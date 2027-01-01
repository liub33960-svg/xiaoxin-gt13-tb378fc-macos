# TurnipMetal v1.3.0 (`GpuAbiVersion = 3`) 升级脚本（`TB378FC / 26C91`）

> 本目录**不包含任何闭源二进制、苹果文件、预编译内核或厂商固件**，仅提供可复现的纯 Python 自动化升级脚本与踩坑说明。

## 上游致谢（必需素材请自行从官方 Release 下载）
1. **[yzddmr6/TurnipMetal v1.3.0](https://github.com/yzddmr6/TurnipMetal/releases/tag/v1.3.0)**
   - 下载：`TurnipMetal.bundle.zip`
   - 校验 SHA-256：`fa692836f41c1da6e9ed5c0936384fc08bc7f006ae204f1a42c54bfdda8bc075`
   - 内置 `arm64e` CDHash：
     - `TurnipMetal`: `280062818e62c1973ea482a74a4c57c74ba8f4d9`
     - `libAdrenoCompiler.dylib`: `0a16d18aab03537a25abcd8f13aa69341a1f54a3`
2. **[yzddmr6/onepluspad-2pro-macos v1.3.0](https://github.com/yzddmr6/onepluspad-2pro-macos/releases/tag/v1.3.0)**
   - 下载：`erhai-prebuilt-kernel.tar.zst`
   - 校验 SHA-256：`671e28fb79a4bdf62f0dbe450f0431ff1b796b79fce894d9995b13cf5bb8f338`

## 为什么要按这套方式升级（已踩过的 4 个坑）
1. **`GpuAbiVersion` 从 `2` 升到 `3`**（`0x41330002 → 0x41330003`）：删除 `GpuMethodEventExport` 并改用系统 `IOSurfaceSharedEvent`，**只替换 `TurnipMetal.bundle` 会报 `Adreno Metal: no device in WindowServer`**。
2. **必须替换全部 14 个匹配的 `Sm8750Gpu` 内核对象**（且**保留小新自己的 `Sm8750Gpu.o`** 避开 `AppleM2ScalerCSCDriver` 与 `26C91` 保留驱动冲突）：
   - `GpuCache.o`、`GpuDevice.o`、`GpuMemory.o`、`GpuResidency.o`、`GpuScheduler.o`、`GpuSpace.o`、`GpuSurfaceCache.o`、`GpuUserClient.o`、`GpuWindows.o`
   - `Adreno830Start.o`（分配新 `GpuDevice` / `GpuDeviceConfig`）
   - `Sm8750GpuPublished.o`（按值传递新 `GpuDeviceConfig`）
   - `A830Dcvs.o`、`A830PowerState.o`、`A830Rings.o`（否则启动报 `gpu dcvs: ceiling 0 MHz`）
3. **`Project` APFS 卷必须固定卷 UUID**：使用 `mkapfs -L Project -u 5E1D2B7C-93A4-4F06-8C2E-6B0F4D9A71C3`（不要用 `newfs_apfs` 随意生成新 UUID，否则挂载 `project image` 报 `status 2`、`launchd` 无法加载 `libSystem.B.dylib`），且体积仅增大 `+16 KiB`（`boot_a` 仍留 `2.03 MiB` 余量）。
4. **必须同步更新 `ARM64_image_size`**：否则 ABL 加载时会在 `trustcache` 处截断。

## 用法（建议先打零刷机 `v2`，验证全绿后再打 `boot_a`）

### 1. 生成零刷机 `fastboot boot` 测试包（推荐第一步）
```bash
python3 upgrade_turnip130.py \
  --build-dir /path/to/build_26c91 \
  --turnip-zip /path/to/TurnipMetal.bundle.zip \
  --kernel-tar /path/to/erhai-prebuilt-kernel.tar.zst \
  --project-img /path/to/project.img \
  --orig-seed /path/to/combined-seed.img \
  --orig-trustcache /path/to/final.trustcache \
  --collection-py /path/to/tools/build-support/collection.py \
  --trustcache-py /path/to/tools/build-support/trustcache.py \
  --packed-ramdisk-py /path/to/image/packed_ramdisk.py \
  --mkapfs /path/to/apfsprogs/mkapfs/mkapfs \
  --base-img /path/to/zhiyu-v2-26C91.img \
  --shim-off 0x1000 \
  --zhyb-off 0x20000 \
  --output /path/to/zhiyu-v2-26C91-tm130.img
```

### 2. 验证通过后生成 `boot_a`（`96 MiB` AVB `SHA256_RSA4096`）
将 `--base-img` 换成你的双系统 `boot_a` 镜像，并加上：
```bash
  --shim-off 0x2c01000 \
  --zhyb-off 0x2c20000 \
  --partition-size 0x6000000 \
  --avb-key /path/to/avb_testkey_rsa4096.pem \
  --avbtool /path/to/avbtool.py \
  --output /path/to/zhiyu-boot-26C91-tm130-avb.img
```
（注：如你的双系统镜像 `ZHYB`/`ARMd` 偏移不同，请先以 `struct` 查找确认后传参。）

## English Summary
`upgrade_turnip130.py` is a zero-binary reproducible helper for upgrading **TB378FC (`macOS 27.3.1 / 26C91`)** to **TurnipMetal v1.3.0 (`GpuAbiVersion = 3`)**. Supply your own official `TurnipMetal.bundle.zip` and `erhai-prebuilt-kernel.tar.zst` (`onepluspad-2pro-macos v1.3.0`). It swaps the exact 14 matched `Sm8750Gpu` objects (keeping TB378FC's `Sm8750Gpu.o` to avoid `AppleM2ScalerCSCDriver` collision), repacks `Project` with fixed UUID `5E1D2B7C-93A4-4F06-8C2E-6B0F4D9A71C3` via `mkapfs`, prepends both v1.3.0 CDHashes to `final.trustcache`, and updates `ZHYB` lengths + `ARM64_image_size` (+ Android `SHA-1` or AVB `SHA256_RSA4096`).
