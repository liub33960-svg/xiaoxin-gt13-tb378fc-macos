# TB378FC Built-in MicroSD / TF Card — Stock-Speed `202.0 MHz SDR104 + 64-bit ADMA2`

> **联想小新 Pad Pro GT 13（`TB378FC` / `SM8750P` / BayHub BH201）** 原生 macOS 27.3（`v5.5` / GitHub `v1.1.0`）内置 TF 卡槽满血驱动与原厂反编译记录。

---

## 一、实测速度进化（闪迪 `SN128` V30 128 GB 卡）

| 阶段 | 总线模式 / 传输方式 | 裸顺序读（16 MiB） | 256 MB 持续真实写入 | 报错 / 重试 |
| :--- | :--- | :---: | :---: | :---: |
| 初版适配 | `25 MHz PIO` | `~8–9 MB/s` | `~8–9 MB/s` | `0` |
| Round 14 | `100.0 MHz SDR50 + ADMA2-64` | `37.7 MB/s`（`4.7×`） | — | `0` |
| Round 18 | `150.0 MHz SDR104-150 + ADMA2-64` | `51.2 MB/s`（`6.4×`） | `39.5 MB/s` | `0` |
| **Round 19 / `v5.5`（当前固化）** | **`202.0 MHz SDR104 + ADMA2-64`（原厂同频）** | **`61.3 MB/s`（`7.6×`）** | **`42.7 MB/s`（`40.7 MiB/s`，`~5×`）** | **`0`** |

- **`CMD19` 自动调谐**：`mask=0xff7f`（**15 / 16 相位通过**，`bestPhase=15`）
- **字节级自检**：`ADMA2 self-test PASSED (byte-identical to PIO)`
- **冷启验收**：已合包进 `v5.5`（AVB `SHA256_RSA4096` + 极简蓝黄液态玻璃双系统选单），固化至 `boot_b`（冷启串口确认 `4-bit 202.0 MHz SDR104` 全绿，0 panic）

> 说明：小新 GT13 卡槽为单排针脚 `UHS-I` 接口，理论总线上限为 `104 MB/s`。实测写入 `42.7 MB/s` 已基本达到闪迪 V30 卡自身颗粒持续写入上限；无需购买更贵的 V60/V90 卡。

---

## 二、原厂驱动反编译核心发现（`vendor_boot_b.img`）

全部关键寄存器与时序均从本机原厂 `vendor_boot_b.img` 提取之 **`gcc-sun.ko`**、**`sdhci-msm.ko`** 与 **DTB `/soc/sdhci@8804000`** 逐字节反汇编/解析得出（**本仓库不分发任何原厂镜像或闭源模块**）：

1. **原厂 `gcc-sun.ko` — 修正 `gcc_gpll4`（`808 MHz`）时钟源选择 `srcSel = 5`**
   - 从 `gcc_parent_data_8` + `gcc_parent_map_8 = {{0,0}, {2,1}, {6,2}, {4,5}, {1,6}}` 解出：
     - `cfg = 2` 实际指向 **`gcc_gpll9`**（此前误选导致 `GCC_SDCC2_APPS_CMD_RCGR` 切换超时）；
     - **`cfg = 5`（`src = 4`）才是真正的 `gcc_gpll4`（`808 MHz`）**，配 `hid = 7`（整数 4 分频）输出原厂 **`202.0 MHz` 50/50 完美方波**；
     - `cfg = 6`（`src = 1`）为 `gcc_gpll0_out_even`（`300 MHz`），`hid = 3` 可得 `150.0 MHz` 整数 2 分频、`hid = 5` 得 `100.0 MHz` 整数 3 分频。
2. **原厂 `sdhci-msm.ko` — `msm_init_cm_dll` 锁定与门控**
   - `kMsmDllLock = 1u << 7`（`tbnz w0, #7` 判定锁定，而非 `bit 0`）；
   - 按原厂序列写入 `DLL_CONFIG_2 (0x254)` 的 `MCLK_FREQ` 与 `bit 21`（`DLL_CLOCK_DISABLE`）门控，`100 / 150 / 200 / 202 MHz` 均稳定锁定。
3. **原厂 `sdhci-msm.ko` — `msm_config_cm_dll_phase` 缺失的 `CDR_EN` 收尾位**
   - 反汇编 `msm_config_cm_dll_phase+0x184` 发现结尾必须执行：
     ```cpp
     cfg = (cfg & ~0x00080000u) | 0x00020000u; // Clear CDR_EXT_EN (bit 19), set CDR_EN (bit 17)
     ```
   - 此前漏写该步时，100 MHz 可勉强兜住，但 200 MHz 下 `CMD19` 后 `CMD13` 直接超时返回 `0x00000000`。
4. **原厂 `sdhci-msm.ko` — `sdhci_msm_execute_tuning` 的 `CLK_PWRSAVE` 保护**
   - `CMD19` 16 相位扫描前关闭 `kMsmClkPwrsave (bit 1)`，结束后恢复。
5. **原厂 DTB `/soc/sdhci@8804000` & 64 位 ADMA2 v3**
   - `qcom,dll-hsr-list = <0x7442c 0x0 0x10 0x90106c0 0x80040868>`；
   - `iommus = <0x2d 0x540 0x0>`（SMMU `SID 0x540` Bypass）；
   - SM8750 DRAM 物理地址位于 `0x8xxxxxxxx`（> 4 GiB），必须启用 **`64 位 ADMA2 v3`**（12 字节 packed 描述符、`HV4=1 | ADDR64=1 | DMA_SEL=0x18`）并配 `dc civac` ARM64 缓存刷新（未刷新时读回仍为旧填充值 `0xa5a5`）。

---

## 三、致谢与归属声明

- **底座框架复用**：`EldenSdhc.h` 的基础 `25 MHz PIO` 读写流程、供电控制（只控 `ldob9` 不碰 `ldob8`）与 `Sm8750SmmuStream.h` 来自 [PickaxeHit/zhiyu-macos](https://github.com/PickaxeHit/zhiyu-macos) / [chenyuhao0628/legion-y700-gen4-macos](https://github.com/chenyuhao0628/legion-y700-gen4-macos) 开源底座。
- **本仓库新增贡献**：`CMD11` 1.8V 切轨、真 `gcc_gpll4`（`srcSel=5`）`202.0 MHz` 切换、原厂 DLL/CDR/`CLK_PWRSAVE` 调谐、`64 位 ADMA2 v3 + dc civac` 硬件 DMA 与全流程实机验证。

---

## English Summary

Reverse-engineered TB378FC's stock `vendor_boot_b.img` (`gcc-sun.ko`, `sdhci-msm.ko`, and DTB `/soc/sdhci@8804000`) to upgrade the built-in BayHub BH201 MicroSD slot in `EldenSdhc.h` from **25 MHz PIO (~8–9 MB/s)** to **stock-speed `202.0 MHz SDR104 + 64-bit ADMA2 v3`**:

- **True `gcc_gpll4` parent select**: decoded `gcc_parent_map_8 = {{0,0}, {2,1}, {6,2}, {4,5}, {1,6}}` in `gcc-sun.ko` — `cfg = 5` is `gcc_gpll4` (808 MHz ÷ 4 = 202.0 MHz 50/50 duty cycle), whereas `cfg = 2` was `gcc_gpll9` (causing RCG update timeouts).
- **Stock DLL/CDR sequence**: `kMsmDllLock = 1u << 7`, `DLL_CONFIG_2 (0x254)` `MCLK_FREQ` + bit 21 gate, final `cfg = (cfg & ~0x80000u) | 0x20000u` (clear `CDR_EXT_EN`, set `CDR_EN`), and `CLK_PWRSAVE` disable/restore around `CMD19` tuning.
- **64-bit ADMA2 v3 + SMMU `SID 0x540` bypass + `dc civac`**: required because SM8750 DRAM sits above 4 GiB (`0x8xxxxxxxx`) and read buffers return stale data without explicit cache maintenance.
- **Measured on SanDisk `SN128` V30 128 GB**: **`61.3 MB/s` raw sequential read (`7.6×`)**, **`42.7 MB/s` (`40.7 MiB/s`) sustained 256 MB write (`~5×`)**, `CMD19` **15/16 passing phases (`mask=0xff7f`)**, **0 errors / 0 retries**.
