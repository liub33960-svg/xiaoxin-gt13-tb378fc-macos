# 从零构建与复现指南（macOS 27.3.1 / 26C91 纯 Mac 零 x86 方案）

> [!CAUTION]
> **合规红线（必读）**  
> 本仓库**仅开放纯源码、构建脚本、补丁与说明文档**，**绝不包含、不分发**任何 Apple 闭源系统文件、SDK/KDK、高通/联想专有固件、单机传感器校准包、原厂分区备份、私钥或序列号。使用者需自行合法准备 Apple 官方 `26C91` 构建输入，并从**自己的** `TB378FC` 设备提取厂商固件与 `sm8750-sensors.pack`。

---

## 一、硬件与软件依赖

### 1. 主机环境（零 x86、零 KVM、零 Docker）
- **主机**：Apple Silicon Mac（`arm64`，macOS 14+ 推荐；磁盘可用空间建议 **≥ 180 GiB**）
- **目标设备**：联想小新 Pad Pro GT 13（`TB378FC` / `zhiyu`，12+256，SM8750P）
- **必备工具**：
  ```bash
  # 1) Xcode Command Line Tools（含 git / clang / clang++ / swiftc）
  xcode-select --install

  # 2) Homebrew 依赖（Python 3.11+ 需内置 tomllib）
  brew install python@3.12 lz4 e2fsprogs
  brew install --cask android-platform-tools   # adb / fastboot

  # 3) 可选：仅重编裸机开机选单 stage0_boot 时需要 llvm-objcopy
  brew install llvm
  ```
- **macOS 系统内置工具**：`hdiutil`、`diskutil`、`fsck_apfs`（构建与校验 128 GiB APFS 系统盘）

### 2. 推荐工作区目录结构
选定一个工作区根目录（下称 `$FOXSHUO_WORKSPACE`），并将本仓库克隆到任意位置（下称 `$OPEN_SOURCE_REPO`）：

```bash
export FOXSHUO_WORKSPACE="$PWD/gt13-build"
export OPEN_SOURCE_REPO="/path/to/xiaoxin-gt13-tb378fc-macos"
mkdir -p "$FOXSHUO_WORKSPACE/stage4"
cd "$FOXSHUO_WORKSPACE"
```

最终工作区结构如下：
```text
$FOXSHUO_WORKSPACE/
├── stage4/
│   ├── voiddel_26c91/          # 上游 VoidDel/XiaoxinPad-Pro-GT13-macOS（已打本仓库 26C91 补丁）
│   ├── kext_work/
│   │   └── zhiyu-macos/        # 上游 PickaxeHit/zhiyu-macos（含 pack-boot.py / kext_builder.py）
│   ├── inputs_26c91/apple/26C91/   # [使用者自备] Apple 官方 26C91 构建输入
│   ├── build_26c91/
│   │   ├── apfsprogs/mkapfs    # 从 apfsprogs 编译的 mkapfs（见步骤三）
│   │   ├── prebuilt/userland/  # graphics / wifi / rotate / utilities 等用户态输入
│   │   └── sm8750-sensors.pack # [使用者自备] 从自己 TB378FC 提取的传感器校准包
│   ├── stage0_boot/            # [可选] 自己生成的 AVB RSA4096 签名私钥与裸机选单产物
│   └── v5_upgrade/out/         # [可选] 用于推导 ADT 的 26C62 zhiyu-v2 模板镜像
└── vendor-fw-zhiyu/            # [使用者自备] 从自己 TB378FC 提取的厂商固件
```

---

## 二、拉取锁定上游源码并应用补丁

### 1. 克隆已验证的上游 commit
```bash
cd "$FOXSHUO_WORKSPACE"

# TB378FC 26C91 驱动与系统构建基座（v1.2.0 + 磁吸键盘休眠修复）
git clone https://github.com/VoidDel/XiaoxinPad-Pro-GT13-macOS.git stage4/voiddel_26c91
git -C stage4/voiddel_26c91 checkout 083d8be

# ZHYB 打包工具与 kext_builder.py
git clone https://github.com/PickaxeHit/zhiyu-macos.git stage4/kext_work/zhiyu-macos
git -C stage4/kext_work/zhiyu-macos checkout a5f9f42
```

### 2. 应用本仓库纯源码补丁与新增头文件
```bash
cd "$FOXSHUO_WORKSPACE/stage4/voiddel_26c91"

git apply "$OPEN_SOURCE_REPO/source/patches/26c91_mac_apfs_and_slim_desktop.patch"
git apply "$OPEN_SOURCE_REPO/source/patches/26c91_double_tap_nt36536.patch"
git apply "$OPEN_SOURCE_REPO/source/patches/26c91_policy_powerkey_delay.patch"
git apply "$OPEN_SOURCE_REPO/source/patches/26c91_sensors_vnode_pack.patch"
git apply "$OPEN_SOURCE_REPO/source/patches/26c91_torch_tb378fc_fallback.patch"

cp "$OPEN_SOURCE_REPO/source/foxshuoInstaller/apfs_mac.py" image/apfs_mac.py
cp "$OPEN_SOURCE_REPO/source/extra-files/third_party/sm8750/drivers/board/zhiyu/touch/DoubleTap.h" \
   drivers/board/zhiyu/touch/DoubleTap.h

# （可选）若要合入 TF 卡 202MHz ADMA2-64 驱动头：
cp "$OPEN_SOURCE_REPO/source/sdhc_202mhz/EldenSdhc.h" drivers/common/ramblock/EldenSdhc.h
```

> **关于触控 GENI SE-DMA 补丁（`zhiyu-touch-geni-sedma.patch`）**：  
> `source/patches/zhiyu-touch-geni-sedma.patch` 与 `source/extra-files/.../touch/{GeniSpi.h,TouchDmaSmmu.h,TouchSpiTiming.h}` 针对 `26C62` 时期 `Nt36536.cpp` 生成（详见 [`../touch_sedma/README.md`](../touch_sedma/README.md)）；`26C91` 上游 `Nt36536.cpp` 目前默认只含 `DoubleTap.h`，如需在 `26C91` 启用 SE-DMA，请按上下文手动迁移合并。

### 3. 运行环境与输入自检
```bash
cd "$FOXSHUO_WORKSPACE"
FOXSHUO_WORKSPACE="$FOXSHUO_WORKSPACE" \
  python3 "$OPEN_SOURCE_REPO/source/foxshuoInstaller/check_build_env.py"
```
确认所有 `[MISS]` 项均已解决，并按提示备好 `[WARN]` 中的自备 Apple `26C91` 输入、`vendor-fw-zhiyu/` 与 `sm8750-sensors.pack`（具体提取方式请参照上游 `VoidDel` 仓库说明与 `pins/apple.lock.toml`、`pins/vendor-firmware.lock.toml`）。

---

## 三、分步从零构建完整系统

> 所有脚本均通过 `FOXSHUO_WORKSPACE` 读取工作区路径，不依赖任何个人硬编码目录。

### 步骤 1：编译用户态原生 App 与外放 DSP
```bash
cd "$FOXSHUO_WORKSPACE"

# 1) 控制中心 Bento UI（foxshuoControl.app）
bash "$OPEN_SOURCE_REPO/source/foxshuoControl/build_foxshuo_control.sh"

# 2) 原生横屏双摄相机（foxshuoCamera.app）
bash "$OPEN_SOURCE_REPO/source/foxshuoCamera/build.sh"

# 3) 自研外放 DSP 引擎（zhiyu-dsp v4.1, arm64）
clang++ -std=c++17 -O2 -arch arm64 \
  "$OPEN_SOURCE_REPO/source/audio_dsp/zhiyu_dsp.cpp" \
  -framework CoreAudio -framework AudioToolbox -framework CoreFoundation \
  -o "$FOXSHUO_WORKSPACE/stage4/build_26c91/zhiyu-dsp"
```

### 步骤 2：编译全部 18 个 TB378FC 26C91 驱动并链接内核
```bash
cd "$FOXSHUO_WORKSPACE"

# 1) 纯 Mac 原生交叉编译 18 个 TB378FC KEXT
FOXSHUO_WORKSPACE="$FOXSHUO_WORKSPACE" \
  python3 "$OPEN_SOURCE_REPO/source/foxshuoInstaller/build_26c91_zhiyu_kexts.py"

# 2) 链接生成 kernelcollection-persistent.bin
BOARD=zhiyu python3 stage4/voiddel_26c91/tools/build-support/collection.py \
  --persistent-data stage4/build_26c91
```

> **（可选）升级至 `TurnipMetal v1.3.0`（`GpuAbiVersion = 3`）**：  
> 在完成步骤 2 后，可按 [`../turnip130_upgrade/README.md`](../turnip130_upgrade/README.md) 执行：
> ```bash
> python3 "$OPEN_SOURCE_REPO/source/turnip130_upgrade/upgrade_turnip130.py" --help
> ```

### 步骤 3：构建 128 GiB APFS 系统盘（`disk.img` / `project.img`）
```bash
# 先做无 sudo 干跑，校验 recipe、固件与 userland 输入是否齐全
FOXSHUO_WORKSPACE="$FOXSHUO_WORKSPACE" \
  python3 "$OPEN_SOURCE_REPO/source/foxshuoInstaller/build_26c91_system_mac.py" \
  --dry-recipe --user yourname --password yourpass

# 正式构建（需要 sudo 以写入正确 APFS 属主 0:0 / 501:20）
sudo FOXSHUO_WORKSPACE="$FOXSHUO_WORKSPACE" \
  python3 "$OPEN_SOURCE_REPO/source/foxshuoInstaller/build_26c91_system_mac.py" \
  --size-mib 131072 --user yourname --password yourpass
```
内部自动调用 `apfs_mac.py`（`hdiutil` + `diskutil apfs` + `fsck_apfs`）构建并校验 `System + Data + Preboot + VM` 与 `Project` 卷。

### 步骤 4：生成 `final.trustcache` 与 Android sparse `store` 镜像
```bash
# 可按实际分区字节数覆盖 MACOS_PART_BYTES（默认 0x2079DFB000 ≈ 129.9 GiB）
sudo FOXSHUO_WORKSPACE="$FOXSHUO_WORKSPACE" \
  python3 "$OPEN_SOURCE_REPO/source/foxshuoInstaller/pack_26c91_all_mac.py"
```
输出位于 `stage4/build_26c91/out_26c91/`：
- `apple.trustcache` / `final.trustcache`
- `macos-store-26C91.simg`
- `macos-store-header-26C91.simg`

### 步骤 5：打包免刷验证镜像（`zhiyu-v2`）与 96 MiB 双系统 `boot_a`

#### 方案 A：基础基线免刷镜像（`pack_26c91_boot_mac.py`）
```bash
sudo FOXSHUO_WORKSPACE="$FOXSHUO_WORKSPACE" \
  python3 "$OPEN_SOURCE_REPO/source/foxshuoInstaller/pack_26c91_boot_mac.py" \
  --template-v2 /path/to/zhiyu-v2-26c62.img
# 若已有现成 26C91 ADT，可改用 --adt /path/to/zhiyu-26c91.adt
```

#### 方案 B：精简 `foxshuo` 卷 + 免刷镜像 + `96.00 MiB` AVB 双系统 `boot_a`
```bash
sudo FOXSHUO_WORKSPACE="$FOXSHUO_WORKSPACE" \
  FOXSHUO_USER="yourname" FOXSHUO_PASSWORD="yourpass" \
  python3 "$OPEN_SOURCE_REPO/source/foxshuoInstaller/build_foxshuo_project_26c91.py"
```
输出位于 `stage4/build_26c91/foxshuo_out/`：
- `zhiyu-v2-26C91-foxshuo.img`（免刷验证镜像）
- `zhiyu-boot-26C91-foxshuo-dualboot-avb.img`（`96.00 MiB` AVB RSA4096 双系统镜像）

### 步骤 6：（可选）重编居中圆角方框双系统开机选单（`stage0_boot`）
```bash
LLVM_BIN="$(brew --prefix llvm)/bin"
clang --target=aarch64-none-elf -Os -ffreestanding -fno-pic -fno-pie \
  -fno-stack-protector -fno-asynchronous-unwind-tables \
  -c "$OPEN_SOURCE_REPO/source/stage0_boot/stage0_bento_zhiyu.c" \
  -o stage0_bento_zhiyu.o

"$LLVM_BIN/llvm-objcopy" -O binary --only-section=.text \
  stage0_bento_zhiyu.o stage0_bento_zhiyu.bin

# 校验尺寸必须 <= 8192 B
wc -c stage0_bento_zhiyu.bin
```

---

## 四、写入系统盘、免刷验证与安全固化

1. **写入 `macos` 分区（仅首次安装或大版本升级时需要）**  
   在安卓端通过 DSU GSI 启动 `adb root`，执行：
   ```bash
   python3 "$OPEN_SOURCE_REPO/source/foxshuoInstaller/write_macos_store_via_gsi.py"
   ```
   确认脚本完成分批流式写入及 11 段 SHA-256 读回校验（`ALL_WRITE_AND_VERIFY_OK=1`）。

2. **先免刷测试（铁律）**  
   ```bash
   # 若当前已在 macOS 下，可通过 USB 串口切到 fastboot：
   python3 "$OPEN_SOURCE_REPO/source/foxshuoInstaller/switch_os.py" fastboot

   fastboot boot stage4/build_26c91/foxshuo_out/zhiyu-v2-26C91-foxshuo.img
   ```

3. **确认桌面、触控、Wi-Fi、声音、休眠全部正常后，再固化到当前活动槽**  
   ```bash
   fastboot getvar current-slot   # 确认当前活动槽为 a，绝不覆盖保留的原厂兜底槽
   fastboot flash boot_a stage4/build_26c91/foxshuo_out/zhiyu-boot-26C91-foxshuo-dualboot-avb.img
   fastboot reboot
   ```

---

## 五、端到端验收清单

- [ ] `check_build_env.py` 全部 `[OK]`（无 `[MISS]`）
- [ ] `build_26c91_zhiyu_kexts.py` 18 个驱动全部编译通过，生成 `kernelcollection-persistent.bin`
- [ ] `build_26c91_system_mac.py --dry-recipe` 校验通过，正式构建 `fsck_apfs` 零错误
- [ ] `pack_26c91_all_mac.py` 产出 `final.trustcache` 与 `macos-store-26C91.simg`
- [ ] `fastboot boot` 免刷进入桌面，`WindowServer` / `Dock` / `Finder` 稳定在线，零 panic
- [ ] 离线保存好原厂 `boot_a` / `boot_b` 备份，未触碰 UFS LUN 0 前 17 个保护分区

> **安全底线**：绝不点击系统设置中的苹果官方 OTA；9008（EDL）说明见 [9008_NOTE.md](./9008_NOTE.md)。

---

## 六、首次进桌面后的实用建议

> [!TIP]
> **强烈建议进系统后第一步先安装 `Deskflow`**（开源免费，推荐无头后台运行 `deskflow-core client`，并在配置中设置 `languageSync=false` 防止跨屏乱切输入法）。  
> 打通主 Mac ↔ 平板的跨屏键鼠与双向剪贴板后，后续在平板终端里复制粘贴代码、安装 `Mos` 鼠标平滑滚动、部署 `zhiyu-dsp v4.1` 音效或微调系统参数都会极其轻松，无需在平板软键盘上手动敲命令。详细配置见 [`../../docs/日常软件搭配指南.md`](../../docs/日常软件搭配指南.md)。
