# 构建与复现指南

本仓库不提供 Apple 闭源系统文件、SDK、KDK 或联想厂商专有固件。以下为从合法上游基线复现构建的通用步骤：

## 1. 准备上游源码与工具链
1. 克隆基座仓库：
   ```bash
   git clone https://github.com/PickaxeHit/zhiyu-macos.git
   cd zhiyu-macos
   ```
2. 应用本仓库纯源码补丁并覆盖本地新增文件：
   ```bash
   git apply <OPEN_SOURCE_REPO>/patches/zhiyu-macos-local.patch
   cp -R <OPEN_SOURCE_REPO>/extra-files/* .
   ```
3. 将 `boards/zhiyu/board.toml`、`scripts/build-zhiyu.py`、`scripts/kext_builder.py` 覆盖至对应目录。
4. 按上游说明自行准备：
   - macOS 主机上的 Xcode 命令行工具（用于编译 `arm64e ptrauth` kext `.o` 与用户态 `TurnipMetal` bundle）
   - 合法取得的 macOS SDK / 内核 `kernel.macho`
   - 从自己 `TB378FC` 设备提取的厂商固件（放入 `.sources/vendor-fw-zhiyu/`）

## 2. 编译驱动与打包
- **Mac 端**：使用 `tools/kext_builder.py`（调用 `clang++ -target arm64e-apple-macos15.0 -fptrauth-calls ...`）编译改动过的 kext `.o`（`Sm8750Dwc3`、`Sm8750Gpu`、`Sm8750Wifi`、`Sm8750WifiEthernet`、`ZhiyuPower` 等）。
- **Linux arm64 VM / 链接环境**：使用 `tools/build-zhiyu.py --v2-only --skip-compile --prebuilt-shim --kernel <kernel.macho> --rootfs <rootfs_dir>` 生成免刷测试镜像 `out/zhiyu-v2.img`（当前 `board.toml` 已内置 `sm8750-gpu-boost=1` 等默认值，无需额外 `--extra-cmdline`）。
- **注意校验**：打包 `rootfs` 时必须确认 `scratch-disk.img` 为 32 字节 `DBRDISK1` 空 seed，切勿与 `scratch-project.img`（`Project` APFS 卷）填反。

## 3. 编译菜单栏控制中心 `ZhiyuControl.app`
```bash
cd ZhiyuControl
bash build_zhiyu_control.sh
```
生成产物位于 `build/ZhiyuControl.app`（纯用户态，无内核依赖）。

## 4. 真机测试安全原则
1. 涉及任何驱动或图形改动，**必须先执行 `fastboot boot out/zhiyu-v2.img` 免刷验证**。
2. 确认串口日志无 panic、无 `Denying core dump` 且桌面正常后再核对 `fastboot getvar current-slot` 刷入活动槽。
3. 始终保留另一槽与原厂离线 `boot` 备份兜底。
