#!/usr/bin/env python3
"""
foxshuoInstaller — Step 3: Build final.trustcache + macos-store-26C91.simg + macos-store-header-26C91.simg
natively on macOS (zero x86 / zero KVM / zero Docker).

Environment:
  FOXSHUO_WORKSPACE   Workspace root containing stage4/voiddel_26c91, stage4/build_26c91,
                      and stage4/inputs_26c91/apple/26C91.
  MACOS_PART_BYTES    Exact byte size of target /dev/block/by-name/macos partition
                      (default: 0x2079DFB000 = 139,483,656,192 B on TB378FC 256 GB layout B).

Usage (requires sudo because project.img and disk.img are 0600 root):
  sudo FOXSHUO_WORKSPACE="$PWD" python3 source/foxshuoInstaller/pack_26c91_all_mac.py
"""
import hashlib
import os
import runpy
import subprocess
import sys
import tempfile
import tomllib
from pathlib import Path

ROOT = Path(os.environ.get("FOXSHUO_WORKSPACE", str(Path(__file__).resolve().parents[2])))
VOIDDEL = ROOT / "stage4/voiddel_26c91"
BUILD = ROOT / "stage4/build_26c91"
WORK = BUILD / "desktop_26c91"
IN_APPLE = ROOT / "stage4/inputs_26c91/apple/26C91"
OUT = BUILD / "out_26c91"
PARTITION_BYTES = int(os.environ.get("MACOS_PART_BYTES", str(0x2079DFB000)), 0)

sys.path.insert(0, str(VOIDDEL / "image"))
import apfs_mac  # noqa: E402
import system_disk  # noqa: E402


def build_apple_trustcache(dest: Path) -> bytes:
    """Unwrap Apple's 3 26C91 IM4P trustcaches into a single DarwinBoot sidecar bundle."""
    apple_trust = runpy.run_path(str(VOIDDEL / "image/apple_trust.py"))
    lock = tomllib.loads((VOIDDEL / "pins/apple.lock.toml").read_text())
    members = [m for m in lock["member"] if m.get("source") == "26C91"]
    bundle = apple_trust["apple_bundle"](IN_APPLE, members)
    dest.write_bytes(bundle)
    return bundle


def is_macho_header(path: Path) -> bool:
    try:
        with path.open("rb") as f:
            magic = f.read(4)
        return magic in (
            b"\xcf\xfa\xed\xfe",  # MH_MAGIC_64
            b"\xfe\xed\xfa\xcf",  # MH_CIGAM_64
            b"\xca\xfe\xba\xbe",  # FAT_MAGIC
            b"\xbe\xba\xfe\xca",  # FAT_CIGAM
        )
    except OSError:
        return False


def collect_project_cdhashes(project_img: Path) -> list[bytes]:
    """Mount project.img read-only and compute 20-byte SHA-256 CDHash for every signed Mach-O."""
    trust_mod = runpy.run_path(str(VOIDDEL / "userland/camera/trust.py"))
    cdhash_fn = trust_mod["cdhash"]
    hashes: set[bytes] = set()
    whole, _ = apfs_mac._hdiutil_attach_raw(project_img, readonly=True)
    try:
        vols = apfs_mac._apfs_volumes_for_whole_disk(whole, 0, expect_main=False)
        with tempfile.TemporaryDirectory(prefix="foxshuo_tc_") as td:
            mp = Path(td) / "proj"
            apfs_mac._mount_apfs_volume(vols[0]["dev"], mp, readonly=True)
            try:
                scanned = 0
                for fp in sorted(mp.rglob("*")):
                    if fp.is_symlink() or not fp.is_file():
                        continue
                    if not is_macho_header(fp):
                        continue
                    scanned += 1
                    try:
                        h = cdhash_fn(fp)
                        if len(h) == 20:
                            hashes.add(bytes(h))
                    except Exception as e:
                        print(f"  [warn] skipping unsigned/unparseable Mach-O {fp.relative_to(mp)}: {e}")
                print(f"  Scanned {scanned} Mach-O files in project.img -> {len(hashes)} unique CDHashes")
            finally:
                subprocess.run(["umount", str(mp)], check=False)
    finally:
        subprocess.run(
            ["hdiutil", "detach", whole, "-force"],
            check=False,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
    return sorted(hashes)


def main():
    if os.geteuid() != 0:
        sys.exit(f"ERROR: Run with sudo: sudo FOXSHUO_WORKSPACE=\"$PWD\" python3 {Path(__file__).resolve()}")

    OUT.mkdir(parents=True, exist_ok=True)
    os.chmod(OUT, 0o755)

    # 1. Build final.trustcache
    print("[1/3] Building 26C91 apple.trustcache + final.trustcache (all project.img Mach-Os) ...")
    apple_tc_path = OUT / "apple.trustcache"
    apple_tc = build_apple_trustcache(apple_tc_path)
    proj_hashes = collect_project_cdhashes(WORK / "project.img")
    tc_mod = runpy.run_path(str(VOIDDEL / "tools/build-support/trustcache.py"))
    final_tc = tc_mod["trust_bundle"](proj_hashes, apple_tc, namespace="org.foxshuo.zhiyu.26c91")
    final_tc_path = OUT / "final.trustcache"
    final_tc_path.write_bytes(final_tc)
    print(f"      OK final.trustcache: {len(final_tc)} B, sha256={hashlib.sha256(final_tc).hexdigest()}")

    # 2. Build macos-store-26C91.simg + macos-store-header-26C91.simg
    print("[2/3] Generating Android sparse SHNGDATA+SHNGEXT1 store images for /dev/block/by-name/macos ...")
    store_simg = OUT / "macos-store-26C91.simg"
    hdr_simg = OUT / "macos-store-header-26C91.simg"
    for p in (store_simg, hdr_simg):
        if p.exists():
            p.unlink()
    pages, present, meta_sha = system_disk.store_image(WORK / "disk.img", store_simg, PARTITION_BYTES)
    system_disk.store_header_image(hdr_simg, PARTITION_BYTES, pages, present)
    print(f"      OK pages={pages} present={present} ({present * 4096 / (1024**3):.2f} GiB data) meta_sha={meta_sha}")
    print(f"      OK {store_simg.name}: {store_simg.stat().st_size / (1024**3):.2f} GiB")
    print(f"      OK {hdr_simg.name}: {hdr_simg.stat().st_size} B")

    # 3. Make output files readable by normal user for boot packing & adb streaming
    for p in OUT.iterdir():
        try:
            os.chmod(p, 0o644)
        except OSError:
            pass
    print("[3/3] Done! All Step 3 artifacts ready in:", OUT)


if __name__ == "__main__":
    main()
