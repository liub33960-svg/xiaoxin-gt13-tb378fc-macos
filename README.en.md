# Xiaoxin Pad Pro GT 13 (TB378FC) — Native macOS 27.3 Integration & Field Report

> [中文主版 README](./README.md) | [Flashing Notes & Pitfalls (中文)](./docs/流程记录.md) | [Status & Roadmap (中文)](./docs/状态与路线图.md)

> [!CAUTION]
> **Disclaimer & High-Risk Warning (Read Before Proceeding)**
> 1. **Warranty & Bricking Risk**: Unlocking the bootloader wipes user data and may void your warranty. Editing GPT partition tables and flashing boot/system partitions carry bricking risk — **proceed strictly at your own risk**.
> 2. **No Public EDL (9008) Local Unbrick**: No public `TB378FC`-signed Firehose programmer exists at this time, so there is no local Qualcomm 9008 hard-brick recovery fallback. Always make complete offline backups of stock partitions and full GPTs first, never touch LUN 0 protected partitions `1..17`, always test via memory-only `fastboot boot` before flashing, and always keep an offline copy of stock `boot_b`.
> 3. **Zero Redistribution**: This repository shares documentation, adaptation notes, and field-test logs only. It **never** distributes Apple system binaries, proprietary vendor firmware, factory calibration backups, or bootable disk images.

Field-tested integration notes, board-level adaptations, and dual-boot status for running **native macOS 27.3 (26C62)** alongside **stock ZUXOS Android** on the **Xiaoxin Pad Pro GT 13 (`TB378FC`, Snapdragon 8 Elite / `SM8750P`)**.

> **Attribution & Scope**: This repository does **not** claim authorship of the underlying macOS drivers. It is an integration, `TB378FC` board-level adaptation, and real-hardware verification project built directly on the shoulders of [PickaxeHit/zhiyu-macos](https://github.com/PickaxeHit/zhiyu-macos) (`TB378FC` base port), [chenyuhao0628/legion-y700-gen4-macos](https://github.com/chenyuhao0628/legion-y700-gen4-macos) (Y700 Gen 4), and [yzddmr6/onepluspad-2pro-macos](https://github.com/yzddmr6/onepluspad-2pro-macos) (OnePlus Pad 2 Pro).

---

## Hardware & OS Versions

| Item | Verified Setup |
| :--- | :--- |
| **Device** | Xiaoxin Pad Pro GT 13 (`TB378FC`, 12 GB + 256 GB) |
| **SoC** | Qualcomm Snapdragon 8 Elite (`SM8750P`) |
| **macOS** | macOS 27.3 (`26C62`), 128 GiB APFS logical volume (**intentionally staying on 27.3 (26C62), not upgrading to macOS 27.3.1** to avoid rebuilding the 128 GiB system volume) |
| **Stock Android** | ZUXOS `2.0.10.169` preserved intact on Slot B (`_b`, 80 GiB `userdata`; 2026-12-30 added a tested Slot B Stage 0 Liquid Glass dual-boot menu while keeping an offline stock `boot_b` backup for lossless restore) |
| **Upstream Base** | `PickaxeHit/zhiyu-macos` (`v0.1.0` / `a5f9f42`, still latest upstream) + `PickaxeHit/xnu-zhiyu` (`5c0ec32`); Stage 4 selectively backports fixes from Y700 Gen 4 (upstream latest `v1.0.2-elden`) and OnePlus Pad 2 Pro (upstream latest `v1.1.0`) |

---

## Current Hardware Status

Features are strictly separated into **Verified Working**, **Tested / Configured (Pending Independent Review)**, **Not Working / Known Issues**, and **Unverified**. Any Stage 4 / 2026-12-30 item without independent end-to-end verification or standalone desktop test logs is downgraded to Pending Review.

### 1. Verified Working

| Area | Feature | Status | Verified Result |
| :--- | :--- | :---: | :--- |
| **Boot & Storage** | Native macOS 27.3 (`26C62`) cold boot + 128 GiB APFS | **Verified** | Stage 3 baseline verified; USB-CDC debug console up in ~16 s (~24.7 s with Slot B Stage 0 menu countdown), full desktop (Dock/Finder) in ~55 s; macOS reports 136 GB (decimal equivalent of 128 GiB); **staying on 27.3 (26C62), not upgrading to 27.3.1** |
| **Dual Boot** | macOS 27.3 ↔ Stock ZUXOS Android | **Verified** | Baseline Fastboot Slot A/B bidirectional switching verified with stock Android intact (PC-free Slot B Stage 0 graphical menu listed under Pending Review below) |
| **Display & GPU/VPU** | 3504×2190 panel (default 120 Hz), Adreno 830 GPU, Iris VPU 3.5 | **Verified** | Dual AW99706 backlight works; GPU `stage 15 (running)` at 1100 MHz DCVS/ACD; 4K 10-bit HEVC hardware decode verified (note: manually switching refresh rate in System Settings currently causes a display crash/reboot — see Known Issues) |
| **Touch & Lock Screen** | Multi-touch + Liquid Glass Touch Lock Screen (`EldenUnlock`) + Kernel Virtual Keyboard HID | **Verified** | `ZhiyuTouch` exposes zero-TCC `EldenVirtualKbdHID`; standalone PIN/gesture lock & unlock verified without a host computer |
| **Base Wireless** | Wi-Fi 7 (WCN7860) + Bluetooth 5.4 basic connectivity | **Verified** | Baseline Wi-Fi and Bluetooth connections work (Stage 4 v5/v5.1 Wi-Fi & AirDrop improvements listed under Pending Review below) |
| **Base Power & Sleep** | Basic charging, Sleep/Wake, SCM Anti-Hang (`3d363530`) | **Verified** | Baseline charging and sleep/wake work with SCM anti-hang patch merged (charge limit/bypass & LPM 607 MHz listed under Pending Review below) |
| **Audio Playback** | Built-in Quad Speakers | **Verified** | Verified in source that all four `AW88480` amps and stock `aw882xx_acf.bin` work properly (userland DSP enhancement listed under Pending Review below) |

### 2. Tested / Configured (Pending Independent Review)

> The Stage 4 and 2026-12-30 (v5 / v5.1 / v5.2) additions below have build, serial, or single-side test evidence, **but lack independent end-to-end review or standalone desktop test logs**, so they are conservatively kept here.

| Area | Feature | Review Status | Evidence & Current State |
| :--- | :--- | :---: | :--- |
| **PC-Free Dual-Boot Menu** | Slot B Stage 0 "Liquid Glass" Graphical Boot Menu (2026-12-30 final) | **Tested (Pending Review)** | Position-independent 7704 B Stage 0 loader + CoreGraphics-rendered blue/amber glass cards + 6.87% dirty-rect partial refresh + flicker-free 5 s numeric countdown + `SHA256_RSA4096` AVB footer flashed to `boot_b` (`boot_a` retains pure macOS boot; stock `boot_b` backed up offline); cold-boot to macOS (24.7 s serial) & switch to stock Android 16 tested; pending independent review |
| **Unified Split Touch Keyboard** | `ErhaiTouchKeyboard.app` + `erhai-osk` (v5 from OnePlus `v1.1.0`) | **Tested (Pending Review)** | TrustCache expanded (5 → 6 modules), replacing `EldenKeyboard.app`; shared across Lock Screen, LoginWindow, and desktop with landscape split-keyboard mode; v5 dry-boot & cold-boot serial logs clean; long-term app compatibility pending review |
| **Dual Cameras** | Front `GC08A8` (8 MP, 30 fps) + Rear `OV13B10` (13 MP, 30 fps) | **Flashed to `boot_a`/`boot_b` (Post-Reboot Desktop Unverified, Pending Review)** | Stock SPMI PMIC on-demand power; both cameras ran at 30 fps with live switching in QuickTime Player during zero-flash testing (rear is fixed focus). **Solidification status**: dual-camera image was flashed to `boot_a` on **2026-12-29 18:55** and carried forward into 2026-12-30 v5/v5.1/v5.2 builds on both `boot_a` and `boot_b` (cold-boot serial confirms `Sm8750Camera: stage 7: ready for live streams`), **but post-reboot desktop dual-camera preview & switching have not yet been verified** |
| **Wi-Fi 7 & AirDrop (v5 + v5.1)** | Disable 120 s BG scan + AWDL channel sync + `en0` parent + `HiddenInterface` + `PINPairingAirDrop=false` | **Tested (Pending Review)** | Keeps `ps=0` anti-drop, RX error-ring/multi-buf/64-bit stats fixes, OnePlus `d86c31cb`/`6c62c82c`/`67acb65c`/`c2646ec6`, and `awdl0` enabled; bidirectional AirDrop transfers work and non-AWDL Wi-Fi download reached up to 548 Mbps, though capture logs still show throughput swings during active AWDL sessions; pending review |
| **Cursor / GPU Power / LPM (v5)** | Cursor decoupling + video low-freq GPU governor + LPM 607 MHz ceiling | **Tested (Pending Review)** | Merged OnePlus `d3420119`/`3b47a26e`/`c457af4a`/`67ddc545`; cold-boot serial confirms `hw-cursor=1` and `Power Saver GPU ceiling 607 MHz`; battery/power benchmarks pending review |
| **Hardware Key Combos (v5.1)** | Power + Vol-Down screenshot + rotation-aware volume keys | **Tested (Pending Review)** | Added `KeyCombo.h` to `ZhiyuButtons`; screenshot reported working, no standalone test log for rotation volume swap; pending review |
| **Display Color & USB Recovery (v5.2)** | Linear-light True Tone / Night Shift (`DpuUcsc`) + USB-C controller recovery (`Dwc3Gadget`) | **Tested (Pending Review)** | Merged OnePlus `119e52ff`/`80c0c3d9`/`ab1b60ab` & `e87f1387`/`7035e4c4`; cold-boot serial confirms Night Shift routing & `Sm8750Dwc3: controller recovery`; visual color accuracy & USB wedge edge cases pending review |
| **MicroSD / TF Slot** | Built-in SDHCI (`EldenSdhc`) R/W | **Tested (Pending Review)** | Adapted for TB378FC BayHub BH201 (`ldob9` only, `ldob8` untouched, 4 mA drive, 256 KiB transfers, 4-bit 25 MHz); serial consistently `READY`, reported **~10 MB/s** APFS R/W with 0 I/O errors; pending review |
| **Battery Charge Limit** | 80% Charge Limit / 40–60% / Bypass (`ZhiyuCharge`) | **Tested (Pending Review)** | Calibrated to TB378FC stock `9.4 A`; menu-bar bypass verified over serial (long-term 80%/40–60% cycling & thermal edge cases unverified); pending review |
| **USB-C Host + 4K 60Hz Display** | Type-C 4K 60Hz DisplayPort + USB-C Host Reclaim + Dock Sleep Hold | **Tested (Pending Review)** | Verified KOIOS K2718UD `3840×2160 @ 60Hz` (widebus 60Hz) + 4K 10-bit HEVC decode + unplug reclaim (`reclaim 1`); actual USB drive/peripheral I/O remains Unverified; pending review |
| **Auto-Rotation Daemon** | Gravity auto-rotation (`sm8750-rotated`) | **Tested (No Standalone Log, Pending Review)** | Built `arm64e` daemon from OnePlus `Sm8750Rotate` as global LaunchAgent (0 extra `boot-args`); reported working with touch sync; no standalone log or orientation lock UI; pending review |
| **Speaker Real-Time DSP** | `BlackHole 2ch` + custom C++ DSP (`zhiyu-dsp v2.5.6`) | **Deployed / Simulated (No Standalone Audio Log, Pending Review)** | Iterated to `v2.5.6` on 2026-12-30: 92 Hz protection HPF, 50–100% dynamic bass rollback, 0–75% gentle loudness lift, `-3.2 dB` brickwall ceiling; math simulation passed 0%–100% and hot-deployed (switch back to `Speaker` anytime to A/B); no standalone audio test log; pending review |
| **System Prefs Bundle (`sysfix`)** | AirPlay 1080p / Screen Sharing / BLE GATT MTU=512 / Apple Music AAC | **Configured (No Standalone Log, Pending Review)** | Applied 2026-12-30 from OnePlus `v1.1.0` guidance (`AVConferenceBasedScreenMirroring=0`, `senderSupports4k60444=0`, `avc1`, `preventHighPerformanceConnections=true`, `GATT/MTU=512`, `noHLS=true`); AirPlay 1080p was previously reported working, while Screen Sharing, Apple Music, and BLE MTU require dedicated hardware verification |
| **Cross-Device Mouse/Keyboard** | Open-source `Deskflow v1.27.0` (Universal Control workaround) | **Tested (No Standalone Log, Pending Review)** | Headless `deskflow-core client` + LaunchAgent on tablet connected to Mac Server (fixed LAN IP); edge crossing, keyboard, and bidirectional clipboard reported working; no standalone log; pending review |

### 3. Not Working / Known Issues

| Feature | Details |
| :--- | :--- |
| **Manual Refresh-Rate Switching in System Settings** | **Warning**: Manually changing refresh rate in System Settings → Displays triggers a display driver crash and reboot; **keep the default `120 Hz`**. |
| **Photo Booth Live Preview** | Live preview shows black (captured photos work); 3-line `TurnipMetal` `Texture.mm` fix (`MTLTextureUsageUnknown`) is drafted locally but **not yet built, deployed, or tested**. |
| **Apple Universal Control** | Blocked by non-Apple hardware attestation / IDS trust (worked around via `Deskflow v1.27.0` above). |
| **Auto-Rotation Orientation Lock UI** | Headless `sm8750-rotated` daemon is deployed, but lacks a menu-bar lock toggle. |
| **Rear Camera Auto-Focus (AF)** | Fixed focus at present; VCM actuator node exists in stock DTBO, CDAF not yet integrated. |
| **Remaining Unmerged Upstream Features (OnePlus `v1.1.0` / Y700 `v1.0.2-elden`)** | Not yet merged: `TurnipMetal 1.1.0` rebuild, fast-charge reboot retention (no 5 W drop), Bluetooth sleep FIFO fix, XProtect/Live Text restoration, 4K120 DSC, etc. |
| **Official Pogo Keyboard / Stylus** | Not adapted (accessories not owned / skipped). |
| **In-OS OTA Updater (`EldenOta`)** | Not ported; TB378FC uses a UEFI-less bare-metal `shim/` boot path rather than UEFI + ESP. |
| **AirPlay Extended Display > 1080p** | Capped at `1920 × 1080` due to Qualcomm lacking HEVC 4:4:4 support. |

### 4. Unverified (Not Tested on Real Hardware Yet)

| Feature | Notes |
| :--- | :--- |
| **USB-C Host Peripherals (Thumb Drives, SSDs, Card Readers, USB Hubs)** | Apple xHCI init, DP 4K 60Hz, and controller reclaim were tested; actual USB storage / peripheral I/O has not been tested yet. |
| **DisplayPort Audio (DP Audio)** | Video output tested only; DP audio passthrough not tested. |
| **Type-C Wired Audio (Digital / Analog)** | Not tested; analog headset requires dedicated WCD939x work. |
| **Built-in Dual Microphones** | No standalone recording test logged yet. |
| **Ambient Light Auto-Brightness & Brightness Curve** | Low-brightness comfort, linearity, and ALS auto-brightness not yet audited. |
| **Finder exFAT Write Fix (`bb625f3c`)** | MicroSD was tested formatted as APFS; exFAT write behavior not independently tested. |
| **Overnight Empty USB-C Deep-Sleep Drain (`6fe42da5`)** | Short sleep/wake tested; overnight drain not audited. |
| **Rear Flash / Torch (`Sm8750Torch`)** | DTBO node confirmed only; not ported or tested. |
| **Qualcomm EDL (9008) Local Unbrick** | No public TB378FC-signed Firehose programmer exists; unverified. |

---

## Flashing Overview & Dual-Boot Slot Layout

1. **Unlock Bootloader**: Apply via the official unlock portal (pick the right tablet category; if your email provider blocks binary unlock attachments, fetch directly from the official CDN link in the email).
2. **Backup via Temporary DSU GSI Root**: Boot a temporary Android 16 GSI via DSU without modifying stock partitions; back up 9 critical partitions and full LUN GPTs with dual-side SHA-256 verification.
3. **Extract 13 Vendor Firmware Files + Sensor Pack**: Compare against upstream `.252` hashes; update hardcoded `gen80000_zap.mbn` and `vpu35_4v.mbn` hashes for `.169`/`.278` and rebuild affected GPU/VPU components.
4. **Plan B Partition Layout (LUN 0, 4 KiB sectors)**:
   - `entry 1..17` (`LBA 6..6365607`): Protected partitions — **never touch**.
   - `entry 18` `userdata`: `LBA 6365608..27337215` (**80.00 GiB**, stock GUID, for Slot B Android).
   - `entry 19` `macos`: `LBA 27337216..61390842` (**129.90 GiB** / `0x2079DFB000`, Apple APFS GUID, for 128 GiB macOS store).
5. **Stream-Write System Store & Dry-Boot Test**: Stock `fastbootd` refuses custom `macos` partitions (`Could not open partition`), so the sparse store is streamed directly in DSU GSI root with multi-point readback SHA-256 checks. Always verify via memory-only `fastboot boot` + USB-CDC debug console before flashing.
6. **Dual-Boot Modes**:
   - **Recommended Baseline (Safest)**: Leave Slot B (`boot_b`) untouched for stock Android, flash macOS only to `boot_a`, and switch via Fastboot (`fastboot set_active b && fastboot reboot` / `fastboot set_active a && fastboot reboot`).
   - **Advanced Mode (2026-12-30, Pending Review)**: Because stock `.169` Android `userdata` is bound to Slot B, a `SHA256_RSA4096` AVB-signed image bundling stock `.169` `boot_b` kernel + Stage 0 Liquid Glass menu + v5.2 macOS boot was flashed to `boot_b` (active slot `b`) for PC-free 5-second boot selection, while `boot_a` retains a pure macOS backup and stock `boot_b` stays backed up offline.

---

## Changelog

### 2026-12-30 (v5 → v5.2 Upstream Backports, Liquid Glass Boot Menu & DSP Finalization)
- **Dual-Camera Status Clarification**: Corrected the outdated note that `boot_a` held only the front camera; dual-camera was flashed to `boot_a` on **2026-12-29 18:55** and carried into 2026-12-30 v5/v5.1/v5.2 builds on `boot_a`/`boot_b` (serial confirms `Sm8750Camera` ready), while post-reboot desktop dual-camera testing remains **unverified / pending review**.
- **Added / Fixed (All Listed Under Pending Independent Review)**:
  - **Slot B Stage 0 Liquid Glass Dual-Boot Menu**: Blue/amber translucent cards, 6.87% dirty-rect partial refresh, flicker-free numeric countdown, AVB-signed on `boot_b`; cold-boot to macOS (24.7 s serial) & switch to stock Android 16 tested.
  - **v5 Backports** (from OnePlus `v1.1.0` & Y700 `v1.0.2-elden`): TrustCache 5 → 6 for unified split touch keyboard (`ErhaiTouchKeyboard.app` + `erhai-osk`, retiring `EldenKeyboard`), Wi-Fi 120 s BG-scan fix + AWDL channel sync + RX error-ring/multi-buf/64-bit stats, cursor decoupling, video low-freq GPU governor, and LPM GPU ceiling `342 → 607 MHz`.
  - **v5.1 Solidification**: AirDrop `en0` parent + `HiddenInterface=true` + `PINPairingAirDrop=false` (bidirectional AirDrop works, non-AWDL Wi-Fi download up to 548 Mbps; active AWDL still shows speed swings), plus `ZhiyuButtons` Power+VolDown screenshot & rotation-aware volume keys.
  - **v5.2 Solidification**: Linear-light True Tone / Night Shift (`DpuUcsc`/`DpuNightShift`) and USB-C controller recovery (`Dwc3Gadget`), synced to both `boot_a` and `boot_b`.
  - **System Preferences Fix Bundle (`sysfix`)**: Configured AirPlay, Screen Sharing, BLE GATT MTU=512, and Apple Music `noHLS` (pending dedicated on-device verification).
  - **`zhiyu-dsp v2.5.6`**: Finalized 92 Hz HPF + 50–100% dynamic bass rollback + 0–75% loudness lift + `-3.2 dB` ceiling (math-simulated 0%–100%, hot-deployed; no standalone audio log).
  - **Known Pitfall Added**: Manually changing refresh rate in System Settings triggers a display crash/reboot — stay on default `120 Hz`.
- **Pending Follow-Up**: Post-reboot desktop dual-camera verification, `TurnipMetal` `Texture.mm` rebuild for Photo Booth, remaining OnePlus `v1.1.0` items (fast-charge reboot, BT sleep FIFO, `TurnipMetal 1.1.0`), brightness/ALS audit, USB-C peripheral I/O & DP Audio, and rear AF.

### 2026-12-29 (Initial Release & Early Stage 4 Sync)
- Completed Plan B dual-boot baseline (128 GiB macOS 27.3 `26C62` + 80 GiB stock ZUXOS), local 18 s build loop, MicroSD, 9.4 A charge limit/bypass, 4K 60Hz DP, Wi-Fi 7 tuning, dual cameras (`boot_a` flashed at 18:55), auto-rotation daemon, `zhiyu-dsp v2.5`, and `Deskflow v1.27.0`.

---

## Credits & Upstream Projects

All core macOS-on-SM8750 drivers and frameworks belong to the upstream authors:

1. **[PickaxeHit/zhiyu-macos](https://github.com/PickaxeHit/zhiyu-macos)** (with [xnu-zhiyu](https://github.com/PickaxeHit/xnu-zhiyu) & [linux-zhiyu](https://github.com/PickaxeHit/linux-zhiyu), `v0.1.0`) — `TB378FC` base port, bare-metal `shim/`, board drivers, and device tree.
2. **[chenyuhao0628/legion-y700-gen4-macos](https://github.com/chenyuhao0628/legion-y700-gen4-macos)** (Y700 Gen 4, latest `v1.0.2-elden`) — Companion SM8750P tablet port supplying `EldenSdhc`, `EldenUnlock`, charge-limit/bypass, dock sleep protection, Wi-Fi copy optimization, and camera porting references.
3. **[yzddmr6/onepluspad-2pro-macos](https://github.com/yzddmr6/onepluspad-2pro-macos)** (OnePlus Pad 2 Pro, latest `v1.1.0`) — Upstream SM8750 macOS foundation (Adreno 830 / TurnipMetal, VPU 3.5, DPU linear Night Shift, USB-C Host/DP/recovery, Wi-Fi/AirDrop/BT, `erhai-osk` split touch keyboard, auto-rotation, key combos, SCM fixes).
4. Special respect to **UniXNU (Leo Zhang / Xiaomi Pad 8 Pro)** as the pioneering origin of native macOS on SM8750.
