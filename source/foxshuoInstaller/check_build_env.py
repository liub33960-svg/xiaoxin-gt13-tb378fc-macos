#!/usr/bin/env python3
"""
foxshuoInstaller — Pre-flight environment & workspace checker for macOS 27.3.1 (26C91) builds.

Checks host tools (Apple Silicon Mac, zero x86 / zero KVM / zero Docker), Python version,
FOXSHUO_WORKSPACE layout, upstream repos, and user-supplied Apple / vendor inputs.
Never modifies files or downloads proprietary binaries.

Usage:
  FOXSHUO_WORKSPACE="$PWD" python3 source/foxshuoInstaller/check_build_env.py
"""
import os
import platform
import shutil
import subprocess
import sys
from pathlib import Path

REQUIRED_TOOLS = [
    ("git", "xcode-select --install"),
    ("clang", "xcode-select --install"),
    ("clang++", "xcode-select --install"),
    ("swiftc", "xcode-select --install"),
    ("lz4", "brew install lz4"),
    ("adb", "brew install --cask android-platform-tools"),
    ("fastboot", "brew install --cask android-platform-tools"),
    ("hdiutil", "built into macOS"),
    ("diskutil", "built into macOS"),
    ("fsck_apfs", "built into macOS"),
]

OPTIONAL_TOOLS = [
    ("llvm-objcopy", "brew install llvm (only needed if rebuilding stage0_boot)"),
    ("mkfs.ext4", "brew install e2fsprogs (only needed for Linux image tooling)"),
]


def ok(msg: str) -> None:
    print(f"  [OK]   {msg}")


def warn(msg: str) -> None:
    print(f"  [WARN] {msg}")


def miss(msg: str, fix: str = "") -> None:
    print(f"  [MISS] {msg}")
    if fix:
        print(f"         -> {fix}")


def main() -> int:
    failures = 0
    print("=== 1. Host & Python ===")
    sys_name = platform.system()
    arch = platform.machine()
    if sys_name == "Darwin":
        ok(f"OS: macOS ({arch})")
        if arch != "arm64":
            warn("Non-arm64 Mac detected; pure Mac build chain is tested on Apple Silicon (arm64).")
    else:
        miss(f"OS: {sys_name} ({arch}) — macOS (hdiutil/diskutil/fsck_apfs) is required.")
        failures += 1

    py_ver = sys.version_info
    if (py_ver.major, py_ver.minor) >= (3, 11):
        ok(f"Python: {py_ver.major}.{py_ver.minor}.{py_ver.micro} (tomllib available)")
    else:
        miss(f"Python: {py_ver.major}.{py_ver.minor} — Python 3.11+ required for tomllib", "brew install python@3.12")
        failures += 1

    print("\n=== 2. Required CLI Tools ===")
    for tool, fix in REQUIRED_TOOLS:
        path = shutil.which(tool)
        if path:
            ok(f"{tool} -> {path}")
        else:
            miss(tool, fix)
            failures += 1

    print("\n=== 3. Optional CLI Tools ===")
    for tool, fix in OPTIONAL_TOOLS:
        path = shutil.which(tool)
        if path:
            ok(f"{tool} -> {path}")
        else:
            warn(f"{tool} not found ({fix})")

    print("\n=== 4. Workspace Layout & Upstream Repos ===")
    ws_env = os.environ.get("FOXSHUO_WORKSPACE", "")
    ws = Path(ws_env) if ws_env else Path.cwd()
    if ws_env:
        ok(f"FOXSHUO_WORKSPACE={ws}")
    else:
        warn(f"FOXSHUO_WORKSPACE not set; defaulting to cwd: {ws}")

    checks = [
        (ws / "stage4/voiddel_26c91", "git clone https://github.com/VoidDel/XiaoxinPad-Pro-GT13-macOS.git stage4/voiddel_26c91"),
        (ws / "stage4/voiddel_26c91/image/apfs_mac.py", "cp <OPEN_SOURCE_REPO>/source/foxshuoInstaller/apfs_mac.py stage4/voiddel_26c91/image/apfs_mac.py"),
        (ws / "stage4/voiddel_26c91/drivers/board/zhiyu/touch/DoubleTap.h", "cp <OPEN_SOURCE_REPO>/source/extra-files/third_party/sm8750/drivers/board/zhiyu/touch/DoubleTap.h stage4/voiddel_26c91/drivers/board/zhiyu/touch/DoubleTap.h"),
        (ws / "stage4/kext_work/zhiyu-macos", "git clone https://github.com/PickaxeHit/zhiyu-macos.git stage4/kext_work/zhiyu-macos"),
        (ws / "stage4/build_26c91/apfsprogs/mkapfs", "Build apfsprogs mkapfs per BUILD_GUIDE.md"),
    ]
    for p, fix in checks:
        if p.exists():
            ok(str(p.relative_to(ws)))
        else:
            miss(str(p.relative_to(ws)), fix)
            failures += 1

    print("\n=== 5. User-Supplied Proprietary Inputs (NOT included in this repo) ===")
    user_inputs = [
        (ws / "stage4/inputs_26c91/apple/26C91", "Prepare official Apple 26C91 input files per VoidDel pins/apple.lock.toml"),
        (ws / "stage4/build_26c91/sm8750-sensors.pack", "Extract sensor calibration pack from your own TB378FC device"),
        (ws / "vendor-fw-zhiyu", "Extract vendor firmware from your own TB378FC device"),
    ]
    for p, note in user_inputs:
        if p.exists():
            ok(f"{p.relative_to(ws)} (present)")
        else:
            warn(f"{p.relative_to(ws)} missing — {note}")

    print("\n=== Summary ===")
    if failures == 0:
        print("Environment check PASSED (0 required items missing).")
        return 0
    print(f"Environment check found {failures} missing required item(s). Fix items marked [MISS] above.")
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
