# 联想小新 Pad Pro GT 13（TB378FC）刷原生 macOS 27.3.1 实测记录与整合指南

![Release](https://img.shields.io/badge/release-v1.3.0-blue) ![macOS](https://img.shields.io/badge/macOS-27.3.1%20(26C91)-black) ![TurnipMetal](https://img.shields.io/badge/TurnipMetal-v1.3.0%20(ABI%203)-green)

> [English README](./README.en.md) | [刷机流程与踩坑记录](./docs/流程记录.md) | [详细状态与路线图](./docs/状态与路线图.md) | [**日常软件搭配指南（foxshuoControl / Deskflow / Mos）**](./docs/日常软件搭配指南.md)

> [!CAUTION]
> **免责声明与高风险警示（动手前必读）**
> 1. **解锁失保与风险自担**：解锁 Bootloader 会清空设备数据并可能导致官方保修失效；修改 GPT 分区表、刷写启动或系统分区存在变砖风险，**请自行评估并承担全部后果**。
> 2. **9008（EDL）救砖**：经上游作者 PickaxeHit 提醒更正——`TB378FC` 的 Firehose 引导文件就在官方线刷包里，免授权；本地尚未实测 9008 救砖。动手前必须完整离线备份原厂分区与全盘 GPT，严守「不动 LUN 0 前 17 个保护分区、先免刷验证再刷写、始终留存可无损还原的原厂 `boot_b` 备份」底线。
> 3. **合规与零分发声明**：本仓库仅分享技术文档、适配踩坑经验与真机验证记录，**绝不提供、不分发**任何 Apple 闭源系统文件、设备厂商专有固件、原厂校准分区或可引导系统镜像。

> 解锁提醒：申请解锁 Bootloader 时，机型类别必须选「拯救者 Y700 第五代 & Y900 11&13 / 小新平板 Pro GT」，选错会浪费解锁名额。申请地址：https://www.zui.com/iunlock

在 **联想小新 Pad Pro GT 13（TB378FC / 骁龙 8 至尊版 SM8750P）** 上基于上游开源社区成果，完成 **128 GiB 原生 macOS 27.3.1（26C91）+ 80 GiB 原厂 ZUXOS 安卓双系统共存** 的纯 Apple Silicon Mac 零 x86 实机整合、板级适配与真机验证记录。

> **开源致谢声明**：本项目**不是**从零原创的 macOS 驱动项目，而是站在 [VoidDel/XiaoxinPad-Pro-GT13-macOS](https://github.com/VoidDel/XiaoxinPad-Pro-GT13-macOS)（`v1.2.0` / `26C91`）、[PickaxeHit/zhiyu-macos](https://github.com/PickaxeHit/zhiyu-macos)（`TB378FC` 底子）、[yzddmr6/TurnipMetal](https://github.com/yzddmr6/TurnipMetal)（`v1.3.0` 图形驱动）、[yzddmr6/onepluspad-2pro-macos](https://github.com/yzddmr6/onepluspad-2pro-macos)（一加 Pad 2 Pro `v1.3.0`）与 [chenyuhao0628/legion-y700-gen4-macos](https://github.com/chenyuhao0628/legion-y700-gen4-macos)（Y700 四代）等上游先驱肩膀上完成的整合、板级适配与实测文档。

---

## 设备与系统版本

| 项目 | 实测配置 |
| :--- | :--- |
| **设备型号** | 联想小新 Pad Pro GT 13（`TB378FC`，12 GB + 256 GB） |
| **SoC 平台** | 高通骁龙 8 至尊版（`SM8750P`） |
| **macOS 版本** | **macOS 27.3.1（`26C91`）**，128 GiB APFS 逻辑盘（**纯 Apple Silicon Mac 零 x86 原生构建升级**，见 [`source/foxshuoInstaller/`](./source/foxshuoInstaller/)；向下兼容 `27.3 (26C62)`） |
| **原厂安卓系统** | ZUXOS `2.0.10.278`（80 GiB `userdata` 完整保留；现役活动槽 `boot_a` 固化 **`v1.3.0`** 居中圆角方框双系统选单〔全程零全屏刷新，源码见 [`source/stage0_boot/`](./source/stage0_boot/)〕，`boot_b` 与离线原厂备份保留随时无损还原） |
| **底层上游基线** | `VoidDel/XiaoxinPad-Pro-GT13-macOS`（`v1.2.0` / `26C91`）+ `PickaxeHit/zhiyu-macos`（`TB378FC` 基座）+ **`TurnipMetal v1.3.0`（`GpuAbiVersion = 3`）** + Y700 四代 PR #115 双击亮屏 + 一加 Pad 2 Pro `v1.3.0`（`Sm8750Gpu` 14 个匹配对象）；[`source/`](./source/) 已开放 **`v1.3.0`** 全套纯源码（含 [`turnip130_upgrade`](./source/turnip130_upgrade/)、控制中心 UI [`foxshuoControl`](./source/foxshuoControl/)、[`foxshuoCamera`](./source/foxshuoCamera/)、[`foxshuoInstaller`](./source/foxshuoInstaller/)、[`stage0_boot`](./source/stage0_boot/)） |

---

## 当前功能状态

> **验证口径铁律**：严格区分 **已验证可用**、**已实测 / 已配置（待独立复核）**、**不能用 / 已知问题** 与 **未验证** 四类。凡 2026-12-29 / 12-30 阶段四新增项中未经独立复核、或缺乏桌面完整复测日志的项目，一律降格归入「待复核」栏；未经真机实测的项目一律标为「未验证」，绝不夸大。

### 1. 已验证可用

| 类别 | 功能项 | 验证状态 | 实测结论 |
| :--- | :--- | :---: | :--- |
| **系统与启动** | 原生 **macOS 27.3.1（`26C91`）** 独立冷启 + 128 GiB APFS | **已验证** | 纯 Apple Silicon Mac 零 x86 构建升级并固化至 `boot_a`（`v1.3.0`）；全部 24 个原生硬件驱动实机 `active` 在线（含 `erhai-backlight=2` 背光、`Sm8750UsbHost` + `Sm8750Dp` 外接 4K60 屏与 DP 音频、`Sm8750Sensors` 直读传感器包自动旋屏） |
| **双系统共存** | macOS 27.3.1 ↔ 原厂 ZUXOS 双系统互切 | **已验证** | `boot_a` 固化居中圆角方框 Stage 0 开机选单（全程绝不全屏刷新，`7544 B`，0 重定位），音量键局部瞬时切换，原厂安卓数据完好无损 |
| **显示与图形** | 3504×2190 内屏（默认 120 Hz，DFPS 支持 144 Hz）+ Adreno 830 GPU + VPU 3.5 硬解 | **已验证** | 双 AW99706 背光正常，GPU `stage 15 (running)`（1100 MHz DCVS/ACD），实测 4K 10-bit HEVC 硬解输出；白底黑字红拖影已破案（关夜览+原彩消失），高刷滑动卡顿已精确定位并向 `TurnipMetal#60` 反馈（详见「已知问题」栏） |
| **触控与锁屏** | 原生多点触控 + 液态玻璃触控锁屏（`EldenUnlock`）+ 免权限虚拟键盘 HID + **双击亮屏（`v5.62`）** | **已验证** | 内核 `ZhiyuTouch` 注入免权限虚拟键盘 HID（`EldenVirtualKbdHID`），支持脱离电脑独立 PIN / 手势锁屏解锁；`v5.62` 移植 Y700 PR #115 纯内核双击亮屏（`zhiyu-double-tap=1`）并联动 `Sm8750Policy` 可调短按电源键熄屏延迟深睡（默认 3 分钟），超时自动进真 `s2idle` 深睡 |
| **基础无线连接** | Wi-Fi 7（WCN7860）+ 蓝牙 5.4 基础连接 | **已验证** | 基线可正常连接 Wi-Fi 与蓝牙（阶段四 v5/v5.1 Wi-Fi 稳态与 AirDrop 改进见下表「待复核」栏） |
| **基础电源与休眠** | 基础充电、休眠唤醒与防睡死补丁（`3d363530`） | **已验证** | 基线充电、休眠与唤醒正常，已合入 SCM 防睡死补丁（80% 限充 / 纯旁路供电与低电量 607 MHz 见下表「待复核」栏） |
| **音频播放与手电筒** | 内置四扬声器外放（`v5.60` 含音量曲线与四向声道）+ 后置闪光灯 / 手电筒（`Sm8750Torch`） | **已验证** | 核实 4 颗 `AW88480` 功放 106 寄存器仅 `0x07`（TDM slot）不同且横屏实测 L/R 映射正确（`slot 0/2` 左、`slot 1/3` 右）；合入 `OutputVolume.h`、`SpeakerRoute.h` 与 `Sm8750Torch`（借自 [`VoidDel`](https://github.com/VoidDel/XiaoxinPad-Pro-GT13-macOS) / [`UniXNU`](https://github.com/lenzhang/UniXNU-xiaomipad8pro)，PM8550 通道 `<1 4>` 掩码 `0x09`，上限 `200 mA`），实机 `zhiyu-torch on 100 3` 亮灯与自动熄灭通过 |

### 2. 已实测 / 已配置（待独立复核）

> 以下阶段四新增与 2026-12-30 v5 / v5.1 / v5.2 升级项已有阶段实测、打包或串口证据，但**尚未完成独立全流程复核（部分缺少桌面专项测试日志）**，统一降格列于本栏。每项更新的「问题 / 解决 / 更新结果」详见下方 [完整更新日志](#更新日志) 与 [docs/状态与路线图.md](./docs/状态与路线图.md)。

| 类别 | 功能项 | 复核状态 | 实测证据与当前状态说明 |
| :--- | :--- | :---: | :--- |
| **免电脑双系统选单** | B 槽 Stage 0「极简液态玻璃」开机图形选单（已同步 `v5.3-pr26`） | **待复核（已实测）** | 零重定位引导核（`7704 B`）+ CoreGraphics 渲染蓝黄透明玻璃双卡片 + 6.87% 局部刷新 + 5 秒无闪烁纯数字倒计时 + `SHA256_RSA4096` AVB 封装，已刷入 `boot_b`（`boot_a` 同步保留纯 macOS 引导，原厂 `boot_b` 离线备份可还原）；`v5.3-pr26` 独立冷启串口全绿（17.1s），切入原厂 Android 16 通过，待独立复核 |
| **触控 SE-DMA + 显示时序 + GPU 显存池（`v5.3-pr26`）** | `ZhiyuTouch` GENI SE-DMA + `ZhiyuDisplay` 固定时序 + `Sm8750Thermal 6b110080` + `TurnipMetal PR #26` | **待复核（已实测）** | `ZhiyuTouch` 升级 QUP1 SE4 硬件 GENI SE-DMA（9.6 MHz，SMMU CB3 `smr=0x800000a3`），SPI 读取 **`1376 us → 149 us`**（-89.2%，`0` 失败），开机固件加载快 10.2×；`ZhiyuDisplay` 移除误报 VRR 补丁恢复固定时序契约（经 `ZhiyuRefresh` 切真 144 Hz 不崩溃）；合入一加 `6b110080` 与 `TurnipMetal PR #26`（memoryless 池 `2s → 15s` + 压力回收，TrustCache 6→7）；已固化 `boot_a`/`boot_b`，待长期复核 |
| **共用拆分触控软键盘** | `ErhaiTouchKeyboard.app` + `erhai-osk`（v5 合入一加 `v1.1.0`） | **待复核（已实测）** | TrustCache 扩容（5 → 6 模块），取代旧版 `EldenKeyboard.app`；实现锁屏/登录页与桌面共用同一原生触控键盘，支持横屏长按收起键拆分为左右两半；v5 免刷与冷启串口通过，长测兼容性待复核 |
| **双摄像头 + 自动对焦 + 独立相机** | 前置 `GC08A8`（8MP）+ 后置 `OV13B10`（13MP + **`DW9807` 自动对焦**）+ [`foxshuoCamera.app`](./source/foxshuoCamera/) | **已验证（`v5.63` 固化至 `boot_a`）** | 纯高通 SPMI PMIC 按需供电（后摄 VCM 为独立 `ldob16` 2.8V，不碰 TF 卡 `ldob9`）；`v5.63` 打通软 I2C 通道与 DW9807 独立双字节写入及 `0..400` 标定兼容，近/远景自动合焦已实机验证通过；配套原生独立相机 `foxshuoCamera.app`（闪光灯直控、前后切换、拍照/录像、变焦、九宫格、倒计时、镜像、缩略图全部可用；目前仅支持自动对焦，无法自由选择对焦点，待完善） |
| **Wi-Fi 7 与 AirDrop（v5 + v5.1）** | 禁 120s 后台全频扫频 + AWDL 信道调度 + `en0` 父接口 + `HiddenInterface` + RX 链修复 | **待复核（已实测）** | 维持 `ps=0` 防断网、合并 RX 错误环/多缓冲/64 位计数修复，合入一加 `d86c31cb`/`6c62c82c`/`67acb65c`/`c2646ec6` 并放行 `awdl0`；实测双向隔空投送可互传、无 AWDL 跳频时 Wi-Fi 下行最高达 548 Mbps；但抓包日志显示 AWDL 活跃期速率仍存在波动，需独立长测复核 |
| **指针解耦 / GPU 省电 / 低电量提频（v5）** | 鼠标指针解耦 + 视频低频省电 + 低电量 GPU 上限 607 MHz | **待复核（已实测）** | 合入一加 `d3420119`/`3b47a26e`/`c457af4a`/`67ddc545`；冷启串口实证 `hw-cursor=1` 与 `Power Saver GPU ceiling 607 MHz`，实际视频功耗与低电量续航对比待复核 |
| **物理按键增强（v5.1）** | 电源+音量减物理截屏 + 音量键随旋屏自动对调 | **待复核（已实测）** | 在 `ZhiyuButtons` 合入 `KeyCombo.h`；维护者实测物理截屏可用，但缺音量键旋屏对调与截屏独立实测日志，待复核 |
| **显示色彩与 USB-C 恢复（v5.2）** | 原彩/夜览线性光计算（`DpuUcsc`）+ USB-C 控制器恢复防卡死（`Dwc3Gadget`） | **待复核（已实测）** | 合入一加 `119e52ff`/`80c0c3d9`/`ab1b60ab` 与 `e87f1387`/`7035e4c4`；冷启串口实证 `night shift` 路由与 `Sm8750Dwc3: controller recovery` 就绪，原彩/夜览色准观感与 USB 异常恢复边界场景待专项复核 |
| **外置存储（TF 卡）** | 内置 TF 卡槽原厂满血高速读写（[`EldenSdhc` / `202.0 MHz SDR104 + ADMA2-64`](./sdhc_202mhz/)） | **已验证（`v5.5` / `v1.1.0`）** | 反编译原厂 `vendor_boot_b.img`（`gcc-sun.ko` + `sdhci-msm.ko` + DTB）打通真 `gcc_gpll4`（`srcSel=5`，`808/4=202.0 MHz`）、`CMD11` 1.8V 切轨、`DLL`（`bit 7` 锁 + `CDR_EN` 修复）、`CMD19`（`15/16` 相位全过）与 `64 位 ADMA2 v3 + SMMU SID 0x540 + dc civac`；实测闪迪 `SN128` V30 卡 **裸读 `61.3 MB/s`（`7.6×`）、`256 MB` 持续写入 `42.7 MB/s`（`~5×`）**、0 报错 / 0 重试 |
| **电池保护（80% 限充）** | 80% 限充 / 40–60% / 纯旁路供电（`ZhiyuCharge`） | **待复核（已实测）** | 校准至小新原厂 `9.4 A` 上限；串口实证菜单栏切纯旁路供电生效（80%/40–60% 长期循环与温控/低电边界未长测），待复核 |
| **USB-C 主机 + 4K 60Hz 外接屏** | Type-C 4K 60Hz 外接显示器（DP）+ 主机控制器热回收 + 防深睡锁 | **待复核（已实测）** | 点亮 KOIOS K2718UD `3840×2160 @ 60Hz`（widebus 满血 60Hz）+ 4K 10-bit HEVC 硬解，拔线回收控制器（`reclaim 1`）并释放防深睡锁（USB-C 外接移动硬盘已实测可用（2026-12-31）），待复核 |
| **重力感应自动旋屏** | 用户态自动旋屏守护（`sm8750-rotated`） | **待复核（无独立日志）** | 基于一加 `Sm8750Rotate` 编译 `arm64e` 守护并配置全局 LaunchAgent（0 字节 `boot-args`）；反馈横竖屏切换与触控坐标同步通过，缺独立日志与方向锁定 UI，待复核 |
| **外放实时 DSP 音效引擎** | 优化 macOS 下声音单薄、模仿原厂立体音效（[`zhiyu-dsp v4.1`](./audio_dsp/)） | **已验证（已实听定版）** | 修复旧版 `hwVolume=0.88`（在 `-60..0 dB` 对数曲线下误砍 `-7.2 dB`）恢复满响度，升级为标准对称 **LR4 零相位双频段 MBDRC（`@ 280 Hz`，叠加误差 `0.000000 dB`）** + 严格隔直 Missing Fundamental 虚拟低音炮 + `0.25 ms` 轻度串扰消除 + `88→136 Hz` 动态保护高通，保留 `v2.7` 两级静音自动休眠；真机实听定版且源码与配置已开源至 [`audio_dsp/`](./audio_dsp/) |
| **系统级偏好修复合集（`sysfix`）** | AirPlay 1080p 防黑屏 / 屏幕共享防黑屏 / 蓝牙 BLE MTU=512 / Apple Music AAC | **待复核（已配置）** | 2026-12-30 参考一加 `v1.1.0` 写入系统偏好；AirPlay 1080p 无线副屏此前已有反馈，屏幕共享 / Apple Music / BLE 外设 MTU 待真机专项复核 |
| **跨屏键鼠与剪贴板共享** | 开源 `Deskflow v1.27.0`（替代原生通用控制） | **待复核（无独立日志）** | 平板端用无界面 `deskflow-core client` + LaunchAgent 连接 Mac 服务端（固定局域网 IP）；反馈跨屏穿梭、键鼠输入与双向剪贴板互通正常，缺独立日志，待复核 |

### 3. 不能用 / 已知问题

| 功能项 | 现状与原因说明 |
| :--- | :--- |
| **白底黑字滚动红拖影（已破案）** | **已定位并解决**：已逐字节核对原厂 `dtbo`/`msm_drm`/`qdcm`（无隐藏 Overdrive/背光差异），且 `v5.3-pr26` 已包含一加 `DpuUcsc` 线性光修复（`80c0c3d9` + `ab1b60ab`）。实测在「系统设置 → 显示器」**同时关闭「夜览（Night Shift）」与「原彩（True Tone）」后，红拖影完全消失**；开启任一项会触发 `DpuUcsc` 暖色温矩阵，在 CSOT NT36526 KSF 红粉广色域 LCD 上放大红通道。日常保持关闭两项即可零红拖影 |
| **`3504×2190` 高刷滚动/拖窗（2026-12-31 重大突破｜部分已解）** | **底层已满血 120 Hz，`PR #4` 已洗清嫌疑**：经 [`yzddmr6/TurnipMetal#60`](https://github.com/yzddmr6/TurnipMetal/issues/60#issuecomment-8241084218) 提醒，此前误判系 **144 Hz vs 120 Hz 档位未对齐**且未逐帧算 **`Mcycles = MHz × work_us / 1e6`** 所致。2026-12-31 同 **120 Hz** + `sm8750-gpu-boost=1`（`boot_b` 已固化）实测：**Safari 滑网页 ~116 fps（`p50 = 8.34 ms / Shown_iv p95 = 8.47 ms`，`6.86 Mcycles @ 832–1100 MHz`）**、**桌面拖窗口 ~109 fps（`p50 = 8.33 ms / p95 = 8.36 ms`，`1.46 Mcycles`）**；而更轻的 **Chrome（`1.08 Mcycles`，`16.55 ms`）** 与 **系统设置（`1.41 Mcycles`，哪怕已到 `1100 MHz / 1.84 ms` 仍为 `16.57 ms`）** 在手滑、键盘与鼠标滚轮下均锁 60 Hz，属 **Chromium / AppKit / SwiftUI 固定 120 Hz 屏滚动节拍**。*欢迎其他作者协助排查非 ProMotion 固定 120 Hz 滚动 60 Hz 策略（见文末求助）* |
| **开原彩/夜览时仍有红拖影（待协作）** | 关闭「夜览 + 原彩」后红拖影完全消失；代码审计发现开启任一项即启用 `DpuUcsc.h`（强制 `gamma 2.2` 且系数格式注释标注为 `inferred` 推断）。待区分是 `UCSC` 驱动问题（可切 `DSPP PCC` 根治）还是 `CSOT NT36526` 暖白底物理红尾 |
| **手动切换刷新率边界** | `v5.3` 移除误报 VRR 补丁恢复固定时序契约（`min = max = 0x2222222`）后，已修复此前切 144 Hz 崩溃重启问题（经 `ZhiyuRefresh` 切真 144 Hz 不崩溃）；系统设置直接切换多档刷新率的长期边界仍待独立复核，日常推荐默认 `120 Hz` |
| **Photo Booth 实时预览** | **已解决（2026-12-31 用户实测确认正常）**；原黑屏系 `TurnipMetal` `Texture.mm` `MTLTextureUsageUnknown` 返回 `0` 而非 `0x17`，现已不再复现 |
| **苹果原生「通用控制」** | 受非苹果硬件证书与 IDS 互信限制不可用（已用开源 `Deskflow v1.27.0` 替代，见上表） |
| **重力旋屏方向锁定菜单栏** | **已解决**：已整合至纯用户态 [`foxshuoControl.app`](./source/foxshuoControl/)（`SIGSTOP`/`SIGCONT` 瞬时锁/解锁方向，含 10 项高频开关：刷新率、旋屏锁、虚拟键盘开关含锁屏保护、双击亮屏待机时长调节、手电筒、限充/旁路、Wi-Fi 低延迟、AirPlay 扩展屏、TF 状态、一键切安卓） |
| **后置摄像头自由点选对焦** | **`v5.63` 已解决定焦问题（支持中心区连续自动对焦）**；但目前**无法自由选择对焦点**（底层 `ErhaiCameraExtension` 尚未开放任意坐标 ROI 对焦，待后续完善） |
| **一加 `v1.1.0` / Y700 `v1.0.2-elden` 其余未合入特性** | 本次仅精选合入核心驱动修复；**尚未合入** `TurnipMetal 1.1.0` 重编、快充重启不掉 5W、蓝牙休眠 FIFO 修复、XProtect/实况文本恢复、4K120 DSC 等（均列为待评估项） |
| **官方磁吸键盘 / 原装手写笔** | 暂未适配（实测环境无对应配件，跳过） |
| **机内免电脑 OTA 自动更新与回滚** | 架构不兼容放弃照搬；小新采用零 UEFI 裸机 `shim/` 启动链，无 UEFI/ESP 选单 |
| **AirPlay 无线扩展屏 4K / 高刷** | 受限于高通芯片不支持 HEVC 4:4:4，无线原生扩展上限固定在 `1920 × 1080` |

### 4. 未验证（尚未实机测试）

| 功能项 | 未验证说明 |
| :--- | :--- |
| **USB-C 更多外设（U 盘 / 读卡器 / 多口扩展坞）** | 外接移动硬盘与 4K 60Hz 外接显示器均已实测可用（2026-12-31）；其余多品牌读卡器与扩展坞兼容性尚未广泛覆盖 |
| **Type-C 外接显示器音频（DP Audio）** | 仅实测视频输出，未测试 DP 音频直通 |
| **Type-C 有线耳机（数字 / 模拟）** | 未实测；模拟耳机需单独适配 WCD939x |
| **内置双麦克风录音** | 未做独立录音质量与降噪实测 |
| **环境光自动亮度与亮度曲线细节** | 未专项实测低亮度舒适度、线性度与自动亮度联动 |
| **Finder 向 exFAT 外置卷写入（`bb625f3c`）** | TF 卡实测采用 APFS 抹盘读写，exFAT 写入未做独立回归验证 |
| **过夜锁屏深睡掉电（`zhiyu-dsp v2.7` + `pmset` + `6fe42da5`）** | **已验证（正常）**：2026-12-31 实测锁屏待机 **一晚上掉电约 `2%`** |
| **高通 9008（EDL）硬砖本地自救** | Firehose 在官方线刷包里、免授权（PickaxeHit 提醒）；本地未实测 9008 恢复 |

---

## 小新 GT13 独有更新 vs 上游借鉴来源说明

> **归属原则（严守实事求是）**：本项目绝不把借自上游的驱动或补丁写成原创。下面先单列 **小新 Pad Pro GT 13（`TB378FC`）独有、上游 `zhiyu-macos` / Y700 四代 / 一加 Pad 2 Pro 均没有的更新**（每项讲清独有边界、问题、解法、结果，若底层依赖上游框架也如实标明底座来源）；随后完整列出 **所有借自上游及第三方开源的项目与准确出处**。

### 1. 小新 GT13（TB378FC）独有更新（上游 zhiyu / Y700 / 一加均没有）

1. **优化 macOS 下声音单薄，模仿原厂系统立体音效（[`zhiyu-dsp v2.5 → v4.1`](./audio_dsp/)）** — *纯本机原创算法与程序（仅借用开源 `BlackHole 2ch` 做音频路由）*
   - **为何独有**：上游 `zhiyu`、Y700 与一加均仅提供基础扬声器输出驱动，均无面向超薄四扬声器的用户态 LR4 双频段 MBDRC / 虚拟低音炮 / 串扰消除 DSP 引擎，也无两级静音释放 `coreaudiod` 休眠锁逻辑。
   - **问题**：① 核查 `aw882xx_acf.bin`（Music `prof=0`）全部 106 个寄存器确认 4 颗 `AW88480` 仅 `0x07`（TDM slot）不同、为对称全频功放，且横屏实测物理左右声道映射正确（`slot 0/2` 左、`slot 1/3` 右）；② 旧版 `v2.7` 将物理 `Speaker` 设为 `0.88`，在 `OutputVolume.h` `-60..0 dB` 对数曲线下误砍 **`-7.2 dB`**（叠 `-3.2 dB` 限幅总峰值上限仅 `-10.4 dBFS`），导致最大声远小于安卓且 `90%` 左右因 `118 Hz` 过推与限幅 lag 出现低频破音次次声；③ 单段全频压缩下鼓点会拉低人声与乐器，缺少杜比全景声的浑厚低音与层次感。
   - **解法**：编写纯原生 `arm64` C++ 实时引擎（源码见 [`audio_dsp/zhiyu_dsp.cpp`](./audio_dsp/zhiyu_dsp.cpp)，定版配置见 [`v4.1_elastic_bass.conf`](./audio_dsp/v4.1_elastic_bass.conf)），支持 30ms 热重载：① `hwVolume=0.99` + `ceilingDb=-1.6 dB` 恢复满幅响度；② 统一前置 4 阶动态保护高通（`88 → 136 Hz`）保证两路相位同源；③ 标准对称 **LR4 双频段分频（`@ 280 Hz`）** + 2-Band 独立压限（鼓点零抽吸人声）；④ 严格隔直 **Missing Fundamental 虚拟低音炮**（`115–250 Hz` 温暖泛音，`bassHarmMix=1.32`、`eqLowDb=12.2`、`eqWarmDb=5.4`）；⑤ 仅作用于 `> 280 Hz` 的 `0.25 ms` 轻度串扰消除 + 4 阶不对称全通与早期反射；⑥ 保留 `v2.7` 两级静音自动休眠。
   - **结果**：数学仿真验算 LR4 `60 Hz – 10 kHz` 叠加误差 **`0.000000 dB`**、相位差 **`+0.00°`**；真机实听定版 `v4.1` 兼顾大音量响度、零破音、浑厚低音弹性与声场层次 —— **已验证（已实听定版）**。

2. **零 UEFI 架构下的 B 槽 Stage 0「极简液态玻璃」开机图形选单（`stage0_bento_zhiyu` + `render_glass_menu.swift` + AVB 封装）** — *图形选单与 B 槽合包方案本机独创（注：ARM64 零重定位入口寄存器保存与 SPMI v7 按键轮询思路参考一加 `boot/stage0/stage0.c` 及 SunUEFI / UniXNU）*
   - **为何独有**：`zhiyu-macos` 采用零 UEFI 裸机 `shim/` 启动链且无任何开机选单；Y700 的 3K 触控选单强依赖 UEFI + ESP 分区，架构与小新完全不兼容；一加 `stage0.c` 仅作无界面跳转 BootShim/UEFI，不含裸机帧缓冲图形界面，也未涉及小新 A/B 槽跨版本数据绑定问题。
   - **问题**：① 脱离电脑无法切系统；② 最初在 A 槽合包 `.278` 内核时安卓卡开机 Logo（根因：现存安卓 `userdata` 与 B 槽 `.169` 版本绑定，`.278` 内核无法直挂）；③ 首版选单切卡片出现整页刷新撕裂感，底部进度条与文字倒计时刷新闪烁。
   - **解法**：改在 **B 槽** 直接合包原厂 `.169` `boot_b` 内核 + 零重定位 `stage0_bento_zhiyu`（`7704 B`，支持关机充电/Recovery 自动进安卓与 18s 看门狗）+ macOS 原生 CoreGraphics 渲染的 `1752×1095` 蓝/琥珀黄液态玻璃双帧（2×2 输出至 `3504×2190` 显存）+ 2 MiB 对齐的最新 macOS 引导镜像，并用 `avbtool.py` `SHA256_RSA4096` 正式封装；移除进度条改为每秒采底图渐变单遍覆盖 `32×48` 无闪烁纯数字，按像素 Diff 包围盒（仅占全屏 **6.87%**）改为局部瞬时刷新 `blit_rgb565_2x_rect(536, 436, 1200, 692)`。
   - **结果**：定版刷入 `boot_b`（`boot_a` 同步保留纯 macOS 引导，原厂 `boot_b` 离线备份）；实测离线冷启 24.7s 串口全绿进 macOS 27.3 及按键切入原厂 Android 16，切换无整页闪烁 —— **待复核（已实测）**。

3. **后置 `OV13B10`（13MP）+ 前置 `GC08A8`（8MP）纯高通 SPMI PMIC 双摄板级驱动适配** — *小新传感器参数、供电树与前摄 ISP 修复为本机独有（注：`Sm8750Camera` ISP 框架与 `ErhaiCameraExtension` 系统扩展底座借自一加 / Y700）*
   - **为何独有**：`zhiyu-macos` 无摄像头驱动；Y700 后摄为三星 `S5KJNS` 且由外置 `WL2868C` PMIC 供电，不可照抄；一加传感器硬件组合不同。
   - **问题**：小新后摄为豪威 `OV13B10`（`0x36`，`CSIPHY5`）、前摄为格科微 `GC08A8`（`0x31`，`CSIPHY1`），均无外置 `WL2868C`，需完全通过高通原厂 SPMI PMIC 按需供电且共享 CSIPHY 轨不能干扰 Wi-Fi 与 TF 卡；初版 ISP 还存在前摄 180° 倒置与暗角表空指针风险。
   - **解法**：反编译原厂 DTBO + 真机只读 I2C 探测实锤两颗传感器 ID、引脚与 SPMI 供电轨，严格执行共享轨（`ldof1`/`ldog3`/`ldoi3`）ON-only 原则（与 TF 卡 `ldob9` 零冲突），补齐 `GC08A8`/`OV13B10` 寄存器序列与 `24 MiB` ping-pong 双缓冲，修复 `rotate180=0` 正立与空指针，并将扩展 CDHash 合入 `final.trustcache`（4→5 模块）。
   - **结果**：免刷 QuickTime 双摄 30fps 预览与切换正常（后摄定焦）；2026-12-29 18:55 刷入 `boot_a` 并沿用至 12-30 `boot_a`/`boot_b`（冷启串口确认 `stage 7: ready`），**但重启进桌面后的双摄切换尚未实测验证** —— **待复核（重启进桌面双摄未验证）**。

4. **内置 TF 卡槽反编译原厂驱动满血突破（[`202.0 MHz SDR104 + 64 位 ADMA2 v3`](./sdhc_202mhz/)）** — *`gcc-sun.ko` / `sdhci-msm.ko` 反编译参数、DLL/CDR 调谐与 64 位 ADMA2 为本机独有（注：`EldenSdhc` 底座与只控 `ldob9` 不动 `ldob8` 原则借自 Y700 四代）*
   - **为何独有**：`zhiyu-macos` 无 TF 卡驱动；一加无 TF 卡槽；Y700 仅跑 PIO/基础高速，未反编译打通小新 BayHub BH201 的 `gcc_gpll4 202.0 MHz SDR104 + 64 位 ADMA2`。
   - **问题**：初版 `25 MHz PIO` 仅 `8~9 MB/s`；切 `1.8V` 与 `202 MHz` 遇到 `DLL lock timeout`、`GCC RCG update timeout`、`32 位 DMA` 寻址失败（SM8750 DRAM 位于 `> 4 GiB`）、读回旧缓存 `0xa5a5`，以及 `200 MHz` `CMD19` 后 `CMD13` 超时。
   - **解法**：直接从本机原厂 `vendor_boot_b.img` 反编译 `gcc-sun.ko`、`sdhci-msm.ko` 与 DTB：① 核实 `gcc_parent_map_8 = {{0,0}, {2,1}, {6,2}, {4,5}, {1,6}}`，修正 **`gcc_gpll4`（`808 MHz`）真正的 `srcSel = 5`**（整数 4 分频出原厂 `202.0 MHz` 50/50 方波）；② 核实 `kMsmDllLock = 1u << 7`、`DLL_CONFIG_2 (0x254)` `MCLK_FREQ` 与 `bit 21` 门控；③ 补齐 `msm_config_cm_dll_phase` 结尾漏写的 **`清 CDR_EXT_EN (bit 19) / 置 CDR_EN (bit 17)`** 与 `CMD19` 前后开关 **`CLK_PWRSAVE`**；④ 启用 **`64 位 ADMA2 v3`**（12 字节描述符、`HV4=1 | ADDR64=1 | DMA_SEL=0x18`）+ `SMMU SID 0x540` Bypass + **`dc civac`** ARM64 缓存刷新。
   - **结果**：随 `v5.5`（GitHub **`v1.1.0`**）固化至 `boot_b`，闪迪 `SN128` V30 卡实测 **裸顺序读 `61.3 MB/s`（`7.6×`）、`256 MB` 持续真实写入 `42.7 MB/s`（`40.7 MiB/s`，`~5×`）**，`CMD19` **`15/16` 相位全过**（`mask=0xff7f`）、全程 **0 报错 / 0 重试**；脱敏源码与反编译笔记已发布至 [`sdhc_202mhz/`](./sdhc_202mhz/) —— **已验证（冷启全绿）**。

5. **小新 GT13 专属 `ZhiyuCharge` 9.4 A 限充校准与满电 2 A 涓流防覆盖修复** — *板级校准与边界 Bug 修复为本机独有（注：80% 限充 / 旁路架构与菜单栏形态参考 Y700 四代）*
   - **为何独有**：`zhiyu-macos` 与一加无此限充旁路模块；Y700 写死 `13 A` 恢复上限不可照搬至小新，且实测暴露的满电涓流覆盖上限边界为本机定位修复。
   - **问题**：长期插电电池满电易老化；直接套用 Y700 `13 A` 不匹配小新电池规格；且满电进入 2 A 涓流阶段时，旧逻辑会误将 2 A 当作原厂恢复上限覆盖掉 `9.4 A`。
   - **解法**：真机 `ioreg -r -c ZhiyuPower` 实读原厂上限 `9400000 uA`（**9.4 A**），在 `BatteryBattmgr.c` 仅白名单放行高通标准 `PBM_OP_BATTERY_SET (0x31) prop=10`，修复满电涓流误覆盖恢复上限逻辑，并加入 10% 低电恢复、45℃ 过温保护与关机/断链强制回 `9.4 A`。
   - **结果**：固化进 `boot_a`/`boot_b`，串口实证菜单栏切纯旁路返回 `ack prop=10 val=0 result=0` 生效，长期循环待测 —— **待复核（已实测）**。

6. **原厂 `.169`/`.278` 固件硬编码哈希全链适配与 36 对 A/B 分区跨槽验签审计** — *TB378FC 实机版本适配独有*
   - **为何独有**：上游 `zhiyu-macos` 在清单、头文件与构建脚本 4 处强硬编码 `.252` 固件哈希，未适配 `.169`/`.278` 设备，也未验证 `.278` TZ 跨槽加载 `.169` 固件的验签兼容性。
   - **问题**：本机 `.169` 的 `gen80000_zap.mbn` 与 `vpu35_4v.mbn` 哈希与 `.252` 不同，直用上游预编译 kext 会触发 GPU/VPU `kIOReturnBadMedia` / `kErrFwPin` 拒载；同时需排除 A 槽空分区进 EDL 或跨槽拒签风险。
   - **解法**：同步替换全部 4 处硬编码哈希并重编 `Sm8750Gpu`/`Sm8750Video`/`Sm8750VideoService.bundle`；在 DSU GSI 只读比对 36 对 A/B 分区并抽检 `.278` 与 `.169` 固件，证实 A 槽 0 空分区且关键固件 100% 逐字节一致。
   - **结果**：GPU `stage 15 (running)`（1100 MHz）与 VPU 3.5（4K 10-bit HEVC 硬解）跨槽零拒载通过 —— **已验证**。

7. **无 9008 兜底下的 DSU GSI 零修改全量备份 + 21 批流式直写 128 GiB `macos` 分区** — *TB378FC 刷机工程闭环独有（注：临时环境借用开源 TrebleDroid Android 16 GSI）*
   - **为何独有**：上游 `zhiyu-macos` 未给出逐步划分区命令，也未覆盖小新无 9008 救砖、ABL/fastbootd 禁 `fetch`、以及原厂 `fastbootd` 拒开自定义 `macos` 分区的实战闭环；Y700/一加分区与刷机工具链均不同。
   - **问题**：公开网络无 `TB378FC` 签名 9008 Firehose，常规 `adb`/`fastboot`/`fastbootd` 均无法备份分区，且划好 `entry 19 macos` 后原厂用户态 `fastbootd` 因 SELinux/`fstab` 策略报 `Could not open partition` 拒绝刷写 20.88 GiB 系统盘。
   - **解法**：通过 DSU 临时启 TrebleDroid GSI 获取 `adb root`，零修改原厂分区完成 9 关键分区 + 全盘 GPT 双边校验备份；严保 `entry 1..17` 划出 80 GiB `userdata` + 129.90 GiB `macos`（`0x2079DFB000`）；编写流式脚本跳过 `DONT_CARE` 分 21 批校验 SHA-256 直写 `/dev/block/by-name/macos` 并通过 11 点读回校验。
   - **结果**：落地 128 GiB 原生 macOS 27.3 + 80 GiB 原厂 ZUXOS 双系统基线，独立冷启 ~55s 进桌面且 A/B 互切完好 —— **已验证**。

8. **TB378FC 移植专属板级排障与实用 Workaround 合集（DP ABI/widebus + WCN7860 `ps=0` + `deskflow-core` 无界面直连 + `ZhiyuDisplay` 固定时序修复）** — *板级问题定位与适配为本机独有（注：DP/USB-C/Wi-Fi 驱动底座借自一加与 Y700，跨屏软件为开源 `Deskflow v1.27.0`）*
   - **问题与解法**：
     1. **DP `PLL rail` 报错与 4K 60Hz 腰斩黑屏**：移植上游 DP 时定位为 `zhiyu` 内核 `sm8750_rpmh_proxy_arc` 仅接受 2 参数 ABI，且 `DpuOutput.h` 未开 widebus；适配 2 参数 ABI 并启用 `kConfig2Wide` 后成功点亮 KOIOS K2718UD `3840×2160 @ 60Hz`（**待复核**）；
     2. **小新 WCN7860 `ps=1` 下行失聪断网**：实测定位本机开 `ps=1` 必现 `in 0 kbit/s` 断网与 53 ms 跨屏鼠标抖动，将内核默认 `sm8750-wifi-ps` 改为 `0` 并配合同刻 Mac 对照排除宽带线路误判（**待复核**）；
     3. **平板端 `Deskflow` Qt6 GUI 静默退出与 Mac 多网卡断连**：改用无界面 `deskflow-core client` + LaunchAgent 直连固定局域网 IP 替代不可用的苹果「通用控制」（**待复核**）；
     4. **`ZhiyuDisplay` 切 144 Hz 崩溃修复**：移除此前误报 VRR 范围的补丁，恢复上游固定时序契约（`min = max = 0x2222222`），经 `ZhiyuRefresh` 切真 144 Hz 不再崩溃（**待复核**）。

9. **TB378FC `NT36526E` 触控 QUP1 SE4 硬件 GENI SE-DMA 板级适配 + `3504×2190` 红拖影破案与高刷卡顿全链路取证（含 `TurnipMetal PR #4` 高分屏实测）** — *小新 SMMU CB3 硬件适配、原厂面板/背光/QDCM 全链路取证与 `3504×2190` 实测定位为本机独有（注：GENI SE-DMA 思路参考 Y700 四代，热调度 `6b110080` 来自一加，`PR #26`/`PR #4` 来自 `yzddmr6/TurnipMetal`）*
   - **为何独有**：上游 `zhiyu-macos` 的 `NT36526E` 仍走 bit-bang SPI（均值 `1376 us`），且各上游均无针对 `TB378FC` CSOT `NT36526` `3504×2190` 面板的 `dtbo`/`msm_drm`/`qdcm` 逐字节过驱审计、夜览/原彩红拖影实证以及 `TurnipMetal PR #4` 高分屏回归实测。
   - **问题**：`3504×2190` 下滑动网页/拖窗体感卡顿且白底黑字带红拖影。
   - **解法**：① 为 `ZhiyuTouch` 落地 QUP1 SE4 硬件 GENI SE-DMA（9.6 MHz，独立 Stage-1 SMMU CB3 `smr=0x800000a3`，失败自动回退 bit-bang）；② 解包逐字节核验本机原厂 `dtbo_b`/`vendor_boot_b`（`msm_drm.ko` 8 张 `AW99706B` 表）/`vendor_b`（QDCM JSON）彻底排除面板过驱与背光寄存器差异；③ 实测破案红拖影（关闭夜览+原彩完全消失）；④ 用 `zhiyu_trace` 与免刷 `TurnipMetal PR #4` 锁定卡顿根因（`p95: 4684 → 6703 us`、GPU 封顶 `734 MHz`、`Sub_iv: 7.0 → 16.6 ms`），避免误合入并将脱敏证据提交上游 [`yzddmr6/TurnipMetal#60`](https://github.com/yzddmr6/TurnipMetal/issues/60)。
   - **结果**：触控 SPI `1376 → 149 us`（-89.2%，`0` 失败），桌面拖窗口达 `109.2~114.2 fps`（96% 满帧），红拖影彻底解决；`v5.3-pr26` 已固化 `boot_a`/`boot_b`，`PR #4` 暂不合入待上游回复 —— **红拖影已破案；`v5.3-pr26` 待复核；卡顿待上游联动**。

---

### 2. 借自上游与第三方开源的更新（明确标明来源，不冒充原创）

| 上游 / 开源项目 | 本项目借用的核心内容与具体提交/版本 | 在小新 GT13 上的改动程度 | 当前验证状态 |
| :--- | :--- | :--- | :---: |
| **[PickaxeHit/zhiyu-macos](https://github.com/PickaxeHit/zhiyu-macos)**（`v0.1.0` / `a5f9f42`）+ **[xnu-zhiyu](https://github.com/PickaxeHit/xnu-zhiyu)**（`5c0ec32`） | `TB378FC` 整机 macOS 27.3 底子、零 UEFI `shim/`、3504×2190 面板与双 AW99706 背光、Adreno 830 / TurnipMetal、VPU 3.5、四扬声器 AW88480、WCN7860 Wi-Fi/BT、基础触控/电源/传感器、`zhiyu.adt` 与 `build-zhiyu.py` | 作为基础底盘；适配 `.169`/`.278` 固件哈希并接入阶段四全部增量驱动 | **已验证** |
| **[yzddmr6/onepluspad-2pro-macos](https://github.com/yzddmr6/onepluspad-2pro-macos)**（`v1.0.0` ~ `v1.1.0`） | SCM 防睡死补丁 `3d363530`（两份 `Sm8750ScmLock.h`） | 原样合入并重编 GPU/VPU/ADSP | **已验证** |
| 同上（一加 `v1.1.0`） | 共用拆分触控软键盘 `erhai-osk` + `ErhaiTouchKeyboard.app` | 编译 `arm64e` 轻度适配小新（默认无磁吸盖、忽略调试口 HID），扩 `TrustCache` 5→6 | **待复核** |
| 同上（一加 `v1.0.0` ~ `v1.1.0`） | Wi-Fi 与 AirDrop 修复套件：`d86c31cb`（去 120s 扫频）、`6c62c82c`（AWDL 信道调度）、`67acb65c`（`en0` 父接口）、`c2646ec6`（`HiddenInterface`）、`25c95c6e`/`688ca69e`/`d9254280`（RX 环/多缓冲/64 位计数） | 原样编入，叠加本机 `ps=0` 防断网默认关闭 | **待复核** |
| 同上（一加 `v1.1.0`） | 指针解耦 `d3420119`、GPU 视频低频省电 `3b47a26e`/`c457af4a`、低电量 607 MHz `67ddc545` | 原样合入 | **待复核** |
| 同上（一加 `v1.1.0`） | 物理组合截屏与音量键随旋屏对调 `eab7b85c`/`99331e48`/`99d2b9a1`（`KeyCombo.h`） | 移植至 `ZhiyuButtons` | **待复核** |
| 同上（一加 `v1.1.0`） | 原彩/夜览线性光计算 `DpuUcsc`（`119e52ff`/`80c0c3d9`/`ab1b60ab`）、USB-C 控制器恢复 `Dwc3Gadget`（`e87f1387`/`7035e4c4`）、热调度被抢占保留 `UTIL_EST`（`Sm8750Thermal` `6b110080`） | 原样合入（`6b110080` 随 `v5.3` 合入） | **待复核** |
| **[yzddmr6/TurnipMetal](https://github.com/yzddmr6/TurnipMetal)**（独立 Metal 驱动仓） | `PR #26`（memoryless 显存池空闲保留 `2s → 15s` + 内存压力回收）；免刷对照评估 `PR #4`（UBWC fast-clear，暂未合入） | `PR #26` 原样合入并本地编译打包 `TurnipMetal.bundle` 固化至 `v5.3-pr26`（TrustCache 6→7）；`PR #4` 因高分屏 `p95` 退化暂缓并反馈至 [`#60`](https://github.com/yzddmr6/TurnipMetal/issues/60) | **`PR #26` 待复核；`PR #4` 暂缓** |
| 同上（一加 `v1.0.0` ~ `v1.1.0`） | USB-C 主机（`Sm8750UsbHost`/`Sm8750XhciHost`）与 DP（`Sm8750Dp`）驱动底座、`Sm8750Camera` ISP 与扩展底座、重力旋屏守护 `Sm8750Rotate`、`sysfix` 系统偏好方案、`boot/stage0/stage0.c` 入口跳转与 SPMI 轮询思路 | 底座/方案借用；USB/DP、双摄与 B 槽液态玻璃选单叠加了上节所述小新独有开发 | **待复核** |
| **[chenyuhao0628/legion-y700-gen4-macos](https://github.com/chenyuhao0628/legion-y700-gen4-macos)**（`v1.0.0` ~ `v1.0.2-elden`） | 液态玻璃触控锁屏 `EldenUnlock` + 内核免权限虚拟键盘 HID `EldenVirtualKbdHID` | 适配 `3504×2190` 面板与小新 `Sm8750Policy`、补接管守护 | **已验证** |
| 同上（Y700 四代） | `EldenSdhc` 驱动底座（含 `ldob9` 不碰 `ldob8` 原则）、QUP1 SE4 触控 GENI SE-DMA 思路、80% 限充/旁路架构思路、外接扩展坞防深睡锁、Wi-Fi 单簇 `mbuf` 直拷、旧版 `EldenKeyboard.app`（已退役） | 底座/思路借用；TF 卡 BH201、小新 `NT36526E` SE-DMA SMMU CB3 适配与 `9.4 A`/涓流修复为小新独有 | **待复核** |
| 同上（Y700 四代 Wave 18） | Photo Booth 实时预览修复（`TurnipMetal` `Texture.mm` `MTLTextureUsageUnknown` `0` → `0x17`） | 参考上游补丁 | **已解决（实测正常）** |
| **[VoidDel/XiaoxinPad-Pro-GT13-macOS](https://github.com/VoidDel/XiaoxinPad-Pro-GT13-macOS)** | `OutputVolume.h` 音量曲线（`transfer function = 5`，50% = `-18 dB` 贴近安卓）与四舍五入缩放、`SpeakerRoute.h` 四扬声器随旋屏 `0/90/180/270°` 声道映射、`Sm8750Torch` 后置手电筒驱动与 `erhai-torch` CLI（原始来源 **[lenzhang/UniXNU-xiaomipad8pro](https://github.com/lenzhang/UniXNU-xiaomipad8pro)**） | 适配本地 `zhiyu_log`、`org.zhiyu.driver.*` 与 TB378FC 默认 SPMI 地址/参数（`0x0c400000` / `0x0c42d000` / `0x0c440000` / `0x0c500000`，通道掩码 `0x09`，上限 `200 mA`）；编译并固化至活动槽 `boot_b`（`v5.4`） | **已验证** |
| **UniXNU**（Leo Zhang / 小米平板 8 Pro） | SM8750 原生 macOS 早期核心驱动源头与 Stage 0 选择器历史渊源 | 经一加/Y700/zhiyu 间接承继 | 上游源头 |
| **第三方开源工具** | `TrebleDroid Android 16 GSI`（DSU 临时 root）、`BlackHole 2ch v0.7.1`（虚拟声卡路由）、`Deskflow v1.27.0`（跨屏键鼠剪贴板）、`OrbStack`（Mac 本地 ARM64 编译环境） | 作为运行或构建基础工具组合使用 | 工具依赖 |

---

## 刷机流程概览与双系统分区说明

```text
1. 官方申请解锁 Bootloader（核对平板类目；海外邮箱拦截附件时走官方 CDN 直链）
2. 临时 DSU GSI Root 全量备份（零修改原厂分区，备份 9 个关键分区 + LUN0/全盘 GPT 并双边校验）
3. 提取 13 个 vendor 固件 + 传感器包（同步更新 .169/.278 的 zap 与 vpu 硬编码校验并重编驱动）
4. 方案 B 划分区（entry 1..17 保护区不动；entry 18 userdata=80 GiB；entry 19 macos=129.90 GiB / 0x2079DFB000）
5. DSU GSI Root 分批流式直写系统盘 + 11 点读回校验（绕过原厂 fastbootd 拒开自定义 macos 分区）
6. 先 fastboot boot 免刷进桌面验收，再固化启动分区（基线仅刷 boot_a；进阶留存原厂 boot_b 离线备份后刷入 B 槽液态玻璃选单）
```

> 关键避坑实录与完整技术细节请阅读：[docs/流程记录.md](./docs/流程记录.md)。

---

## 更新日志

> **记录规范**：每一项更新均按「**来源标签 + 问题 → 解决 → 结果**」如实说明，绝不把借自上游的内容写成原创。

### 2027-01-01 晚（Release **`v1.2.3`**：纯 Mac 零 x86 升级 **`macOS 27.3.1 (26C91)`** + 控制中心 Bento UI + 居中圆角方框双系统选单）

1. **【纯 Mac 原生构建工具链】[`source/foxshuoInstaller/`](./source/foxshuoInstaller/)**：无需 x86 电脑、KVM 或 Docker，在 Apple Silicon Mac 上通过原生 `hdiutil` + `diskutil apfs` + `fsck_apfs` 完成 128 GiB `macOS 27.3.1 (26C91)` 系统盘、18 个 TB378FC KEXT 与 `96.00 MiB` AVB 双系统引导镜像全流程构建与固化。
2. **【全新控制中心 UI】[`source/foxshuoControl/`](./source/foxshuoControl/)（`v1.2.3`）**：升级为原生 SwiftUI + 毛玻璃 `NSPopover` 控制中心 Bento 网格面板，兼容 `26C91` `ErhaiPower` 限充/旁路、对齐 `26C91` 锁屏软键盘协议（`modeBits=7` / `modeFinger=3`，桌面默认不乱弹、锁屏手指一点即弹）、单实例防重、开机自启与在线检查更新。
3. **【居中圆角方框双系统选单】[`source/stage0_boot/`](./source/stage0_boot/)**：全程绝不全屏刷新（仅在屏幕正中绘制圆角方框并局部瞬时切换左右选项，`7544 B`，0 重定位），正式开放全部源码。
4. **【26C91 核心补丁与全驱对齐】[`source/patches/`](./source/patches/)**：完整移植 `DoubleTap.h` 双击亮屏、`Sm8750Policy` 可调延迟深睡、无 `macos_esp` 分区直读 `/opt/erhai/share/sm8750-sensors.pack`（自动旋屏与环境光）、TB378FC 后置手电筒（200 mA）、`erhai-backlight=2` 背光、`sm8750-usbhost=1 sm8750-usb-handoff=1 sm8750-usb-smmu=2` 外接 4K60 屏与 DP 音频，并原生合入 `VoidDel/083d8be` 原厂磁吸键盘驱动（`ZhiyuKeyboard` 已默认启用，支持 `s2idle` 深睡断电与唤醒恢复、`sm8750-sleep-wake=0x5`；因手头无原厂磁吸键盘暂未实机测试）；全部 24 个原生驱动实机 `active` 在线；用户态配套无头 `Deskflow v1.27.0`（`languageSync=false`）、`Mos 4.4.1`、`zhiyu-dsp v4.1`（`$HOME` 适配）。

<details>
<summary><strong>展开历史版本记录（macOS 27.3 / 26C62：v5.0 ~ v5.63，2026-12-28 ~ 2027-01-01）</strong></summary>

### 2027-01-01 午（`v5.61 ~ v5.62`：移植 Y700 PR #115 双击亮屏 + 短按电源键可调延迟深睡 + `foxshuoControl.app` 升级至 10 项功能）

1. **【借自 `chenyuhao0628/legion-y700-gen4-macos` PR #115】`NT36526E` 纯内核双击亮屏（`v5.61`）**
   - **问题（现象与根因）**：平板熄屏后只能摸实体电源键亮屏，缺少移动端常用的双击唤醒体验。
   - **解决（方法）**：移植 `DoubleTap.h` 至 `ZhiyuTouch`（`Nt36536.cpp`，补丁见 [`source/patches/v562-dt2w-powerkey-delay.patch`](./source/patches/v562-dt2w-powerkey-delay.patch) 与 [`DoubleTap.h`](./source/extra-files/third_party/sm8750/drivers/board/zhiyu/touch/DoubleTap.h)），通过 `boot-args` 加入 `zhiyu-double-tap=1` 启用（默认关闭）；内屏熄灭且整机未深睡时保留触控 IRQ/SPI，校验帧后识别单指双击并调用 `IOPMrootDomain::requestUserActive`，整机 `s2idle` 深睡仍完全断电。主机 ASan+UBSan 单测通过。
   - **更新（结果与验证状态）**：与 `v5.60` 全套底座合并，去 `zhiyu-reset-to=bootloader` 后 `boot-args` 仅 `865` B，实机验证 `ZhiyuTouch: double-tap display wake enabled` —— **已验证**。

2. **【小新 GT13 独有整合】短按电源键可调熄屏延迟深睡 + `foxshuoControl.app` 实时调节 / 锁屏键盘与自启修复（`v5.62`）**
   - **问题（现象与根因）**：① `Sm8750Policy` 原逻辑在短按电源键时立刻下发 `kIOPMSleepNow` 进 `s2idle` 深睡（触控断电），导致按电源键后无法双击亮屏；② macOS 27 ARM64 下 `IODisplayWrangler` 的 `IORequestIdle` 不再触发熄屏，实际需由用户态调用 WindowServer 的 `_SLSDisplayManagerRequestDisplaysIdle`（即无 sudo 的 `/usr/bin/pmset displaysleepnow`）；③ 关闭 `foxshuoControl` 的「键盘自动弹出」后锁屏界面也无法弹出键盘输密码；④ 覆盖更新 `foxshuoControl.app` 时旧 `LaunchAgent` 路径失效导致开机未自启。
   - **解决（方法）**：
     - **`Sm8750Policy.cpp`**：新增可热调属性 `PowerKeySleepDelaySec`（默认 `180` s = 3 分钟，范围 `0..3600`）与 `PowerKeyDisplaySleepHandler` / `PowerKeyDisplaySleepReq` 握手：短按电源键通知用户态立刻熄屏并启动内核延迟深睡倒计时；倒计时内双击/按键亮屏自动取消深睡，超时无人触碰内核自动下发 `kIOPMSleepNow` 进入真 `s2idle` 深睡；若 `foxshuoControl` 未运行则自动回退原版立刻深睡；
     - **`foxshuoControl.app`**（源码见 [`source/foxshuoControl/`](./source/foxshuoControl/)）：新增「**双击亮屏：`关闭 / 30 秒 / 1 / 3 / 5 / 10 分钟`**」实时子菜单（免密码、无需终端热生效）；监听 `com.apple.screenIsLocked` / `screenIsUnlocked` 在锁屏时自动临时恢复弹键盘输密码、解锁后还原偏好；启动时自动刷新 `LaunchAgent` 路径并补齐 `Aqua` 会话配置。
   - **更新（结果与验证状态）**：已正式固化至活动槽 **`boot_a`**（AVB `SHA256_RSA4096`，SHA-256 `f0c5845fe47adbb63e1604b2c071a39352d09119a1078766c41669c3af677199`，余量 `920 KiB`）；实机串口完整验证「3 次 30 秒内双击亮屏自动取消深睡 + 第 4 次满 30 秒自动 `entering s2idle sleep`（`CPUs down to ss3` + `UFS Hibern8` + `RPMh cxsd/ddr`）」与独立冷启全绿 —— **已验证**。

#### 双击亮屏 & `foxshuoControl.app` 使用说明
1. **内核侧**：构建内核时合入 [`source/extra-files/third_party/sm8750/drivers/board/zhiyu/touch/DoubleTap.h`](./source/extra-files/third_party/sm8750/drivers/board/zhiyu/touch/DoubleTap.h) 与 [`source/patches/v562-dt2w-powerkey-delay.patch`](./source/patches/v562-dt2w-powerkey-delay.patch)，并在 `boot-args` 中加入 `zhiyu-double-tap=1`（默认短按电源键延迟 `180` 秒深睡，也可不改参数在菜单栏随时改）。
2. **用户态安装与开机自启**：
   - 在平板或 ARM64 Mac 上进入 [`source/foxshuoControl/`](./source/foxshuoControl/) 执行 `bash build_foxshuo_control.sh` 编译 `foxshuoControl.app`（或直接解压 Release 附带的 `foxshuoControl.app.zip`）；
   - 将 `foxshuoControl.app` 拖入 **`/Applications/`（应用程序）** 并双击运行；
   - 打开 **系统设置 → 通用 → 登录项与扩展 → 「登录时打开」点 `+` → 选中 `/Applications/foxshuoControl.app`**（原生登录项 100% 稳定自启）。
3. **日常使用**：
   - 点击菜单栏图标 → **「双击亮屏：3 分钟」**，随时免密码切换 `关闭（按电源键立刻深睡） / 30 秒 / 1 分钟 / 3 分钟 / 5 分钟 / 10 分钟`；
   - 开启后：**短按电源键立刻熄屏 → 设定时间内快速双击屏幕秒亮屏 → 超时无人触碰自动进真 `s2idle` 深睡省电**；
   - 勾选/取消 **「键盘自动弹出」** 可控制日常点输入框是否自动弹软键盘，**锁屏输密码时会自动临时弹出，解锁后自动恢复你的设置**。
4. **日常搭配推荐（跨屏键鼠与平滑滚动）**：搭配 `Deskflow`（Mac ↔ 平板跨屏键鼠与双向剪贴板，含 `#10471` `languageSync=false` 避坑）与 `Mos`（120 Hz 外接/跨屏鼠标平滑滚动与独立滚轮方向，注意避免两端重复反转）的完整配置步骤，详见 **[docs/日常软件搭配指南.md](./docs/日常软件搭配指南.md)**。

### 2027-01-01（`v5.51 ~ v5.60` / Release `v1.2.0`：TurnipMetal v1.2.0 全核心、AWDL 防断网、联想 HQ 电池遥测、`boot-args` 精简、串口降噪、`foxshuoControl.app` 快捷开关）

1. **【借自 `yzddmr6/TurnipMetal v1.2.0`：`a82d47b` + `3216cda` + `f4c0168` + `3776d42`】回迁全部四项性能核心（`v5.54 ~ v5.56`）**
   - **问题（现象与根因）**：旧版 26C62 本地分支缺少 `TurnipMetal v1.2.0` 的 `GpuSpace` 分片释放锁与后端 `Freed<T>` 异步回收等核心路径。
   - **解决（方法）**：回迁 `f4c0168`（`GpuSpace.h/.cpp` 2 MiB 分片释放 `lock_`）与 `3776d42`（`backend/{adreno.h,device.h,jobs.cc,heap.cc,memory.cc}`），并用新 `adreno.h` 全量重编全部 26 个 `driver/*.mm`（消除 `+8 B` 结构体偏移 ABI 错位），签出 `TurnipMetal_377_clean.bundle`（TrustCache `8 → 9`）。
   - **更新（结果与验证状态）**：免刷与独立冷启验证通过，零 `WindowServer` 崩溃、零 panic —— **已验证**。

2. **【借自 `yzddmr6/onepluspad-2pro-macos v1.2.0` `4f6968e`】AWDL 换信道重建链路（`v5.57`）**
   - **问题（现象与根因）**：开启「所有人」AirDrop 时与 Wi-Fi 争用信道导致断网或卡顿。
   - **解决（方法）**：按 `build-zhiyu.py` 完整逻辑（保留联想 `V1A` `kWmiCfgFlags2` 与 `GpuAddon` 固件加载）回迁 `4f6968e` 到 `Sm8750Wifi.cpp`、`WifiAssoc.h`、`WifiAwdlBridge.h`、`WifiHw.h`。
   - **更新（结果与验证状态）**：用户实测开启「所有人」AirDrop 与 Wi-Fi 不再冲突，隔空传输速度约 **`4 MB/s`（~32 Mbps）** —— **已验证**。

3. **【借自 `VoidDel/XiaoxinPad-Pro-GT13-macOS` `669f24b` + `8971751` + `fa92081`】联想 HQ 电池遥测（`v5.58`）**
   - **问题（现象与根因）**：旧版 `ZhiyuPower` 缺少联想电池健康度（SOH）、总输入电流与 PD PPS 识别。
   - **解决（方法）**：回迁 `PbmLayoutLenovo = 3` 与 `PBM_OP_HQ_GET = 0x60u` 到 `BatteryBattmgr.{h,c}` / `PowerSource.cpp` / `ZhiyuPower.cpp`，保留 `ZhiyuChargeLimit` 白名单 `0x31 prop=10` 不变。
   - **更新（结果与验证状态）**：平板 `ioreg -r -c ZhiyuPower -d 1` 实测命中 `"BatterySOHPercent" = 100`、`"IBUSTotalMA" = 1172` —— **已验证**。

4. **【小新 GT13 独有整合】`boot-args` 精简 + 串口全链路降噪（`v5.59 ~ v5.60`）**
   - **问题（现象与根因）**：`m3_kernel_args` 加 `--extra-cmdline` 已达 `1012` 字节，贴近 `1024` 硬上限且 `launchd` 日志尾部截断；同时 `Sm8750Dwc3`、`Sm8750Wifi` 与 `Sm8750Wifi80211` 开机高频流水账将串口日志堆至 `489 KB` / `4,807` 行。
   - **解决（方法）**：将 `sm8750-wifi-{iova,native-boot,phy,country}` 与 `sm8750-gpu-boost` 收进驱动默认值（仍支持覆盖），`board.toml` 移除冗余项；静音 `Dwc3Gadget.h` per-EP 高频事件、`Sm8750Wifi.cpp` 逐条寄存器 `write`、`Sm8750Wifi80211.h` 逐次 `selector` 打印并下调 `IOUC failure` / `SIOCGIFMEDIA` 提示上限。
   - **更新（结果与验证状态）**：已正式固化至活动槽 **`boot_a`**（AVB `SHA256_RSA4096`，SHA-256 `be131f7612e8412caa6896db68a473494c92c7b2f3b9e414e20b80c69c8d4c5c`）；`boot-args` **`1012 → 872` B**（不再截断，留出 `152` B 余量），冷启串口日志 **`489 KB / 4,807 行 → 262 KB / 2,694 行`**（`Sm8750Dwc3` `526 → 108`、`Sm8750Wifi write` `95 → 0`、`Sm8750Wifi80211` `219 → 83`），`domain is CN`、`step 714: associated`、`the PHY HE`、`ZhiyuChargeLimit: enabled`、零 panic / 零 `Denying core dump` —— **已验证**。

5. **【小新用户态】`foxshuoControl.app` 快捷开关与 Deskflow `#10471` 崩溃修复**
   - **Deskflow 崩溃**：平板 `~/Library/Logs/DiagnosticReports/deskflow-core-*.ips` 确认撞上 `deskflow/deskflow#10471`（后台线程调用 `HIToolbox` 输入法 API 触发 `SIGTRAP`）；在 `~/Library/Deskflow/Deskflow.conf` 添加 `[client] languageSync=false` 后恢复稳定连接。
   - **`foxshuoControl.app`（随 Release `v1.2.0` 发布）**：新增「**Wi-Fi：低延迟 / 省电**」（`sysctl machdep.sm8750_wifi_ps`）与「**AirPlay 扩展屏**」（`com.apple.controlcenter AirPlayRecieverEnabled`）快捷开关。

### 2027-01-01 晚（固化升级 `TurnipMetal v1.3.0` / `GpuAbiVersion = 3` 至 `boot_a`）

1. **【借自 `yzddmr6/TurnipMetal v1.3.0` + `onepluspad-2pro-macos v1.3.0`｜TB378FC 成对升级避坑】`macOS 27.3.1 (26C91)` 正式合入 `TurnipMetal v1.3.0`**
   - **升级收益**：支持 Apple 4–7、Metal 3 与 Mac Catalyst 1/2，新增 MetalFX 时域超分，广色域重绘跳过多余格式转换（Flutter GPU 单帧耗时 `5.3 → 2.9 ms`），大型 `switch` 着色器编译快 70%，修复渐变模糊 GPU 缺页（`#89`），共享事件改用系统 `IOSurfaceSharedEvent`。
   - **踩坑与解决方案**：① `v1.3.0` 将 **`GpuAbiVersion` 由 `2` 升至 `3`**（`0x41330002 → 0x41330003`），单换用户态 `bundle` 报 `Adreno Metal: no device in WindowServer`；② 同步从 `onepluspad-2pro-macos v1.3.0` 替换 **14 个**匹配的 `Sm8750Gpu` 内核对象（9 个 `Gpu*.o` + `Adreno830Start.o` + `Sm8750GpuPublished.o` + `A830Dcvs.o` + `A830PowerState.o` + `A830Rings.o`），保留小新 `Sm8750Gpu.o` 避开 `AppleM2ScalerCSCDriver` 冲突后，`collection.py` 重链一次通过（`raw_kc = 0x6d90000`）；③ 零刷机 `zhiyu-v2` 重打包同步更新 **`ARM64_image_size`** 与 Android `SHA-1` 防止 ABL 截断 `trustcache`；④ `Project` 卷改用 `mkapfs -L Project -u 5E1D2B7C-93A4-4F06-8C2E-6B0F4D9A71C3` 精确保留固定卷 UUID（避免 `status 2`），体积仅 `+16 KiB`（`boot_a` 留余 `2.03 MiB`）。
   - **冷启验收**：`boot_a`（`96.00 MiB` AVB `SHA256_RSA4096`，`boot_b` 未动）独立冷启全绿：`project image: /dev/disk1s1, stage 5, 12 views, 0 refused, status 0`、`gpu dcvs: ceiling 1100 MHz`、`stage 15 (running)`、双 `v1.3.0` CDHash 校验 `status=0`、`WindowServer=1 loginwindow=1 Dock=1 Finder=1 console_user=501`、`ERHAI-STATE settled`（零崩溃 / 零 panic）。

### 2026-12-30 晚 ~ 2026-12-31（`v5.3-pr26` 固化、红拖影破案、卡顿精确定位与 `TurnipMetal#60`、`zhiyu-dsp v2.7` 休眠修复）

1. **【触控 SE-DMA 思路借自 Y700 四代 + 小新 SMMU CB3 适配 / 热调度借自一加 `6b110080` / 显存池借自 `TurnipMetal PR #26`】`v5.3 → v5.3-pr26` 正式固化（触控提速 9.2× + 固定时序修 144Hz 崩溃 + 15s 显存池）**
   - **问题（现象与根因）**：① `ZhiyuTouch` 旧版 bit-bang SPI 单次读取耗时 `1376 us`（max `3452 us`），手指滚动网页被锁死在 `50.7~59.7 fps`；② 此前误报 VRR 范围的补丁导致切换 144 Hz 崩溃重启；③ `TurnipMetal` 旧版 `memoryless` 显存池仅空闲保留 `2 s`，停顿后重绘易触发重建尖峰。
   - **解决（方法）**：① 为 `ZhiyuTouch` 移植落地 QUP1 SE4 硬件 GENI SE-DMA（9.6 MHz，独立 Stage-1 SMMU CB3 `smr=0x800000a3`，失败自动回退 bit-bang）；② `ZhiyuDisplay` 恢复上游固定时序契约（`min = max = 0x2222222`）；③ `Sm8750Thermal` 合入一加 `6b110080`（被抢占线程保留 `UTIL_EST`）；④ 本机编译合入 `TurnipMetal PR #26`（`memoryless` 池 `2s → 15s` + 压力回收）重打 `Project` APFS 卷并将新 CDHash 写入 `final.trustcache`（6→7 模块）。
   - **更新（结果与验证状态）**：固化至 `boot_b`（极简液态玻璃双系统 AVB `SHA256_RSA4096`）与 `boot_a`（纯 macOS 备份），独立冷启 `17.1s` 串口全绿 0 panic；触控 SPI 均值 **`1376 → 149 us`**（-89.2%，`0` 失败）、开机触控固件快 10.2×、桌面拖窗口实测 **`109.2~114.2 fps`**（96% 满帧），经 `ZhiyuRefresh` 切真 144 Hz 不再崩溃 —— **待复核（已实测）**。

2. **【小新 GT13 独有全链路取证与对比实测｜`PR #4` 来自 `yzddmr6/TurnipMetal#4`】白底黑字红拖影破案 + `3504×2190` 卡顿精确定位与上游 Issue 反馈**
   - **问题（现象与根因）**：同机原厂 Android 无红影无卡顿，而 macOS 27.3 滑动白底黑字有明显红拖影且存在高刷微卡顿。
   - **解决（方法）**：① 解包逐字节核对本机原厂 `dtbo_b`、`vendor_boot_b`（`msm_drm.ko` 8 张 `AW99706B` 寄存器表）与 `vendor_b`（QDCM JSON），彻底排除隐藏 Overdrive 或背光初始化差异；② 实机逐项排除 CPU 锁最高频、字体平滑、ICC 描述文件、降低透明度与冷唤醒重发面板序列，最终定位**同时关闭「夜览（Night Shift）」与「原彩（True Tone）」后红拖影完全消失**（开启任一项即触发 `DpuUcsc` 暖色温矩阵，在 CSOT NT36526 KSF 广色域 LCD 上突出红通道）；③ 144 Hz `zhiyu_trace` 定位真实掉帧点在 WindowServer `Sub`（`rAF=143.4 Hz`，DPU `404→404` 零丢帧，但 `GpuFrame work_us p50=3225 us, max=4074 us` 逼近周期上限）；④ 免刷单测上游 `TurnipMetal PR #4`（UBWC fast-clear，不动分区），对比发现虽降低 `work_us p50`（`2632 → 1974 / 2419 us`），但重帧 **`p95` 从 `4684 us` 恶化至 `6703 us`（max `6796 us`，第 2 轮 `5667 / 5756 us`）**、**GPU 频率封顶 `734 MHz`**（基线 `160~1100 MHz`）、**`Sub_iv p50` 从 `7.0 ms` 锁回 `16.62 / 16.56 ms`（60 Hz）**。
   - **更新（结果与验证状态）**：红拖影已彻底破案（日常关夜览+原彩即可零红影）；`PR #4` 因长尾退化与锁 60 Hz 暂不合入固化，已将完整脱敏数据与排障记录提交至 **[`yzddmr6/TurnipMetal#60`](https://github.com/yzddmr6/TurnipMetal/issues/60)** 请教是否须与 `PR #29 / #36` 配套及 DCVS 频率 floor —— **红拖影已破案；卡顿已精确定位待上游联动**。

3. **【小新纯原创｜借用开源 `BlackHole 2ch` 路由】`zhiyu-dsp v2.7` 两级静音自动休眠与锁屏待机高功耗修复**
   - **问题（现象与根因）**：底层实证已启用真 `s2idle state=3`（GPU/UFS/DPU/Wi-Fi 均进入深度省电），但锁屏待机功耗偏高；定位根因为用户态 `zhiyu-dsp` 常驻音频流使 `coreaudiod` 持 `PreventUserIdleSystemSleep` 锁，叠加 `powernap`/`tcpkeepalive` 致 27 分钟高频 RTC 唤醒 147 次。
   - **解决（方法）**：保留 `v2.5.6` 全部音质参数升级 `zhiyu-dsp` 至 `v2.7`，静音 1s / 无音频 3s 自动停硬件扬声器与功放、4s 无客户端自动释放 `BlackHole` 进 0% CPU 休眠并清除 `coreaudiod` 休眠锁，有声毫秒级唤醒；平板执行 `pmset -a powernap 0 tcpkeepalive 0 ttyskeepawake 0 proximitywake 0`。
   - **更新（结果与验证状态）**：已热更新上线、播放唤醒正常，2026-12-31 实测锁屏待机 **一晚上掉电约 `2%`** —— **已验证**。

---

### 2026-12-30（液态玻璃双系统选单、v5 → v5.2 上游精华合入、`sysfix`、`zhiyu-dsp v2.5.6` 与双摄状态纠偏）

1. **【小新独创｜入口思路借自一加 `stage0.c`】免电脑 B 槽 Stage 0「极简液态玻璃」开机双系统选单（含蓝黄定版与局部刷新优化）**
   - **问题（现象与根因）**：① 基线双系统切换依赖电脑执行 `fastboot set_active`，离线无法自选系统；② 最初尝试将无损还原的 A 槽 `.278` 内核与 macOS 合包免刷时，安卓分支卡开机 Logo，根因是本机现存安卓 `userdata` 与 B 槽 `.169` 版本绑定，A 槽 `.278` 内核无法直接挂载 `.169` 数据；③ 首版选单落地 B 槽后，按音量键切换卡片出现整页刷新撕裂感，底部进度条与倒计时文字刷新存在闪烁。
   - **解决（方法）**：改在 **B 槽** 合包原厂 `.169` `boot_b` 内核 + 零重定位 `stage0_bento_zhiyu`（`7704 B`，只读 SPMI v7 `PON` / `PM8550 GPIO6`，支持关机充电/Recovery 自动进安卓与 18s 看门狗）+ CoreGraphics 渲染的蓝/琥珀黄液态玻璃双帧 + 2 MiB 对齐的最新 macOS 引导镜像，并用 `avbtool.py add_hash_footer`（`SHA256_RSA4096`）正式封装；移除底部进度条槽改为每秒单遍覆盖 `32×48` 几何纯数字并采样底图渐变消除闪烁，再按像素级 Diff 包围盒（真实变化仅占全屏 **6.87%**）改为局部刷新 `blit_rgb565_2x_rect(536, 436, 1200, 692)`。
   - **更新（结果与验证状态）**：定版镜像刷入 `boot_b`（活跃槽 `b`；`boot_a` 同步保留纯 macOS 引导，原厂 `boot_b` 离线留存可无损还原）；实测离线冷启 24.7s 串口全绿进 macOS 27.3 及按键切回原厂 Android 16，切换无整页闪烁 —— **待复核（已实测）**。

2. **【借自一加 `v1.1.0`｜轻度板级适配】v5 — 锁屏/桌面共用拆分触控软键盘（`ErhaiTouchKeyboard.app` + `erhai-osk`）**
   - **问题（现象与根因）**：旧版 `EldenKeyboard.app` 仅覆盖桌面场景，不支持锁屏/登录页共用与 13 寸横屏拆分，横屏双手输入不便；直接部署新版键盘守护进程时若不写入内核 `TrustCache` 白名单，会被系统签名策略拦截导致登录页无法拉起。
   - **解决（方法）**：参考一加 `v1.1.0` 编译适配小新的 `erhai-osk` 与 `ErhaiTouchKeyboard.app`（`arm64e`，默认无磁吸盖秒就位、忽略调试口 HID、预对接 `ZhiyuButtons`），将 `final.trustcache` 从 5 扩至 6 模块收录其 CDHash，并在平板卸载旧版 `EldenKeyboard.app` 及自启项。
   - **更新（结果与验证状态）**：随 v5–v5.2 固化至 `boot_a`/`boot_b`，实现锁屏/登录页与桌面共用同一原生触控键盘并支持横屏长按收起键左右拆分；免刷与冷启串口通过，长测兼容性待观察 —— **待复核（已实测）**。

3. **【借自一加 `v1.0.0`~`v1.1.0`｜叠加本机 `ps=0`】v5 + v5.1 — Wi-Fi 稳态与原生 AirDrop 深度修复（去 120s 扫频 / AWDL 调度 / `en0` 父接口 / `HiddenInterface` / RX 链修复）**
   - **问题（现象与根因）**：① 已连 Wi-Fi 每 120 秒出现约 3 秒周期性卡顿，根因是驱动在已关联状态下仍定时全频后台扫频切离信道；② 开启 AirDrop 时 5 GHz Wi-Fi 每 205 ms 停顿 105 ms，根因是 `awdl0` 死占 5 GHz 信道迫使固件时分切频；③ `wifip2pd` 空闲重启后 AirDrop 失效并拖慢 `mDNSResponder` 解析 30 秒超时，根因是影子接口 `Sm8750AirLinkInfra` 无 BSD 网卡导致 `getVIRTUAL_IF_PARENT` 返回空名称、`wifip2pd` 认不出父接口 `en0`；④ 局域网设备发现异常，根因是 `configd` 把 `awdl0` 误当第二 Wi-Fi 配地址导致 `mDNSResponder` 自问自答；⑤ 重排单元丢弃超长多缓冲帧时只归还首块链表造成缓冲泄漏，且 32 位字节计数超过 4 GiB 回绕被误判重启导致速率归零。
   - **解决（方法）**：保持 `ps=0` 防断网，真实编入一加 `d86c31cb`（已连接禁 120s 扫频）、`6c62c82c`（AWDL 随系统信道调度并在空闲时错开当前 Wi-Fi 频段）、`67acb65c`（建 `awdl0` 时临时借用 `en0` 的 `ifnet` 上报父接口）、`c2646ec6`（为 `awdl0` 设 `HiddenInterface=true`）、`25c95c6e`/`688ca69e`/`d9254280`（RX 错误环止步、多缓冲整链归还、64 位字节计数），平板端配 `PINPairingAirDrop=false` 并放行 `awdl0`。
   - **更新（结果与验证状态）**：固化至 v5.1/v5.2 `boot_a`/`boot_b`，实测双向 AirDrop 可互传、无 AWDL 跳频时 Wi-Fi 下行最高达 548 Mbps；抓包显示 AWDL 活跃期速率仍存在波动，需长测复核 —— **待复核（已实测）**。

4. **【借自一加 `v1.1.0`】v5 — 鼠标指针解耦 + GPU 视频低频省电 + 低电量 GPU 上限 607 MHz**
   - **问题（现象与根因）**：① GPU 满载时鼠标指针卡顿掉帧（高负载延迟可达 ~275 ms），根因是显示拷贝线程无限等待 GPU 桌面帧完成，指针更新被迫排队；② 播 60 fps 视频时 GPU 长期飙至 ≥967 MHz 发热耗电，根因是旧 `A830Governor` 要求连续 8 帧视频才降频，穿插任意 1 帧 UI 绘制就清零重算；③ 低电量模式桌面掉帧（90 Hz 实测仅 54 fps），根因是旧上限锁死 `342 MHz`（单帧桌面需 11.7 ms，超出刷新周期）。
   - **解决（方法）**：合入一加 `d3420119`（拷贝线程在刷新前 1 ms 截止等待，纯指针移动/换图越过等待帧先行叠加到面板）、`3b47a26e`/`c457af4a`（改进 `A830Governor`/`A830Dcvs` 区分 CPU 等待任务、视频流与动画，单帧 UI 不再清零视频计数）、`67ddc545`（`Sm8750Policy` 将低电量 GPU 上限由 `342 MHz` 提至 `607 MHz`）。
   - **更新（结果与验证状态）**：固化至 v5/v5.2 `boot_a`/`boot_b`，冷启串口实证 `hw-cursor=1` 与 `Power Saver GPU ceiling 607 MHz`；实际视频功耗与低电量续航对比待测 —— **待复核（已实测）**。

5. **【借自一加 `v1.1.0`｜移植至 `ZhiyuButtons`】v5.1 — 物理按键组合截屏与音量键随旋屏自动对调（`ZhiyuButtons`）**
   - **问题（现象与根因）**：无外接键盘时缺乏快捷截屏方式；且平板旋屏后物理音量键仍按固定 HID 键值上报，导致「音量+」位于左侧或下方，与视觉方向相反。
   - **解决（方法）**：在 `ZhiyuButtons` 合入一加 `eab7b85c`/`99331e48`/`99d2b9a1`（新增 `KeyCombo.h`）：150 ms 内同按电源+音量减键拦截单键并触发 `ErhaiTouchKeyboard` 发送 `Shift+Command+3` 截屏；新按音量键时读取触控旋转角动态对调键值并在重叠按压期间锁存。
   - **更新（结果与验证状态）**：固化至 v5.1/v5.2 `boot_a`/`boot_b`，维护者实测物理截屏可用，但缺音量键旋屏对调与截屏独立实测日志 —— **待复核（已实测）**。

6. **【借自一加 `v1.1.0`】v5.2 — 原彩/夜览线性光计算（`DpuUcsc`）与 USB-C 控制器恢复防卡死（`Dwc3Gadget`）**
   - **问题（现象与根因）**：① 开原彩/夜览时纯色偏色、渐变出现色带，且原彩渐变 5 秒会刷屏数百条日志——根因是 macOS 下发的是线性光矩阵，旧驱动直接套用到 gamma 空间的 DPU PCC 模块且每步微调都打日志；② USB-C 设备控制器偶发挂死失联且不再自愈——根因是 `CMD_STARTTRANSFER` 失败时无条件发旧资源 `ENDTRANSFER` 并误清 `ep.busy`，且恢复流程重置后就清空挂起标记，若后续步骤失败将不再重试。
   - **解决（方法）**：合入一加 `119e52ff`/`80c0c3d9`/`ab1b60ab`（将原彩/夜览矩阵迁至每条管线硬件 UCSC 模块完成 de-gamma 2.2 → 半浮点矩阵 → re-gamma 2.2 线性光计算，仅开关变化时记日志）与 `e87f1387`/`7035e4c4`（`CMD_STARTTRANSFER` 失败跳过无效 `endXfer()`、超时保持 `busy`，且恢复后半段失败时保留挂起标记确保 1s 自动重试）。
   - **更新（结果与验证状态）**：固化至 v5.2 `boot_a`/`boot_b`，冷启串口实证 `night shift` 路由与 `Sm8750Dwc3: controller recovery` 就绪，原彩/夜览色准观感与 USB 异常恢复边界待复测 —— **待复核（已实测）**。

7. **【借自一加 `v1.1.0`】系统级偏好修复合集（`sysfix`：AirPlay / 屏幕共享 / BLE MTU / Apple Music）**
   - **问题（现象与根因）**：① AirPlay 无线镜像/扩展到 Mac 黑屏（根因：高通不支持 HEVC 4:4:4 且默认 AVConference 路径不兼容）；② macOS 屏幕共享黑屏（根因：默认高性能编码通道不兼容）；③ 蓝牙外设 HID 描述符偶发截断（根因：默认 BLE GATT MTU 过小）；④ Apple Music 默认 HLS 流播放异常。
   - **解决（方法）**：参考一加 `v1.1.0` 通过 `sysfix` 一次性写入 `AVConferenceBasedScreenMirroring=0`、`senderSupports4k60444=0`、`wirelessdisplay_encoder_codec_type=avc1`、`preventHighPerformanceConnections=true`、`GATT/MTU=512`、`noHLS=true`、`PINPairingAirDrop=false`。
   - **更新（结果与验证状态）**：配置全部写入平板；AirPlay 1080p 无线副屏此前已有可用反馈，屏幕共享 / Apple Music / BLE MTU 尚缺真机专项实测日志 —— **待复核（已配置）**。

8. **【小新纯原创｜借用开源 `BlackHole 2ch` 路由】自研外放实时 DSP 音效引擎迭代定版（`zhiyu-dsp v2.5 → v2.5.6`）**
   - **问题（现象与根因）**：v2.5 上线后实听暴露两处问题：① 音量条前 50% 变化过小、后半段猛增；② 70%–100% 高音量播重鼓点时超薄扬声器振膜仍出现「动次打次」削波与呲呲破音。根因是固定增益曲线不贴合人耳响度感知，且高音量下固定 `+11.2 dB` 低音增益与过高限幅阈值顶爆振膜行程。
   - **解决（方法）**：经 `v2.7.1` → `v2.5.3` → `v2.5.4` → `v2.5.5` 多轮调校与全档位数学仿真定版 `v2.5.6`：保护高通提至 `92 Hz`、增加 50%–100% 动态自适应低音回落（`+11.2 dB` 平滑收敛至 `+3.7 dB`）、增加 0%–75% 温和前置提亮（25% 峰值 `+7.2 dB`、80%–100% 归 `0 dB` 零顶爆零底噪）及 `-3.2 dB` 硬限幅。
   - **更新（结果与验证状态）**：0%–100% 逐档仿真验算 3/3 PASS 并已热更新部署至平板（可随时切回原生 `Speaker` 对比），缺独立客观音频实测日志 —— **待复核（已部署/仿真验算）**。

9. **【本机实测运维记录】双摄固化状态纠偏与刷新率手动切换崩溃避坑记录**
   - **问题（现象与根因）**：① 旧版文档误写「`boot_a` 仅含前摄」，根因是 12-29 18:55 双摄刷入 `boot_a` 后文档未同步；② 实测在「系统设置 → 显示器」手动切换刷新率触发显示驱动崩溃重启，根因待定位（与 DPU 面板模式切换时序相关）。
   - **解决（方法）**：核对串口日志修正双摄固化时间线并如实保留桌面未验证标注；暂缓使用 `ZhiyuRefresh.app`，文档显眼提示保持默认 `120 Hz` 勿手动切换。
   - **更新（结果与验证状态）**：文档与实机现状完全对齐；双摄桌面切换为 **待复核（未验证）**，手动切刷新率为 **已知问题**。

---

### 2026-12-28 ~ 2026-12-29（基线刷机、阶段三双系统验收与阶段四前期更新）

1. **【小新工程闭环｜借用开源 TrebleDroid GSI】Bootloader 解锁与零修改全量原厂备份（DSU GSI Root）**
   - **问题（现象与根因）**：① 官方解锁入口选错类目校验失败，海外邮箱拦截二进制解锁附件；② 公开网络无 `TB378FC` 签名 9008 Firehose 救砖文件，且解锁后普通 `adb shell` 读分区报 `Permission denied`、ABL `fastboot` 与用户态 `fastbootd` 均禁 `fetch`、官方 OTA 包内分区全为 `BROTLI_BSDIFF` 差分，无法直接备份完整原厂分区。
   - **解决（方法）**：核对平板类目并改用官方邮件内 CDN 直链完成解锁；通过 DSU 临时启动 TrebleDroid Android 16 GSI 获取临时 `adb root`，零修改原厂分区完成 9 个关键分区与全盘 GPT 备份及双边 SHA-256 校验，随后 `gsi_tool disable` 无痕退回。
   - **更新（结果与验证状态）**：离线归档完整原厂备份（含原厂 `boot_b`）与全盘 GPT，确立 Fastboot 防变砖底线 —— **已验证**。

2. **【小新独有版本适配】原厂 `.169` / `.278` 固件硬编码哈希适配与跨槽验签核查**
   - **问题（现象与根因）**：直接复用上游 `.252` 预编译 kext 搭配本机 `.169` 固件时，GPU 与视频硬解报 `kIOReturnBadMedia` / `kErrFwPin` 拒载；根因是 `gen80000_zap.mbn` 与 `vpu35_4v.mbn` 两个 OEM 签名固件哈希与 `.252` 不同，且上游在源码与构建脚本存在 4 处强硬编码校验；另需排除 A 槽（`.278`）空分区进 EDL 或 TZ 跨槽拒签风险。
   - **解决（方法）**：同步将全部硬编码校验哈希更新为本机固件哈希并重编 `Sm8750Gpu`/`Sm8750Video`/`Sm8750VideoService.bundle`；在 DSU GSI 只读比对 36 对 A/B 分区并提取 A 槽 `zap`/`vpu`/Wi-Fi 固件逐字节核验，证实 A 槽 0 空分区且与 `.169` 100% 一致。
   - **更新（结果与验证状态）**：GPU `stage 15 (running)`（1100 MHz）与 VPU 3.5（4K 10-bit HEVC 硬解）跨槽零拒载点亮 —— **已验证**。

3. **【小新工程闭环】方案 B 128 GiB 双系统分区与 DSU 流式直写（绕过原厂 `fastbootd` 拒开 `macos`）**
   - **问题（现象与根因）**：划好 `entry 19 macos`（`0x2079DFB000`）后进入原厂用户态 `fastbootd` 刷写 20.88 GiB 系统盘时报错 `Could not open partition`；根因是原厂 Android `fastbootd` 的 SELinux / `fstab` 策略不允许打开自定义命名的 `macos` 物理分区。
   - **解决（方法）**：在 DSU GSI Root 下用 `sgdisk` 严保 `entry 1..17` 不动、将 `entry 18 userdata` 缩为 80 GiB、新建 `entry 19 macos`（129.90 GiB，Apple APFS GUID）；编写流式脚本跳过 `DONT_CARE` 块、分 21 批校验 SHA-256 后经 `dd` 直写 `/dev/block/by-name/macos`，最后写头部并做 11 点读回校验；先 `fastboot boot` 免刷验证进桌面，再仅刷 `boot_a` 保留 `boot_b` 实测 A/B 互切。
   - **更新（结果与验证状态）**：落地 128 GiB macOS 27.3（`26C62`，系统显示 136 GB）+ 80 GiB 原厂 ZUXOS 双系统基线，独立冷启 ~55s 进桌面，A/B 互切往返通过 —— **已验证**。

4. **【工程环境｜基于 `zhiyu-macos` `build-zhiyu.py` + 开源 `OrbStack`】本地 18 秒自编译流水线（Apple Silicon Mac + OrbStack）**
   - **问题（现象与根因）**：依赖外部云端构建镜像迭代周期长，阶段四驱动排障需要高频本地编译与免刷验证。
   - **解决（方法）**：部署 OrbStack Ubuntu 24.04 ARM64 虚拟机并复用已验证种子、`final.trustcache`、`zhiyu.adt` 与 `.169` 哈希补丁，打通本地 `build-zhiyu.py`。
   - **更新（结果与验证状态）**：18 秒产出免刷 `zhiyu-v2.img` 与固化 `zhiyu-boot-v4.img`，全程不动 128 GiB 系统盘 —— **已验证**。

5. **【借自 Y700 四代｜适配 3504×2190 面板】液态玻璃触控锁屏（`EldenUnlock`）+ 免权限虚拟键盘 HID（`ZhiyuTouch`）**
   - **问题（现象与根因）**：平板脱离电脑后锁屏页无法调出软键盘输密码，根因是 macOS 锁屏/登录页拦截第三方无障碍软件模拟输入。
   - **解决（方法）**：在内核 `ZhiyuTouch` 注入免权限 `EldenVirtualKbdHID (0x4b42)` 与零 TCC 控制口（`0x4b43`），移植适配 `3504×2190` 面板的 `EldenUnlock` 触控锁屏与接管守护并通过 5 套 ASan+UBSan 单测。
   - **更新（结果与验证状态）**：固化进 `boot_a`，脱离电脑独立 PIN / 手势锁屏解锁通过 —— **已验证**。

6. **【借自一加 `3d363530`】SCM 防睡死补丁（`3d363530`）**
   - **问题（现象与根因）**：SM8750 开机约 1/40 概率出现 CPU 丢失或睡死，根因是核心首次进 PSCI 休眠撞上 DSP 鉴权等 2 ms 连续安全世界调用后无法被定时器/中断唤醒。
   - **解决（方法）**：合入一加 `3d363530` 更新两份 `Sm8750ScmLock.h`，安全调用期间持退出延迟锁阻止 CPU 进休眠，并重编 GPU/视频/ADSP 驱动。
   - **更新（结果与验证状态）**：固化进 `boot_a`，基础充电、休眠唤醒与防睡死通过 —— **已验证**。

7. **【底座借自 Y700 四代｜BH201 4 mA/跳 `CMD6`/256 KiB 为小新独有】内置 TF 卡槽高速读写（`EldenSdhc` 适配 BayHub BH201）**
   - **问题（现象与根因）**：初期移植出现冷启 `step=read0` 失败及 4-bit 写入 `Data CRC Error (0x208000)`；根因是小新 BayHub BH201 在无 DLL 调谐时收 50 MHz `CMD6` 必触发 `0x208000`，且 6/16 mA 驱动强度在走线上振铃，同时 `ldob8` 为后摄电源不可触碰。
   - **解决（方法）**：只控 `ldob9` 不动 `ldob8`、开 `0x260` bit24 外部反馈时钟、`GPIO55` 检卡、禁发 BH201 配置与 `CMD6`、驱动强度回调原厂 **4 mA**、单次传输扩至 **256 KiB** + 32-bit 展开 PIO。
   - **更新（结果与验证状态）**：固化进 `boot_a`/`boot_b`，冷启 0.1s 稳挂 4-bit 25 MHz，维护者实测 APFS 读写 **~10 MB/s**、0 I/O 报错 —— **待复核（已实测）**。

8. **【架构参考 Y700 四代｜9.4 A 校准与涓流覆盖修复为小新独有】80% 限充 / 40–60% / 纯旁路供电（`ZhiyuCharge`）**
   - **问题（现象与根因）**：长期插电电池满电老化，且不可照搬 Y700 的 `13 A` 上限；另发现满电 2 A 涓流会误覆盖恢复电流上限。
   - **解决（方法）**：实读 `ioreg` 校准小新原厂 `9.4 A` 上限，白名单放行高通 `battmgr` `prop=10` 指令，修复满电涓流覆盖边界，带 10% 低电/45℃ 过温/关机断链保护及菜单栏工具。
   - **更新（结果与验证状态）**：固化进 `boot_a`/`boot_b`，串口实证菜单栏切纯旁路生效，长期循环待测 —— **待复核（已实测）**。

9. **【底座借自一加/Y700｜2 参数 RPMh ABI 与 `kConfig2Wide` 为小新适配】USB-C 10Gbps 主机模式 + Type-C 4K 60Hz 外接屏（DP）+ 防深睡保护**
   - **问题（现象与根因）**：初版移植 DP 报 `PLL rail` 错（根因：`sm8750_rpmh_proxy_arc` 与 zhiyu 2 参数 ABI 不匹配）、4K 60Hz 帧率腰斩黑屏（根因：`DpuOutput.h` 未开 widebus `kConfig2Wide`）、接扩展坞息屏易进深睡。
   - **解决（方法）**：按原厂 `dtbo_b` 实锤 `i2c3@0x0e` + `GPIO 61`、`LM4/LM5` 空闲，适配 2 参数 RPMh ABI、开启 `kConfig2Wide` widebus 并合入防深睡锁（0 字节 `boot-args`）。
   - **更新（结果与验证状态）**：固化进 `boot_a`/`boot_b`，维护者实测点亮 KOIOS K2718UD `3840×2160 @ 60Hz` + 4K 10-bit HEVC 硬解，拔线热回收正常（USB 外设读写未验证） —— **待复核（已实测）**。

10. **【底座借自一加/Y700｜默认 `ps=0` 防断网为小新定位】Wi-Fi 7 首轮断网排查与提速（`ps=0` + 接收环修复 + 单簇直拷）**
    - **问题（现象与根因）**：日常偶发断网（`in 0 kbit/s`）及跨屏鼠标 53 ms 抖动，且中科大测速仅 0.6–4 Mbps；定位根因为 WCN7860 固件 `ps=1` 导致下行失聪断网、RX 错误环越空槽读取风险，且对照 Mac 同刻测速证实中科大晚高峰慢系跨省线路拥堵（同刻局域网 271 Mbps、Cloudflare 67 Mbps）。
    - **解决（方法）**：将内核默认 `sm8750-wifi-ps` 改 `0`、恢复满血 `phy=3`/`rxba=3`，合入 `25c95c6e` RX 错误环止步与 Y700 单簇直拷（次日 v5/v5.1 继续根治 AWDL 与 120s 扫频）。
    - **更新（结果与验证状态）**：固化进 `boot_a`，消除 `ps=1` 断网与 53 ms 抖动，网关延迟 ~2.5 ms 0% 丢包 —— **待复核（已实测）**。

11. **【ISP/扩展底座借自一加/Y700｜`OV13B10`/`GC08A8` 纯 SPMI 驱动与正立修复为小新独有】前后双摄像头（`GC08A8` + `OV13B10`）30fps 驱动与系统扩展**
    - **问题（现象与根因）**：无摄像头驱动，且后摄型号与供电架构均不同于 Y700（小新无外置 WL2868C）；初版 ISP 存在前摄倒置与暗角表空指针风险，扩展未入 `TrustCache` 被拒载。
    - **解决（方法）**：原厂 DTBO + 只读 I2C 探明前摄 `GC08A8`（`CSIPHY1`）与后摄 `OV13B10`（`CSIPHY5`）均走纯高通 SPMI PMIC 按需供电（共享 CSIPHY 轨 ON-only 不干扰 Wi-Fi），补齐寄存器与 `24 MiB` 双缓冲、修 `rotate180=0` 与空指针，将扩展 CDHash 合入 `final.trustcache`（4→5 模块）。
    - **更新（结果与验证状态）**：免刷 QuickTime 双摄 30fps 预览与切换正常（后摄定焦），12-29 18:55 刷入 `boot_a` 并沿用至 12-30 `boot_a`/`boot_b`（冷启串口就绪），但**重启进桌面双摄尚未实测验证** —— **待复核（桌面未验证）**。

12. **【旋屏借自一加 / 跨屏用开源 `Deskflow`（无界面直连为本机方案） / DSP 为小新原创】重力自动旋屏（`sm8750-rotated`）、跨屏键鼠（`Deskflow v1.27.0`）与外放 DSP 初版（`zhiyu-dsp v2.5`）**
    - **问题（现象与根因）**：① macOS 桌面无重力旋屏服务；② 苹果原生通用控制受非苹果硬件证书拦截不可用，且平板端 `Deskflow` Qt6 GUI 静默退出、Mac 多网卡易断连；③ 四扬声器硬件正常但缺安卓闭源杜比 DSP 显得单薄，`eqMac` 免费版仅静态 EQ 易破音。
    - **解决（方法）**：① 编译一加 `Sm8750Rotate` 为 `arm64e` 全局 LaunchAgent；② 平板改用无界面 `deskflow-core client` + LaunchAgent 固定局域网 IP 连接 Mac 服务端；③ 用 `BlackHole 2ch` + 自研 C++ `zhiyu-dsp v2.5`（次日升级至 `v2.5.6`）。
    - **更新（结果与验证状态）**：三项均已部署并开机自启，维护者实测旋屏/跨屏/音效可用，均缺独立专项测试日志 —— **待复核（无独立日志）**。

</details>

---

## 后续维护路线图

**现役系统基线**：**macOS 27.3.1（`26C91`）** + 原厂 ZUXOS `2.0.10.278` 双系统（`boot_a` 已固化 `v1.3.0`，含 `TurnipMetal v1.3.0` / `GpuAbiVersion = 3`，全套 24 个原生硬件驱动实机在线）。

- **持续迭代**：跟进上游 `TurnipMetal`、`VoidDel`、`onepluspad-2pro-macos` 与 `legion-y700-gen4-macos` 新进展，持续维护 `foxshuoControl` / `foxshuoCamera` / `foxshuoInstaller` / `stage0_boot` 开源源码；严禁点击系统设置官方 OTA。
- **P2（后续进阶探索）**：后摄自动对焦（AF）与色彩校准、USB-C 外设实插读写与 DP 音频、UFS WriteBooster 调优、后置闪光灯。

> 完整进度与待办拆解请见：[docs/状态与路线图.md](./docs/状态与路线图.md)。

---

## 求助社区 / 欢迎其他作者协作排查

以下 2 项已定位到明确边界、留存了完整实测数据，欢迎 SM8750 / macOS 社区作者指点或提 Issue / PR 协作：

1. **【高优先】固定 120 Hz（非 ProMotion）屏下 Chrome 与「系统设置」锁 60 Hz 滚动**
   - **已验证对比（`v5.3-pr26 + sm8750-gpu-boost=1`，固定 120 Hz，详见 [`TurnipMetal#60`](https://github.com/yzddmr6/TurnipMetal/issues/60#issuecomment-8242039317)）**：
     - Safari 滑网页：`347 / 346`（**~116 fps**，`Sub_iv p50 = 8.34 ms / Shown_iv p95 = 8.47 ms`，`6.86 Mcycles @ 832–1100 MHz`）
     - 桌面拖窗口：`326 / 325`（**~109 fps**，`Sub_iv p50 = 8.33 ms / p95 = 8.36 ms`，`1.46 Mcycles`）
     - Chrome 滑网页：`202 / 203`（~67 fps，`Sub_iv p50 = 16.55 ms / p95 = 25.00 ms`，`1.08 Mcycles`）
     - 系统设置滑动：`146 / 145`（~48 fps，`Sub_iv p50 = 16.57 ms / p95 = 41.79 ms`，`1.41 Mcycles @ 1100 MHz, 1.84 ms`）
   - **关键线索**：Chrome 与系统设置在**手指滑动、键盘方向键/空格、外接鼠标滚轮**下全部锁 60 Hz，已排除 `ZhiyuTouch` / `TouchNative.h` 与 GPU 算力瓶颈。
   - **求助方向**：是否有安全的 `NativeGopDisplay` / `ZhiyuDisplay` VRR/ProMotion 声明（如合法 `min=60, max=120` 且不触发异常切换崩溃）或 macOS 27.3 AppKit / SwiftUI / Chromium 120 Hz 滚动节拍解决方案？
2. **【中优先】开启原彩（True Tone）/ 夜览（Night Shift）时白底黑字仍泛红拖影**
   - 关闭两项后红拖影完全消失；代码审计发现开启任一项即启用 `DpuUcsc.h`（强制 `gamma 2.2`，且注释注明系数布局为 `inferred` 推断）。
   - **求助方向**：能否协助确认是 `UCSC v1.1` 寄存器/gamma 处理问题（可切 `DSPP PCC` 验证），还是 `CSOT NT36526` KSF 红粉广色域 LCD 在暖白底下的物理拖影？

---

## 致谢与上游项目

本项目完全建立在以下开源社区先驱的工作之上，在此向各位作者致以最高敬意：

1. **[PickaxeHit/zhiyu-macos](https://github.com/PickaxeHit/zhiyu-macos)**（及 [PickaxeHit/xnu-zhiyu](https://github.com/PickaxeHit/xnu-zhiyu)、[PickaxeHit/linux-zhiyu](https://github.com/PickaxeHit/linux-zhiyu)，当前 `v0.1.0`）
   —— 小新 Pro GT 13（`zhiyu` / `TB378FC`）原生 macOS 移植底子、零 UEFI 裸机 `shim/`、整机板级驱动与设备树来源。
2. **[chenyuhao0628/legion-y700-gen4-macos](https://github.com/chenyuhao0628/legion-y700-gen4-macos)**（Y700 四代，上游最新 `v1.0.2-elden`）
   —— 同为 SM8750P 平板平台，为本项目提供了内置 TF 卡 `EldenSdhc`、软键盘与触控锁屏 `EldenUnlock`、限充/旁路供电、Wi-Fi 单簇拷贝、防深睡与双摄移植的关键代码和思路参考。
3. **[yzddmr6/onepluspad-2pro-macos](https://github.com/yzddmr6/onepluspad-2pro-macos)**（一加 Pad 2 Pro，已跟进至 **`v1.3.0`**）与 **[yzddmr6/TurnipMetal](https://github.com/yzddmr6/TurnipMetal)**（独立 Metal 驱动仓，已升级至 **`v1.3.0`**，感谢 `@wuyi-levard`、`@cyq1017`、`@chentairan`、`@scmmm`、`@stmtc233`、`@ydog0654` 等贡献者）
   —— 骁龙 8 至尊版（SM8750）运行原生 macOS 的上游核心驱动基建（Adreno 830 / TurnipMetal `v1.3.0` Apple 4–7 & Metal 3 & MetalFX & 广色域优化 & `IOSurfaceSharedEvent` 及 `PR #26` 等优化、VPU 3.5、DPU 线性光/夜览、USB-C 主机/DP/恢复、Wi-Fi/AirDrop/蓝牙、共用拆分软键盘 `erhai-osk`、自动旋屏、物理按键、热调度与防睡死补丁等）。
4. **[VoidDel/XiaoxinPad-Pro-GT13-macOS](https://github.com/VoidDel/XiaoxinPad-Pro-GT13-macOS)**（`v1.2.0` / `26C91`）
   —— 提供了 `TB378FC` `26C91` 适配基线、原厂磁吸键盘 `ZhiyuKeyboard`、手电筒 `Sm8750Torch`、`OutputVolume` / `SpeakerRoute` 与联想 HQ 电池遥测参考。
5. 同时向 SM8750 原生 macOS 早期探索源头 **UniXNU（Leo Zhang / 小米平板 8 Pro）** 致敬。

> 再次重申：我们仅做整合、板级参数适配、问题定位与真机实测记录，绝不冒充原创驱动。

---

## 补充合规声明

1. **非商业与非官方声明**：本项目为个人技术实验与学习记录，与任何硬件厂商或操作系统厂商无关联。
2. **严禁传播受版权保护文件**：任何复现者均需从自有合法设备提取本机所需固件，切勿向公开网络上传原厂校准分区（如 `persist`）、专有固件或系统镜像。

交流 QQ 群：1087327934

