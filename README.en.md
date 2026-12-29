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
| **Upstream Base** | `PickaxeHit/zhiyu-macos` (`v0.1.0` / `a5f9f42`) + `PickaxeHit/xnu-zhiyu` (`5c0ec32`), with Stage 4 ports from Y700 Gen 4 (`v1.0.0-elden`) and OnePlus Pad 2 Pro (`v1.0.0`; note: upstream OnePlus `v1.0.1` with soft-keyboard/DP/deep-sleep fixes is **not yet merged**, tracked as pending evaluation) |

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
| **Audio Playback** | Built-in Speakers | **Verified** | Verified in source that all four `AW88480` amps and stock `aw882xx_acf.bin` work properly (Android's fuller bass relies on closed-source Dolby Atmos DSP; userland DSP enhancement is listed under Pending Review below) |

### 2. Tested (Maintainer Report, Pending Review)

> The Stage 4 additions and fixes below are based on the maintainer's real-hardware test reports and **have not yet been independently reviewed/verified**; they are downgraded accordingly.

| Area | Feature | Review Status | Reported Result & Current Image State |
| :--- | :--- | :---: | :--- |
| **MicroSD / TF Slot** | Built-in SDHCI (`EldenSdhc`) R/W | **Tested (maintainer report, pending review)** | Adapted for TB378FC BayHub BH201 (4 mA drive strength, 256 KiB transfers, 4-bit 25 MHz); the maintainer reported APFS format & copies reaching **~10 MB/s** with 0 I/O errors; pending review |
| **Dual Cameras** | Front `GC08A8` (8 MP, 30 fps) + Rear `OV13B10` (13 MP, 30 fps) & Dual-Camera Switching | **Tested (Solidification Unverified, Pending Review)** | Stock SPMI PMIC on-demand power; Front + Back 30 fps live preview and switching worked in QuickTime Player during zero-flash testing (rear is fixed focus). **Solidification status**: at the initial public release, dual-camera was memory-only via `fastboot boot` (reboot fell back to front-camera-only `boot_a`); later the same evening a dual-camera image was flashed to `boot_a` with a clean 16.6 s early kernel serial boot log, **but post-reboot desktop dual-camera testing and independent solidification sign-off are still not completed**, so it remains downgraded as pending solidification verification |
| **Battery Charge Limit** | 80% Charge Limit / 40–60% / Bypass (`ZhiyuCharge`) | **Tested (maintainer report, pending review)** | Calibrated to TB378FC stock `9.4 A` limit; serial & UI test verified menu-bar bypass mode (long-term 80%/40–60% cycling & thermal/low-battery edge cases unverified); pending review |
| **USB-C Host + 4K 60Hz Display** | Type-C 4K 60Hz DisplayPort + USB-C Host Controller Reclaim + Dock Sleep Hold | **Tested (maintainer report, pending review)** | Verified KOIOS K2718UD at `3840×2160 @ 60Hz` (2 lanes @ 8100 Mbit/s, widebus enabled) + 4K 10-bit HEVC hardware decode, with controller reclaim (`reclaim 1`) and sleep-hold release on unplug (actual USB drive/peripheral I/O remains Unverified); pending review |
| **Wi-Fi 7 Fix & Tuning** | Wi-Fi 7 (WCN7860) anti-drop fix, speed audit & steady-state tuning | **Tested (maintainer report, pending review)** | Kernel power-save disabled by default (`ps=0`) + OnePlus `25c95c6e` RX error-ring guard + single-cluster copy; evening same-LAN control testing proved slow domestic speedtests were evening ISP peering congestion (LAN single-stream reached 271 Mbps, Cloudflare 67.5 Mbps matching a Mac on the same LAN, gateway ping steady at ~2.58 ms); restored full `phy=3` (Wi-Fi 6 160 MHz / 2402 Mbps) & `rxba=3`, keeping only `ps=0` + periodic `awdl0`/`llw0` down daemon (trades off AirDrop while active; elevated `reo err` counter still under observation); pending review |
| **AirDrop** | Native AirDrop | **Tested (No Standalone Log, Pending Review)** | Preserves native hardware identity; reported working (slower throughput; no standalone log file, and requires temporarily re-enabling `awdl0` if the Wi-Fi anti-jitter daemon is active); pending review |
| **Wireless Side Display** | AirPlay to Mac (Mirror / Extended Display) | **Tested (No Standalone Log, Pending Review)** | Disabling 4:4:4 fixes black screen; reported working up to `1920 × 1080` wireless extended display (no standalone log file); pending review |
| **Auto-Rotation Daemon** | Gravity auto-rotation (`sm8750-rotated`) | **Tested (No Standalone Log, Pending Review)** | Built `arm64e` daemon from OnePlus `Sm8750Rotate` and installed as global LaunchAgent (0 extra `boot-args`, active at LoginWindow & desktop); operation log notes portrait/landscape switching and touch-coordinate sync passed, but no standalone runtime log or menu-bar orientation lock exists yet; pending review |
| **Speaker DSP Enhancement** | `BlackHole 2ch` + custom real-time DSP (`zhiyu-dsp v2.5`) | **Tested (No Standalone Log, Pending Review)** | Replaced static `eqMac` with open-source `BlackHole 2ch` + custom native arm64 5-stage C++ DSP (76 Hz protection HPF, sub-bass harmonics, 4-stage all-pass 3D spatializer, lookahead limiter, LaunchAgent auto-start, switch back to `Speaker` anytime to A/B); no standalone audio test log; pending review |
| **Cross-Device Mouse/Keyboard** | Open-source `Deskflow v1.27.0` (Universal Control workaround) | **Tested (No Standalone Log, Pending Review)** | Headless `deskflow-core client` + LaunchAgent on tablet (bypassing Qt6 GUI silent exit) connected to Mac Server (fixed LAN IP recommended on multi-NIC Macs); operation log notes edge crossing, keyboard, and bidirectional clipboard work; no standalone log; pending review |

### 3. Not Working / Known Issues

| Feature | Details |
| :--- | :--- |
| **Photo Booth Live Preview** | Live preview shows black (captured photos work); root-caused to `TurnipMetal` `Texture.mm` returning `0` instead of `0x17` for `MTLTextureUsageUnknown`; 3-line patch drafted in local source tree but **not yet compiled, deployed, or tested** |
| **Apple Universal Control** | Cross-screen pointer sharing does not trigger (blocked by non-Apple hardware attestation / IDS trust; open-source `Deskflow v1.27.0` workaround tested under Pending Review above) |
| **Auto-Rotation Orientation Lock UI** | Headless `sm8750-rotated` daemon is deployed for testing (see Pending Review), but a menu-bar orientation lock toggle is not yet built |
| **Rear Camera Auto-Focus (AF)** | Fixed focus at present; VCM actuator node exists in stock DTBO, CDAF not yet integrated |
| **Upstream OnePlus `v1.0.1` Fixes (Soft Keyboard / External DP / Deep Sleep)** | Upstream `yzddmr6/onepluspad-2pro-macos` has released `v1.0.1`; **not yet evaluated or merged** into this TB378FC tree (tracked as pending follow-up) |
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
- **Tested (Pending Review)**: MicroSD R/W (~10 MB/s), 9.4 A 80% charge limit/bypass, USB-C host controller reclaim + 4K 60Hz Type-C DP + dock sleep hold, Wi-Fi 7 anti-drop & evening speed tuning (`phy=3`/`rxba=3` restored + `ps=0` + `awdl0` anti-jitter daemon), native AirDrop, AirPlay 1080p wireless extended screen, dual cameras (`GC08A8` + `OV13B10`, **post-reboot desktop verification & independent solidification sign-off still pending**), gravity auto-rotation daemon (`sm8750-rotated`), speaker real-time DSP (`BlackHole 2ch` + `zhiyu-dsp v2.5`), cross-device mouse/keyboard (`Deskflow v1.27.0`).
- **Next Up (P0–P1)**: Complete post-reboot desktop verification & solidification sign-off for dual cameras; build & deploy the `TurnipMetal` `Texture.mm` fix for Photo Booth live preview; audit brightness curve & ALS auto-brightness; evaluate and selectively follow up on upstream OnePlus `v1.0.1` (soft keyboard / external DP / deep-sleep fixes).
- **Planned (P2)**: Rear AF (CDAF) & color tuning, USB-C peripheral I/O & DP Audio, UFS WriteBooster, rear torch.

---

## Changelog

### 2026-12-29 (Stage 4 Sync Update)
- **Verified (Baseline Unchanged)**: Slot A 128 GiB macOS 27.3 (`26C62`, **not upgrading to 27.3.1**) cold boot, Slot A/B dual-boot switching, display/GPU/VPU, zero-TCC virtual keyboard HID + touch lock screen, SCM anti-hang (`3d363530`), base Wi-Fi/BT, and 4× `AW88480` speaker output.
- **Tested (Pending Independent Review)**:
  - **Dual-camera `boot_a` status**: At initial publish, dual cameras (`GC08A8` + `OV13B10`) were memory-only via `fastboot boot` (reboot fell back to front-camera-only `boot_a`); later that evening a dual-camera image was flashed to `boot_a` with a clean 16.6 s early serial boot log, **but post-reboot desktop dual-camera verification & independent solidification sign-off are still pending**;
  - **Wi-Fi 7 evening audit & tuning**: Same-LAN control tests confirmed slow domestic speedtests were ISP evening peering congestion (LAN up to 271 Mbps, Cloudflare 67.5 Mbps matching a Mac, gateway ping ~2.58 ms); restored full `phy=3`/`rxba=3` (2402 Mbps) while keeping `ps=0` and periodic `awdl0`/`llw0` down daemon;
  - **Gravity auto-rotation**: Built and deployed `sm8750-rotated` LaunchAgent (0 extra `boot-args`); portrait/landscape & touch sync reported working (no standalone log);
  - **Speaker DSP**: Confirmed 4× `AW88480` amps and stock profile are active; deployed `BlackHole 2ch` + custom native arm64 5-stage DSP `zhiyu-dsp v2.5` (no standalone audio test log);
  - **Cross-device mouse/keyboard**: Native Universal Control remains blocked; deployed headless `Deskflow v1.27.0` client with bidirectional clipboard (no standalone log);
  - **Carried-over Stage 4 pending-review items**: MicroSD R/W (~10 MB/s), 9.4 A charge limit/bypass, USB-C host controller + 4K 60Hz DP, native AirDrop, AirPlay 1080p.
- **Incomplete / Pending Follow-Up**: Post-reboot dual-camera solidification sign-off, Photo Booth live preview (`Texture.mm` drafted in source only, not built/deployed), brightness/ALS audit, USB-C peripheral I/O & DP Audio, rear AF, and **upstream OnePlus `v1.0.1` (soft keyboard / external DP / deep sleep) — not yet merged, tracked for follow-up**.

### 2026-12-29 (Initial Public Release)
- Published Plan B dual-boot (128 GiB macOS 27.3 `26C62` + 80 GiB stock ZUXOS) flashing workflow, pitfalls, and Stage 4 roadmap for Lenovo Xiaoxin Pad Pro GT 13 (`TB378FC`).

---

## Credits & Upstream Projects

All core macOS-on-SM8750 drivers and frameworks belong to the upstream authors:

- **[PickaxeHit/zhiyu-macos](https://github.com/PickaxeHit/zhiyu-macos)** (with [xnu-zhiyu](https://github.com/PickaxeHit/xnu-zhiyu) & [linux-zhiyu](https://github.com/PickaxeHit/linux-zhiyu)) — TB378FC base port, bare-metal `shim/`, board drivers, and device tree.
- **[chenyuhao0628/legion-y700-gen4-macos](https://github.com/chenyuhao0628/legion-y700-gen4-macos)** (`v1.0.0-elden`) — Lenovo SM8750P companion port supplying `EldenSdhc`, `EldenKeyboard`, `EldenUnlock`, charge-limit/bypass, dock sleep protection, Wi-Fi copy optimization, and camera porting references.
- **[yzddmr6/onepluspad-2pro-macos](https://github.com/yzddmr6/onepluspad-2pro-macos)** (`v1.0.0` baseline & `TurnipMetal`; upstream `v1.0.1` has been released and is tracked as pending evaluation, not yet merged) — Upstream SM8750 macOS foundation (Adreno 830 / TurnipMetal, VPU 3.5, DPU, USB-C Host/DP, Wi-Fi/BT, SCM fixes).

---

## Disclaimer

Unlocking the bootloader wipes user data and may void your warranty. Modifying GPT partitions and flashing system partitions carry bricking risk, and **no public TB378FC-signed EDL (9008) Firehose programmer is available for local hard-brick recovery**. Proceed strictly at your own risk. This repository shares documentation and test records only, with zero Apple binaries, vendor firmware, factory backups, or OS images.
