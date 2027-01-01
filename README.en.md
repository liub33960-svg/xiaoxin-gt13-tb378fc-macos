# Xiaoxin Pad Pro GT 13 (TB378FC) — Native macOS 27.3.1 Integration & Field Report

![Release](https://img.shields.io/badge/release-v1.3.0-blue) ![macOS](https://img.shields.io/badge/macOS-27.3.1%20(26C91)-black) ![TurnipMetal](https://img.shields.io/badge/TurnipMetal-v1.3.0%20(ABI%203)-green)

> [中文主版 README](./README.md) | [Flashing Notes & Pitfalls (中文)](./docs/流程记录.md) | [Status & Roadmap (中文)](./docs/状态与路线图.md)

> [!CAUTION]
> **Disclaimer & High-Risk Warning (Read Before Proceeding)**
> 1. **Warranty & Bricking Risk**: Unlocking the bootloader wipes user data and may void your warranty. Editing GPT partition tables and flashing boot/system partitions carry bricking risk — **proceed strictly at your own risk**.
> 2. **EDL (9008) Unbrick**: Corrected thanks to upstream author PickaxeHit — the `TB378FC` Firehose programmer is in the official stock flashing package, no authorization needed; local 9008 recovery not yet tested. Always make complete offline backups of stock partitions and full GPTs first, never touch LUN 0 protected partitions `1..17`, always test via memory-only `fastboot boot` before flashing, and always keep an offline copy of stock `boot_b`.
> 3. **Zero Redistribution**: This repository shares documentation, adaptation notes, and field-test logs only. It **never** distributes Apple system binaries, proprietary vendor firmware, factory calibration backups, or bootable disk images.

Field-tested integration notes, board-level adaptations, and dual-boot status for running **native macOS 27.3.1 (26C91)** alongside **stock ZUXOS Android** on the **Xiaoxin Pad Pro GT 13 (`TB378FC`, Snapdragon 8 Elite / `SM8750P`)**, built 100% natively on Apple Silicon Mac with zero x86 / KVM / Docker.

> **Attribution & Scope**: This repository does **not** claim authorship of the underlying macOS drivers. It is an integration, `TB378FC` board-level adaptation, and real-hardware verification project built directly on the shoulders of [VoidDel/XiaoxinPad-Pro-GT13-macOS](https://github.com/VoidDel/XiaoxinPad-Pro-GT13-macOS) (`v1.2.0` / `26C91`), [PickaxeHit/zhiyu-macos](https://github.com/PickaxeHit/zhiyu-macos) (`TB378FC` base port), [yzddmr6/TurnipMetal](https://github.com/yzddmr6/TurnipMetal) (`v1.3.0` GPU driver), [yzddmr6/onepluspad-2pro-macos](https://github.com/yzddmr6/onepluspad-2pro-macos) (OnePlus Pad 2 Pro `v1.3.0`), and [chenyuhao0628/legion-y700-gen4-macos](https://github.com/chenyuhao0628/legion-y700-gen4-macos) (Y700 Gen 4).

---

## Hardware & OS Versions

| Item | Verified Setup |
| :--- | :--- |
| **Device** | Xiaoxin Pad Pro GT 13 (`TB378FC`, 12 GB + 256 GB) |
| **SoC** | Qualcomm Snapdragon 8 Elite (`SM8750P`) |
| **macOS** | **macOS 27.3.1 (`26C91`)**, 128 GiB APFS logical volume (pure Apple Silicon Mac zero-x86 build via [`source/foxshuoInstaller/`](./source/foxshuoInstaller/)) |
| **Stock Android** | ZUXOS `2.0.10.278` (80 GiB `userdata` preserved intact; active slot `boot_a` runs **`v1.3.0`** centered rounded-box dual-boot menu with zero full-screen refresh, source in [`source/stage0_boot/`](./source/stage0_boot/)) |
| **Upstream Base** | `VoidDel/XiaoxinPad-Pro-GT13-macOS` (`v1.2.0` / `26C91`) + `PickaxeHit/zhiyu-macos` + **`TurnipMetal v1.3.0` (`GpuAbiVersion = 3`)** + Y700 Gen 4 PR #115 double-tap wake + OnePlus Pad 2 Pro `v1.3.0` (14 matched `Sm8750Gpu` objects); [`source/`](./source/) publishes **`v1.3.0`** (incl. [`turnip130_upgrade`](./source/turnip130_upgrade/), Control Center UI [`foxshuoControl`](./source/foxshuoControl/), [`foxshuoCamera`](./source/foxshuoCamera/), [`foxshuoInstaller`](./source/foxshuoInstaller/), [`stage0_boot`](./source/stage0_boot/)) |

---

## Current Hardware Status

Features are strictly separated into **Verified Working**, **Tested / Configured (Pending Independent Review)**, **Not Working / Known Issues**, and **Unverified**. Every update entry in the [Changelog](#changelog) below documents three explicit parts: **Problem (symptom & root cause)**, **Solution (method)**, and **Update (result & verification status)**.

### 1. Verified Working

| Area | Feature | Status | Verified Result |
| :--- | :--- | :---: | :--- |
| **Boot & Storage** | Native **macOS 27.3.1 (`26C91`)** cold boot + 128 GiB APFS | **Verified** | Built natively on Apple Silicon Mac (zero x86) and solidified on `boot_a` (`v1.3.0`); all 24 native drivers verified active (incl. `erhai-backlight=2`, `Sm8750UsbHost` + `Sm8750Dp` 4K60 external display & DP audio, `Sm8750Sensors` auto-rotation) |
| **Dual Boot** | macOS 27.3.1 ↔ Stock ZUXOS Android | **Verified** | `boot_a` runs centered rounded-box Stage 0 graphical menu with zero full-screen refresh (`7544 B`, zero relocations); stock Android preserved intact |
| **Display & GPU/VPU** | 3504×2190 panel (default 120 Hz, 144 Hz DFPS), Adreno 830 GPU, Iris VPU 3.5 | **Verified** | Dual AW99706 backlight works; GPU `stage 15 (running)` at 1100 MHz DCVS/ACD; 4K 10-bit HEVC hardware decode verified; white-bg black-text red smearing is solved (disappears when Night Shift & True Tone are off), and high-refresh stutter root cause is pinpointed and reported in `TurnipMetal#60` (see Known Issues) |
| **Touch & Lock Screen** | Multi-touch + Liquid Glass Touch Lock Screen (`EldenUnlock`) + Kernel Virtual Keyboard HID | **Verified** | `ZhiyuTouch` exposes zero-TCC `EldenVirtualKbdHID`; standalone PIN/gesture lock & unlock verified without a host computer |
| **Base Wireless** | Wi-Fi 7 (WCN7860) + Bluetooth 5.4 basic connectivity | **Verified** | Baseline Wi-Fi and Bluetooth connections work (Stage 4 v5/v5.1 Wi-Fi & AirDrop improvements listed under Pending Review below) |
| **Base Power & Sleep** | Basic charging, Sleep/Wake, SCM Anti-Hang (`3d363530`) | **Verified** | Baseline charging and sleep/wake work with SCM anti-hang patch merged (charge limit/bypass & LPM 607 MHz listed under Pending Review below) |
| **Audio & Rear Torch** | Built-in Quad Speakers (`v5.5` curve & routing) + Rear Flash / Torch (`Sm8750Torch`) | **Verified** | Verified all four `AW88480` amps differ only in `0x07` (TDM slot) and `slot 0/2` left / `slot 1/3` right. Merges `OutputVolume.h`, `SpeakerRoute.h`, and `Sm8750Torch` (from [`VoidDel`](https://github.com/VoidDel/XiaoxinPad-Pro-GT13-macOS) / [`UniXNU`](https://github.com/lenzhang/UniXNU-xiaomipad8pro), PM8550 channels `<1 4>`, mask `0x09`, `200 mA` max); `zhiyu-torch on 100 3` flash & auto-off verified on device. |

### 2. Tested / Configured (Pending Independent Review)

| Area | Feature | Review Status | Evidence & Current State |
| :--- | :--- | :---: | :--- |
| **PC-Free Dual-Boot Menu** | Slot B Stage 0 "Liquid Glass" Graphical Boot Menu (synced to `v5.3-pr26`) | **Pending Review (Tested)** | Position-independent 7704 B Stage 0 loader + CoreGraphics-rendered blue/amber glass cards + 6.87% dirty-rect partial refresh + flicker-free 5 s numeric countdown + `SHA256_RSA4096` AVB footer flashed to `boot_b` (`boot_a` retains pure macOS boot; stock `boot_b` backed up offline); `v5.3-pr26` cold-boot serial clean (17.1 s) & switch to stock Android 16 tested |
| **Touch SE-DMA + Display Timing + GPU Pool (`v5.3-pr26`)** | `ZhiyuTouch` GENI SE-DMA + fixed `ZhiyuDisplay` timing + `Sm8750Thermal 6b110080` + `TurnipMetal PR #26` | **Pending Review (Tested)** | Upgraded `ZhiyuTouch` to QUP1 SE4 hardware GENI SE-DMA (9.6 MHz, isolated SMMU CB3 `smr=0x800000a3`): SPI read **`1376 us → 149 us`** (-89.2%, `0` failures), firmware load 10.2× faster; reverted bad VRR range patch to fixed timing (`min = max = 0x2222222`, fixing 144 Hz switch crash via `ZhiyuRefresh`); merged OnePlus `6b110080` & `TurnipMetal PR #26` (memoryless pool `2s → 15s` + memory-pressure drain, TrustCache 6→7); flashed to `boot_a`/`boot_b` |
| **Unified Split Touch Keyboard** | `ErhaiTouchKeyboard.app` + `erhai-osk` (v5 from OnePlus `v1.1.0`) | **Pending Review (Tested)** | TrustCache expanded (5 → 6 modules), replacing `EldenKeyboard.app`; shared across Lock Screen, LoginWindow, and desktop with landscape split-keyboard mode; v5 dry-boot & cold-boot serial logs clean |
| **Dual Cameras** | Front `GC08A8` (8 MP, 30 fps) + Rear `OV13B10` (13 MP, 30 fps) | **Pending Review (Flashed to `boot_a`/`boot_b`; Post-Reboot Desktop Unverified)** | Stock SPMI PMIC on-demand power; both cameras ran at 30 fps with live switching in QuickTime Player during zero-flash testing (rear is fixed focus). Flashed to `boot_a` on **2026-12-29 18:55** and carried into 2026-12-30 v5–v5.2 on `boot_a`/`boot_b` (serial confirms `Sm8750Camera: stage 7: ready for live streams`), **but post-reboot desktop preview & switching remain unverified** |
| **Wi-Fi 7 & AirDrop (v5 + v5.1)** | Disable 120 s BG scan + AWDL channel sync + `en0` parent + `HiddenInterface` + RX ring fixes | **Pending Review (Tested)** | Keeps `ps=0` anti-drop, RX error-ring/multi-buf/64-bit stats fixes, OnePlus `d86c31cb`/`6c62c82c`/`67acb65c`/`c2646ec6`, and `awdl0` enabled; bidirectional AirDrop works and non-AWDL Wi-Fi download reached up to 548 Mbps, though capture logs still show throughput swings during active AWDL sessions |
| **Cursor / GPU Power / LPM (v5)** | Cursor decoupling + video low-freq GPU governor + LPM 607 MHz ceiling | **Pending Review (Tested)** | Merged OnePlus `d3420119`/`3b47a26e`/`c457af4a`/`67ddc545`; cold-boot serial confirms `hw-cursor=1` and `Power Saver GPU ceiling 607 MHz`; battery/power benchmarks pending |
| **Hardware Key Combos (v5.1)** | Power + Vol-Down screenshot + rotation-aware volume keys | **Pending Review (Tested)** | Added `KeyCombo.h` to `ZhiyuButtons`; screenshot reported working, no standalone test log for rotation volume swap |
| **Display Color & USB Recovery (v5.2)** | Linear-light True Tone / Night Shift (`DpuUcsc`) + USB-C controller recovery (`Dwc3Gadget`) | **Pending Review (Tested)** | Merged OnePlus `119e52ff`/`80c0c3d9`/`ab1b60ab` & `e87f1387`/`7035e4c4`; cold-boot serial confirms Night Shift routing & `Sm8750Dwc3: controller recovery`; visual accuracy & USB wedge edge cases pending |
| **MicroSD / TF Slot** | Stock-speed built-in SDHCI ([`EldenSdhc` / `202.0 MHz SDR104 + ADMA2-64`](./sdhc_202mhz/)) | **Verified (`v5.5` / `v1.1.0`)** | Reverse-engineered stock `vendor_boot_b.img` (`gcc-sun.ko`, `sdhci-msm.ko`, DTB): true `gcc_gpll4` `srcSel=5` (`808/4=202.0 MHz`), `CMD11` 1.8 V, `DLL` (`bit 7` lock + `CDR_EN` fix), `CMD19` (`15/16` phases), and `64-bit ADMA2 v3 + SMMU SID 0x540 + dc civac`; SanDisk `SN128` V30 hits **`61.3 MB/s` raw read (`7.6×`) / `42.7 MB/s` sustained 256 MB write (`~5×`)**, **0 errors / 0 retries** |
| **Battery Charge Limit** | 80% Charge Limit / 40–60% / Bypass (`ZhiyuCharge`) | **Pending Review (Tested)** | Calibrated to TB378FC stock `9.4 A`; menu-bar bypass verified over serial (long-term cycling & thermal edge cases unverified) |
| **USB-C Host + 4K 60Hz Display** | Type-C 4K 60Hz DisplayPort + USB-C Host Reclaim + Dock Sleep Hold | **Pending Review (Tested)** | Verified KOIOS K2718UD `3840×2160 @ 60Hz` (widebus 60Hz) + 4K 10-bit HEVC decode + unplug reclaim (`reclaim 1`); USB-C external drive and external display verified working (2026-12-31) |
| **Auto-Rotation Daemon** | Gravity auto-rotation (`sm8750-rotated`) | **Pending Review (No Standalone Log)** | Built `arm64e` daemon from OnePlus `Sm8750Rotate` as global LaunchAgent (0 extra `boot-args`); reported working with touch sync; lacks orientation lock UI |
| **Speaker Real-Time DSP** | Fix thin macOS sound & emulate stock stereo audio ([`zhiyu-dsp v4.1`](./audio_dsp/)) | **Verified (Hardware-Tuned)** | Fixes legacy `hwVolume=0.88` silently losing `-7.2 dB` on the `-60..0 dB` log curve; upgrades to symmetric **LR4 zero-phase dual-band MBDRC (`@ 280 Hz`, `0.000000 dB` sum error)** + AC-coupled Missing Fundamental virtual subwoofer + `0.25 ms` crosstalk cancellation + `88→136 Hz` dynamic HPF, retaining `v2.7` two-stage idle sleep. Tuned on real hardware; source & preset published in [`audio_dsp/`](./audio_dsp/) |
| **System Prefs Bundle (`sysfix`)** | AirPlay 1080p / Screen Sharing / BLE GATT MTU=512 / Apple Music AAC | **Pending Review (Configured)** | Applied 2026-12-30 from OnePlus `v1.1.0` guidance; AirPlay 1080p previously reported working, while Screen Sharing, Apple Music, and BLE MTU require dedicated hardware verification |
| **Cross-Device Mouse/Keyboard** | Open-source `Deskflow v1.27.0` (Universal Control workaround) | **Pending Review (No Standalone Log)** | Headless `deskflow-core client` + LaunchAgent on tablet connected to Mac Server (fixed LAN IP); edge crossing, keyboard, and bidirectional clipboard reported working |

### 3. Not Working / Known Issues

| Feature | Details |
| :--- | :--- |
| **Red Smearing on White-BG Black Text (Solved)** | **Root Cause Solved**: Byte-for-byte audit of stock `dtbo`/`msm_drm`/`qdcm` ruled out hidden Overdrive or backlight register differences, and `v5.3-pr26` already includes OnePlus's `DpuUcsc` linear-light fix (`80c0c3d9` + `ab1b60ab`). Real-hardware testing confirmed that **turning off both Night Shift and True Tone in System Settings → Displays completely eliminates the red smearing** (enabling either triggers `DpuUcsc` warm-tint matrices that accentuate the red channel on the CSOT NT36526 KSF red-phosphor LCD). Keep both off for zero red smearing. |
| **High-Refresh Scroll/Drag at `3504×2190` (2026-12-31 Breakthrough｜Partially Solved)** | **Underlying stack hits full 120 Hz; `PR #4` exonerated**: Following [`yzddmr6/TurnipMetal#60`](https://github.com/yzddmr6/TurnipMetal/issues/60#issuecomment-8241084218), we confirmed the prior regression claim stemmed from a **144 Hz vs 120 Hz mismatch** and comparing raw `work_us` instead of **`Mcycles = MHz × work_us / 1e6`**. Same **120 Hz** + `sm8750-gpu-boost=1` (now flashed to `boot_b`) measurements: **Safari scroll ~116 fps (`p50 = 8.34 ms / Shown_iv p95 = 8.47 ms`, `6.86 Mcycles @ 832–1100 MHz`)** and **Desktop window drag ~109 fps (`p50 = 8.33 ms / p95 = 8.36 ms`, `1.46 Mcycles`)**; lighter **Chrome (`1.08 Mcycles`, `16.55 ms`)** and **System Settings (`1.41 Mcycles`, still `16.57 ms` even at `1100 MHz / 1.84 ms`)** stay locked at 60 Hz across touch, keyboard, and mouse scroll — pointing to **Chromium / AppKit / SwiftUI 60 Hz scroll pacing on fixed 120 Hz non-ProMotion displays**. *Open call for help from other developers below.* |
| **Red Smearing While True Tone / Night Shift Is On (Seeking Help)** | Completely gone when both are off. Code audit found enabling either activates `DpuUcsc.h` (hardcoded `gamma 2.2`, coefficient layout marked `inferred`). Still need to separate `UCSC` behavior (switchable to `DSPP PCC`) vs physical warm-white tail on CSOT NT36526 KSF phosphor. |
| **Refresh-Rate Switching Edge Cases** | `v5.3` removed the erroneous VRR-range patch and restored fixed timing (`min = max = 0x2222222`), resolving the prior 144 Hz crash (verified via `ZhiyuRefresh` at 144 Hz without crashing). Long-term edge cases when switching modes directly in System Settings remain pending review; default `120 Hz` is recommended. |
| **Photo Booth Live Preview** | **Resolved (confirmed working on device, 2026-12-31)**; previously black due to `TurnipMetal` `Texture.mm` returning `0` instead of `0x17` for `MTLTextureUsageUnknown` |
| **Apple Universal Control** | Blocked by non-Apple hardware attestation / IDS trust (worked around via `Deskflow v1.27.0` above). |
| **Auto-Rotation Orientation Lock UI** | **Resolved**: integrated into user-space [`ZhiyuControl.app`](./source/ZhiyuControl/) (`SIGSTOP`/`SIGCONT` toggle, alongside 10 quick controls incl. double-tap wake delay & lock-screen keyboard guard). |
| **Rear Camera Auto-Focus (AF)** | Fixed focus at present; VCM actuator node exists in stock DTBO, CDAF not yet integrated. |
| **Remaining Unmerged Upstream Features (OnePlus `v1.1.0` / Y700 `v1.0.2-elden`)** | Not yet merged: `TurnipMetal 1.1.0` rebuild, fast-charge reboot retention (no 5 W drop), Bluetooth sleep FIFO fix, XProtect/Live Text restoration, 4K120 DSC, etc. |
| **Official Pogo Keyboard / Stylus** | Not adapted (accessories not owned / skipped). |
| **In-OS OTA Updater (`EldenOta`)** | Not ported; TB378FC uses a UEFI-less bare-metal `shim/` boot path rather than UEFI + ESP. |
| **AirPlay Extended Display > 1080p** | Capped at `1920 × 1080` due to Qualcomm lacking HEVC 4:4:4 support. |

### 4. Unverified (Not Tested on Real Hardware Yet)

| Feature | Notes |
| :--- | :--- |
| **More USB-C Peripherals (Thumb Drives, Card Readers, Multi-Port Hubs)** | External SSD/drive and 4K 60Hz display verified working (2026-12-31); broader hub/card-reader compatibility not yet swept. |
| **DisplayPort Audio (DP Audio)** | Video output tested only; DP audio passthrough not tested. |
| **Type-C Wired Audio (Digital / Analog)** | Not tested; analog headset requires dedicated WCD939x work. |
| **Built-in Dual Microphones** | No standalone recording test logged yet. |
| **Ambient Light Auto-Brightness & Brightness Curve** | Low-brightness comfort, linearity, and ALS auto-brightness not yet audited. |
| **Finder exFAT Write Fix (`bb625f3c`)** | MicroSD was tested formatted as APFS; exFAT write behavior not independently tested. |
| **Overnight Deep-Sleep Drain (`zhiyu-dsp v2.7` + `pmset` + `6fe42da5`)** | **Verified (normal)**: ~**2% battery drain overnight** on real hardware (2026-12-31). |
| **Qualcomm EDL (9008) Local Unbrick** | Firehose is in the official stock package, no authorization needed (per PickaxeHit); not yet tested locally. |

---

## TB378FC-Exclusive Work vs. Upstream Attribution

> **Strict Attribution Rule**: We never present borrowed upstream drivers or patches as original work. Section 1 below isolates the **TB378FC-exclusive work that does not exist in upstream `zhiyu-macos`, Y700 Gen 4, or OnePlus Pad 2 Pro** (explicitly documenting any upstream base frameworks underneath, plus Problem / Solution / Result). Section 2 maps **every borrowed upstream and third-party open-source component** to its exact origin.

### 1. Exclusive to Xiaoxin Pad Pro GT 13 (Not in Upstream `zhiyu` / Y700 / OnePlus)

1. **Fix Thin macOS Sound & Emulate Stock Stereo Audio ([`zhiyu-dsp v2.5 → v4.1`](./audio_dsp/))** — *100% custom algorithm & native C++ implementation (routed via open-source `BlackHole 2ch`)*
   - **Why Exclusive**: Upstream `zhiyu`, Y700, and OnePlus ship basic speaker output only, with no userland LR4 dual-band MBDRC / virtual subwoofer / crosstalk-cancellation DSP tailored for ultra-thin quad speakers or two-stage idle release of `coreaudiod` sleep assertions.
   - **Problem**: (1) Auditing all 106 registers of stock `aw882xx_acf.bin` (Music `prof=0`) confirmed all four `AW88480` amps differ only in `0x07` (TDM slot) — symmetric full-range drivers — and landscape L/R testing verified physical channel mapping (`slot 0/2` left, `slot 1/3` right). (2) Legacy `v2.7` set physical `Speaker` scalar to `0.88`, which mapped to **`-7.2 dB`** on `OutputVolume.h`'s `-60..0 dB` log curve (capping peak output at `-10.4 dBFS` with `ceilingDb=-3.2`), making max volume much quieter than Android while over-boosting `118 Hz` at 90% caused rattling distortion. (3) Single-band compression let bass kicks pump vocals and highs, flattening soundstage depth.
   - **Solution**: Rebuilt as a zero-dependency native `arm64` C++ engine ([`audio_dsp/zhiyu_dsp.cpp`](./audio_dsp/zhiyu_dsp.cpp), preset [`v4.1_elastic_bass.conf`](./audio_dsp/v4.1_elastic_bass.conf)) with 30 ms hot-reload: (1) `hwVolume=0.99` + `ceilingDb=-1.6 dB` restores full loudness; (2) unified pre-crossover 4th-order dynamic HPF (`88 → 136 Hz`) keeps both bands phase-coherent; (3) standard symmetric **LR4 dual-band crossover (`@ 280 Hz`)** with independent 2-band compression; (4) AC-coupled **Missing Fundamental virtual subwoofer** (`115–250 Hz` warm harmonics, `bassHarmMix=1.32`, `eqLowDb=12.2`, `eqWarmDb=5.4`); (5) `0.25 ms` subtle crosstalk cancellation + 4-stage all-pass & early reflections strictly above `280 Hz`; (6) keeps `v2.7` two-stage idle sleep.
   - **Result**: Verified LR4 sum flatness error **`0.000000 dB`** and **`+0.00°`** phase diff across `60 Hz – 10 kHz`; finalized on hardware with full loudness, zero clipping at 100%, punchy bass elasticity, and clear layering — **Verified (Hardware-Tuned)**.

2. **UEFI-Less Slot B Stage 0 "Liquid Glass" Graphical Dual-Boot Menu (`stage0_bento_zhiyu` + `render_glass_menu.swift` + AVB Packaging)** — *Graphical menu & Slot B bundle are original to this project (note: position-independent ARM64 entry register preservation and SPMI v7 polling draw from OnePlus `boot/stage0/stage0.c` / SunUEFI / UniXNU)*
   - **Why Exclusive**: `zhiyu-macos` uses a UEFI-less bare-metal `shim/` path with no boot menu; Y700's 3K touch menu requires UEFI + ESP (incompatible architecture); OnePlus `stage0.c` is a headless dispatcher to BootShim/UEFI without framebuffer UI or TB378FC's cross-slot `.169`/`.278` userdata binding fix.
   - **Problem**: (1) Switching OSes required a PC running `fastboot set_active`. (2) Bundling Slot A's `.278` kernel hung on the Lenovo logo because stock Android `userdata` is bound to Slot B `.169`. (3) The first graphical menu caused full-screen redraw tearing and progress-bar/countdown flicker.
   - **Solution**: Repackaged directly on **Slot B** combining stock `.169` `boot_b` kernel + 7704 B position-independent `stage0_bento_zhiyu` (charge/recovery auto-Android, 18 s watchdog) + CoreGraphics `1752×1095` blue/amber translucent glass frames (2×2 blitted to `3504×2190` framebuffer) + 2 MiB-aligned macOS boot image, signed with `avbtool.py` `SHA256_RSA4096`. Replaced the progress bar with single-pass background-blended `32×48` numeric digits and restricted card toggles to a dirty-rect partial blit covering only **6.87%** of the screen (`blit_rgb565_2x_rect(536, 436, 1200, 692)`).
   - **Result**: Flashed to `boot_b` (`boot_a` retains pure macOS boot; stock `boot_b` archived offline); tested cold-boot to macOS 27.3 (24.7 s serial) and switching to stock Android 16 with zero full-screen flicker — **Pending Review (Tested)**.

3. **Rear `OV13B10` (13 MP) + Front `GC08A8` (8 MP) Pure-SPMI-PMIC Dual-Camera Board Adaptation** — *Sensor registers, pure-SPMI power rails & front ISP fixes are TB378FC-exclusive (note: `Sm8750Camera` ISP framework & `ErhaiCameraExtension` base are borrowed from OnePlus / Y700)*
   - **Why Exclusive**: `zhiyu-macos` has no camera driver; Y700 uses a Samsung `S5KJNS` rear sensor powered by an external `WL2868C` PMIC (incompatible); OnePlus uses different sensors.
   - **Problem**: TB378FC pairs `GC08A8` (`0x31`, `CSIPHY1`) and `OV13B10` (`0x36`, `CSIPHY5`) with no external `WL2868C`, requiring pure Qualcomm SPMI PMIC on-demand power without disturbing Wi-Fi or MicroSD rails; early ISP also inverted the front camera and lacked vignette null checks.
   - **Solution**: Audited stock DTBO + live read-only I2C probes to map both sensors' pins and SPMI rails (keeping shared CSIPHY rails `ldof1`/`ldog3`/`ldoi3` ON-only so Wi-Fi is unaffected and `ldob9` never conflicts), wrote sensor sequences and `24 MiB` ping-pong buffers, fixed `rotate180=0` and null checks, and added the extension CDHash to `final.trustcache` (4 → 5 modules).
   - **Result**: Both cameras previewed & switched at 30 fps in QuickTime during zero-flash testing (rear fixed focus); flashed to `boot_a` on 2026-12-29 18:55 and carried into 12-30 `boot_a`/`boot_b` (serial confirms `stage 7: ready`), **but post-reboot desktop verification remains pending** — **Pending Review (Post-Reboot Desktop Unverified)**.

4. **Stock-Speed MicroSD / TF Slot via Reverse Engineering ([`202.0 MHz SDR104 + 64-bit ADMA2 v3`](./sdhc_202mhz/))** — *`gcc-sun.ko` / `sdhci-msm.ko` decompilation, DLL/CDR tuning & 64-bit ADMA2 are TB378FC-exclusive (note: `EldenSdhc` base & `ldob9`-only/`ldob8`-untouched rule are borrowed from Y700 Gen 4)*
   - **Why Exclusive**: `zhiyu-macos` has no SDHCI driver; OnePlus has no MicroSD slot; Y700 does not ship reverse-engineered `gcc_gpll4 202.0 MHz SDR104 + 64-bit ADMA2` for TB378FC's BayHub BH201.
   - **Problem**: Initial `25 MHz PIO` peaked at `8–9 MB/s`; bringing up 1.8 V / 202 MHz hit `DLL lock timeout`, `GCC RCG update timeout`, 32-bit DMA limits (SM8750 DRAM > 4 GiB), stale `0xa5a5` cache reads, and post-`CMD19` `CMD13` timeouts.
   - **Solution**: Disassembled stock `vendor_boot_b.img` (`gcc-sun.ko`, `sdhci-msm.ko`, DTB): (1) decoded `gcc_parent_map_8 = {{0,0}, {2,1}, {6,2}, {4,5}, {1,6}}` proving **`gcc_gpll4` (`808 MHz`) is `srcSel = 5`** (÷4 = `202.0 MHz` 50/50 duty cycle, not `2` / `gcc_gpll9`); (2) matched `kMsmDllLock = 1u << 7` and `DLL_CONFIG_2 (0x254)` `MCLK_FREQ` + bit 21 gate; (3) added the missing `msm_config_cm_dll_phase` exit write (**clear `CDR_EXT_EN` bit 19, set `CDR_EN` bit 17**) plus `CLK_PWRSAVE` disable/restore around `CMD19`; (4) implemented **`64-bit ADMA2 v3`** (12-byte descriptors, `HV4=1 | ADDR64=1 | DMA_SEL=0x18`) + `SMMU SID 0x540` bypass + **`dc civac`** cache maintenance.
   - **Result**: Flashed to `boot_b` in `v5.5` (GitHub **`v1.1.0`**); SanDisk `SN128` V30 measured **`61.3 MB/s` raw sequential read (`7.6×`)**, **`42.7 MB/s` (`40.7 MiB/s`) sustained 256 MB write (`~5×`)**, `CMD19` **15/16 passing phases (`mask=0xff7f`)**, **0 errors / 0 retries**. Clean source & notes published in [`sdhc_202mhz/`](./sdhc_202mhz/) — **Verified (Clean Cold Boot)**.

5. **TB378FC `ZhiyuCharge` `9.4 A` Calibration & 2 A Trickle-Overwrite Bug Fix** — *Board calibration & trickle-guard fix are TB378FC-exclusive (note: 80% limit / bypass architecture & menu-bar concept follow Y700 Gen 4)*
   - **Why Exclusive**: Neither `zhiyu-macos` nor OnePlus ships charge-limit bypass; Y700 hardcodes `13 A` (wrong for TB378FC), and the full-charge 2 A trickle overwrite edge case was caught and fixed on this device.
   - **Problem**: Continuous AC power degrades battery health, Y700's `13 A` does not fit TB378FC, and entering 2 A trickle at 100% could overwrite the restore current limit.
   - **Solution**: Read stock `9.4 A` (`9400000 uA`) from `ioreg -r -c ZhiyuPower`, whitelisted Qualcomm `battmgr` `prop=10` only, fixed the 2 A trickle overwrite guard, and kept 10% low-battery, 45°C thermal, and shutdown restore safeguards.
   - **Result**: Flashed to `boot_a`/`boot_b`; serial confirms menu-bar pure bypass (`ack prop=10 val=0 result=0`); long-term cycling untested — **Pending Review (Tested)**.

6. **Stock `.169`/`.278` Firmware Hardcoded Hash Adaptation & 36-Pair Cross-Slot Audit** — *TB378FC firmware-version adaptation exclusive to this project*
   - **Why Exclusive**: Upstream `zhiyu-macos` hardcodes `.252` firmware hashes in 4 places across manifests, headers, and build scripts, rejecting `.169`/`.278` devices with `kIOReturnBadMedia` / `kErrFwPin`.
   - **Problem**: Local `gen80000_zap.mbn` and `vpu35_4v.mbn` hashes differed from `.252`, and cross-slot TZ signature compatibility between Slot A (`.278`) and Slot B (`.169`) had to be proven before switching slots.
   - **Solution**: Updated all 4 hardcoded hashes, rebuilt `Sm8750Gpu`/`Sm8750Video`/`Sm8750VideoService.bundle`, and audited all 36 A/B partition pairs in DSU GSI (0 empty partitions; byte-identical `zap`/`vpu`/Wi-Fi firmware across `.278` and `.169`).
   - **Result**: Adreno 830 GPU (`stage 15`, 1100 MHz) and VPU 3.5 (4K 10-bit HEVC) run with zero rejection across slots — **Verified**.

7. **Zero-Modification DSU GSI Full Backup + 21-Batch Streaming Write for 128 GiB `macos` Partition** — *TB378FC flashing engineering workflow exclusive to this project (uses open-source TrebleDroid Android 16 GSI)*
   - **Why Exclusive**: Upstream `zhiyu-macos` has no step-by-step dual-boot partitioning workflow or workaround for stock `fastbootd` refusing custom `macos` partitions under no-EDL constraints.
   - **Problem**: With no public `TB378FC` 9008 Firehose, stock `adb`/`fastboot`/`fastbootd` all blocked partition reads, and stock userland `fastbootd` failed flashing with `Could not open partition` due to SELinux/`fstab` rules.
   - **Solution**: Booted TrebleDroid Android 16 GSI via DSU for temporary `adb root` to back up 9 critical partitions and full GPTs with dual-side SHA-256 verification; carved 80 GiB `userdata` + 129.90 GiB `macos` while leaving `entry 1..17` untouched; streamed 20.88 GiB of RAW chunks (skipping `DONT_CARE`) in 21 verified batches via `dd` with 11-point readback verification.
   - **Result**: Clean 128 GiB macOS 27.3 + 80 GiB stock ZUXOS dual-boot cold-booting in ~55 s with verified A/B switching — **Verified**.

8. **TB378FC Board-Level Porting Fixes & Field Workarounds (DP 2-Arg ABI / Widebus + WCN7860 `ps=0` + Headless `deskflow-core` + `ZhiyuDisplay` Fixed Timing)** — *Board-specific root-cause fixes & workarounds (driver bases borrowed from OnePlus/Y700; cross-screen tool is open-source `Deskflow v1.27.0`)*
   - **Summary**: (1) Adapted `Sm8750Dp` to `zhiyu`'s 2-argument `sm8750_rpmh_proxy_arc` ABI (fixing `PLL rail` error) and enabled `kConfig2Wide` widebus in `DpuOutput.h` (fixing 4K 60Hz black screen) to light KOIOS K2718UD `3840×2160 @ 60Hz` (**Pending Review**); (2) Diagnosed TB378FC WCN7860 going deaf (`in 0 kbit/s` + 53 ms jitter) under `ps=1` and defaulted `sm8750-wifi-ps=0` (**Pending Review**); (3) Worked around tablet Qt6 GUI silent exits & multi-NIC drops by running headless `deskflow-core client` over fixed LAN IP (**Pending Review**); (4) Reverted the erroneous VRR range patch to fixed `ZhiyuDisplay` timing (`min = max = 0x2222222`), eliminating the 144 Hz switch crash (**Pending Review**).

9. **TB378FC `NT36526E` QUP1 SE4 Hardware GENI SE-DMA Touch Adaptation + `3504×2190` Full-Chain Display Audit, Red-Smearing Closure & `TurnipMetal PR #4` Field Benchmark** — *SMMU CB3 board adaptation, stock panel/backlight/QDCM byte-level verification & `3504×2190` profiling are TB378FC-exclusive (note: GENI SE-DMA concept follows Y700 Gen 4; `6b110080` thermal patch is from OnePlus; `PR #26` / `PR #4` are from `yzddmr6/TurnipMetal`)*
   - **Why Exclusive**: Upstream `zhiyu-macos` uses bit-bang SPI (`1376 us` avg) on `NT36526E`, and no upstream repo has audited the TB378FC CSOT `NT36526` `3504×2190` stock `dtbo`/`msm_drm`/`qdcm` chain, isolated Night Shift/True Tone red smearing, or benchmarked `TurnipMetal PR #4` at `3504×2190`.
   - **Problem**: `3504×2190` scrolling/dragging felt stuttery with obvious red smearing on white-background black text.
   - **Solution**: (1) Ported QUP1 SE4 hardware GENI SE-DMA (9.6 MHz, isolated Stage-1 SMMU CB3 `smr=0x800000a3`, bit-bang fallback) for `ZhiyuTouch`; (2) Byte-compared stock `dtbo_b`, `msm_drm.ko` (all 8 `AW99706B` tables), and `qdcm` JSON to rule out hidden Overdrive/backlight deltas; (3) Confirmed disabling Night Shift + True Tone completely eliminates red smearing; (4) Used `zhiyu_trace` and memory-only `TurnipMetal PR #4` testing to pinpoint heavy-frame `p95` regression (`4684 → 6703 us`), `734 MHz` GPU cap, and `16.6 ms` `Sub_iv` lock, withheld `PR #4` from flashed images, and filed [`yzddmr6/TurnipMetal#60`](https://github.com/yzddmr6/TurnipMetal/issues/60).
   - **Result**: Touch SPI read cut `1376 → 149 us` (-89.2%, `0` failures), DPU window drag reached `109.2–114.2 fps` (96% full-rate), red smearing solved; `v5.3-pr26` flashed to `boot_a`/`boot_b` — **Red Smearing Solved; `v5.3-pr26` Pending Review; Stutter Tracking Upstream**.

---

### 2. Borrowed from Upstream & Open-Source Projects (Explicit Attribution)

| Upstream / Open-Source Project | Borrowed Features / Commits / Versions | Adaptation Scope on TB378FC | Status |
| :--- | :--- | :--- | :---: |
| **[PickaxeHit/zhiyu-macos](https://github.com/PickaxeHit/zhiyu-macos)** (`v0.1.0` / `a5f9f42`) + **[xnu-zhiyu](https://github.com/PickaxeHit/xnu-zhiyu)** (`5c0ec32`) | Full `TB378FC` macOS 27.3 base port, UEFI-less `shim/`, 3504×2190 panel & dual AW99706 backlight, Adreno 830 / TurnipMetal, VPU 3.5, quad AW88480 audio, WCN7860 Wi-Fi/BT, touch/power/sensors, `zhiyu.adt`, `build-zhiyu.py` | Core foundation; adapted `.169`/`.278` firmware hashes + layered Stage 4 drivers | **Verified** |
| **[yzddmr6/onepluspad-2pro-macos](https://github.com/yzddmr6/onepluspad-2pro-macos)** (`v1.0.0`–`v1.1.0`) | SCM anti-hang patch `3d363530` (both `Sm8750ScmLock.h` copies) | Direct backport + kext rebuild | **Verified** |
| Same (OnePlus `v1.1.0`) | Unified split touch keyboard `erhai-osk` + `ErhaiTouchKeyboard.app` | Built `arm64e` with minor TB378FC tweaks; expanded `TrustCache` 5 → 6 | **Pending Review** |
| Same (OnePlus `v1.0.0`–`v1.1.0`) | Wi-Fi & AirDrop fix suite: `d86c31cb` (no 120 s BG scan), `6c62c82c` (AWDL channel sync), `67acb65c` (`en0` parent), `c2646ec6` (`HiddenInterface`), `25c95c6e`/`688ca69e`/`d9254280` (RX ring/multi-buf/64-bit stats) | Direct backport, combined with TB378FC default `ps=0` | **Pending Review** |
| Same (OnePlus `v1.1.0`) | Pointer decoupling `d3420119`, video low-freq GPU governor `3b47a26e`/`c457af4a`, LPM 607 MHz ceiling `67ddc545` | Direct backport | **Pending Review** |
| Same (OnePlus `v1.1.0`) | Hardware screenshot combo & rotation-aware volume keys `eab7b85c`/`99331e48`/`99d2b9a1` (`KeyCombo.h`) | Ported into `ZhiyuButtons` | **Pending Review** |
| Same (OnePlus `v1.1.0`) | Linear-light True Tone / Night Shift `DpuUcsc` (`119e52ff`/`80c0c3d9`/`ab1b60ab`), USB-C controller recovery `Dwc3Gadget` (`e87f1387`/`7035e4c4`), and `Sm8750Thermal` `UTIL_EST` preservation (`6b110080`) | Direct backport (`6b110080` merged in `v5.3`) | **Pending Review** |
| **[yzddmr6/TurnipMetal](https://github.com/yzddmr6/TurnipMetal)** (standalone Metal driver) | `PR #26` (memoryless pool idle retention `2s → 15s` + memory-pressure drain); memory-only evaluation of `PR #4` (UBWC fast-clear, withheld) | `PR #26` built locally into `TurnipMetal.bundle` and flashed in `v5.3-pr26` (TrustCache 6→7); `PR #4` withheld after `p95`/clock regression and reported in [`#60`](https://github.com/yzddmr6/TurnipMetal/issues/60) | **`PR #26` Pending Review; `PR #4` Withheld** |
| Same (OnePlus `v1.0.0`–`v1.1.0`) | USB-C Host (`Sm8750UsbHost`/`Sm8750XhciHost`) & DP (`Sm8750Dp`) bases, `Sm8750Camera` ISP/extension base, `Sm8750Rotate` daemon, `sysfix` preferences bundle, `boot/stage0/stage0.c` entry/SPMI polling concept | Base drivers/recipes borrowed; TB378FC-exclusive work layered on top per Section 1 | **Pending Review** |
| **[chenyuhao0628/legion-y700-gen4-macos](https://github.com/chenyuhao0628/legion-y700-gen4-macos)** (`v1.0.0`–`v1.0.2-elden`) | Touch Lock Screen `EldenUnlock` + zero-TCC kernel virtual keyboard HID `EldenVirtualKbdHID` | Adapted to `3504×2190` panel & TB378FC `Sm8750Policy` | **Verified** |
| Same (Y700 Gen 4) | `EldenSdhc` driver base (`ldob9`-only / `ldob8`-untouched rule), QUP1 SE4 touch GENI SE-DMA concept, 80% charge-limit/bypass architecture, dock sleep hold, Wi-Fi single-cluster `mbuf` copy, legacy `EldenKeyboard.app` (retired) | Base/concept borrowed; BH201 `4 mA`/no-`CMD6`/`256 KiB`, `NT36526E` SE-DMA SMMU CB3 adaptation & `9.4 A`/trickle fixes are TB378FC-exclusive | **Pending Review** |
| Same (Y700 Gen 4 Wave 18) | Photo Booth live preview fix (`TurnipMetal` `Texture.mm` `MTLTextureUsageUnknown` `0` → `0x17`) | Per upstream patch | **Resolved (working)** |
| **[VoidDel/XiaoxinPad-Pro-GT13-macOS](https://github.com/VoidDel/XiaoxinPad-Pro-GT13-macOS)** | `OutputVolume.h` curve (`transfer function = 5`, 50% = `-18 dB` closer to Android) & rounded scaling, `SpeakerRoute.h` 0/90/180/270° quad-speaker routing table, `Sm8750Torch` rear torch kext & `erhai-torch` CLI (originally from **[lenzhang/UniXNU-xiaomipad8pro](https://github.com/lenzhang/UniXNU-xiaomipad8pro)**) | Adapted to local `zhiyu_log`, `org.zhiyu.driver.*`, and TB378FC SPMI defaults (`0x0c400000` / `0x0c42d000` / `0x0c440000` / `0x0c500000`, mask `0x09`, `200 mA` max); built and flashed to active slot `boot_b` (`v5.4`) | **Verified** |
| **UniXNU** (Leo Zhang / Xiaomi Pad 8 Pro) | Pioneering SM8750 native macOS driver origin & historical Stage 0 selector lineage | Inherited via OnePlus / Y700 / zhiyu | Upstream Origin |
| **Third-Party Open-Source Tools** | `TrebleDroid Android 16 GSI` (DSU root), `BlackHole 2ch v0.7.1` (audio routing), `Deskflow v1.27.0` (cross-screen input), `OrbStack` (ARM64 build VM) | Used as runtime/build dependencies | Tooling |

---

## Changelog

> **Format Standard**: Every update explicitly documents its **origin tag** (TB378FC-exclusive vs. upstream source), **Problem**, **Solution**, and **Verification Status**.

### 2027-01-01 (Release **`v1.2.3`**: Pure-Mac Zero-x86 Upgrade to **`macOS 27.3.1 / 26C91`** + Control Center UI + Centered-Box Dual-Boot Menu)

1. **[Pure Apple Silicon Mac Upgrader]** [`source/foxshuoInstaller/`](./source/foxshuoInstaller/): Builds the 128 GiB `macOS 27.3.1 (26C91)` APFS system volume, all 18 TB378FC kexts, and the `96.00 MiB` AVB dual-boot image natively on Mac with zero x86 / KVM / Docker.
2. **[Control Center Bento UI]** [`source/foxshuoControl/`](./source/foxshuoControl/) (`v1.2.3`): Redesigned as a native SwiftUI `NSPopover` Control Center panel supporting `26C91` `ErhaiPower` charge limit/bypass, `26C91` lock-screen OSK protocol (`modeBits=7` / `modeFinger=3`), single-instance guard, launch-at-login, and GitHub auto-updates.
3. **[Centered Rounded-Box Stage 0 Menu]** [`source/stage0_boot/`](./source/stage0_boot/): Never performs a full-screen refresh (`7544 B`, zero relocations); draws a centered rounded menu box with instant partial left/right switching.
4. **[26C91 Core Patches & Full 24-Driver Bring-up]** [`source/patches/`](./source/patches/): Double-tap display wake (`DoubleTap.h`), adjustable power-key delayed `s2idle`, ESP-less `/opt/erhai/share/sm8750-sensors.pack` auto-rotation & ALS, TB378FC rear torch (`200 mA`), `erhai-backlight=2`, `sm8750-usbhost=1 sm8750-usb-handoff=1 sm8750-usb-smmu=2` 4K60 external display & DP audio, plus native `VoidDel/083d8be` Pogo magnetic keyboard driver (`ZhiyuKeyboard`, merged and enabled by default with `s2idle` power-down/resume and `sm8750-sleep-wake=0x5`; not yet field-tested due to lack of physical cover); paired with headless `Deskflow v1.27.0` (`languageSync=false`), `Mos 4.4.1`, and `$HOME`-aware `zhiyu-dsp v4.1`.

<details>
<summary><strong>Expand Legacy Changelog (macOS 27.3 / 26C62: v5.0 – v5.63, 2026-12-28 – 2027-01-01)</strong></summary>

### 2027-01-01 (`v5.61 – v5.62`: Double-Tap Display Wake + Adjustable Power-Key Delayed `s2idle` + `ZhiyuControl.app` 10 Quick Controls)

1. **[Backported from `chenyuhao0628/legion-y700-gen4-macos` PR #115] Pure-Kernel `NT36526E` Double-Tap Display Wake (`v5.61`)**
   - Ported `DoubleTap.h` into `ZhiyuTouch` (`Nt36536.cpp`, opt-in via `zhiyu-double-tap=1`). Keeps touch IRQ/SPI active only while the display is off and the system is awake; full `s2idle` deep sleep still powers touch completely off.
2. **[TB378FC-Exclusive] Adjustable Power-Key Display-Only Sleep Delay + `ZhiyuControl.app` (`v5.62`)**
   - Added live-adjustable `PowerKeySleepDelaySec` (default `180s` = 3 min, `0..3600s`) and `PowerKeyDisplaySleepHandler` / `PowerKeyDisplaySleepReq` handshake to `Sm8750Policy.cpp`. Short-pressing Power triggers instant display-off via `/usr/bin/pmset displaysleepnow` (macOS 27 ARM64 `_SLSDisplayManagerRequestDisplaysIdle`), allowing double-tap wake during the window and automatically entering true `s2idle` (`CPUs down to ss3` + `UFS Hibern8`) when the timer expires. Falls back to instant `s2idle` if `ZhiyuControl` is closed.
   - Updated [`ZhiyuControl.app`](./source/ZhiyuControl/) with a password-free live submenu (`Off / 30s / 1m / 3m / 5m / 10m`), lock-screen auto-popup protection for the virtual keyboard toggle, and LaunchAgent path auto-refresh.
   - **How to use**: Apply [`source/extra-files/third_party/sm8750/drivers/board/zhiyu/touch/DoubleTap.h`](./source/extra-files/third_party/sm8750/drivers/board/zhiyu/touch/DoubleTap.h) + [`source/patches/v562-dt2w-powerkey-delay.patch`](./source/patches/v562-dt2w-powerkey-delay.patch), add `zhiyu-double-tap=1` to `boot-args`, copy `ZhiyuControl.app` to `/Applications/`, and add it under **System Settings → General → Login Items & Extensions → Open at Login**.
   - **Daily companion apps (`Deskflow` + `Mos` + `ZhiyuControl`)**: See [`docs/日常软件搭配指南.md`](./docs/日常软件搭配指南.md) for setting up headless `deskflow-core client` (with `languageSync=false` for `#10471`) alongside `Mos` smooth scrolling / reverse wheel without double-inversion across Mac ↔ tablet.

### 2027-01-01 (`v5.51 – v5.60` / Release `v1.2.0`: Full TurnipMetal v1.2.0 Core, AWDL Fix, Lenovo HQ Battery Telemetry, Lean `boot-args`, Quiet Serial, `ZhiyuControl.app`)

1. **[Backported from `yzddmr6/TurnipMetal v1.2.0`: `a82d47b` + `3216cda` + `f4c0168` + `3776d42`] Complete 4-Part Performance Core (`v5.54 – v5.56`)**
   - **Problem**: Local 26C62 tree lacked `GpuSpace` chunked unlock and backend `Freed<T>` async reclamation from TurnipMetal v1.2.0.
   - **Solution**: Backported `f4c0168` (`GpuSpace.h/.cpp` 2 MiB chunked unlock) and `3776d42` (`backend/{adreno.h,device.h,jobs.cc,heap.cc,memory.cc}`), and rebuilt all 26 `driver/*.mm` files against the updated `adreno.h` (+8 B ABI fix), shipping `TurnipMetal_377_clean.bundle` (TrustCache `8 → 9`).
   - **Update**: Clean cold boot, zero `WindowServer` crashes, zero panics — **Verified**.

2. **[Backported from `yzddmr6/onepluspad-2pro-macos v1.2.0` `4f6968e`] AWDL Channel-Switch Link Rebuild (`v5.57`)**
   - **Problem**: AirDrop set to "Everyone" conflicted with active Wi-Fi connections.
   - **Solution**: Backported `4f6968e` into `Sm8750Wifi.cpp`, `WifiAssoc.h`, `WifiAwdlBridge.h`, and `WifiHw.h` while preserving Lenovo `V1A` `kWmiCfgFlags2` and `GpuAddon` firmware loading.
   - **Update**: AirDrop ("Everyone") and Wi-Fi coexist stably at **`~4 MB/s` (~32 Mbps)** — **Verified**.

3. **[Backported from `VoidDel/XiaoxinPad-Pro-GT13-macOS` `669f24b` + `8971751` + `fa92081`] Lenovo HQ Battery Telemetry (`v5.58`)**
   - **Problem**: Missing battery health (SOH), total input current, and PD PPS classification in `ZhiyuPower`.
   - **Solution**: Backported `PbmLayoutLenovo = 3` and `PBM_OP_HQ_GET = 0x60u` while keeping `ZhiyuChargeLimit` whitelist (`0x31 prop=10`) untouched.
   - **Update**: Live `ioreg -r -c ZhiyuPower -d 1` confirmed `"BatterySOHPercent" = 100` and `"IBUSTotalMA" = 1172` — **Verified**.

4. **[TB378FC-Exclusive] Lean `boot-args` + Full-Chain Serial Log Reduction (`v5.59 – v5.60`)**
   - **Problem**: `m3_kernel_args` + `--extra-cmdline` hit `1012` bytes (dangerously close to the `1024`-byte limit and truncated in `launchd` logs); `Sm8750Dwc3`, `Sm8750Wifi`, and `Sm8750Wifi80211` flooded serial logs (`489 KB` / `4,807` lines).
   - **Solution**: Moved `sm8750-wifi-{iova,native-boot,phy,country}` and `sm8750-gpu-boost` to driver defaults (still overridable via boot-arg), dropped redundant entries from `board.toml`, silenced per-EP DWC3 chatter, per-register Wi-Fi `write` logs, and per-call `selector` logs, and lowered `IOUC failure` / `SIOCGIFMEDIA` caps.
   - **Update**: Flashed to active slot **`boot_a`** (AVB `SHA256_RSA4096`, SHA-256 `be131f7612e8412caa6896db68a473494c92c7b2f3b9e414e20b80c69c8d4c5c`); `boot-args` reduced **`1012 → 872` B** (no truncation, `152` B headroom); cold-boot serial reduced **`489 KB / 4,807 lines → 262 KB / 2,694 lines`** (`Sm8750Dwc3` `526 → 108`, `Sm8750Wifi write` `95 → 0`, `Sm8750Wifi80211` `219 → 83`); `domain is CN`, `step 714: associated`, `the PHY HE`, `ZhiyuChargeLimit: enabled`, zero panics — **Verified**.

5. **[Userspace] `ZhiyuControl.app` Quick Toggles & Deskflow `#10471` Crash Workaround**
   - **Deskflow**: Diagnosed `deskflow/deskflow#10471` (`HIToolbox` main-thread assertion `SIGTRAP`); added `[client] languageSync=false` in `~/Library/Deskflow/Deskflow.conf`.
   - **`ZhiyuControl.app` (attached to Release `v1.2.0`)**: Added **Wi-Fi Low-Latency / Power-Save** (`machdep.sm8750_wifi_ps`) and **AirPlay Receiver** (`com.apple.controlcenter AirPlayRecieverEnabled`) toggles.

### 2026-12-30 Late – 2026-12-31 (`v5.3-pr26`, Red Smearing Solved, Stutter Pinpointed + `TurnipMetal#60`, `zhiyu-dsp v2.7`)

1. **[Touch SE-DMA concept from Y700 + TB378FC SMMU CB3 / Thermal `6b110080` from OnePlus / `PR #26` from TurnipMetal] `v5.3 → v5.3-pr26` Flashed (9.2× Faster Touch SPI + Fixed Display Timing + 15 s Memoryless Pool)**
   - **Problem (Symptom & Root Cause)**: Bit-bang SPI on `ZhiyuTouch` averaged `1376 us` (max `3452 us`), capping finger-scroll rates at `50.7–59.7 fps`; an erroneous VRR range patch triggered 144 Hz switch crashes; old `TurnipMetal` purged `memoryless` pools after `2 s`, causing post-pause rebuild spikes.
   - **Solution (Method)**: Ported QUP1 SE4 hardware GENI SE-DMA (9.6 MHz, isolated Stage-1 SMMU CB3 `smr=0x800000a3`, automatic bit-bang fallback) to `ZhiyuTouch`; restored fixed `ZhiyuDisplay` timing (`min = max = 0x2222222`); merged OnePlus `6b110080` (`Sm8750Thermal` `UTIL_EST`); built `TurnipMetal PR #26` (`2s → 15s` + memory-pressure drain) into the `Project` APFS volume and added its CDHash to `final.trustcache` (6 → 7 modules).
   - **Update (Result & Status)**: Flashed to `boot_b` (Liquid Glass AVB `SHA256_RSA4096`) and `boot_a` (pure macOS backup) with clean `17.1 s` cold-boot serial; touch SPI dropped **`1376 → 149 us`** (-89.2%, `0` failures), firmware load sped up 10.2×, window drag reached **`109.2–114.2 fps`** (96% full-rate), and 144 Hz switching via `ZhiyuRefresh` no longer crashes — **Pending Review (Tested)**.

2. **[TB378FC-Exclusive Full-Chain Audit | `PR #4` from `yzddmr6/TurnipMetal#4`] Red Smearing Solved + `3504×2190` Stutter Pinpointed & Reported Upstream**
   - **Problem (Symptom & Root Cause)**: Scrolling white-background black text showed red smearing and high-refresh stutter on macOS 27.3, unlike stock Android on the same tablet.
   - **Solution (Method)**: (1) Byte-compared stock `dtbo_b`, `msm_drm.ko` (8 `AW99706B` tables), and `qdcm` JSON, ruling out hidden Overdrive or backlight deltas; (2) Ruled out CPU clock lock, font smoothing, ICC profiles, Reduce Transparency, and cold panel re-init, proving **disabling both Night Shift and True Tone completely eliminates red smearing** (warm `DpuUcsc` matrix accentuates red on the KSF LCD); (3) 144 Hz `zhiyu_trace` confirmed `rAF = 143.4 Hz` and zero DPU drops (`404 → 404`), isolating drops to WindowServer `Sub` (`GpuFrame work_us p50 = 3225 us, max = 4074 us`); (4) Memory-only `TurnipMetal PR #4` testing lowered `p50` (`2632 → 1974 / 2419 us`) but **worsened `p95` from `4684 us` to `6703 us` (max `6796 us`; Round 2 `5667 / 5756 us`), capped GPU clocks at `734 MHz` (vs `160–1100 MHz`), and locked `Sub_iv p50` at `16.62 / 16.56 ms` (60 Hz vs `7.0 ms`)**.
   - **Update (Result & Status)**: Red smearing solved (keep Night Shift & True Tone off); `PR #4` withheld from flashed builds and full sanitized findings filed at **[`yzddmr6/TurnipMetal#60`](https://github.com/yzddmr6/TurnipMetal/issues/60)** asking about `PR #29 / #36` pairing and DCVS frequency floor — **Red Smearing Solved; Stutter Pinpointed & Tracking Upstream**.

3. **[TB378FC-Exclusive Original | Routed via `BlackHole 2ch`] `zhiyu-dsp v2.7` Two-Stage Idle Auto-Sleep & Standby Drain Fix**
   - **Problem (Symptom & Root Cause)**: Even with true `s2idle state=3` verified on GPU/UFS/DPU/Wi-Fi, lock-screen standby drain remained high because `zhiyu-dsp`'s persistent audio stream kept `coreaudiod` holding `PreventUserIdleSystemSleep`, alongside 147 RTC wakeups in 27 min from `powernap`/`tcpkeepalive`.
   - **Solution (Method)**: Upgraded `zhiyu-dsp` to `v2.7` (keeping all `v2.5.6` acoustic tuning): stops hardware amps after 1 s silence / 3 s idle, releases `BlackHole` at 4 s for 0% CPU sleep (clearing `coreaudiod`'s assertion) with millisecond wake on audio; ran `pmset -a powernap 0 tcpkeepalive 0 ttyskeepawake 0 proximitywake 0`.
   - **Update (Result & Status)**: Hot-deployed with instant playback wake verified; overnight drain audit pending — **Pending Review (Tested)**.

---

### 2026-12-30 (Liquid Glass Boot Menu, v5 → v5.2 Backports, `sysfix`, `zhiyu-dsp v2.5.6` & Status Correction)

1. **[TB378FC-Exclusive | Entry/SPMI concept from OnePlus `stage0.c`] Slot B Stage 0 "Liquid Glass" PC-Free Dual-Boot Menu (Blue/Amber Final + 6.87% Partial Refresh)**
   - **Problem (Symptom & Root Cause)**: (1) Baseline dual-boot switching required a PC running `fastboot set_active`. (2) Initial attempts to bundle a restored Slot A `.278` kernel with macOS hung on the boot logo when selecting Android — root cause: stock Android `userdata` is bound to Slot B `.169`, so the `.278` Slot A kernel cannot mount `.169` user data. (3) The initial Slot B menu caused visible full-screen redraw tearing on card switches and flicker on the countdown/progress bar.
   - **Solution (Method)**: Repackaged on **Slot B** with stock `.169` `boot_b` kernel + position-independent `stage0_bento_zhiyu` (`7704 B`, read-only SPMI v7 `PON` / `PM8550 GPIO6`, auto-Android on charge/recovery, 18 s watchdog) + CoreGraphics blue/amber translucent glass frames + 2 MiB-aligned macOS boot image, signed via `avbtool.py add_hash_footer` (`SHA256_RSA4096`). Removed the bottom progress bar in favor of single-pass `32×48` numeric digits blended with background pixels, and restricted card toggles to a dirty-rect partial blit (`blit_rgb565_2x_rect(536, 436, 1200, 692)`, covering only 6.87% of the screen).
   - **Update (Result & Status)**: Flashed to `boot_b` (active slot `b`; `boot_a` retains pure macOS boot, stock `boot_b` kept offline); cold-boot to macOS 27.3 (24.7 s serial) and switching to stock Android 16 tested without full-screen flicker — **Pending Review (Tested)**.

2. **[From OnePlus `v1.1.0` | Minor TB378FC tweaks] v5 — Unified Split Touch Keyboard (`ErhaiTouchKeyboard.app` + `erhai-osk`)**
   - **Problem (Symptom & Root Cause)**: Legacy `EldenKeyboard.app` only worked on the desktop and lacked lock-screen/login-window sharing and 13-inch landscape split typing; meanwhile macOS code-signing blocks new system-level keyboard daemons on the login screen unless listed in the kernel `TrustCache`.
   - **Solution (Method)**: Built TB378FC-adapted `erhai-osk` and `ErhaiTouchKeyboard.app` (`arm64e`, based on OnePlus `v1.1.0`, ignoring debug HID and ready without a pogo cover), expanded `final.trustcache` from 5 to 6 modules with its CDHash, and uninstalled legacy `EldenKeyboard.app`.
   - **Update (Result & Status)**: Flashed in v5–v5.2 (`boot_a`/`boot_b`); lock-screen, login-window, and desktop now share one native split-capable keyboard with clean dry-boot and cold-boot serial logs — **Pending Review (Tested)**.

3. **[From OnePlus `v1.0.0`–`v1.1.0` | Plus TB378FC `ps=0`] v5 + v5.1 — Wi-Fi Stability & Native AirDrop Fixes (BG Scan / AWDL Sync / `en0` Parent / `HiddenInterface` / RX Fixes)**
   - **Problem (Symptom & Root Cause)**: (1) Associated Wi-Fi froze for ~3 s every 120 s because a background timer scanned all channels off-channel. (2) With AirDrop open, 5 GHz Wi-Fi paused 105 ms out of every 205 ms because `awdl0` stayed fixed on 5 GHz, forcing radio time-division. (3) After `wifip2pd` restarted on demand, AirDrop failed and stalled `mDNSResponder` for 30 s because shadow interface `Sm8750AirLinkInfra` had no BSD interface and answered `getVIRTUAL_IF_PARENT` with an empty name instead of `en0`. (4) Local network discovery broke because `configd` treated `awdl0` as a second Wi-Fi service with DHCP/link-local addresses. (5) Dropped multi-buffer RX frames leaked trailing link-descriptor buffers, and 32-bit byte counters wrapped past 4 GiB causing false reset/zero-rate reports.
   - **Solution (Method)**: Kept `ps=0` anti-drop and compiled in OnePlus `d86c31cb` (no 120 s scan while associated), `6c62c82c` (AWDL follows system channel schedule off Wi-Fi's band at rest), `67acb65c` (lend `en0` `ifnet` during `awdl0` creation), `c2646ec6` (`HiddenInterface=true`), `25c95c6e`/`688ca69e`/`d9254280` (RX error-ring stop, full-chain buffer return, 64-bit byte stats), plus `PINPairingAirDrop=false` and `awdl0` enabled.
   - **Update (Result & Status)**: Flashed in v5.1/v5.2 (`boot_a`/`boot_b`); bidirectional AirDrop transfers work and non-AWDL Wi-Fi download reached 548 Mbps, though capture logs still show throughput swings during active AWDL — **Pending Review (Tested)**.

4. **[From OnePlus `v1.1.0`] v5 — Pointer Decoupling, Video Low-Freq GPU Governor & 607 MHz LPM Ceiling**
   - **Problem (Symptom & Root Cause)**: (1) Heavy GPU load caused pointer stutter (up to ~275 ms latency) because the copy thread waited unboundedly for desktop frame writes before showing cursor movement. (2) 60 fps video kept the GPU at ≥967 MHz because a single UI frame reset the 8-frame low-clock streak in `A830Governor`. (3) Low Power Mode dropped desktop frame rate to ~54 fps at 90 Hz because the legacy `342 MHz` ceiling needed 11.7 ms per desktop frame.
   - **Solution (Method)**: Merged OnePlus `d3420119` (end wait 1 ms before refresh and push cursor-only updates asynchronously), `3b47a26e`/`c457af4a` (separate CPU-waited work, video, and animations in `A830Governor`/`A830Dcvs`), and `67ddc545` (raise `Sm8750Policy` LPM GPU ceiling from `342 MHz` to `607 MHz`).
   - **Update (Result & Status)**: Flashed in v5/v5.2 (`boot_a`/`boot_b`); cold-boot serial confirms `hw-cursor=1` and `Power Saver GPU ceiling 607 MHz`; battery/power benchmarks pending — **Pending Review (Tested)**.

5. **[From OnePlus `v1.1.0` | Ported to `ZhiyuButtons`] v5.1 — Hardware Key Combo Screenshot & Rotation-Aware Volume Keys (`ZhiyuButtons`)**
   - **Problem (Symptom & Root Cause)**: Without a physical keyboard there was no hardware screenshot shortcut, and fixed volume-key HID reports inverted up/down orientation when the tablet rotated.
   - **Solution (Method)**: Merged OnePlus `eab7b85c`/`99331e48`/`99d2b9a1` (`KeyCombo.h`) into `ZhiyuButtons`: Power + Vol-Down pressed within 150 ms suppresses individual actions and triggers `Shift+Command+3` via `ErhaiTouchKeyboard`; fresh volume presses read the published touch rotation angle and latch mapping during overlapping holds.
   - **Update (Result & Status)**: Flashed in v5.1/v5.2 (`boot_a`/`boot_b`); screenshot reported working, standalone test log for rotation volume swap still needed — **Pending Review (Tested)**.

6. **[From OnePlus `v1.1.0`] v5.2 — Linear-Light True Tone / Night Shift (`DpuUcsc`) & USB-C Controller Recovery (`Dwc3Gadget`)**
   - **Problem (Symptom & Root Cause)**: (1) True Tone / Night Shift caused color cast on saturated colors, gradient banding, and hundreds of log lines over a 5 s fade — root cause: macOS sends a linear-light matrix, whereas the old driver applied it in gamma-encoded DPU PCC and logged every step. (2) USB-C device controller occasionally stayed wedged despite logging "tried again in 1 s" — root cause: failed `CMD_STARTTRANSFER` unconditionally ran stale `ENDTRANSFER` and cleared `ep.busy`, and recovery cleared the wedged flag before verifying restart succeeded.
   - **Solution (Method)**: Merged OnePlus `119e52ff`/`80c0c3d9`/`ab1b60ab` (run True Tone / Night Shift in per-pipe hardware UCSC with gamma 2.2 de-gamma/re-gamma and log on/off transitions only) and `e87f1387`/`7035e4c4` (skip `endXfer()` on failed `CMD_STARTTRANSFER`, retain `busy` on `CMDACT` timeout, and keep the wedged flag set if post-reset recovery fails).
   - **Update (Result & Status)**: Flashed in v5.2 (`boot_a`/`boot_b`); cold-boot serial confirms Night Shift routing and `Sm8750Dwc3: controller recovery`; visual accuracy and USB wedge edge cases pending — **Pending Review (Tested)**.

7. **[From OnePlus `v1.1.0`] System Preferences Fix Bundle (`sysfix`: AirPlay / Screen Sharing / BLE MTU / Apple Music)**
   - **Problem (Symptom & Root Cause)**: AirPlay extended display and macOS Screen Sharing showed black screens (Qualcomm lacks HEVC 4:4:4 and incompatible high-perf encoder paths), BLE peripherals risked truncated HID descriptors under small default GATT MTU, and Apple Music HLS streams failed to play properly.
   - **Solution (Method)**: Applied OnePlus `v1.1.0` preference fixes (`AVConferenceBasedScreenMirroring=0`, `senderSupports4k60444=0`, `avc1`, `preventHighPerformanceConnections=true`, `GATT/MTU=512`, `noHLS=true`, `PINPairingAirDrop=false`).
   - **Update (Result & Status)**: Preferences written to tablet; AirPlay 1080p was previously reported working, while Screen Sharing, Apple Music, and BLE MTU await dedicated hardware logs — **Pending Review (Configured)**.

8. **[TB378FC-Exclusive Original | Routed via `BlackHole 2ch`] Custom Real-Time Speaker DSP Engine Finalized (`zhiyu-dsp v2.5 → v2.5.6`)**
   - **Problem (Symptom & Root Cause)**: Real-world listening on v2.5 revealed two issues: volume changed too slowly in the lower 50% then jumped abruptly, and heavy bass tracks at 70%–100% volume still clipped/rattled the thin tablet diaphragms — root cause: fixed `+11.2 dB` bass boost and linear curve exceeded speaker excursion at high volume.
   - **Solution (Method)**: Iterated through `v2.7.1`/`v2.5.3`–`v2.5.5` to `v2.5.6`: raised protection HPF to `92 Hz`, added 50%–100% dynamic bass rollback (`+11.2 dB` → `+3.7 dB`), added 0%–75% gentle loudness lift (`+7.2 dB` peak at 25%, `0 dB` at 80%–100% with zero low-volume noise floor), and locked a `-3.2 dB` brickwall ceiling.
   - **Update (Result & Status)**: Passed 0%–100% mathematical simulation (3/3 PASS) and hot-deployed to tablet (switchable back to stock `Speaker`); lacks standalone objective audio test log — **Pending Review (Deployed / Simulated)**.

9. **[Field Audit] Dual-Camera Solidification Correction & Refresh-Rate Crash Pitfall**
   - **Problem (Symptom & Root Cause)**: Earlier docs falsely stated `boot_a` contained only the front camera (stale doc after 12-29 18:55 flash); also, manually switching refresh rate in System Settings triggered a display driver crash and reboot (root cause under investigation).
   - **Solution (Method)**: Audited serial logs to record accurate dual-camera solidification on `boot_a`/`boot_b` while keeping post-reboot desktop verification explicitly marked unverified; shelved `ZhiyuRefresh.app` and documented keeping default `120 Hz`.
   - **Update (Result & Status)**: Docs aligned with hardware state; post-reboot desktop dual-cam is **Pending Review (Unverified)** and manual refresh-rate switching is **Known Issue**.

---

### 2026-12-28 – 2026-12-29 (Baseline Flashing, Stage 3 Acceptance & Early Stage 4)

1. **[TB378FC Workflow | Uses open-source TrebleDroid GSI] Bootloader Unlock & Zero-Modification Stock Backup (DSU GSI Root)**
   - **Problem (Symptom & Root Cause)**: Wrong portal category failed unlock requests and email providers blocked binary unlock attachments; no public `TB378FC` 9008 Firehose exists, while stock `adb shell` lacked permission, both ABL `fastboot` and `fastbootd` refused `fetch`, and official OTA payloads were `BROTLI_BSDIFF` incremental patches.
   - **Solution (Method)**: Used the tablet category and official CDN direct link for unlock; booted a temporary TrebleDroid Android 16 GSI via DSU for temporary `adb root` to read-only back up 9 critical partitions and full LUN GPTs with dual-side SHA-256 verification, then exited cleanly via `gsi_tool disable`.
   - **Update (Result & Status)**: Offline stock partition backups (including `boot_b`) and full GPT backups archived — **Verified**.

2. **[TB378FC-Exclusive Firmware Adaptation] Stock `.169`/`.278` Firmware Hash Adaptation & Cross-Slot Signature Audit**
   - **Problem (Symptom & Root Cause)**: Stock `.169` firmware paired with upstream `.252` prebuilt kexts caused GPU/VPU load failures (`kIOReturnBadMedia` / `kErrFwPin`) because `gen80000_zap.mbn` and `vpu35_4v.mbn` differed in SHA-256 across 4 hardcoded checks; Slot A (`.278`) also required verification against empty partitions or TZ rejection.
   - **Solution (Method)**: Updated all hardcoded hashes to match local firmware and rebuilt `Sm8750Gpu`/`Sm8750Video`/`Sm8750VideoService.bundle`; verified all 36 A/B partition pairs in DSU GSI (0 empty partitions) and confirmed byte-identical `zap`/`vpu`/Wi-Fi firmware across `.278` and `.169`.
   - **Update (Result & Status)**: Adreno 830 GPU (`stage 15`, 1100 MHz) and VPU 3.5 (4K 10-bit HEVC) run with zero rejection across slots — **Verified**.

3. **[TB378FC-Exclusive Flashing Workflow] Plan B 128 GiB Partitioning & DSU Stream-Write (Bypassing Stock `fastbootd` Refusal)**
   - **Problem (Symptom & Root Cause)**: After creating custom `entry 19 macos` (`0x2079DFB000`), stock userland `fastbootd` refused flashing with `Could not open partition` because stock SELinux/`fstab` policies block custom partition names.
   - **Solution (Method)**: Preserved LUN 0 `entry 1..17` untouched, shrank `userdata` to 80 GiB, created `macos` (129.90 GiB, Apple APFS GUID), streamed 20.88 GiB of RAW sparse chunks in 21 SHA-256-verified batches via `dd` in DSU GSI root (skipping `DONT_CARE`), wrote the 4 KiB header, and passed 11-point readback verification; dry-booted via `fastboot boot` before flashing `boot_a` only and verifying A/B round-trip switching.
   - **Update (Result & Status)**: 128 GiB macOS 27.3 (`26C62`, reported as 136 GB) + 80 GiB stock ZUXOS dual-boot cold-boots in ~55 s with verified A/B switching — **Verified**.

4. **[Build Infra | `zhiyu-macos` `build-zhiyu.py` + `OrbStack`] Local 18-Second Self-Build Pipeline (OrbStack Ubuntu 24.04 ARM64)**
   - **Problem (Symptom & Root Cause)**: External cloud builds slowed Stage 4 driver debugging and iteration.
   - **Solution (Method)**: Set up OrbStack ARM64 VM on Mac reusing verified `combined-seed.img`, `final.trustcache`, `zhiyu.adt`, and `.169` hash patches with `build-zhiyu.py`.
   - **Update (Result & Status)**: Produces dry-boot `zhiyu-v2.img` and flashable `zhiyu-boot-v4.img` in ~18 s without touching the 128 GiB system volume — **Verified**.

5. **[From Y700 Gen 4 | Adapted to `3504×2190`] Liquid Glass Touch Lock Screen (`EldenUnlock`) + Zero-TCC Virtual Keyboard HID (`ZhiyuTouch`)**
   - **Problem (Symptom & Root Cause)**: Without a connected host PC, macOS lock screen blocked userland accessibility keyboards, preventing standalone password unlock.
   - **Solution (Method)**: Injected `EldenVirtualKbdHID (0x4b42)` + zero-TCC control endpoint (`0x4b43`) in `ZhiyuTouch` and ported `EldenUnlock` for the `3504×2190` panel (5 ASan+UBSan unit tests passed).
   - **Update (Result & Status)**: Flashed to `boot_a`; standalone PIN/gesture lock and unlock verified — **Verified**.

6. **[From OnePlus `3d363530`] SCM Anti-Hang Patch (`3d363530`)**
   - **Problem (Symptom & Root Cause)**: ~1 in 40 boots lost a CPU or hung on sleep because a CPU's first PSCI suspend overlapped a 2 ms secure-world call (such as DSP auth) and never woke.
   - **Solution (Method)**: Merged OnePlus `3d363530` into both `Sm8750ScmLock.h` copies to hold an exit-latency lock during secure calls and rebuilt GPU/Video/ADSP kexts.
   - **Update (Result & Status)**: Flashed to `boot_a`; baseline boot and sleep/wake stability confirmed — **Verified**.

7. **[Base from Y700 Gen 4 | BH201 `4 mA`/no-`CMD6`/`256 KiB` TB378FC-Exclusive] Built-in MicroSD / TF Slot (`EldenSdhc` for BayHub BH201)**
   - **Problem (Symptom & Root Cause)**: Initial port suffered cold-boot `step=read0` failures and 4-bit write `Data CRC Error (0x208000)` because TB378FC's BayHub BH201 fails 50 MHz `CMD6` without DLL tuning, 6/16 mA drive strength caused trace ringing, and `ldob8` powers the rear camera.
   - **Solution (Method)**: Controlled `ldob9` only (`ldob8` untouched), enabled `0x260` bit24 feedback clock, used `GPIO55` card detect, skipped `CMD6` / BH201 config commands, restored stock `4 mA` drive strength, and expanded transfers to `256 KiB` with unrolled 32-bit PIO.
   - **Update (Result & Status)**: Flashed to `boot_a`/`boot_b`; 0.1 s 4-bit 25 MHz init and ~10 MB/s APFS R/W with 0 I/O errors reported — **Pending Review (Tested)**.

8. **[Concept from Y700 Gen 4 | `9.4 A` & Trickle-Guard Fix TB378FC-Exclusive] 80% Charge Limit / 40–60% / Pure Bypass (`ZhiyuCharge`)**
   - **Problem (Symptom & Root Cause)**: Continuous plugged-in use stresses the battery, Y700's `13 A` limit does not match TB378FC, and full-charge 2 A trickle could overwrite the restore current limit.
   - **Solution (Method)**: Read stock `9.4 A` limit from `ioreg`, whitelisted Qualcomm `battmgr` `prop=10` only, fixed the trickle overwrite edge case, and added 10% low-battery / 45°C thermal / shutdown restore guards plus menu-bar UI.
   - **Update (Result & Status)**: Flashed to `boot_a`/`boot_b`; serial confirms menu-bar bypass activation (`val=0 result=0`); long-term cycling untested — **Pending Review (Tested)**.

9. **[Base from OnePlus/Y700 | 2-Arg RPMh ABI & `kConfig2Wide` TB378FC Adaptation] USB-C 10Gbps Host + 4K 60Hz DisplayPort + Dock Sleep Protection**
   - **Problem (Symptom & Root Cause)**: Initial port hit DP `PLL rail` errors (mismatch with zhiyu's 2-arg `sm8750_rpmh_proxy_arc` ABI), 4K 60Hz halved-rate black screen (missing widebus `kConfig2Wide`), and deep-sleep drops when docked.
   - **Solution (Method)**: Verified `i2c3@0x0e` + `GPIO 61` and idle `LM4/LM5` from stock `dtbo_b`, adapted 2-arg RPMh ABI, enabled `kConfig2Wide` widebus, and merged dock sleep hold (0 extra `boot-args`).
   - **Update (Result & Status)**: Flashed to `boot_a`/`boot_b`; lit KOIOS K2718UD `3840×2160 @ 60Hz` + 4K 10-bit HEVC with clean unplug `reclaim 1` (USB-C external drive verified 2026-12-31) — **Pending Review (Tested)**.

10. **[Base from OnePlus/Y700 | Default `ps=0` TB378FC Fix] Wi-Fi 7 Initial Anti-Drop & Throughput Tuning (`ps=0` + RX Error Ring + Single-Cluster Copy)**
    - **Problem (Symptom & Root Cause)**: Random disconnects (`in 0 kbit/s`), 53 ms cross-screen mouse jitter, and 0.6–4 Mbps on USTC speedtest — traced to WCN7860 firmware going deaf under `ps=1`, RX error-ring over-reading past empty slots, and ISP peering congestion to USTC (same-minute Mac & tablet both hit 65–67 Mbps on Cloudflare and 271 Mbps on LAN).
    - **Solution (Method)**: Defaulted `sm8750-wifi-ps=0`, kept `phy=3`/`rxba=3`, merged `25c95c6e` RX error-ring stop and Y700 single-cluster `mbuf` copy (followed by v5/v5.1 AWDL & BG-scan fixes on 12-30).
    - **Update (Result & Status)**: Flashed to `boot_a`; eliminated `ps=1` drops and 53 ms jitter (~2.5 ms gateway ping, 0% loss) — **Pending Review (Tested)**.

11. **[ISP/Ext Base from OnePlus/Y700 | `OV13B10`/`GC08A8` Pure-SPMI & Upright Fixes TB378FC-Exclusive] Dual Cameras (`GC08A8` Front + `OV13B10` Rear, 30 fps) & System Extension**
    - **Problem (Symptom & Root Cause)**: No camera driver existed; TB378FC's rear sensor and pure SPMI PMIC power differ from Y700 (`S5KJNS` + external `WL2868C`), early ISP inverted the front feed and lacked vignette null-checks, and unsigned extensions failed without `TrustCache`.
    - **Solution (Method)**: Verified `GC08A8` (`CSIPHY1`) and `OV13B10` (`CSIPHY5`) via stock DTBO + read-only I2C probe on stock SPMI PMIC (shared CSIPHY rails kept ON-only to avoid Wi-Fi interference), added `24 MiB` ping-pong buffers, fixed `rotate180=0` and null checks, and added `ErhaiCameraExtension` CDHash to `final.trustcache` (4 → 5 modules).
    - **Update (Result & Status)**: Both cameras previewed & switched at 30 fps in QuickTime during zero-flash testing (rear fixed focus); flashed to `boot_a` on 12-29 18:55 and kept in 12-30 `boot_a`/`boot_b` (serial confirms ready), **post-reboot desktop verification still pending** — **Pending Review (Desktop Unverified)**.

12. **[Rotate from OnePlus / `Deskflow` Headless Workaround / Custom `zhiyu-dsp`] Auto-Rotation (`sm8750-rotated`), Cross-Device Input (`Deskflow v1.27.0`) & Initial Speaker DSP (`zhiyu-dsp v2.5`)**
    - **Problem (Symptom & Root Cause)**: macOS lacks native gravity rotation; Apple Universal Control is blocked by hardware attestation (and Deskflow's Qt6 GUI exited silently on tablet / multi-NIC Mac caused drops); quad speakers sounded thin without Android's closed-source Dolby DSP while free `eqMac` clipped easily.
    - **Solution (Method)**: Built OnePlus `Sm8750Rotate` as an `arm64e` LaunchAgent; switched tablet Deskflow to headless `deskflow-core client` over fixed LAN IP; replaced `eqMac` with `BlackHole 2ch` + custom C++ `zhiyu-dsp v2.5` (superseded by `v2.5.6` on 12-30).
    - **2027-01-01 Update — `TurnipMetal v1.3.0` (`GpuAbiVersion = 3`) Flashed to `boot_a`**: Upgraded both userspace `TurnipMetal.bundle v1.3.0` (Apple 4–7, Metal 3, Mac Catalyst 1/2, MetalFX temporal upscaling, wide-color fast path, ~70% faster large `switch` shader compiles, variable blur fix `#89`, system `IOSurfaceSharedEvent`) and **14 matched `Sm8750Gpu` kernel objects** (`9× Gpu*.o` + `Adreno830Start.o` + `Sm8750GpuPublished.o` + `A830Dcvs.o` + `A830PowerState.o` + `A830Rings.o`) from `onepluspad-2pro-macos v1.3.0`, keeping TB378FC's `Sm8750Gpu.o` to avoid `AppleM2ScalerCSCDriver` collision. Repacked `Project` with `mkapfs -L Project -u 5E1D2B7C-93A4-4F06-8C2E-6B0F4D9A71C3` (`+16 KiB`, `2.03 MiB` headroom) and updated `ARM64_image_size` + Android `SHA-1`. Cold boot verified clean (`project image status 0`, `ceiling 1100 MHz`, `stage 15`, both `v1.3.0` CDHashes `status=0`, `WindowServer=1 loginwindow=1 Dock=1 Finder=1`, `ERHAI-STATE settled`).
    - **Update (Result & Status)**: All three deployed with auto-start and reported working, lacking standalone test logs — **Pending Review (No Standalone Log)**.

</details>

---

## Call for Help / Community Collaboration

The following 2 open items have clear boundaries and reproducible field data. Ideas, Issues, and PRs from other SM8750 / macOS porters are warmly welcome:

1. **[High] Chrome & System Settings Locked at 60 Hz on Fixed 120 Hz (Non-ProMotion) Panel**
   - **Verified 120 Hz benchmark (`v5.3-pr26 + sm8750-gpu-boost=1`, see [`TurnipMetal#60`](https://github.com/yzddmr6/TurnipMetal/issues/60#issuecomment-8242039317))**:
     - Safari scroll: `347 / 346` (**~116 fps**, `Sub_iv p50 = 8.34 ms / Shown_iv p95 = 8.47 ms`, `6.86 Mcycles @ 832–1100 MHz`)
     - Desktop window drag: `326 / 325` (**~109 fps**, `Sub_iv p50 = 8.33 ms / p95 = 8.36 ms`, `1.46 Mcycles`)
     - Chrome scroll: `202 / 203` (~67 fps, `Sub_iv p50 = 16.55 ms / p95 = 25.00 ms`, `1.08 Mcycles`)
     - System Settings scroll: `146 / 145` (~48 fps, `Sub_iv p50 = 16.57 ms / p95 = 41.79 ms`, `1.41 Mcycles @ 1100 MHz, 1.84 ms`)
   - **Key clue**: Both Chrome and System Settings stay locked at 60 Hz across touch, keyboard arrows/Space, and mouse wheel, ruling out `ZhiyuTouch` / `TouchNative.h` and GPU throughput.
   - **What would help**: Safe `NativeGopDisplay` / `ZhiyuDisplay` ProMotion/VRR reporting (e.g., valid `min=60, max=120` without triggering mode-switch crashes) or ways to unlock 120 Hz scrolling in AppKit / SwiftUI / Chromium on macOS 27.3.
2. **[Medium] Red Smearing Returns When True Tone / Night Shift Is Enabled**
   - Completely disappears when both are off. `DpuUcsc.h` enables hardcoded `gamma 2.2` and marks its FP16 coefficient layout as `inferred`.
   - **What would help**: Insight on whether this is a `UCSC v1.1` pipeline issue (testable by routing to `DSPP PCC`) or physical KSF red-phosphor lag on warm-white backgrounds.

---

## Credits & Upstream Projects

All core macOS-on-SM8750 drivers and frameworks belong to the upstream authors:

1. **[PickaxeHit/zhiyu-macos](https://github.com/PickaxeHit/zhiyu-macos)** (with [xnu-zhiyu](https://github.com/PickaxeHit/xnu-zhiyu) & [linux-zhiyu](https://github.com/PickaxeHit/linux-zhiyu), `v0.1.0`) — `TB378FC` base port, bare-metal `shim/`, board drivers, and device tree.
2. **[chenyuhao0628/legion-y700-gen4-macos](https://github.com/chenyuhao0628/legion-y700-gen4-macos)** (Y700 Gen 4, latest `v1.0.2-elden`) — Companion SM8750P tablet port supplying `EldenSdhc`, `EldenUnlock`, charge-limit/bypass, dock sleep protection, Wi-Fi copy optimization, and camera porting references.
3. **[yzddmr6/onepluspad-2pro-macos](https://github.com/yzddmr6/onepluspad-2pro-macos)** (OnePlus Pad 2 Pro, upgraded to **`v1.3.0`** kernel objects) & **[yzddmr6/TurnipMetal](https://github.com/yzddmr6/TurnipMetal)** (standalone Metal driver, upgraded to **`v1.3.0`**, thanks to `@wuyi-levard`, `@cyq1017`, `@chentairan`, `@scmmm`, `@stmtc233`, `@ydog0654`, et al.) — Upstream SM8750 macOS foundation (Adreno 830 / TurnipMetal `v1.3.0` Apple 4–7 & Metal 3 & MetalFX & wide-color fast path & `IOSurfaceSharedEvent`, `PR #26`, VPU 3.5, DPU linear Night Shift, USB-C Host/DP/recovery, Wi-Fi/AirDrop/BT, `erhai-osk` split touch keyboard, auto-rotation, key combos, thermal & SCM fixes).
4. **[VoidDel/XiaoxinPad-Pro-GT13-macOS](https://github.com/VoidDel/XiaoxinPad-Pro-GT13-macOS)** (`v1.2.0` / `26C91`) — `TB378FC` `26C91` adaptation base, stock `ZhiyuKeyboard` magnetic keyboard, `Sm8750Torch`, `OutputVolume` / `SpeakerRoute`, and Lenovo HQ battery telemetry.
5. Special respect to **UniXNU (Leo Zhang / Xiaomi Pad 8 Pro)** as the pioneering origin of native macOS on SM8750.
