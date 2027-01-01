# 联想小新 Pad Pro GT 13（TB378FC）构建源码开放版

> **版本线**：`1.3.0`（`1.3.0-macos-27.3.1`，`macOS 27.3.1 (26C91)` + **`TurnipMetal v1.3.0` (`GpuAbiVersion = 3`)**，含一键可复现升级脚本 [`turnip130_upgrade/`](./turnip130_upgrade/)）  
> **状态**：**正式开放版（已通过红线审查，仅含纯源码与说明文档）**  
> **适用设备**：联想小新 Pad Pro GT 13（`TB378FC` / `zhiyu`，12+256，SM8750P）  
> **最新系统基线**：**macOS 27.3.1（`26C91`）** + ZUXOS `2.0.10.278` 极简蓝黄液态玻璃双系统（向下兼容 `27.3 (26C62)`）  

> [!CAUTION]
> **免责声明与安全红线（必读）**
> 1. **零闭源分发**：本仓库**仅包含构建源码、纯源码补丁、板级配置、菜单栏工具源码与说明文档**，**绝不包含、不分发**任何 Apple 闭源系统文件、SDK、KDK、系统镜像、联想厂商专有固件、校准分区、私钥或序列号。
> 2. **刷机风险自担**：解锁 Bootloader、修改 GPT 或刷写启动分区均可能导致数据丢失或设备无法开机，请务必先完整离线备份原厂分区并始终保留另一槽兜底。
> 3. **9008（EDL）更正说明**：此前文档曾误写「无公开免授权 Firehose」；经 **PickaxeHit** 提醒更正：**Firehose 位于官方线刷包内且免授权**（但**本地尚未实测** 9008 救砖流程，动手前仍请做好离线全盘备份）。详见 [docs/9008_NOTE.md](./docs/9008_NOTE.md)。

---

## 一、我们解决的核心问题与独特更新

| 模块 | 问题（现象与根因） | 解决方法 | 我们独特的结果 |
| :--- | :--- | :--- | :--- |
| **内置 TF 卡（`sdhc_202mhz/`）** | 原先 TF 卡运行速度远低于原厂上限 | 移植/适配 `202.0 MHz SDR104 + 64 位 ADMA2` + `CMD19` 调谐（见 [sdhc_202mhz/README.md](./sdhc_202mhz/README.md)） | 裸读 `61.3 MB/s` / 持续写入 `42.7 MB/s`、`CMD19` 15/16 相位全过 |
| **外放音效（`audio_dsp/`）** | 扬声器低频单薄、大音量易破音 | 用户态 `zhiyu-dsp v4.1` 弹性低音曲线与两级静音自动休眠（见 [audio_dsp/README.md](./audio_dsp/README.md)） | 兼顾音质与待机功耗，整夜待机约掉电 `2%` |
| **菜单栏控制中心（`ZhiyuControl/`）** | 缺少集中切换刷新率、限充、手电筒、双击亮屏待机时长与无线的入口 | 纯用户态 Swift 原生菜单栏工具 | 支持刷新率、旋屏锁定、虚拟键盘（含锁屏保护）、**双击亮屏待机时长（`关闭/30秒/1/3/5/10分钟`）**、手电筒、充电限制/旁路、**Wi-Fi 低延迟/省电**、**AirPlay 扩展屏** |
| **双击亮屏与电源键延迟深睡（`patches/v562-dt2w-powerkey-delay.patch` + `DoubleTap.h`）** | 熄屏后无法双击亮屏；短按电源键立刻深睡导致无法双击 | 移植 Y700 PR #115 + `Sm8750Policy` 可调延迟深睡 | `zhiyu-double-tap=1` 启用；短按电源键立刻黑屏，设定时间内双击秒亮屏，超时自动进真 `s2idle` 深睡 |
| **`boot-args` 精简** | `m3_kernel_args` 加 `--extra-cmdline` 达到 `1012` B，逼近 `1024` B 上限且 `launchd` 日志尾部截断 | 将已定型参数收进驱动默认值（仍支持 boot-arg 覆盖） | 从 **`1012 → 872` B**（腾出 `152` B 安全余量，`launchd` 不再截断） |
| **串口全链路降噪** | `Sm8750Dwc3`、`Sm8750Wifi`、`Sm8750Wifi80211` 开机高频流水账堆至 `489 KB / 4,807 行` | 静音无害 per-EP 事件、逐条寄存器 `write`、逐次 `selector` 打印并收紧提示上限 | 降至 **`262 KB / 2,694 行`**（`Dwc3` `526→108`、`Wifi write` `95→0`、`Wifi80211` `219→83`） |

---

## 二、上游来源与致谢（完整明细见 [UPSTREAM_CREDITS.md](./UPSTREAM_CREDITS.md)）

本项目站在社区开源先驱的肩膀上完成 `TB378FC` 整合与实机适配，**绝不将借自上游的代码宣称为原创**：

- **[PickaxeHit/zhiyu-macos](https://github.com/PickaxeHit/zhiyu-macos)**（`v0.1.0`）：`TB378FC` 底层驱动基座与构建工具链
- **[VoidDel/XiaoxinPad-Pro-GT13-macOS](https://github.com/VoidDel/XiaoxinPad-Pro-GT13-macOS)**：联想 HQ 电池遥测（`669f24b` `IBUSTotalMA`、`8971751` `BatterySOHPercent`、`fa92081` PD PPS）、相机高光防偏紫与 `DW9807` 参考补丁
- **[yzddmr6/onepluspad-2pro-macos](https://github.com/yzddmr6/onepluspad-2pro-macos)**：AWDL 换信道重建链路修复（`4f6968e`）、热调度参考（`6b110080`）
- **[yzddmr6/TurnipMetal](https://github.com/yzddmr6/TurnipMetal)**：`v1.2.0` 性能核心（`a82d47b`、`3216cda`、`f4c0168`、`3776d42`）与 `PR #26`
- **[chenyuhao0628/legion-y700-gen4-macos](https://github.com/chenyuhao0628/legion-y700-gen4-macos)**：触控 GENI SE-DMA 思路与 `Sm8750Torch` 等板级经验
- **[lenzhang/UniXNU-xiaomipad8pro](https://github.com/lenzhang/UniXNU-xiaomipad8pro)**（原 `mccding/UniXNU-xiaomipad8pro`）：参考架构与 PM8550 闪光灯等实现

---

## 三、目录结构

- `stage0_boot/`：**极简蓝黄液态玻璃免电脑双系统开机选单源码**（`stage0_bento_zhiyu.c` 零重定位裸机引导核 + `render_glass_menu.swift` 视网膜级 UI 渲染器）
- `foxshuoInstaller/`：**纯 Mac 原生 `macOS 27.3.1 (26C91)` 零 x86 升级构建工具链**（`apfs_mac.py`、`build_26c91_zhiyu_kexts.py`、`build_26c91_system_mac.py`、`build_foxshuo_project_26c91.py`）
- `foxshuoControl/`：**macOS 控制中心 Bento UI 风格** 菜单栏控制中心源码与编译脚本（`v1.2.3`，支持 `26C91` `ErhaiPower` / 锁屏软键盘 / 双击亮屏待机 / 手电筒 / 旋屏锁定 / 刷新率 / AirPlay / 自动更新）
- `foxshuoCamera/`：原生横屏相机源码与编译脚本（支持前后双摄 + `DW9807` 自动对焦 + 直控 `Sm8750Torch` 闪光灯）
- `patches/`：`26C91` 核心补丁（`26c91_double_tap_nt36536.patch`、`26c91_sensors_vnode_pack.patch`、`26c91_torch_tb378fc_fallback.patch`、`26c91_policy_powerkey_delay.patch`）、**触控 GENI SE-DMA 优化补丁（`zhiyu-touch-geni-sedma.patch`）** 及历史 `26C62` 补丁
- `touch_sedma/`：触控硬件 **GENI SE-DMA（9.6 MHz，SMMU CB3 隔离）** 优化说明与实测指标
- `extra-files/`：本地新增（untracked）纯源码头文件与测试（含 **`GeniSpi.h`**、**`TouchDmaSmmu.h`**、**`TouchSpiTiming.h`**、**`ZhiyuChargeLimit.h`**、`KeyCombo.h`、`VirtualKbdHid.h`、`SpeakerRoute.h`、`EldenSdhc.h`、`DpuUcsc.h`、`Sm8750TimedI2c.h`、`Sm8750TlmmIrq.h`、`Sm8750TlmmPins.h`、`UsbssSwitch.h` 等，按原相对路径摆放）
- `scripts/build-zhiyu.py`、`scripts/kext_builder.py`：构建编排与 `arm64e` `ptrauth` kext 编译脚本
- `boards/zhiyu/board.toml`：`TB378FC` 板级配置
- `audio_dsp/`：`zhiyu-dsp v4.1` 外放音效与自动休眠源码（已支持 `$HOME` 通用路径）
- `sdhc_202mhz/`：`202.0 MHz SDR104 + 64 位 ADMA2` TF 卡驱动源码
- `docs/BUILD_GUIDE.md`：从源码复现构建的完整步骤
- `docs/9008_NOTE.md`：9008（EDL）更正说明

---

## 四、快速构建方法

详见 [docs/BUILD_GUIDE.md](./docs/BUILD_GUIDE.md)（需要使用者自行准备合法的 macOS SDK/内核及从自己设备提取的厂商固件，本仓库不提供任何闭源二进制）。
