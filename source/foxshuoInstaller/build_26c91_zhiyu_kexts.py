#!/usr/bin/env python3
"""Pure macOS-native compiler for all TB378FC (zhiyu) board-specific kexts on VoidDel v1.2.0 (26C91)."""
import importlib.util
import json
import os
import shutil
import subprocess
import sys
import tomllib
from pathlib import Path

KEXT_WORK = Path(os.environ.get("FOXSHUO_WORKSPACE", str(Path(__file__).resolve().parents[2]))) / "stage4/kext_work/zhiyu-macos")
VOIDDEL = Path(os.environ.get("FOXSHUO_WORKSPACE", str(Path(__file__).resolve().parents[2]))) / "stage4/voiddel_26c91")
BUILD = Path(os.environ.get("FOXSHUO_WORKSPACE", str(Path(__file__).resolve().parents[2]))) / "stage4/build_26c91")
OUT = BUILD / "kexts"
INC = BUILD / "include"
WORK = BUILD / "gen"

OUT.mkdir(parents=True, exist_ok=True)
INC.mkdir(parents=True, exist_ok=True)
WORK.mkdir(parents=True, exist_ok=True)

sys.path.insert(0, str(KEXT_WORK / "tools"))
import kext_builder as kb  # noqa: E402

spec = importlib.util.spec_from_file_location("bz", str(KEXT_WORK / "tools/build-zhiyu.py"))
bz = importlib.util.module_from_spec(spec)
spec.loader.exec_module(bz)

PRIV = bz.stage_xnu_priv_headers()
BSD = bz.stage_xnu_bsd_headers()
DRV = VOIDDEL / "drivers"
BOARD_TOML = VOIDDEL / "boards/zhiyu/board.toml"
BOARD = tomllib.loads(BOARD_TOML.read_text())
PINS = VOIDDEL / "pins"

COMMON_INC = [
    INC,
    DRV / "common/hid",
    DRV / "common/include",
    DRV / "common/irq",
    DRV / "common/smmu",
    DRV / "common/scm",
    DRV / "common/mdt",
    DRV / "common/fat",
    DRV / "common/rpmh",
    DRV / "common/log",
    DRV / "common/tlmm",
    DRV / "soc/frametrace",
    DRV / "soc/gpu",
    PRIV,
    BSD,
]

# Stage shared headers into INC
for src in (
    DRV / "common/smmu/Sm8750SmmuLock.h",
    DRV / "common/smmu/DramStage1.h",
    DRV / "common/log/LogLine.h",
    DRV / "soc/frametrace/FrameTrace.h",
    DRV / "soc/gpu/GpuFrame.h",
):
    dst = INC / src.name
    dst.write_bytes(src.read_bytes())

subprocess.run([sys.executable, str(DRV / "soc/wifi/board-header.py"), str(BOARD_TOML), str(INC / "ErhaiWifiBoard.h")], check=True)


FAILED = []
def safe_compile(name, *args, **kwargs):
    if (OUT / f'{name}.json').is_file():
        print(f'[skip] {name} already built', flush=True)
        return OUT / f'{name}.json'
    try:
        return kb.compile_driver(name, *args, **kwargs)
    except Exception as e:
        print(f'FAIL {name}:', str(e).splitlines()[-3:])
        FAILED.append(name)

def run_py(script, *args):
    subprocess.run([sys.executable, str(script), *(str(a) for a in args)], check=True)


def build_all():
    # 1. NativeRamBlock (with 202MHz ADMA2-64 EldenSdhc.h)
    safe_compile(
        "NativeRamBlock",
        [DRV / "common/ramblock/NativeRamBlock.cpp"],
        includes=[DRV / "common/ramblock", *COMMON_INC],
        defines=["U:TARGET_OS_OSX", "TARGET_OS_OSX=1"],
        descriptor=DRV / "common/ramblock/NativeRamBlock.json",
        out_root=OUT,
    )

    # 2. Sm8750Torch
    safe_compile(
        "Sm8750Torch",
        [DRV / "soc/torch/Sm8750Torch.cpp"],
        includes=[DRV / "soc/torch", *COMMON_INC],
        defines=["U:TARGET_OS_OSX", "TARGET_OS_OSX=1"],
        descriptor=DRV / "soc/torch/Sm8750Torch.json",
        out_root=OUT,
    )

    # 3. Sm8750Camera (OV13B10 + GC08A8 + DW9807 AF + fallback)
    run_py(DRV / "soc/camera/board-header.py", BOARD_TOML, INC / "ErhaiCameraBoard.h")
    safe_compile(
        "Sm8750Camera",
        [DRV / "soc/camera/Sm8750Camera.cpp"],
        includes=[DRV / "soc/camera", DRV / "board/zhiyu/camera", DRV / "soc/power/Sm8750Power", *COMMON_INC],
        defines=["U:TARGET_OS_OSX", "TARGET_OS_OSX=1"],
        descriptor=DRV / "soc/camera/Sm8750Camera.json",
        out_root=OUT,
    )

    # 4. ZhiyuBacklight (dual AW99706B)
    bl = DRV / "board/zhiyu/backlight"
    run_py(bl / "generate.py", BOARD_TOML, INC / "ZhiyuBacklightBoard.h")
    safe_compile(
        "ZhiyuBacklight",
        [bl / "ZhiyuBacklight.cpp"],
        includes=[bl, *COMMON_INC],
        defines=["U:TARGET_OS_OSX", "TARGET_OS_OSX=1"],
        descriptor=bl / "ZhiyuBacklight.json",
        out_root=OUT,
    )

    # 5. ZhiyuTouch (NT36526E)
    tch = DRV / "board/zhiyu/touch"
    tcom = DRV / "common/touch"
    run_py(tcom / "board-header.py", BOARD_TOML, INC / "TouchBoard.h")
    import runpy
    board_mod = runpy.run_path(str(VOIDDEL / "tools/board.py"))
    fw_name, = board_mod["GROUPS"]["touch"]["firmware"]
    pins_fw = tomllib.loads((PINS / "vendor-firmware.lock.toml").read_text())["file"]
    fw_rec = [f for f in pins_fw if f["path"] == fw_name][0]
    (INC / "TouchFirmware.h").write_text(
        "// SPDX-License-Identifier: BSD-2-Clause-Patent\n#pragma once\n#include <stdint.h>\nnamespace erhai {\n"
        f'constexpr char firmwarePath[] = "/Library/Firmware/{fw_name}";\n'
        f'constexpr unsigned imageSize = {fw_rec["size"]};\n'
        f'constexpr uint8_t digest[] = {{{", ".join(f"{v:#04x}" for v in bytes.fromhex(fw_rec["sha256"]))}}};\n'
        "}\n"
    )
    safe_compile(
        "ZhiyuTouch",
        [tch / "Nt36536.cpp", tcom / "TouchScreen.cpp"],
        includes=[tch, tcom, *COMMON_INC],
        defines=["U:TARGET_OS_OSX", "TARGET_OS_OSX=1", "ZHIYU_NT36526E=1"],
        descriptor=tch / "ZhiyuTouch.json",
        out_root=OUT,
    )

    # 6. ZhiyuKeyboard
    kbd = DRV / "board/zhiyu/keyboard"
    kbd_w = WORK / "keyboard"
    kbd_w.mkdir(exist_ok=True)
    run_py(kbd / "board-header.py", BOARD_TOML, kbd_w / "KeyboardBoard.h")
    safe_compile(
        "ZhiyuKeyboard",
        [kbd / "ZhiyuKeyboard.cpp", kbd / "KeyboardUart.cpp", kbd / "QupDma.cpp"],
        includes=[kbd, kbd_w, *COMMON_INC],
        defines=["U:TARGET_OS_OSX", "TARGET_OS_OSX=1"],
        descriptor=kbd / "ZhiyuKeyboard.json",
        out_root=OUT,
    )

    # 7. ErhaiButtons (TB378FC inverted volume + screenshot)
    inp_cfg = BOARD["input"]
    (INC / "ErhaiInputBoard.h").write_text(
        "// SPDX-License-Identifier: BSD-2-Clause-Patent\n#pragma once\n"
        f'#define ERHAI_INPUT_PON_PPID {inp_cfg["pon_ppid"]:#x}u\n'
        f'#define ERHAI_INPUT_PON_POWER_BIT {inp_cfg["pon_power_bit"]:#x}u\n'
        f'#define ERHAI_INPUT_PON_VOL_UP_BIT {inp_cfg["pon_vol_up_bit"]:#x}u\n'
        f'#define ERHAI_INPUT_PON_VOL_DOWN_BIT {inp_cfg["pon_vol_down_bit"]:#x}u\n'
        f'#define ERHAI_INPUT_GPIO_PPID {inp_cfg["gpio_ppid"]:#x}u\n'
        f'#define ERHAI_INPUT_GPIO_VOL_DOWN_BIT {inp_cfg["gpio_vol_down_bit"]:#x}u\n'
        f'#define ERHAI_INPUT_GPIO_VOL_UP_BIT {inp_cfg["gpio_vol_up_bit"]:#x}u\n'
        f'#define ERHAI_INPUT_NEAR_VOLUME_BIT {inp_cfg["near_volume_bit"]:#x}u\n'
    )
    inp = DRV / "soc/input/ErhaiButtons"
    safe_compile(
        "ErhaiButtons",
        [inp / "ErhaiButtons.cpp"],
        includes=[inp, *COMMON_INC],
        defines=["U:TARGET_OS_OSX", "TARGET_OS_OSX=1", "ERHAI_INPUT_BOARD=1"],
        descriptor=DRV / "soc/input/ErhaiButtons.json",
        out_root=OUT,
    )

    # 8. ErhaiAdsp
    adsp_w = WORK / "adsp"
    adsp_w.mkdir(exist_ok=True)
    adsp_vals = {"soccp_sdam_offset": 0, **BOARD["adsp"], "sdam_ppid": BOARD["boot"]["stage0"]["sdam_ppid"]}
    (adsp_w / "ErhaiAdspBoard.h").write_text(
        "// SPDX-License-Identifier: BSD-2-Clause-Patent\n#pragma once\n"
        + "\n".join(f"#define ERHAI_ADSP_{k.upper()} {v:#x}ULL" for k, v in adsp_vals.items())
        + "\n"
    )
    adsp_dir = DRV / "soc/power/Sm8750Power"
    adsp_srcs = [
        DRV / "soc/adsp/ErhaiAdsp.cpp",
        *(adsp_dir / n for n in (
            "Sm8750Adsp.cpp", "Sm8750AdspFirmware.c", "QcomGlink.c", "QcomQmp.c",
            "QcomSmem.c", "QcomSmp2p.c", "Sm8750Qrtr.c", "QcomQrtr.c", "QrtrPorts.c",
        )),
        DRV / "common/fat/FatVolume.c",
        DRV / "common/mdt/QcomMdt.c",
        DRV / "common/scm/Sm8750Scm.c",
    ]
    safe_compile(
        "ErhaiAdsp",
        adsp_srcs,
        includes=[adsp_dir, adsp_w, *COMMON_INC],
        defines=["U:TARGET_OS_OSX", "TARGET_OS_OSX=1"],
        descriptor=DRV / "soc/adsp/ErhaiAdsp.json",
        out_root=OUT,
    )

    # 9. ErhaiPower (Lenovo 9.4A + HQ battery telemetry)
    pwr_w = WORK / "power"
    pwr_w.mkdir(exist_ok=True)
    run_py(DRV / "soc/power/compile.py", "--header", BOARD_TOML, pwr_w / "ErhaiPowerBoard.h")
    pwr = DRV / "soc/power"
    safe_compile(
        "ErhaiPower",
        [pwr / "ErhaiPower.cpp", pwr / "AppleSMCBridge.cpp", pwr / "PowerSource.cpp", pwr / "protocol/BatteryBattmgr.c"],
        includes=[pwr, pwr / "protocol", pwr_w, pwr / "Sm8750Power", pwr / "wired", *COMMON_INC],
        defines=["U:TARGET_OS_OSX", "TARGET_OS_OSX=1"],
        descriptor=pwr / "ErhaiPower.json",
        out_root=OUT,
    )

    # 10. ErhaiAudio (quad AW88480 + WCD939x)
    aud_w = WORK / "audio"
    aud_w.mkdir(exist_ok=True)
    run_py(DRV / "soc/audio/board-header.py", BOARD_TOML, aud_w / "ErhaiAudioBoard.h")
    run_py(DRV / "soc/audio-input/board-header.py", BOARD_TOML, aud_w / "ErhaiMicBoard.h")
    run_py(DRV / "soc/audio/speaker-parameters.py", aud_w / "SpeakerParameters.h")
    amp_exclude = {"SpeakerAmps.cpp", "Aw88261.cpp", "Aw88461.cpp"}
    aud_srcs = [p for p in sorted((DRV / "soc/audio").glob("*.cpp")) if p.name not in amp_exclude]
    aud_sm = DRV / "soc/audio/Sm8750Audio"
    safe_compile(
        "ErhaiAudio",
        [
            *aud_srcs,
            *sorted((DRV / "soc/audio-input").glob("*.cpp")),
            *(aud_sm / n for n in ("Sm8750Gpr.c", "Sm8750AudioReach.c", "AudioSequence.c")),
        ],
        includes=[DRV / "soc/audio", DRV / "soc/audio-input", aud_sm, aud_w, adsp_dir, *COMMON_INC],
        defines=["U:TARGET_OS_OSX", "TARGET_OS_OSX=1"],
        descriptor=DRV / "soc/audio/ErhaiAudio.json",
        out_root=OUT,
    )

    # 11. Sm8750Thermal
    run_py(DRV / "soc/thermal/board-header.py", BOARD_TOML, INC / "ErhaiThermalConnectors.h")
    safe_compile(
        "Sm8750Thermal",
        [DRV / "soc/thermal/Sm8750Thermal.cpp"],
        includes=[*COMMON_INC],
        defines=[
            "U:TARGET_OS_OSX", "TARGET_OS_OSX=1",
            "SYSCTL_OID_MANUAL=SYSCTL_OID",
            "SYSCTL_NODE_MANUAL=SYSCTL_NODE",
        ],
        descriptor=DRV / "soc/thermal/Sm8750Thermal.json",
        out_root=OUT,
    )

    # 12. Sm8750Sensors
    sens_dir = DRV / "soc/sensors"
    run_py(sens_dir / "board-header.py", BOARD_TOML, INC / "ErhaiSensorsBoard.h")
    safe_compile(
        "Sm8750Sensors",
        [
            sens_dir / "Sm8750Sensors/Sm8750Sensors.cpp",
            *sorted((sens_dir / "Sm8750Sensors").glob("*.c")),
            sens_dir / "Sm8750Rotate/AutoStream.c",
            DRV / "common/fat/FatVolume.c",
        ],
        includes=[sens_dir / "Sm8750Sensors", sens_dir / "Sm8750Rotate", *COMMON_INC],
        defines=["U:TARGET_OS_OSX", "TARGET_OS_OSX=1"],
        descriptor=sens_dir / "Sm8750Sensors.json",
        out_root=OUT,
    )

    # 13. Sm8750Bluetooth
    bt = DRV / "soc/bluetooth"
    safe_compile(
        "Sm8750Bluetooth",
        [bt / "Sm8750Bluetooth.cpp", bt / "BtFirmware.c", bt / "QbtTty.c", DRV / "common/fat/FatVolume.c"],
        includes=[bt, adsp_dir, *COMMON_INC],
        defines=["U:TARGET_OS_OSX", "TARGET_OS_OSX=1"],
        descriptor=bt / "Sm8750Bluetooth.json",
        out_root=OUT,
    )

    # 14. Sm8750Video
    vid = DRV / "soc/video"
    run_py(vid / "video-pin.py", BOARD_TOML, PINS / "vendor-firmware.lock.toml", INC / "ErhaiVideoBoard.h")
    safe_compile(
        "Sm8750Video",
        [
            *(vid / n for n in ("Sm8750Video.cpp", "vt/Sm8750VideoVTParavirt.cpp", "vt/Sm8750VideoVTHost.cpp", "vt/Sm8750VideoVTEncHost.cpp")),
            DRV / "common/mdt/QcomMdt.c",
            DRV / "common/scm/Sm8750Scm.c",
        ],
        includes=[vid, vid / "vt", *COMMON_INC],
        defines=["U:TARGET_OS_OSX", "TARGET_OS_OSX=1"],
        descriptor=vid / "Sm8750Video.json",
        out_root=OUT,
    )

    # 15. Sm8750Dwc3
    usb_cfg = BOARD["usb"]
    (INC / "ErhaiUsbRepeater.inc").write_text(
        "".join(f"{{0x{reg:02x}, 0x{val:02x}}},\n" for reg, val in usb_cfg["repeater"]["tuning"])
    )
    g_name = usb_cfg["gadget"]["name"]
    g_mac = bytes.fromhex(usb_cfg["gadget"]["mac"].replace(":", ""))
    dwc3 = DRV / "soc/usb/Sm8750Dwc3"
    safe_compile(
        "Sm8750Dwc3",
        [dwc3 / "Sm8750Dwc3.cpp", dwc3 / "Sm8750UsbNet.cpp"],
        includes=[dwc3, DRV / "soc/bluetooth", *COMMON_INC, BSD],
        defines=[
            "U:TARGET_OS_OSX", "TARGET_OS_OSX=1",
            f'ERHAI_USB_NAME="{g_name}"',
            f'ERHAI_USB_SERIAL="{g_name.upper()}DBG"',
            f'ERHAI_USB_MAC={",".join(map(hex, g_mac))}',
        ],
        descriptor=DRV / "soc/usb/Sm8750Dwc3.json",
        out_root=OUT,
    )

    # 16. Sm8750Policy
    pol = DRV / "common/policy/Sm8750Policy"
    safe_compile(
        "Sm8750Policy",
        [pol / "Sm8750Policy.cpp"],
        includes=[pol, *COMMON_INC],
        defines=["U:TARGET_OS_OSX", "TARGET_OS_OSX=1"],
        descriptor=DRV / "common/policy/Sm8750Policy.json",
        out_root=OUT,
    )

    # 17. Sm8750Dpu (CSOT NT36526 3504x2190 120/144Hz)
    dpu_ad = DRV / "soc/display/dpu"
    dpu_dir = DRV / "soc/display/Sm8750Dpu"
    run_py(dpu_ad / "board-header.py", BOARD_TOML, INC / "ErhaiDpuBoard.h")
    dpu_srcs = [dpu_dir / n for n in ("Sm8750Dpu.cpp", "DpuFlip.cpp", "DpuSlices.cpp")]
    safe_compile(
        "Sm8750Dpu",
        dpu_srcs,
        includes=[dpu_ad, *COMMON_INC],
        defines=["U:TARGET_OS_OSX", "TARGET_OS_OSX=1", "SM8750_DPU_IOSURFACE_CACHE_MODE=1"],
        descriptor=dpu_ad / "Sm8750Dpu.json",
        out_root=OUT,
    )

    # 18. Sm8750UsbHost (TB378FC SBU I2C + orientation GPIO 61)
    uh = DRV / "soc/usb/host"
    run_py(uh / "board-header.py", BOARD_TOML, INC / "ErhaiUsbHostBoard.h")
    safe_compile(
        "Sm8750UsbHost",
        [uh / "Sm8750UsbHost/Sm8750UsbHost.cpp", uh / "Sm8750UsbHost/Usbss.cpp"],
        includes=[uh / "Sm8750UsbHost", DRV / "soc/usb/Sm8750Dwc3", DRV / "soc/power/Sm8750Power", DRV / "common/usbss", *COMMON_INC],
        defines=["U:TARGET_OS_OSX", "TARGET_OS_OSX=1"],
        descriptor=uh / "Sm8750UsbHost.json",
        out_root=OUT,
    )

    print("FAILED LIST:", FAILED)
    print("\n=== BUILT 18 TB378FC 26C91 KEXTS NATIVELY ON MAC ===")


if __name__ == "__main__":
    build_all()
