# zhiyu-dsp v4.1：优化 macOS 下声音单薄，模仿原厂系统立体音效

面向小新 Pad Pro GT 13（`TB378FC`，4 × `AW88480` 全频 SmartPA）的独家外放优化方案。纯原生 `arm64` C++ 实时 DSP 引擎，零第三方依赖（仅借用开源 `BlackHole 2ch` 做虚拟音频路由）。

## 核心特性
- **释放 `+8.8 dB` 满幅响度**：修复旧版 `hwVolume=0.88` 在 `OutputVolume.h` `-60..0 dB` 对数曲线下误砍 `-7.2 dB` 的问题，改为 `hwVolume=0.99`（`-0.6 dB`）+ `ceilingDb=-1.6 dB`。
- **标准对称 LR4 零相位双频段 MBDRC（`@ 280 Hz`）**：统一前置 4 阶动态保护高通（`88 → 136 Hz`）保证两路相位同源；数学验算 `60 Hz – 10 kHz` 叠加误差 **`0.000000 dB`**、相位差 **`+0.00°`**，低频鼓点与中高频人声独立压限、零相位抵消、零抽吸。
- **Missing Fundamental 虚拟低音炮**：提取 `42–105 Hz` 真低音基波，生成严格隔直的 `115–250 Hz` 温暖泛音（`bassHarmMix=1.32`），浑厚有弹性且不增加物理振膜打底冲程。
- **Dolby Virtualizer 同款轻度串扰消除（`0.25 ms`）**：配合 4 阶不对称全通与早期反射（仅作用于 `> 280 Hz` 中高频），声场开阔有层次。
- **两级静音自动休眠**：保留 `v2.7` 低功耗机制（静音 1s / 无音频 3s 停功放，4s 释放 `BlackHole` 消除 `coreaudiod` 防休眠锁）。

## 编译与部署
```bash
clang++ -std=c++17 -O3 -arch arm64 -framework CoreAudio -framework CoreFoundation zhiyu_dsp.cpp -o zhiyu-dsp
mkdir -p ~/Library/Application\ Support/ZhiyuDSP ~/.config
cp zhiyu-dsp ~/Library/Application\ Support/ZhiyuDSP/zhiyu-dsp
cp v4.1_elastic_bass.conf ~/.config/zhiyu-dsp.conf
chmod +x ~/Library/Application\ Support/ZhiyuDSP/zhiyu-dsp
```
配置文件 `~/.config/zhiyu-dsp.conf` 支持 **30ms 实时热重载**，无需重编译或重启进程。

## 硬件核查备注
- 逐项比对原厂 `aw882xx_acf.bin` Music (`prof=0`) 106 个寄存器：4 颗 `AW88480` 仅 `0x07`（TDM slot `0xb000/0xb111/0xb222/0xb333`）不同，其余 105 个完全一致（对称全频，无硬件高低音分频）。
- 横屏实测左右声道物理映射 100% 正确（`slot 0/2` = 左侧两颗，`slot 1/3` = 右侧两颗）。
