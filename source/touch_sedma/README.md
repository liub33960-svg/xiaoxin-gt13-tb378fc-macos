# `ZhiyuTouch` 触控硬件 GENI SE-DMA 优化补丁（TB378FC）

本目录说明联想小新 Pad Pro GT 13（`TB378FC` / `zhiyu`）的 `NT36526E` 触控 **QUPv3_1 GENI SE4 SPI4（`0x00a90000`）SE-DMA + SMMU Stage-1 独立域隔离** 优化补丁与头文件。

## 文件清单

| 路径（相对仓库 `source/`） | 说明 |
| :--- | :--- |
| `patches/zhiyu-touch-geni-sedma.patch` | `third_party/sm8750/drivers/board/zhiyu/touch/Nt36536.cpp` 从 GENI SPI FIFO / bit-bang 升级到 SE-DMA（9.6 MHz，含失败自动回退）的统一补丁 |
| `extra-files/third_party/sm8750/drivers/board/zhiyu/touch/GeniSpi.h` | SM8750 QUPv3_1 SE4（`spi@a90000`）硬件 SPI FIFO / SE-DMA 与时钟分频辅助头 |
| `extra-files/third_party/sm8750/drivers/board/zhiyu/touch/TouchDmaSmmu.h` | 面向 `apps-smmu@15000000`（SID `0x00a3`）的 ARM SMMUv2 Stage-1 独立 IOVA 域管理头 |
| `extra-files/third_party/sm8750/drivers/board/zhiyu/touch/TouchSpiTiming.h` | `cntvct_el0` 半周期计时与纯 TX SPI Mode 0 辅助头（回退路径复用） |

## 关键设计与实测指标（TB378FC `NT36526E`）

- **硬件通道**：`QUPv3_1` `SE4`（`spi@a90000`），`GENI SE4 DMA`（`ver=40000000`、`fw=00000102`、`proto=1`、`fifo=16x32b`、`clk=19200000/2`，即 **9.6 MHz**）。
- **SMMU 隔离**：通过 `Sm8750AppsSmmuGuard` 动态分配空闲 SMR slot 与私有 CB/ASID（实测 `sid=0xa3`、`smr=0x800000a3`、`cb=3`、`asid=3`、`sctlr=0x27`），**不复用 CB0、不硬编码 SMR 槽位、不写回不透明固件 S2CR 复位值**，避免与 UFS/DPU/Wi-Fi/Video/Camera/Sensors/Audio/USB 冲突或触发 External Abort。
- **失败自动回退**：若 SE-DMA 初始化或 SMMU 接管失败，自动回退至软件 bit-bang 路径。
- **实测对比**（`v5.3` TB378FC 真机记录）：
  - 触控 SPI 单次读取均值：`1376 us` → **`149 us`**（**-89.2%**，0 失败）
  - 触控 SPI 单次读取峰值：`3452 us` → **`191 us`**
  - 开机触控固件加载（253,952 B）：`2253 ms` → **`221 ms`**（约 **10.2×** 加速）
  - 桌面滑动与拖窗流畅度显著提升（`109~114 fps`）

## 上游归属与许可

- 所有头文件均标明 `SPDX-License-Identifier: BSD-2-Clause-Patent`。
- GENI SE-DMA 与 SMMU Stage-1 触控优化思路及参考实现源自 [chenyuhao0628/legion-y700-gen4-macos](https://github.com/chenyuhao0628/legion-y700-gen4-macos) 与 `UniXNU/QcomGeniSpi`（`BSD-2-Clause-Patent`）；寄存器与时钟信息对照 Linux mainline（`gcc-sm8750.c`、`spi-geni-qcom.c`、`qcom-geni-se.c`、`sm8750.dtsi`）。
- 本地基于 `PickaxeHit/zhiyu-macos` `ZhiyuTouch`（`Nt36536.cpp`）完成 `TB378FC` 实机适配与整合。

## 应用方式

将 `extra-files/third_party/sm8750/drivers/board/zhiyu/touch/{GeniSpi.h,TouchDmaSmmu.h,TouchSpiTiming.h}` 复制到对应源码目录后，在 `zhiyu-macos` 源码根目录执行：

```bash
git apply /path/to/source/patches/zhiyu-touch-geni-sedma.patch
```

> **提示**：该补丁针对 `v5.3`（`26C62`）时期 `Nt36536.cpp`（已含 `GeniSpi.h` FIFO 路径）生成；若合入更新基线（如 `26C91` 或上游最新提交），请按上下文手动解决差异。
