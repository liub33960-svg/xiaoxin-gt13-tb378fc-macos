#!/usr/bin/env python3
"""
foxshuoInstaller — Pure macOS-native 27.3.1 (26C91) Project + 128 GiB Disk + TrustCache + Dual-Boot Builder.
Zero x86, zero KVM, zero Docker.

Usage:
  1) Verify recipe & all firmware/userland inputs (no sudo):
       python3 build_26c91_system_mac.py --dry-recipe
  2) Build complete 26C91 Project + 128 GiB APFS Disk + TrustCache + boot images (requires sudo for APFS ownership):
       sudo python3 build_26c91_system_mac.py
"""
import argparse
import os
import runpy
import shutil
import subprocess
import sys
from pathlib import Path

PROJECT_ROOT = Path(os.environ.get("FOXSHUO_WORKSPACE", str(Path(__file__).resolve().parents[2])))
VOIDDEL = PROJECT_ROOT / "stage4/voiddel_26c91"
BUILD = PROJECT_ROOT / "stage4/build_26c91"
IN_APPLE = PROJECT_ROOT / "stage4/inputs_26c91/apple"
VENDOR_FW = PROJECT_ROOT / "vendor-fw-zhiyu"


def ensure_layout():
    """Link prebuilt userland dirs and vendor firmware into BUILD where VoidDel desktop.py expects them."""
    pre_u = BUILD / "prebuilt/userland"
    for name in ("graphics", "wifi", "rotate", "krunkit", "utilities"):
        dst = BUILD / name
        if not dst.exists():
            dst.symlink_to(pre_u / name)

    # Link vendor firmware into VoidDel's expected firmware path if needed
    fw_dst = VOIDDEL / "firmware/vendor/zhiyu"
    if not fw_dst.exists() and VENDOR_FW.is_dir():
        fw_dst.parent.mkdir(parents=True, exist_ok=True)
        fw_dst.symlink_to(VENDOR_FW)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--dry-recipe", action="store_true", help="Only generate desktop.toml and verify all inputs (no sudo)")
    p.add_argument("--size-mib", type=int, default=131072, help="System disk size in MiB (default 131072 = 128 GiB)")
    p.add_argument("--user", default="dou", help="Default macOS username (lowercase [a-z][a-z0-9_]*)")
    p.add_argument("--password", default="123456", help="Default macOS password")
    args = p.parse_args()

    ensure_layout()
    os.environ["BOARD"] = "zhiyu"
    os.environ["APFS_PREBUILT_DIR"] = str(BUILD / "apfsprogs/mkapfs")

    work = BUILD / "desktop_26c91"
    work.mkdir(parents=True, exist_ok=True)

    # Create custom user recipe with DOU account + zh-Hans + foxshuo apps
    custom_recipe = work / "foxshuo_recipe.toml"
    custom_recipe.write_text(
        f'[settings]\n'
        f'user = "{args.user}"\n'
        f'password = "{args.password}"\n'
        f'auto_login = true\n'
        f'skip_setup = true\n'
        f'language = "zh-Hans"\n'
        f'locale = "zh_CN"\n'
    )

    desktop_mod = runpy.run_path(str(VOIDDEL / "tools/build-support/desktop.py"))
    print("[1/3] Generating 26C91 desktop.toml recipe and verifying all firmware/userland inputs ...")
    recipe_path = desktop_mod["desktop_recipe"](BUILD, custom_recipe, work, development=False)
    print(f"      OK recipe generated: {recipe_path} ({recipe_path.stat().st_size} B)")

    if args.dry_recipe:
        print("DRY-RECIPE PASS! All firmware, TurnipMetal 1.2.0, krunkit, and userland files verified.")
        return

    if os.geteuid() != 0:
        sys.exit("ERROR: Building APFS volumes with proper macOS ownership (0:0 / 501:20) requires sudo.\n"
                 f"Run: sudo python3 {Path(__file__).resolve()}")

    if (work / "scratch-project.img").is_file() and (work / "project.img").is_file():
        print("[2/3] Reusing already-built & verified 26C91 Project APFS volume (scratch-project.img) ...")
    else:
        print("[2/3] Building 26C91 Project APFS volume (scratch-project.img) natively on Mac ...")
        subprocess.run(
            [
                sys.executable,
                str(VOIDDEL / "image/build_volumes.py"),
                "Project",
                str(IN_APPLE / "26C91"),
                str(work),
                "--recipe", str(recipe_path),
            ],
            check=True,
            env=os.environ,
        )

    print(f"[3/3] Building {args.size_mib // 1024} GiB 26C91 APFS System+Preboot+Data+VM disk natively on Mac ...")
    full_log = work / "build_disk_full.log"
    with open(full_log, "w") as lf:
        proc = subprocess.Popen(
            [
                sys.executable, "-u",
                str(VOIDDEL / "image/build_volumes.py"),
                "Disk",
                str(IN_APPLE / "26C91"),
                str(work),
                "--recipe", str(recipe_path),
                "--size-mib", str(args.size_mib),
            ],
            env=os.environ,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
        )
        assert proc.stdout is not None
        for line in proc.stdout:
            sys.stdout.write(line)
            sys.stdout.flush()
            lf.write(line)
            lf.flush()
        rc = proc.wait()
    if rc != 0:
        raise subprocess.CalledProcessError(rc, proc.args)
    print("\n=== ALL 26C91 APFS VOLUMES BUILT & VERIFIED NATIVELY ON MAC ===")
    for name in ("scratch-project.img", "disk.img", "scratch-disk.img", "disk.json"):
        fp = work / name
        if fp.exists():
            print(f"  {fp.name}: {fp.stat().st_size / 1048576:.2f} MiB")


if __name__ == "__main__":
    main()
