# foxshuoInstaller — 纯 Mac 原生 macOS 27.3.1 (26C91) 零 x86 构建与升级工具链

无需 x86 电脑、无需 KVM 虚拟机、无需 Docker，在 Apple Silicon Mac 上即可完成全流程构建：

- **`check_build_env.py`**：构建前环境自检脚本（校验 Apple Silicon 主机、Python 3.11+、Homebrew 工具、上游仓库、补丁与用户自备输入目录）。
- **`apfs_mac.py`**：基于 macOS 原生 `hdiutil` + `diskutil apfs` + `fsck_apfs` 构建与校验 128 GiB `System + Data + Preboot + VM` 与 `Project` APFS 镜像。
- **`build_26c91_zhiyu_kexts.py`**：纯 Mac 原生交叉编译 TB378FC 全套 18 个板级与 SoC KEXT。
- **`build_26c91_system_mac.py`**：原生生成 `26C91` 系统卷与 `Project` 卷（支持 `--dry-recipe` / `--user` / `--password`）。
- **`pack_26c91_all_mac.py`**：原生生成 `apple.trustcache`、`final.trustcache`、`macos-store-26C91.simg` 与 `macos-store-header-26C91.simg`。
- **`pack_26c91_boot_mac.py`**：打包 `26C91` 基础免刷 LZ4 测试镜像（`zhiyu-v2-26C91.img`，支持 `--adt` / `--template-v2`）。
- **`build_foxshuo_project_26c91.py`**：一键打包精简 `foxshuo` 卷（内置 `foxshuoControl` + `foxshuoCamera` + 锁屏软键盘 + 传感器包）、TrustCache、`zhiyu-v2` 免刷镜像与 `96.00 MiB` AVB 双系统 `boot_a` 镜像（通过 `FOXSHUO_USER` / `FOXSHUO_PASSWORD` 参数化）。
- **`write_macos_store_via_gsi.py`**：DSU GSI `adb root` 分批流式写入 `macos` 分区 + 11 段 SHA-256 读回校验脚本。
- **`switch_os.py`**：通过 USB 串口快速切换至 `fastboot`。

> **上游归属与致谢**：
> - 构建底座、设备树、固件定义与 `26C91` 驱动栈源自 **[VoidDel/XiaoxinPad-Pro-GT13-macOS](https://github.com/VoidDel/XiaoxinPad-Pro-GT13-macOS)**（`v1.2.0` / `083d8be`）、**[yzddmr6/onepluspad-2pro-macos](https://github.com/yzddmr6/onepluspad-2pro-macos)**、**[lenzhang/UniXNU-xiaomipad8pro](https://github.com/lenzhang/UniXNU-xiaomipad8pro)** 与 **[PickaxeHit/zhiyu-macos](https://github.com/PickaxeHit/zhiyu-macos)**（`pack-boot.py` / `kext_builder.py` / `ZHYB` 打包格式）。
> - 本目录仅新增纯 Apple Silicon Mac 原生 APFS 适配（`apfs_mac.py`）与无 x86 编排脚本，绝不将上游驱动或工具链宣称为原创；详细逐文件归属见 [`../UPSTREAM_CREDITS.md`](../UPSTREAM_CREDITS.md)。
> - 本目录仅包含纯开源构建脚本，不包含任何 Apple 闭源系统文件或高通原厂固件。
