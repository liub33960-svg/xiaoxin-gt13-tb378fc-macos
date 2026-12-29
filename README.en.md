# Lenovo Xiaoxin Pad Pro GT 13 (TB378FC) — Native macOS 27.3 Integration & Field Report

> [中文主版 README](./README.md) | [Flashing Notes & Pitfalls (中文)](./docs/流程记录.md) | [Status & Roadmap (中文)](./docs/状态与路线图.md)

Field-tested integration notes, board-level adaptations, and dual-boot status for running **native macOS 27.3 (26C62)** alongside **stock ZUXOS Android** on the **Lenovo Xiaoxin Pad Pro GT 13 (`TB378FC`, Snapdragon 8 Elite / `SM8750P`)**.

> **Attribution & Scope**: This repository does **not** claim authorship of the underlying macOS drivers. It is an integration, TB378FC board-level adaptation, and real-hardware verification project built directly on the shoulders of [PickaxeHit/zhiyu-macos](https://github.com/PickaxeHit/zhiyu-macos), [chenyuhao0628/legion-y700-gen4-macos](https://github.com/chenyuhao0628/legion-y700-gen4-macos), and [yzddmr6/onepluspad-2pro-macos](https://github.com/yzddmr6/onepluspad-2pro-macos). No Apple system files, proprietary vendor firmware, or bootable disk images are distributed here.

---

## Hardware & OS Versions

| Item | Verified Setup |
| :--- | :--- |
| **Device** | Lenovo Xiaoxin Pad Pro GT 13 (`TB378FC`, 12 GB + 256 GB) |
| **SoC** | Qualcomm Snapdragon 8 Elite (`SM8750P`) |
| **macOS** | macOS 27.3 (`26C62`), cold-booted from Slot A (`_a`), 128 GiB APFS logical volume (**intentionally staying on 27.3 (26C62), not upgrading to macOS 27.3.1** to avoid rebuilding the 128 GiB system volume) |
| **Stock Android** | ZUXOS `2.0.10.169` preserved intact on Slot B (`_b`), 80 GiB `userdata` |
| **Upstream Base** | `PickaxeHit/zhiyu-macos` (`v0.1.0` / `a5f9f42`) + `PickaxeHit/xnu-zhiyu` (`5c0ec32`), with Stage 4 ports from Y700 Gen 4 (`v1.0.0-elden`) and OnePlus Pad 2 Pro (`v1.0.0`) |

---

## Current Hardware Status

Features are strictly separated into **Verified Working**, **Tested (Maintainer Report, Pending Review)**, **Not Working / Known Issues**, and **Unverified**. Stage 4 additions tested by the maintainer without independent verification are kept in a dedicated pending-review table.

### 1. Verified Working

| Area | Feature | Status | Verified Result |
| :--- | :--- | :---: | :--- |
| **Boot & Storage** | Slot A macOS 27.3 (`26C62`) cold boot + 128 GiB APFS | **Verified** | Flashed to `boot_a`; USB-CDC debug console up in ~16 s, full desktop (Dock/Finder) in ~55 s; macOS reports 136 GB (decimal equivalent of 128 GiB); **staying on 27.3 (26C62), not upgrading to 27.3.1** |
| **Dual Boot** | Slot A macOS ↔ Slot B Stock Android | **Verified** | Flashed; bidirectional switching verified with stock Android intact |
| **Display & GPU/VPU** | 3504×2190 panel, 60–144 Hz, Adreno 830 GPU, Iris VPU 3.5 | **Verified** | Flashed; dual AW99706 backlight and refresh rates work; GPU `stage 15 (running)` at 1100 MHz DCVS/ACD; 4K 10-bit HEVC hardware decode verified |
| **Touch & Lock Screen** | Multi-touch + Liquid Glass Touch Lock Screen (`EldenUnlock`) + Kernel Virtual Keyboard HID | **Verified** | `ZhiyuTouch` exposes zero-TCC `EldenVirtualKbdHID`; standalone PIN/gesture lock & unlock verified without a host computer |
| **Base Wireless** | Wi-Fi 7 (WCN7860) + Bluetooth 5.4 basic connectivity | **Verified** | Baseline Wi-Fi and Bluetooth connections work (Stage 4 Wi-Fi 7 stability/speed fixes and AirDrop are listed under Pending Review below) |
| **Base Power & Sleep** | Basic charging, Sleep/Wake, SCM Anti-Hang (`3d363530`) | **Verified** | Baseline charging and sleep/wake work with SCM anti-hang patch merged (80% charge limit / bypass is listed under Pending Review below) |
| **Audio Playback** | Built-in Speakers | **Verified** | Audio output works (raw passthrough without Dolby EQ, bass is currently thin) |

### 2. Tested (Maintainer Report, Pending Review)

> The Stage 4 additions and fixes below are based on the maintainer's real-hardware test reports and **have not yet been independently reviewed/verified**; they are downgraded accordingly.

| Area | Feature | Review Status | Reported Result & Current Image State |
| :--- | :--- | :---: | :--- |
| **MicroSD / TF Slot** | Built-in SDHCI (`EldenSdhc`) R/W | **Tested (maintainer report, pending review)** | Adapted for TB378FC BayHub BH201 (4 mA drive strength, 256 KiB transfers, 4-bit 25 MHz); the maintainer reported APFS format & copies reaching **~10 MB/s** with 0 I/O errors; pending review |
| **Dual Cameras** | Front `GC08A8` (8 MP, 30 fps) + Rear `OV13B10` (13 MP, 30 fps) & Dual-Camera Switching | **Tested (maintainer report, pending review)** | Stock SPMI PMIC on-demand power; the maintainer reported Front + Back 30 fps live preview and switching working in QuickTime Player (rear is fixed focus). **Current state: dual-camera is running via memory-only `fastboot boot`; rebooting falls back to `boot_a` (front camera `GC08A8` only); the flashable dual-camera image is already packaged and awaiting flash**; pending review |
| **Battery Charge Limit** | 80% Charge Limit / 40–60% / Bypass (`ZhiyuCharge`) | **Tested (maintainer report, pending review)** | Calibrated to TB378FC stock `9.4 A` limit; the maintainer reported menu-bar bypass mode working via debug console & status bar; pending review |
| **USB-C Host + 4K 60Hz Display** | Type-C 4K 60Hz DisplayPort + USB-C Host Controller Reclaim + Dock Sleep Hold | **Tested (maintainer report, pending review)** | The maintainer reported KOIOS K2718UD at `3840×2160 @ 60Hz` (2 lanes @ 8100 Mbit/s, widebus enabled), with controller reclaim (`reclaim 1`) and sleep-hold release on unplug (actual USB drive/peripheral I/O remains Unverified); pending review |
| **Wi-Fi 7 Fix** | Wi-Fi 7 (WCN7860) anti-drop & throughput fix | **Tested (maintainer report, pending review)** | Power-save disabled by default (`ps=0`) + RX ring guard + single-cluster copy; the maintainer reported stable 30+ Mbps with AirDrop off; pending review |
| **AirDrop** | Native AirDrop | **Tested (maintainer report, pending review)** | Preserves native hardware identity; the maintainer reported native AirDrop working (slower throughput); pending review |
| **Wireless Side Display** | AirPlay to Mac (Mirror / Extended Display) | **Tested (maintainer report, pending review)** | Disabling 4:4:4 fixes black screen; the maintainer reported up to `1920 × 1080` wireless extended display; pending review |

### 3. Not Working / Known Issues

| Feature | Details |
| :--- | :--- |
| **Photo Booth Live Preview** | Live preview shows black (captured photos work); root-caused to `TurnipMetal` `Texture.mm` returning `0` instead of `0x17` for `MTLTextureUsageUnknown` |
| **Apple Universal Control** | Cross-screen pointer sharing does not trigger (blocked by non-Apple hardware attestation / IDS trust) |
| **Auto-Rotation (Accelerometer)** | Kernel sensor hub runs, but macOS lacks a native tablet auto-rotate daemon (planned menu-bar utility) |
| **Rear Camera Auto-Focus (AF)** | Fixed focus at present; VCM actuator node exists in stock DTBO, CDAF not yet integrated |
| **Official Pogo Keyboard / Stylus** | Not adapted (hardware accessories not owned / skipped) |
| **In-OS OTA Updater (`EldenOta`)** | Not ported; TB378FC uses a UEFI-less bare-metal `shim/` + `boot_a` rather than UEFI + ESP |
| **AirPlay Extended Display > 1080p** | Capped at `1920 × 1080` due to Qualcomm lacking HEVC 4:4:4 support |

### 4. Unverified (Not Tested on Real Hardware Yet)

| Feature | Notes |
| :--- | :--- |
| **USB-C Host Peripherals (Thumb Drives, SSDs, Card Readers, USB Hubs)** | Apple xHCI init, DP 4K 60Hz, and controller reclaim were verified (`USB devices 0` in DP session); actual USB storage / peripheral I/O has not been tested yet |
| **DisplayPort Audio (DP Audio)** | Video output verified only; DP audio passthrough not tested |
| **Type-C Wired Audio (Digital / Analog)** | Not tested; analog headset requires dedicated WCD939x work |
| **Built-in Dual Microphones** | No standalone recording test logged yet |
| **Ambient Light Auto-Brightness & Brightness Curve** | Low-brightness comfort, curve linearity, and ALS auto-brightness not yet audited |
| **Finder exFAT Write Fix (`bb625f3c`)** | MicroSD was tested formatted as APFS; exFAT write behavior not independently tested |
| **Overnight Empty USB-C Deep-Sleep Drain (`6fe42da5`)** | Short sleep/wake verified; overnight drain and isolated `6fe42da5` regression not tested |
| **Refresh-Rate Menu App (`ZhiyuRefresh.app`) Long-Term Test** | Built natively for arm64; no standalone on-device soak test logged |
| **Rear Flash / Torch (`Sm8750Torch`)** | DTBO node confirmed only; not ported or tested |
| **Qualcomm EDL (9008) Local Unbrick** | No public TB378FC-signed Firehose programmer exists; unverified |

---

## Flashing Overview & Dual-Boot Slot Layout

1. **Unlock Bootloader**: Apply via Lenovo's official unlock portal (pick the right tablet category; if your email provider blocks binary unlock attachments, fetch directly from the official CDN link in the email).
2. **Backup via Temporary DSU GSI Root**: Boot a temporary Android 16 GSI via DSU without modifying stock partitions; back up 9 critical partitions and full LUN GPTs with dual-side SHA-256 verification.
3. **Extract 13 Vendor Firmware Files + Sensor Pack**: Compare against upstream `.252` hashes; update hardcoded `gen80000_zap.mbn` and `vpu35_4v.mbn` hashes for `.169`/`.278` and rebuild affected GPU/VPU components.
4. **Plan B Partition Layout (LUN 0, 4 KiB sectors)**:
   - `entry 1..17` (`LBA 6..6365607`): Lenovo protected partitions — **never touch**.
   - `entry 18` `userdata`: `LBA 6365608..27337215` (**80.00 GiB**, stock GUID, for Slot B Android).
   - `entry 19` `macos`: `LBA 27337216..61390842` (**129.90 GiB** / `0x2079DFB000`, Apple APFS GUID, for 128 GiB macOS store).
5. **Stream-Write System Store & Dry-Boot Test**: Stock `fastbootd` refuses custom `macos` partitions (`Could not open partition`), so the sparse store is streamed directly in DSU GSI root with multi-point readback SHA-256 checks. Always verify via memory-only `fastboot boot` + USB-CDC debug console before flashing `boot_a`.
6. **Dual-Boot Switching**: Keep Slot B (`boot_b`) untouched for stock Android, and flash macOS only to `boot_a`:
   - Switch to Android: `fastboot set_active b && fastboot reboot`
   - Switch to macOS: `fastboot set_active a && fastboot reboot`

---

## Stage 4 Roadmap

**OS Version Policy**: Intentionally **staying on macOS 27.3 (`26C62`) and not upgrading to macOS 27.3.1** (avoids rebuilding the 128 GiB APFS volume).

- **Verified & Merged**: Local 18-second build loop (macOS + OrbStack ARM64 VM), kernel virtual keyboard HID + touch lock screen, SCM anti-hang patch (`3d363530`).
- **Tested (Maintainer Report, Pending Review)**: MicroSD R/W (~10 MB/s), 9.4 A 80% charge limit/bypass, USB-C host controller reclaim + 4K 60Hz Type-C DP + dock sleep hold, Wi-Fi 7 anti-drop & speedup fix, native AirDrop, AirPlay 1080p wireless extended screen, dual cameras (`GC08A8` + `OV13B10`, **currently running via memory-only `fastboot boot`; rebooting falls back to front-camera-only `boot_a`; flashable image packaged and awaiting flash**).
- **Next Up (P0)**: Independently review the Stage 4 reported items above and flash the packaged dual-camera (`GC08A8` + `OV13B10`) boot image to `boot_a`; fix `TurnipMetal` `Texture.mm` for Photo Booth live preview.
- **Planned (P1–P2)**: Brightness curve & ALS audit, gravity auto-rotation tray utility, speaker channel audit & EQ tuning, cross-device mouse/keyboard sharing, rear AF (CDAF) & color tuning, UFS WriteBooster, DP Audio.

---

## Credits & Upstream Projects

All core macOS-on-SM8750 drivers and frameworks belong to the upstream authors:

- **[PickaxeHit/zhiyu-macos](https://github.com/PickaxeHit/zhiyu-macos)** (with [xnu-zhiyu](https://github.com/PickaxeHit/xnu-zhiyu) & [linux-zhiyu](https://github.com/PickaxeHit/linux-zhiyu)) — TB378FC base port, bare-metal `shim/`, board drivers, and device tree.
- **[chenyuhao0628/legion-y700-gen4-macos](https://github.com/chenyuhao0628/legion-y700-gen4-macos)** (`v1.0.0-elden`) — Lenovo SM8750P companion port supplying `EldenSdhc`, `EldenKeyboard`, `EldenUnlock`, charge-limit/bypass, dock sleep protection, Wi-Fi copy optimization, and camera porting references.
- **[yzddmr6/onepluspad-2pro-macos](https://github.com/yzddmr6/onepluspad-2pro-macos)** (`v1.0.0` & `TurnipMetal`) — Upstream SM8750 macOS foundation (Adreno 830 / TurnipMetal, VPU 3.5, DPU, USB-C Host/DP, Wi-Fi/BT, SCM fixes).

---

## Disclaimer

Unlocking the bootloader wipes user data and may void your warranty. Modifying GPT partitions and flashing system partitions carry bricking risk, and **no public TB378FC-signed EDL (9008) Firehose programmer is available for local hard-brick recovery**. Proceed strictly at your own risk. This repository shares documentation and test records only, with zero Apple binaries, vendor firmware, factory backups, or OS images.
