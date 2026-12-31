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
| `sdhc_202mhz/EldenSdhc.h` | 迁移自本地 `voiddel_26c91` / 参考 `VoidDel` & `Y700` | `202.0 MHz SDR104 + 64 位 ADMA2` + `CMD19` 调谐 TF 卡驱动 |
| `audio_dsp/zhiyu_dsp.cpp` + `v4.1_elastic_bass.conf` | 本地原创（路由借用开源 `BlackHole 2ch`） | `zhiyu-dsp v4.1` 弹性低音曲线与两级静音自动休眠 |
| `ZhiyuControl/*` | 本地原创 | 原生 Swift 菜单栏控制中心（刷新率、旋屏、键盘、手电筒、限充/旁路、Wi-Fi 低延迟/省电、AirPlay 扩展屏） |
| `patches/upstream-audit/op_4f6968e_awdl.patch` | 上游参考 | `yzddmr6/onepluspad-2pro-macos` commit `4f6968e` |
| `patches/upstream-audit/vd_c0d286e_camera.patch` | 上游参考（未合入） | `VoidDel/XiaoxinPad-Pro-GT13-macOS` commit `c0d286e` |
