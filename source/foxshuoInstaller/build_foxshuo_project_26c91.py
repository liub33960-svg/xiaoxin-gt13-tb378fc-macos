#!/usr/bin/env python3
"""
foxshuoInstaller — Build slim foxshuo Project volume (replaces upstream apps with foxshuoControl + foxshuoCamera,
drops optional 9.8 MiB krunkit), final.trustcache, zero-flash v2 image, AND 96 MiB AVB dual-boot boot_a image.

Run with sudo on Mac:
  sudo python3 build_foxshuo_project_26c91.py
"""
import hashlib
import os
import runpy
import struct
import subprocess
import sys
import tempfile
import tomllib
from pathlib import Path

ROOT = Path(os.environ.get("FOXSHUO_WORKSPACE", str(Path(__file__).resolve().parents[2])))
VOIDDEL = ROOT / "stage4/voiddel_26c91"
KEXT_WORK = ROOT / "stage4/kext_work/zhiyu-macos"
BUILD = ROOT / "stage4/build_26c91"
IN_APPLE = ROOT / "stage4/inputs_26c91/apple/26C91"
OUT = BUILD / "foxshuo_out"

KC = BUILD / "kernelcollection-persistent.bin"
DISK_SEED = BUILD / "desktop_26c91/scratch-disk.img"
SHIM = KEXT_WORK / "out/zhiyu-xnu-shim.bin"
DTB = KEXT_WORK / "out/zhiyu.hw.dtb"
PACK_BOOT = KEXT_WORK / "tools/pack-boot.py"
AVB_KEY = ROOT / "stage4/stage0_boot/avb_testkey_rsa4096.pem"
AVBTOOL = KEXT_WORK / "tools/build-support/avbtool.py"
V563_V2 = ROOT / "stage4/v5_upgrade/out/zhiyu-v2-v563-af.img"
DUALBOOT_TMPL = ROOT / "stage4/v5_upgrade/out/zhiyu-boot-v563-af-dt2w-delay-quiet-clean-powerhq-377-awdl-nobootloader-torch-sdhc202-audio-gpuboost-clean-glass-avb.img"

CMDLINE_26C91_FOXSHUO = (
    "pstore-console=0xa3500000 pstore-console-size=0x200000 sheng-smp=1 vm_compressor=4 "
    "sm8750-usb=2 sm8750-usb-shell=1 sm8750-usb-handoff=1 sm8750-usb-smmu=2 sm8750-usbhost=1 "
    "droidvm-timebase-hz=24000000 native-ufs-root=1 offline-apfs-load=1 rootauth=0 "
    "sm8750-gpu=2 sm8750-gpu-suspend=1 native-ufs-suspend=1 panic_on_crash_disabled=1 "
    "acm_fastsim=1 data-persist=2 native-gop-display-builtin=1 project-image=1 "
    "sm8750-cpuidle=2 cs-native4k-threads=6 sm8750-rtc=1 sm8750-rtc-sdam-offset=0x60 "
    "sm8750-wifi=8 sm8750-wifi-iova=1 sm8750-wifi-apple80211=1 sm8750-wifi-phy=3 "
    "sm8750-wifi-country=CN sm8750-wifi-sheng=0x7b sm8750-wifi-sleepoff=2 "
    "sm8750-bt=1 bt_pcie_srs=2 bt-transport-override=3 "
    "sm8750-policy=2 sm8750-sleep=1 sm8750-sleep-wake=0x5 zhiyu-double-tap=1 "
    "erhai-backlight=2 erhai-buttons=1 sm8750-torch=2 sm8750-dpu=2 sm8750-dpu-flip=4 "
    "sm8750-dpu-ahb-vote=1 native-gop-display-flip=1 native-gop-display-night-shift=1 "
    "native-gop-display-shot=1 sm8750-video=1 sm8750-video-vt=1 sm8750-sensors=1 sm8750-rotate=3"
)

sys.path.insert(0, str(VOIDDEL / "image"))
import apfs_mac  # noqa: E402


def is_macho_header(path: Path) -> bool:
    try:
        with path.open("rb") as f:
            magic = f.read(4)
        return magic in (b"\xcf\xfa\xed\xfe", b"\xfe\xed\xfa\xcf", b"\xca\xfe\xba\xbe", b"\xbe\xba\xfe\xca")
    except OSError:
        return False


def collect_project_cdhashes(project_img: Path) -> list[bytes]:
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
                    if fp.is_symlink() or not fp.is_file() or not is_macho_header(fp):
                        continue
                    scanned += 1
                    try:
                        h = cdhash_fn(fp)
                        if len(h) == 20:
                            hashes.add(bytes(h))
                    except Exception as e:
                        print(f"  [warn] skip {fp.relative_to(mp)}: {e}")
                print(f"  Scanned {scanned} Mach-O files in foxshuo project.img -> {len(hashes)} unique CDHashes")
            finally:
                subprocess.run(["umount", str(mp)], check=False)
    finally:
        subprocess.run(["hdiutil", "detach", whole, "-force"], check=False, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return sorted(hashes)


def extract_26c91_adt(dest: Path) -> None:
    d = V563_V2.read_bytes()
    pos = 0x20000
    zm, zv, zf, zhdr, zk, za, zs, zt, zg, zp, zrk, _ = struct.unpack_from("<12I", d, pos)
    assert zm == 0x4259485A and zv == 1 and zhdr == 1072
    adt = bytearray(d[pos + zhdr + zk : pos + zhdr + zk + za])
    old_u = b"A1F403C5-3F35-493E-9265-223E2549ECF9"
    new_u = b"F0E48403-5DA1-4FCB-9A47-9ECA8B7D9D5A"
    assert adt.count(old_u) == 1
    adt = adt.replace(old_u, new_u, 1)
    assert new_u in adt and b"0BAB6062-B9B4-4F63-BA6D-B774C1509568" in adt and b"8748FE31-7E7F-4BFA-A7E2-7A4F5E14D0F6" in adt
    dest.write_bytes(bytes(adt))


def main():
    if os.geteuid() != 0:
        sys.exit(f"ERROR: Run with sudo: sudo python3 {Path(__file__).resolve()}")

    OUT.mkdir(parents=True, exist_ok=True)
    os.environ["BOARD"] = "zhiyu"
    os.environ["FOXSHUO_SLIM"] = "1"
    os.environ["APFS_PREBUILT_DIR"] = str(BUILD / "apfsprogs/mkapfs")

    # 1. Generate slim foxshuo recipe (foxshuoControl + foxshuoCamera, NO upstream apps, NO krunkit)
    print("[1/5] Generating slim foxshuo desktop.toml (foxshuoControl + foxshuoCamera, no krunkit/upstream apps) ...")
    custom_recipe = OUT / "foxshuo_recipe.toml"
    default_user = os.environ.get("FOXSHUO_USER", "user")
    default_pass = os.environ.get("FOXSHUO_PASSWORD", "123456")
    custom_recipe.write_text(
        f'[settings]\nuser = "{default_user}"\npassword = "{default_pass}"\n'
        'auto_login = true\nskip_setup = true\nlanguage = "zh-Hans"\nlocale = "zh_CN"\n'
    )
    desktop_mod = runpy.run_path(str(VOIDDEL / "tools/build-support/desktop.py"))
    recipe_path = desktop_mod["desktop_recipe"](BUILD, custom_recipe, OUT, development=False)
    rtext = recipe_path.read_text()
    assert "foxshuoControl.app" in rtext and "foxshuoCamera.app" in rtext
    assert "ErhaiTouchKeyboard.app" in rtext and "erhai-osk" in rtext and "org.foxshuo.control.plist" in rtext
    for bad in ("ErhaiStatus.app", "ErhaiCamera.app", "ErhaiPen.app", "krunkit"):
        assert bad not in rtext, f"Unexpected upstream item leaked into desktop.toml: {bad}"
    print("      OK verified: foxshuoControl (auto-start) + foxshuoCamera + lock-screen OSK IN; ErhaiStatus/Camera/Pen/krunkit OUT")

    # 2. Build slim Project APFS volume
    print("[2/5] Building slim foxshuo Project volume natively on Mac ...")
    proj_log = Path("/tmp/foxshuo_project_build.log")
    with open(proj_log, "w") as lf:
        proc = subprocess.Popen(
            [sys.executable, "-u", str(VOIDDEL / "image/build_volumes.py"), "Project", str(IN_APPLE), str(OUT), "--recipe", str(recipe_path)],
            env=os.environ, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
        )
        assert proc.stdout is not None
        for line in proc.stdout:
            sys.stdout.write(line); sys.stdout.flush()
            lf.write(line); lf.flush()
        rc = proc.wait()
    os.chmod(proj_log, 0o644)
    if rc != 0:
        raise subprocess.CalledProcessError(rc, proc.args)
    proj_seed = OUT / "scratch-project.img"
    print(f"      OK slim scratch-project.img: {proj_seed.stat().st_size / 1048576:.2f} MiB")

    # 3. Build final.trustcache with all foxshuo Project Mach-Os
    print("[3/5] Building final.trustcache (Apple 26C91 + foxshuo Project Mach-Os) ...")
    apple_trust = runpy.run_path(str(VOIDDEL / "image/apple_trust.py"))
    lock = tomllib.loads((VOIDDEL / "pins/apple.lock.toml").read_text())
    apple_tc = apple_trust["apple_bundle"](IN_APPLE, [m for m in lock["member"] if m.get("source") == "26C91"])
    proj_hashes = collect_project_cdhashes(OUT / "project.img")
    tc_mod = runpy.run_path(str(VOIDDEL / "tools/build-support/trustcache.py"))
    final_tc = tc_mod["trust_bundle"](proj_hashes, apple_tc, namespace="org.foxshuo.zhiyu.26c91.v2")
    final_tc_path = OUT / "final.trustcache"
    final_tc_path.write_bytes(final_tc)
    print(f"      OK final.trustcache: {len(final_tc)} B")

    # 4. Pack zero-flash v2 image
    print("[4/5] Packing zero-flash zhiyu-v2-26C91-foxshuo.img ...")
    adt_path = OUT / "zhiyu-26c91.adt"
    extract_26c91_adt(adt_path)
    combined_seed = OUT / "combined-seed-26C91-foxshuo.img"
    dseed = DISK_SEED.read_bytes()
    pseed = proj_seed.read_bytes()
    assert len(dseed) == 32 and dseed[:8] == b"DBRDISK1" and pseed[:8] == b"DBRDISK1"
    combined_seed.write_bytes(dseed + pseed)

    out_v2 = OUT / "zhiyu-v2-26C91-foxshuo.img"
    env = os.environ.copy()
    env["PATH"] = f"{ROOT / 'stage4/foxshuoUpdater/bin'}:{env.get('PATH', '')}"
    subprocess.run(
        [
            sys.executable, str(PACK_BOOT),
            "--mode", "appended", "--compress-kernel", "lz4",
            "--shim", str(SHIM), "--kernel", str(KC), "--adt", str(adt_path),
            "--seed", str(combined_seed), "--trust", str(final_tc_path), "--dtb", str(DTB),
            "--cmdline", CMDLINE_26C91_FOXSHUO, "--output", str(out_v2),
        ],
        check=True, env=env,
    )
    print(f"      OK {out_v2.name}: {out_v2.stat().st_size / 1048576:.2f} MiB")

    # 5. Assemble 96 MiB AVB-signed dual-boot boot_a image (if payload fits!)
    print("[5/5] Assembling 96 MiB AVB dual-boot image -> zhiyu-boot-26C91-foxshuo-dualboot-avb.img ...")
    tmpl = bytearray(DUALBOOT_TMPL.read_bytes())
    meta_off = tmpl.find(b"ZHIYU-BENTO-V1\x00\x00")
    assert meta_off != -1
    _, _, _, macos_off = struct.unpack_from("<QIIQ", tmpl, meta_off + 16)
    v2_raw = out_v2.read_bytes()
    v2_ksize = struct.unpack_from("<I", v2_raw, 8)[0]
    payload = v2_raw[4096 : 4096 + v2_ksize]
    if len(payload) % 4096:
        payload += b"\x00" * (4096 - len(payload) % 4096)
    new_ksize = macos_off + len(payload)
    headroom = 0x6000000 - new_ksize
    print(f"      macos_off={macos_off / 1048576:.2f} MiB, payload={len(payload) / 1048576:.2f} MiB, total={new_ksize / 1048576:.2f} MiB, headroom={headroom / 1024:.0f} KiB")
    if headroom >= 128 * 1024:
        out_avb = OUT / "zhiyu-boot-26C91-foxshuo-dualboot-avb.img"
        img = bytearray(tmpl[: 4096 + macos_off])
        img.extend(payload)
        struct.pack_into("<I", img, 8, new_ksize)
        out_avb.write_bytes(img)
        subprocess.run(
            [
                sys.executable, str(AVBTOOL), "add_hash_footer",
                "--image", str(out_avb),
                "--partition_name", "boot", "--partition_size", "100663296",
                "--algorithm", "SHA256_RSA4096", "--key", str(AVB_KEY),
                "--prop", "com.android.build.boot.os_version:15",
                "--prop", "com.android.build.boot.security_patch:2025-06-05",
            ],
            check=True,
        )
        print(f"      OK {out_avb.name}: 96.00 MiB, sha256={hashlib.sha256(out_avb.read_bytes()).hexdigest()}")
    else:
        print(f"      [WARN] Payload slightly exceeds 96 MiB dual-boot slot by {-headroom / 1024:.0f} KiB; zero-flash v2 ready!")

    for p in OUT.iterdir():
        try:
            os.chmod(p, 0o644)
        except OSError:
            pass
    print("\n=== DONE! FOXSHUO 26C91 IMAGES READY IN:", OUT, "===")


if __name__ == "__main__":
    main()
