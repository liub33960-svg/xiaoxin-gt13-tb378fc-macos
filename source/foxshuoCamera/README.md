# foxshuoCamera

专为 **联想小新 Pad Pro GT 13（TB378FC）原生 macOS 27.3** 打造的原生平板横屏相机 App（纯 Swift + AppKit + AVFoundation + IOKit，免第三方依赖）。

## 已实机验证可用的功能

- **前后摄像头一键切换**：默认优先打开后置 `OV13B10`（配合 `v5.63` 支持 `DW9807` 自动对焦），前置自动镜像。
- **拍照 / 录像双模式**：支持快门白闪反馈、内置双麦收音、红色录制计时胶囊，自动保存至 `~/Pictures/foxshuoCamera/`。
- **直控后置闪光灯 / 补光灯**：直连内核 `Sm8750Torch` IOKit 属性 `sm8750-torch-set`（免 sudo），支持「关闭 / 常亮补光（100 mA）/ 拍照闪光」三档。
- **常用拍摄工具**：`1x / 1.5x / 2x / 3x` 变焦、九宫格构图线、倒计时（3s / 10s）、镜像开关、右下角缩略图点击直开。
- **快捷键**：`空格` 拍照/录停、`Tab` 切前后摄、`G` 开关九宫格。

## 当前已知限制（待完善）

- **目前仅支持连续自动对焦（中心区域测焦），无法自由选择对焦点**：底层 `ErhaiCameraExtension` 目前尚未向 `AVFoundation` 开放任意坐标 ROI 对焦接口，触控点选对焦待后续在驱动/扩展层补齐直控接口后完善。

## 安装与自行编译

- **直接安装**：在仓库 [Releases](https://github.com/liub33960-svg/xiaoxin-gt13-tb378fc-macos/releases) 下载 `foxshuoCamera.app.zip`，解压后拖入 `/Applications/` 双击运行，首次使用按系统提示授予相机与麦克风权限即可。
- **本地编译**：
  ```bash
  bash build.sh
  ```
