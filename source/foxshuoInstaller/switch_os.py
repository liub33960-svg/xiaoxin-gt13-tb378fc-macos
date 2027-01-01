#!/usr/bin/env python3
"""小新 Pro GT 13 (TB378FC) 插线一键切换 macOS (A槽) / Android (B槽) 脚本。

用法:
  python3 switch_os.py macos     # 切到 A 槽 macOS 并重启
  python3 switch_os.py android   # 切到 B 槽原厂安卓并重启
  python3 switch_os.py fastboot  # 仅进入英文 ABL fastboot（不切槽）
"""
import glob
import os
import select
import subprocess
import sys
import time
import tty


def run(cmd):
    return subprocess.run(cmd, capture_output=True, text=True)


def in_fastboot():
    return bool(run(["fastboot", "devices"]).stdout.strip())


def enter_fastboot():
    if in_fastboot():
        print("设备已在 fastboot 模式。")
        return True

    # 1. 检测 macOS 调试串口 (/dev/cu.usbmodemZHIYUDBG1)
    devs = sorted(glob.glob("/dev/cu.usbmodem*"))
    if devs:
        dev = devs[0]
        print(f"检测到 macOS 串口 {dev}，发送 reset fastboot ...")
        fd = os.open(dev, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        try:
            tty.setraw(fd)
            while select.select([fd], [], [], 0.1)[0]:
                os.read(fd, 8192)
            os.write(fd, b"reset fastboot\n")
            time.sleep(0.5)
        finally:
            os.close(fd)
    else:
        # 2. 检测 Android ADB
        adb_out = run(["adb", "devices"]).stdout
        lines = [l for l in adb_out.splitlines()[1:] if "\tdevice" in l]
        if lines:
            print("检测到 Android ADB，执行 adb reboot bootloader ...")
            r = run(["adb", "reboot", "bootloader"])
            if r.returncode != 0:
                print(r.stderr.strip())
                return False
        else:
            print("未检测到 macOS 串口、Android ADB 或 fastboot 设备，请确认已用原装线直连 Mac。")
            return False

    print("等待进入 fastboot (最多 25 秒)...")
    t0 = time.time()
    while time.time() - t0 < 25:
        if in_fastboot():
            print(f"已进入 fastboot ({time.time() - t0:.1f}s)。")
            return True
        time.sleep(0.5)
    print("超时：未检测到 fastboot 设备。")
    return False


def main():
    if len(sys.argv) != 2 or sys.argv[1] not in ("macos", "android", "fastboot"):
        print(__doc__.strip())
        sys.exit(1)

    target = sys.argv[1]
    if not enter_fastboot():
        sys.exit(2)

    if target == "fastboot":
        print("已停留在 fastboot 模式。")
        return

    slot = "a" if target == "macos" else "b"
    for args in (["set_active", slot], ["getvar", "current-slot"], ["reboot"]):
        r = run(["fastboot"] + args)
        if r.stdout.strip():
            print(r.stdout.strip())
        if r.stderr.strip():
            print(r.stderr.strip())
        if r.returncode != 0:
            sys.exit(r.returncode)
    print(f"已切换至槽位 {slot} ({target}) 并重启！（若出现橙色解锁提示，短按一下电源键即可）")


if __name__ == "__main__":
    main()
