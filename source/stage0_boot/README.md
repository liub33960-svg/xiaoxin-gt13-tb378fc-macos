# 极简蓝黄液态玻璃双系统开机选单源码 (`stage0_boot`)

本目录包含联想小新 Pad Pro GT 13（`TB378FC` / `zhiyu`）免电脑双系统开机选单的完整源码：

- **`stage0_bento_zhiyu.c`**：零重定位纯 `.text` ARM64 裸机 Stage 0 引导核心（`~8 KB`），通过只读 SPMI v7 监听电源键/音量键，支持 5 秒自动倒计时、音量键 6.87% 局部瞬时刷新切换 macOS / Android、18 秒看门狗保护，以及关机充电/Recovery 自动直通原厂安卓。
- **`render_glass_menu.swift`**：基于 macOS 原生 CoreGraphics 渲染 `1752×1095` RGB565 双状态液态玻璃卡片帧（2×2 满屏输出至 `3504×2190` 显存）。

> **参考与归属说明**：
> - 无 UEFI 裸机内核劫持跳转思路与 `ZHYB` 封装格式参考 **[PickaxeHit/zhiyu-macos](https://github.com/PickaxeHit/zhiyu-macos)**，SPMI v7 按键寄存器访问参考高通 Linux `spmi-pmic-arb`；居中圆角方框局部刷新选单逻辑与 CoreGraphics 卡片渲染器为本项目编写。详见 [`../UPSTREAM_CREDITS.md`](../UPSTREAM_CREDITS.md)。
> - 本目录仅包含纯开源源码，不包含原厂内核或 AVB 签名密钥。
