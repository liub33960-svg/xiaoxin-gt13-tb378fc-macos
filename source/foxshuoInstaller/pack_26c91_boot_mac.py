#!/usr/bin/env python3
"""
foxshuoInstaller — Step 3b: Pack 27.3.1 (26C91) zero-flash LZ4 test image (zhiyu-v2-26C91.img).

Environment:
  FOXSHUO_WORKSPACE   Workspace root containing stage4/kext_work/zhiyu-macos and stage4/build_26c91.
  ADT_PATH            Optional pre-built 26C91 ADT file path (skips template extraction).
  V563_V2_TEMPLATE    Optional 26C62 zhiyu-v2 image path to extract & patch the System UUID into 26C91 ADT.

Usage (requires sudo because scratch-project.img is 0600 root):
  sudo FOXSHUO_WORKSPACE="$PWD" python3 source/foxshuoInstaller/pack_26c91_boot_mac.py
"""
import argparse
import hashlib
import os
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(os.environ.get("FOXSHUO_WORKSPACE", str(Path(__file__).resolve().parents[2])))
KEXT_WORK = ROOT / "stage4/kext_work/zhiyu-macos"
BUILD = ROOT / "stage4/build_26c91"
OUT = BUILD / "out_26c91"

KC = BUILD / "kernelcollection-persistent.bin"
DISK_SEED = BUILD / "desktop_26c91/scratch-disk.img"
PROJ_SEED = BUILD / "desktop_26c91/scratch-project.img"
COMBINED_SEED = OUT / "combined-seed-26C91.img"
TRUST = OUT / "final.trustcache"
SHIM = KEXT_WORK / "out/zhiyu-xnu-shim.bin"
DTB = KEXT_WORK / "out/zhiyu.hw.dtb"
PACK_BOOT = KEXT_WORK / "tools/pack-boot.py"

OLD_SYS_UUID = b"A1F403C5-3F35-493E-9265-223E2549ECF9"  # 27.3 (26C62)
NEW_SYS_UUID = b"F0E48403-5DA1-4FCB-9A47-9ECA8B7D9D5A"  # 27.3.1 (26C91)

# Baseline 26C91 cmdline with verified TB378FC hardware flags
CMDLINE_26C91 = (
    "pstore-console=0xa3500000 pstore-console-size=0x200000 sheng-smp=1 vm_compressor=4 "
    "sm8750-usb=2 sm8750-usb-hid=1 droidvm-timebase-hz=24000000 native-ufs-root=1 "
    "offline-apfs-load=1 rootauth=0 sm8750-gpu=2 sm8750-gpu-user-vm=1 sm8750-gpu-mem=paged "
    "sm8750-gpu-idle=2 sm8750-gpu-idle-ddr=3 panic_on_crash_disabled=1 acm_fastsim=1 "
    "data-persist=2 native-gop-display-builtin=1 project-image=1 sm8750-cpuidle=2 "
    "sm8750-rtc=1 sm8750-rtc-sdam-offset=0x60 sm8750-wifi=8 sm8750-wifi-iova=1 sm8750-wifi-apple80211=1 "
    "sm8750-wifi-sheng=0x7b sm8750-bt=1 bt_pcie_srs=2 bt-transport-override=3 "
    "sm8750-policy=2 sm8750-sleep=1 sm8750-sleep-state=3 sm8750-llcc-island-live=1 "
    "sm8750-sleep-wake=0x5 zhiyu-buttons=1 zhiyu-backlight=1 sm8750-dpu=2 sm8750-dpu-flip=4 "
    "sm8750-dpu-pcc=1 native-gop-display-flip-lossless=1 native-gop-display-night-shift=1 "
    "sm8750-sensors=4 sm8750-sensors-rotate=2"
)


def extract_adt_from_v2(template_v2: Path, dest: Path) -> None:
    d = template_v2.read_bytes()
    pos = 0x20000
    zm, zv, _zf, zhdr, zk, za, *_ = struct.unpack_from("<12I", d, pos)
    if not (zm == 0x4259485A and zv == 1 and zhdr == 1072):
        raise ValueError(f"Unexpected ZHYB header in {template_v2}: magic={zm:#x} ver={zv} hdr={zhdr}")
    adt = bytearray(d[pos + zhdr + zk : pos + zhdr + zk + za])
    if adt.count(OLD_SYS_UUID) != 1:
        raise ValueError(f"Expected exactly 1 old System UUID in ADT, got {adt.count(OLD_SYS_UUID)}")
    adt = adt.replace(OLD_SYS_UUID, NEW_SYS_UUID, 1)
    assert NEW_SYS_UUID in adt and OLD_SYS_UUID not in adt
    dest.write_bytes(bytes(adt))
    print(f"  OK generated {dest.name}: {len(adt)} B (System UUID -> {NEW_SYS_UUID.decode()})")


def main():
    ap = argparse.ArgumentParser(description="Pack 26C91 zero-flash LZ4 zhiyu-v2 image")
    ap.add_argument("--adt", default=os.environ.get("ADT_PATH", ""), help="Pre-built 26C91 ADT file")
    ap.add_argument("--template-v2", default=os.environ.get("V563_V2_TEMPLATE", ""), help="26C62 zhiyu-v2 image to derive ADT from")
    ap.add_argument("--cmdline", default=CMDLINE_26C91, help="Override kernel command line")
    ap.add_argument("--output", default=str(OUT / "zhiyu-v2-26C91.img"), help="Output boot image path")
    args = ap.parse_args()

    if os.geteuid() != 0:
        sys.exit(f"ERROR: Run with sudo: sudo FOXSHUO_WORKSPACE=\"$PWD\" python3 {Path(__file__).resolve()}")

    OUT.mkdir(parents=True, exist_ok=True)
    adt_path = Path(args.adt) if args.adt else (OUT / "zhiyu-26c91.adt")
    if not args.adt:
        if not args.template_v2:
            sys.exit(
                "ERROR: Provide either --adt /path/to/zhiyu-26c91.adt "
                "or --template-v2 /path/to/zhiyu-v2-26c62.img (or set ADT_PATH / V563_V2_TEMPLATE)."
            )
        extract_adt_from_v2(Path(args.template_v2), adt_path)

    # Concatenate 32-byte empty system-disk seed + packed Project image (ProjectDisk.h)
    disk_seed = DISK_SEED.read_bytes()
    proj_seed = PROJ_SEED.read_bytes()
    assert len(disk_seed) == 32 and disk_seed[:8] == b"DBRDISK1" and proj_seed[:8] == b"DBRDISK1"
    COMBINED_SEED.write_bytes(disk_seed + proj_seed)
    os.chmod(COMBINED_SEED, 0o644)
    print(f"  OK combined-seed-26C91.img: {len(disk_seed)}B + {len(proj_seed)}B = {COMBINED_SEED.stat().st_size}B")

    out_v2 = Path(args.output)
    print(f"[pack] Packing zero-flash LZ4 image -> {out_v2.name} ...")
    subprocess.run(
        [
            sys.executable,
            str(PACK_BOOT),
            "--mode", "appended",
            "--compress-kernel", "lz4",
            "--shim", str(SHIM),
            "--kernel", str(KC),
            "--adt", str(adt_path),
            "--seed", str(COMBINED_SEED),
            "--trust", str(TRUST),
            "--dtb", str(DTB),
            "--cmdline", args.cmdline,
            "--output", str(out_v2),
        ],
        check=True,
    )
    os.chmod(out_v2, 0o644)
    os.chmod(adt_path, 0o644)
    sha = hashlib.sha256(out_v2.read_bytes()).hexdigest()
    print("\n=== ZERO-FLASH 26C91 BOOT IMAGE READY ===")
    print(f"  Path   : {out_v2}")
    print(f"  Size   : {out_v2.stat().st_size / 1048576:.2f} MiB")
    print(f"  SHA256 : {sha}")


if __name__ == "__main__":
    main()
