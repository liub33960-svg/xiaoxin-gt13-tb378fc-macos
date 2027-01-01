# 构建与复现指南（macOS 27.3.1 / 26C91 纯 Mac 零 x86 方案）

> [!CAUTION]
> 本仓库**绝不提供** Apple 闭源系统文件、SDK/KDK、高通/联想专有固件、原厂分区备份或私钥。使用者需自行合法准备 Apple 官方 `26C91` 安装输入文件，并从自己的 `TB378FC` 设备提取厂商固件与传感器包。

---

## 一、环境准备（仅需一台 Apple Silicon Mac）

- **无需 x86 电脑、无需 KVM、无需 Docker**
- macOS 主机需安装：Xcode Command Line Tools、`python3`、`android-platform-tools`（`adb` / `fastboot`）、`lz4`、`e2fsprogs`
- 设置工作区环境变量（所有 `foxshuoInstaller` 脚本均读取此变量）：
  ```bash
  export FOXSHUO_WORKSPACE="$PWD"
  ```

---

## 二、准备上游源码并应用本仓库补丁

1. 克隆上游 `26C91` 基座与 `ZHYB` 打包工具：
   ```bash
   mkdir -p stage4
   git clone https://github.com/VoidDel/XiaoxinPad-Pro-GT13-macOS.git stage4/voiddel_26c91
   git clone https://github.com/PickaxeHit/zhiyu-macos.git stage4/kext_work/zhiyu-macos
   ```
2. 应用本仓库纯源码补丁（含纯 Mac 原生 APFS 适配、双击亮屏、电源键延迟深睡、无 ESP 直读传感器包、手电筒回退与 `FOXSHUO_SLIM` 瘦身）：
   ```bash
   cd stage4/voiddel_26c91
   git apply <OPEN_SOURCE_REPO>/source/patches/26c91_mac_apfs_and_slim_desktop.patch
   git apply <OPEN_SOURCE_REPO>/source/patches/26c91_double_tap_nt36536.patch
   git apply <OPEN_SOURCE_REPO>/source/patches/26c91_policy_powerkey_delay.patch
   git apply <OPEN_SOURCE_REPO>/source/patches/26c91_sensors_vnode_pack.patch
   git apply <OPEN_SOURCE_REPO>/source/patches/26c91_torch_tb378fc_fallback.patch
   cp <OPEN_SOURCE_REPO>/source/foxshuoInstaller/apfs_mac.py image/apfs_mac.py
   cp <OPEN_SOURCE_REPO>/source/extra-files/third_party/sm8750/drivers/board/zhiyu/touch/DoubleTap.h drivers/board/zhiyu/touch/DoubleTap.h
   ```
3. 按上游 `VoidDel` 说明准备好：
   - Apple `26C91` 输入文件置于 `stage4/inputs_26c91/apple/26C91/`
   - 从自己平板提取的厂商固件与 `sm8750-sensors.pack`（置于 `stage4/build_26c91/sm8750-sensors.pack`）

---

## 三、编译工具 App、内核驱动与系统镜像

### 1. 编译用户态原生 App（`foxshuoControl` / `foxshuoCamera` / `zhiyu-dsp`）
```bash
# 1) 控制中心 Bento UI
bash source/foxshuoControl/build_foxshuo_control.sh

# 2) 原生横屏双摄相机
bash source/foxshuoCamera/build.sh

# 3) 自研外放 DSP 引擎 (arm64)
clang++ -std=c++17 -O2 -arch arm64 source/audio_dsp/zhiyu_dsp.cpp \
  -framework CoreAudio -framework AudioToolbox -framework CoreFoundation \
  -o zhiyu-dsp
```

### 2. 纯 Mac 原生编译全部 18 个 TB378FC 26C91 驱动并链接内核
```bash
python3 source/foxshuoInstaller/build_26c91_zhiyu_kexts.py
BOARD=zhiyu python3 stage4/voiddel_26c91/tools/build-support/collection.py \
  --persistent-data stage4/build_26c91
```

### 3. 纯 Mac 原生构建 128 GiB APFS 系统盘与稀疏镜像
```bash
sudo python3 source/foxshuoInstaller/build_26c91_system_mac.py
```
（自动通过 macOS 原生 `hdiutil` + `diskutil apfs` + `fsck_apfs` 构建并校验 128 GiB `System + Data + Preboot + VM` 卷。）

### 4. 构建精简 `foxshuo` 卷、免刷镜像与 96 MiB 双系统 `boot_a`
```bash
sudo python3 source/foxshuoInstaller/build_foxshuo_project_26c91.py
```
输出产物位于 `stage4/build_26c91/foxshuo_out/`：
- `zhiyu-v2-26C91-foxshuo.img`（免刷验证镜像）
- `zhiyu-boot-26C91-foxshuo-dualboot-avb.img`（`96.00 MiB` AVB RSA4096 双系统镜像）

### 5. （可选）编译居中圆角方框双系统开机选单 (`stage0_boot`)
```bash
clang --target=aarch64-none-elf -Os -ffreestanding -fno-pic -fno-pie \
  -fno-stack-protector -fno-asynchronous-unwind-tables \
  -c source/stage0_boot/stage0_bento_zhiyu.c -o stage0_bento_zhiyu.o
```
（提取纯 `.text` 段，校验 0 重定位且 `<= 8192 B` 后嵌入双系统 `boot_a`。）

---

## 四、写入系统盘、免刷验证与安全固化

1. **写入 128 GiB `macos` 分区（仅首次安装或大版本升级时需要）**：
   - 在安卓端通过 DSU GSI 启动 `adb root`，运行：
     ```bash
     python3 source/foxshuoInstaller/write_macos_store_via_gsi.py
     ```
   - 脚本分批流式写入并做 11 段 SHA-256 读回校验，确认 `ALL_WRITE_AND_VERIFY_OK=1`。
2. **先免刷测试（铁律）**：
   ```bash
   # 如当前在 macOS 下，可用 USB 串口一键进 fastboot：
   python3 source/foxshuoInstaller/switch_os.py fastboot
   fastboot boot stage4/build_26c91/foxshuo_out/zhiyu-v2-26C91-foxshuo.img
   ```
3. **核验无误后再固化到当前活动槽（严禁误切槽位或覆盖另一槽兜底）**：
   ```bash
   fastboot getvar current-slot   # 确认当前活动槽为 a
   fastboot flash boot_a stage4/build_26c91/foxshuo_out/zhiyu-boot-26C91-foxshuo-dualboot-avb.img
   fastboot reboot
   ```

> **安全底线**：永远保留离线原厂 `boot_a` / `boot_b` 备份，绝不触碰 UFS LUN 0 前 17 个保护分区，绝不点击系统设置中的苹果官方 OTA。

---

## 五、首次进桌面后的实用建议

> [!TIP]
> **强烈建议进系统后第一步先安装 `Deskflow`**（开源免费，推荐无头后台运行 `deskflow-core client`，并在配置中设置 `languageSync=false` 防止跨屏乱切输入法）。  
> 打通主 Mac ↔ 平板的跨屏键鼠与双向剪贴板后，后续在平板终端里复制粘贴代码、安装 `Mos` 鼠标平滑滚动、部署 `zhiyu-dsp v4.1` 音效或微调系统参数都会极其轻松，无需在平板软键盘上手动敲命令。详细配置见 [`../../docs/日常软件搭配指南.md`](../../docs/日常软件搭配指南.md)。
