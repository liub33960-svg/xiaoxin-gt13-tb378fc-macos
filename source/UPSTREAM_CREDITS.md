# 上游来源与归属清单

> **原则**：逐模块标清哪些是 **TB378FC 本地整合/原创改动**，哪些 **借自上游开源仓库**，方便社区审阅与追溯。

| 目录 / 文件 | 归属类型 | 来源与说明 |
| :--- | :--- | :--- |
| `scripts/build-zhiyu.py` | 改编自上游 | 基座来自 `PickaxeHit/zhiyu-macos`；本地增加 `ZhiyuPower` 白名单、`Sm8750Wifi` 联想 `V1A` 适配、`Sm8750Torch` 与 `v5.x` 构建流程 |
| `scripts/kext_builder.py` | 改编自上游 | 基座来自 `PickaxeHit/zhiyu-macos`；适配 Mac Xcode `arm64e ptrauth` kext 编译 |
| `boards/zhiyu/board.toml` | 改编自上游 | 基座来自 `PickaxeHit/zhiyu-macos`；本地精简 `m3_kernel_args` 至 `872` B |
| `patches/zhiyu-macos-local.patch` | 混合（逐项见下） | 基于 `PickaxeHit/zhiyu-macos` 的 72 个纯源码文件 diff |
| ├ `drivers-v016/soc/gpu/Sm8750Gpu/*` | 借自上游 + 本地适配 | 核心性能优化回迁自 `yzddmr6/TurnipMetal`（`a82d47b`、`3216cda`、`f4c0168`、`3776d42`、`PR #26`）；本地默认开启 `sm8750-gpu-boost=1` |
| ├ `drivers-v016/soc/wifi/Sm8750Wifi/*` | 借自上游 + 本地适配 | AWDL 换信道修复回迁自 `yzddmr6/onepluspad-2pro-macos`（`4f6968e`）；本地保留联想 `V1A` `kWmiCfgFlags2`、收进 `iova/native-boot/phy/country` 默认值，并静音逐条 `write` 与逐次 `selector` 刷屏 |
| ├ `drivers-v016/soc/usb/Sm8750Dwc3/Dwc3Gadget.h` | 本地优化 | 将 `kSetupNotes` 从 `48` 降至 `8`，屏蔽 per-EP `xfer-complete` / `not-ready` 刷屏 |
| ├ `drivers/soc/power/*` | 借自上游 + 本地保留 | 联想 HQ 电池遥测（`669f24b`、`8971751`、`fa92081`）回迁自 `VoidDel/XiaoxinPad-Pro-GT13-macOS`；保留本地 `ZhiyuChargeLimit` 白名单控制 |
| ├ `drivers/board/zhiyu/touch/*` | 借自上游 + 本地适配 | GENI SE-DMA 思路来自 `chenyuhao0628/legion-y700-gen4-macos`，本地完成 `TB378FC` SMMU CB3 适配 |
| ├ `drivers/soc/audio/*` | 改编自上游 + 本地调音 | 基座来自 `PickaxeHit/zhiyu-macos`，本地补入音量曲线与扬声器路由 |
| ├ `drivers-v016/soc/display/*` | 改编自上游 + 本地适配 | 基座来自 `PickaxeHit/zhiyu-macos`，本地恢复固定时序契约修复 144 Hz 切换崩溃 |
| `sdhc_202mhz/EldenSdhc.h` | 借自上游 + 本地适配 | 移植参考 `chenyuhao0628/legion-y700-gen4-macos`（`EldenSdhc`）与 `VoidDel/XiaoxinPad-Pro-GT13-macOS`；本地适配 `TB378FC` BayHub BH201 `202.0 MHz SDR104 + 64 位 ADMA2` + `CMD19` 调谐 |
| `audio_dsp/zhiyu_dsp.cpp` + `v4.1_elastic_bass.conf` | 本地原创（音频路由借用开源 `BlackHole 2ch`） | `zhiyu-dsp v4.1` LR4 零相位双频段 MBDRC 弹性低音引擎与两级静音自动休眠（已适配 `$HOME` 通用路径） |
| `foxshuoControl/*`（原 `ZhiyuControl/*`） | 本地原创（调用上游驱动接口） | 原生 SwiftUI + AppKit 控制中心 Bento UI（调用 `ErhaiPower`/`ZhiyuPower`、`Sm8750Torch`、`Sm8750Policy`、`EldenSdhcDisk`、`sm8750-rotated`、`ErhaiTouchKeyboard` `ERHAI_OSK_MODE` 协议，上述驱动/协议归属各自上游作者） |
| `foxshuoCamera/*` | 本地原创（调用上游驱动接口） | 原生横屏双摄拍照/录像 App，通过标准 `AVFoundation` 与 `Sm8750Torch` IOKit 属性联动 |
| `stage0_boot/*` | 本地原创（底层思路参考上游） | 居中圆角方框双系统开机选单（`stage0_bento_zhiyu.c` + `render_glass_menu.swift`）；无 UEFI 裸机内核入口与 SPMI v7 按键寄存器思路参考 `PickaxeHit/zhiyu-macos` 与高通 Linux `spmi-pmic-arb` |
| `foxshuoInstaller/apfs_mac.py` | 本地原创（对接上游镜像格式） | 纯 Apple Silicon Mac 原生 APFS 卷构建引擎，用于替换 `VoidDel/XiaoxinPad-Pro-GT13-macOS`（源自 `yzddmr6/onepluspad-2pro-macos`）的 Linux/KVM `apfs_vm.py` 流程 |
| `foxshuoInstaller/build_26c91_*.py`、`build_foxshuo_project_26c91.py` | 改编自上游 + 本地整合 | 编排与打包逻辑改编自 `VoidDel/XiaoxinPad-Pro-GT13-macOS`（`v1.2.0` / `083d8be`）、`PickaxeHit/zhiyu-macos`（`pack-boot.py` / `kext_builder.py`）与 `yzddmr6/onepluspad-2pro-macos`；本地新增纯 Mac 零 x86 构建流、`FOXSHUO_SLIM` 96 MiB 瘦身打包与 AVB 双系统封装 |
| `foxshuoInstaller/write_macos_store_via_gsi.py`、`switch_os.py` | 本地原创 | DSU GSI `adb root` 分批流式写入 `macos` 分区 + 11 段 SHA-256 读回校验脚本、USB 串口快速切 `fastboot` 脚本 |
| `patches/26c91_mac_apfs_and_slim_desktop.patch` | 基于上游适配 | 基于 `VoidDel/XiaoxinPad-Pro-GT13-macOS` / `yzddmr6/onepluspad-2pro-macos`，使 `build_volumes.py` / `system_disk.py` / `apfs-add-volumes.py` / `desktop.py` 支持在 macOS 原生跳过 Linux `unshare -r` 并支持 `FOXSHUO_SLIM=1` 精简打包 |
| `patches/zhiyu-touch-geni-sedma.patch` + `touch_sedma/` + `extra-files/.../touch/{GeniSpi.h,TouchDmaSmmu.h,TouchSpiTiming.h}` | 借自上游 + 本地适配 | `NT36526E` 触控 QUPv3_1 GENI SE4 SPI4（9.6 MHz）SE-DMA + SMMU Stage-1 独立域隔离优化；思路与参考实现源自 `chenyuhao0628/legion-y700-gen4-macos` 与 `UniXNU/QcomGeniSpi`（`BSD-2-Clause-Patent`），本地完成 `TB378FC` 实机适配 |
| `patches/26c91_double_tap_nt36536.patch` | 移植自上游 | 核心双击算法 `DoubleTap.h` 完整移植自 `chenyuhao0628/legion-y700-gen4-macos` **PR #115**，适配接入 `VoidDel/XiaoxinPad-Pro-GT13-macOS` `26C91` `Nt36536.cpp`（原源头 `lenzhang/UniXNU-xiaomipad8pro`） |
| `patches/26c91_torch_tb378fc_fallback.patch` | 基于上游小改 | 基于 `VoidDel/XiaoxinPad-Pro-GT13-macOS`（原源头 `lenzhang/UniXNU-xiaomipad8pro`）`Sm8750Torch.cpp`，仅新增无 ADT `/chosen/erhai-torch` 节点时的 `TB378FC` PM8550 硬件默认参数回退 |
| `patches/26c91_sensors_vnode_pack.patch` | 基于上游小改 | 基于 `VoidDel/XiaoxinPad-Pro-GT13-macOS` / `yzddmr6/onepluspad-2pro-macos` `Sm8750Sensors.cpp`，新增无 `macos_esp` 分区时从 `/opt/erhai/share/sm8750-sensors.pack` 回退读取 |
| `patches/26c91_policy_powerkey_delay.patch` | 基于上游小改 | 基于 `VoidDel/XiaoxinPad-Pro-GT13-macOS` / `yzddmr6/onepluspad-2pro-macos` `Sm8750Policy.cpp`，新增短按电源键可调熄屏延迟深睡（`PowerKeySleepDelaySec`） |
| `26C91` 内核原生包含的原厂磁吸键盘（`ZhiyuKeyboard`） | 完全来自上游 | 直接采用 `VoidDel/XiaoxinPad-Pro-GT13-macOS` commit `083d8be`（作者 `xiafeng`），本仓库零改动 |
| `patches/upstream-audit/op_4f6968e_awdl.patch` | 上游参考 | `yzddmr6/onepluspad-2pro-macos` commit `4f6968e` |
| `patches/upstream-audit/vd_c0d286e_camera.patch` | 上游参考 | `VoidDel/XiaoxinPad-Pro-GT13-macOS` commit `c0d286e` |
