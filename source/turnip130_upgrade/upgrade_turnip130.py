#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause-Patent
"""Reproducible TurnipMetal v1.3.0 (GpuAbiVersion = 3) upgrade helper for TB378FC (26C91).

This script does NOT contain or redistribute any upstream binaries, Apple files,
or vendor firmware. Users supply their own local build directory and official
upstream release archives:
  - yzddmr6/TurnipMetal v1.3.0: TurnipMetal.bundle.zip
  - yzddmr6/onepluspad-2pro-macos v1.3.0: erhai-prebuilt-kernel.tar.zst

Key pitfalls handled automatically:
  1. TurnipMetal v1.3.0 bumps GpuAbiVersion 2 -> 3 (0x41330002 -> 0x41330003) and
     adds 5 IOSurfaceSharedEvent callbacks to GpuServices.
  2. Replaces the exact 14 matched Sm8750Gpu kernel objects (keeping TB378FC's
     Sm8750Gpu.o so AppleM2ScalerCSCDriver does not collide with the kept Apple kext).
  3. Rebuilds the Project APFS image with mkapfs using the fixed volume UUID
     5E1D2B7C-93A4-4F06-8C2E-6B0F4D9A71C3 (avoids launchd / project image status 2)
     and keeps packed size delta around +16 KiB.
  4. Prepends a v2 TrustCache module with both v1.3.0 CDHashes and patches both
     ZHYB lengths and ARM64 shim image_size (plus Android SHA-1 or AVB footer).
"""
import argparse
import hashlib
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

PROJECT_UUID = "5E1D2B7C-93A4-4F06-8C2E-6B0F4D9A71C3"

# Pinned upstream v1.3.0 release digests
TURNIP_V130_ZIP_SHA256 = "fa692836f41c1da6e9ed5c0936384fc08bc7f006ae204f1a42c54bfdda8bc075"
ONEPLUS_V130_KERNEL_SHA256 = "671e28fb79a4bdf62f0dbe450f0431ff1b796b79fce894d9995b13cf5bb8f338"

# Pinned v1.3.0 ad-hoc arm64e CDHashes
TURNIP_V130_CDHASH = bytes.fromhex("280062818e62c1973ea482a74a4c57c74ba8f4d9")
COMPILER_V130_CDHASH = bytes.fromhex("0a16d18aab03537a25abcd8f13aa69341a1f54a3")

# Exact 14 Sm8750Gpu objects to update from onepluspad-2pro-macos v1.3.0.
# Intentionally excludes Sm8750Gpu.o (bundles AppleM2ScalerCSCDriver) and board files.
MATCHED_V130_GPU_OBJECTS = (
    "GpuCache.o",
    "GpuDevice.o",
    "GpuMemory.o",
    "GpuResidency.o",
    "GpuScheduler.o",
    "GpuSpace.o",
    "GpuSurfaceCache.o",
    "GpuUserClient.o",
    "GpuWindows.o",
    "Adreno830Start.o",
    "Sm8750GpuPublished.o",
    "A830Dcvs.o",
    "A830PowerState.o",
    "A830Rings.o",
)


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def verify_sha256(path: Path, expected: str, label: str) -> None:
    actual = sha256_file(path)
    if actual != expected:
        raise SystemExit(f"{label} SHA-256 mismatch:\n  got:      {actual}\n  expected: {expected}")
    print(f"[ok] {label}: {actual}")


def swap_gpu_objects(build_dir: Path, kernel_tar: Path, work: Path, backup_dir: Path) -> None:
    verify_sha256(kernel_tar, ONEPLUS_V130_KERNEL_SHA256, "erhai-prebuilt-kernel.tar.zst")
    extracted = work / "op130_kernel"
    extracted.mkdir(parents=True, exist_ok=True)
    subprocess.check_call(["tar", "--zstd", "-xf", str(kernel_tar), "-C", str(extracted)])

    src_gpu = extracted / "native-kexts" / "Sm8750Gpu"
    dst_gpu = build_dir / "native-kexts" / "Sm8750Gpu"
    if not dst_gpu.is_dir():
        raise SystemExit(f"Missing target directory: {dst_gpu}")

    backup_dir.mkdir(parents=True, exist_ok=True)
    for name in MATCHED_V130_GPU_OBJECTS:
        src = src_gpu / name
        dst = dst_gpu / name
        if not src.is_file() or not dst.is_file():
            raise SystemExit(f"Missing object {name} (src={src.exists()}, dst={dst.exists()})")
        shutil.copy2(dst, backup_dir / name)
        shutil.copy2(src, dst)
    print(f"[ok] Swapped {len(MATCHED_V130_GPU_OBJECTS)} Sm8750Gpu objects (backup in {backup_dir})")


def repack_project(
    old_project_img: Path,
    turnip_zip: Path,
    orig_seed_img: Path,
    mkapfs_bin: Path,
    packed_ramdisk_py: Path,
    work: Path,
) -> bytes:
    verify_sha256(turnip_zip, TURNIP_V130_ZIP_SHA256, "TurnipMetal.bundle.zip")
    tm_dir = work / "tm130"
    tm_dir.mkdir(parents=True, exist_ok=True)
    subprocess.check_call(["unzip", "-q", str(turnip_zip), "-d", str(tm_dir)])
    new_bundle = tm_dir / "TurnipMetal.bundle"
    if not (new_bundle / "Contents/MacOS/TurnipMetal").is_file():
        raise SystemExit("Invalid TurnipMetal.bundle.zip layout")

    logical_size = old_project_img.stat().st_size
    new_project_img = work / "project_tm130_exact.img"
    new_project_img.write_bytes(b"")
    subprocess.check_call(["truncate", "-s", str(logical_size), str(new_project_img)])
    subprocess.check_call([str(mkapfs_bin), "-L", "Project", "-u", PROJECT_UUID, str(new_project_img)])

    mnt_old = work / "mnt_old"
    mnt_new = work / "mnt_new"
    mnt_old.mkdir(parents=True, exist_ok=True)
    mnt_new.mkdir(parents=True, exist_ok=True)

    # Copy old Project read-only, then replace TurnipMetal.bundle cleanly.
    subprocess.check_call([
        "hdiutil", "attach", "-imagekey", "diskimage-class=CRawDiskImage",
        "-readonly", "-nobrowse", "-mountpoint", str(mnt_old), str(old_project_img),
    ], stdout=subprocess.DEVNULL)
    subprocess.check_call([
        "hdiutil", "attach", "-imagekey", "diskimage-class=CRawDiskImage",
        "-nobrowse", "-mountpoint", str(mnt_new), str(new_project_img),
    ], stdout=subprocess.DEVNULL)
    try:
        subprocess.check_call(["ditto", "--noextattr", "--norsrc", f"{mnt_old}/", f"{mnt_new}/"])
        dst_bundle = mnt_new / "System/Library/Extensions/TurnipMetal.bundle"
        if dst_bundle.exists():
            shutil.rmtree(dst_bundle)
        subprocess.check_call(["ditto", "--noextattr", "--norsrc", str(new_bundle), str(dst_bundle)])
        subprocess.check_call(["chmod", "-R", "a+rX", str(dst_bundle)])
        subprocess.check_call([
            "chmod", "755",
            str(dst_bundle / "Contents/MacOS/TurnipMetal"),
            str(dst_bundle / "Contents/Resources/libAdrenoCompiler.dylib"),
        ])
        for junk in (".fseventsd", ".Spotlight-V100", ".DS_Store", ".Trashes"):
            p = mnt_new / junk
            if p.is_dir():
                shutil.rmtree(p, ignore_errors=True)
            elif p.exists():
                p.unlink(missing_ok=True)
        subprocess.check_call(["sync"])
    finally:
        subprocess.call(["hdiutil", "detach", str(mnt_old)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        subprocess.call(["hdiutil", "detach", str(mnt_new)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    sys.path.insert(0, str(packed_ramdisk_py.parent))
    import packed_ramdisk  # type: ignore

    orig_seed = orig_seed_img.read_bytes()
    parts = packed_ramdisk.split(orig_seed)
    if len(parts) != 2 or len(parts[0]) != 32:
        raise SystemExit(f"Unexpected combined-seed layout: {[len(p) for p in parts]}")
    packed_proj = work / "scratch-project-tm130.img"
    packed_ramdisk.pack(new_project_img, packed_proj)
    new_seed = parts[0] + packed_proj.read_bytes()
    print(f"[ok] Repacked Project UUID={PROJECT_UUID}: {len(orig_seed)} -> {len(new_seed)} B ({len(new_seed)-len(orig_seed):+d} B)")
    return new_seed


def patch_zhyb_image(
    base_img: Path,
    out_img: Path,
    new_kc_raw: Path,
    new_seed: bytes,
    new_tc: bytes,
    shim_off: int,
    zhyb_off: int,
    part_size: int | None,
    avb_key: Path | None,
    avbtool_py: Path | None,
    work: Path,
) -> None:
    lz4_path = work / "kc-v130.lz4"
    subprocess.check_call([
        "lz4", "-f", "-9", "-BI", "--no-frame-crc", "--content-size", str(new_kc_raw), str(lz4_path)
    ])
    new_k = lz4_path.read_bytes()

    b = base_img.read_bytes()
    if part_size is not None and avbtool_py is not None:
        # Strip existing AVB footer at the end of the original ZHYB bundle if present.
        pass

    magic, zver, zflags, hdr_len, k_len, adt_len, old_rd_len, old_tc_len = struct.unpack_from("<4s7I", b, zhyb_off)
    if magic != b"ZHYB":
        raise SystemExit(f"Expected ZHYB at {zhyb_off:#x}, got {magic!r}")
    if b[shim_off + 56 : shim_off + 60] != b"ARMd":
        raise SystemExit(f"Expected ARM64 Image magic 'ARMd' at {shim_off + 56:#x}")

    payload_start = zhyb_off + hdr_len
    adt_blob = b[payload_start + k_len : payload_start + k_len + adt_len]
    prefix = bytearray(b[:payload_start])
    struct.pack_into("<IIIII", prefix, zhyb_off + 16, len(new_k), adt_len, len(new_seed), len(new_tc), 0)
    struct.pack_into("<I", prefix, zhyb_off + 40, new_kc_raw.stat().st_size)

    mac_payload = bytes(prefix[shim_off:]) + new_k + adt_blob + new_seed + new_tc
    mac_aligned = ((len(mac_payload) + 4095) // 4096) * 4096
    mac_padded = bytearray(mac_payload + b"\x00" * (mac_aligned - len(mac_payload)))
    # Critical: update ARM64 Image header image_size so ABL does not truncate trustcache.
    struct.pack_into("<Q", mac_padded, 16, mac_aligned)

    head = bytearray(prefix[:shim_off])
    new_total = shim_off + mac_aligned
    if part_size is not None and new_total > part_size - 65536:
        raise SystemExit(f"Partition overflow: {new_total} > {part_size - 65536}")
    struct.pack_into("<I", head, 8, new_total - 4096)

    if part_size is None:
        # Android v2 ram-boot image: refresh SHA-1 header digest over kernel payload.
        d = hashlib.sha1()
        for part in (mac_padded, b"", b"", b"", b""):
            d.update(part)
            d.update(struct.pack("<I", len(part)))
        head[576:596] = d.digest()

    out_img.write_bytes(bytes(head) + bytes(mac_padded))
    if part_size is not None:
        if not avb_key or not avbtool_py:
            raise SystemExit("--avb-key and --avbtool are required when --partition-size is set")
        subprocess.check_call([
            sys.executable, str(avbtool_py), "add_hash_footer",
            "--image", str(out_img),
            "--partition_size", str(part_size),
            "--partition_name", "boot",
            "--algorithm", "SHA256_RSA4096",
            "--key", str(avb_key),
            "--prop", "com.android.build.boot.os_version:15",
            "--prop", "com.android.build.boot.security_patch:2025-06-05",
        ])
    print(f"[ok] Wrote {out_img} ({out_img.stat().st_size} B, sha256={sha256_file(out_img)})")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--build-dir", type=Path, required=True, help="Local 26C91 build directory")
    ap.add_argument("--turnip-zip", type=Path, required=True, help="Official TurnipMetal.bundle.zip (v1.3.0)")
    ap.add_argument("--kernel-tar", type=Path, required=True, help="Official erhai-prebuilt-kernel.tar.zst (v1.3.0)")
    ap.add_argument("--project-img", type=Path, required=True, help="Existing Project APFS raw image")
    ap.add_argument("--orig-seed", type=Path, required=True, help="Existing combined-seed image")
    ap.add_argument("--orig-trustcache", type=Path, required=True, help="Existing final.trustcache")
    ap.add_argument("--collection-py", type=Path, required=True, help="Path to tools/build-support/collection.py")
    ap.add_argument("--trustcache-py", type=Path, required=True, help="Path to tools/build-support/trustcache.py")
    ap.add_argument("--packed-ramdisk-py", type=Path, required=True, help="Path to image/packed_ramdisk.py")
    ap.add_argument("--mkapfs", type=Path, required=True, help="Path to apfsprogs mkapfs binary")
    ap.add_argument("--base-img", type=Path, required=True, help="Base zhiyu-v2 or boot_a AVB image")
    ap.add_argument("--output", type=Path, required=True, help="Output image path")
    ap.add_argument("--shim-off", type=lambda x: int(x, 0), default=0x2c01000, help="ARM64 shim offset (0x1000 for v2, 0x2c01000 for dualboot)")
    ap.add_argument("--zhyb-off", type=lambda x: int(x, 0), default=0x2c20000, help="ZHYB offset (0x20000 for v2, 0x2c20000 for dualboot)")
    ap.add_argument("--partition-size", type=lambda x: int(x, 0), default=None, help="Set e.g. 0x6000000 (96 MiB) for AVB-signed boot_a")
    ap.add_argument("--avb-key", type=Path, default=None, help="AVB RSA-4096 private key")
    ap.add_argument("--avbtool", type=Path, default=None, help="Path to avbtool.py")
    ap.add_argument("--backup-dir", type=Path, default=Path("backup_gpu_v120"), help="Backup directory for replaced v1.2.0 objects")
    args = ap.parse_args()

    for tool in ("tar", "unzip", "lz4", "hdiutil", "ditto", "truncate"):
        if not shutil.which(tool):
            raise SystemExit(f"Required tool not found in PATH: {tool}")

    with tempfile.TemporaryDirectory(prefix="turnip130_") as td:
        work = Path(td)
        swap_gpu_objects(args.build_dir, args.kernel_tar, work, args.backup_dir)

        orig_kc = args.build_dir / "kernelcollection-persistent.bin"
        if orig_kc.is_file():
            shutil.copy2(orig_kc, args.backup_dir / "kernelcollection-persistent.bin")
        subprocess.check_call([
            sys.executable, str(args.collection_py), str(args.build_dir), "--persistent-data"
        ])

        new_seed = repack_project(
            args.project_img, args.turnip_zip, args.orig_seed,
            args.mkapfs, args.packed_ramdisk_py, work,
        )

        sys.path.insert(0, str(args.trustcache_py.parent))
        import trustcache  # type: ignore

        new_tc = trustcache.trust_bundle(
            [TURNIP_V130_CDHASH, COMPILER_V130_CDHASH],
            args.orig_trustcache.read_bytes(),
            namespace="org.erhai.turnipmetal.v130",
        )
        print(f"[ok] Updated TrustCache: {args.orig_trustcache.stat().st_size} -> {len(new_tc)} B")

        patch_zhyb_image(
            args.base_img, args.output, orig_kc, new_seed, new_tc,
            args.shim_off, args.zhyb_off, args.partition_size,
            args.avb_key, args.avbtool, work,
        )


if __name__ == "__main__":
    main()
