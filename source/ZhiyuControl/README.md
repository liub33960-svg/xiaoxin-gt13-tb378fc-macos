# ZhiyuControl.app — 小新 GT 13 菜单栏一键控制中心

纯用户态、零内核风险，替代零散的 `ZhiyuRefresh.app` 与 `ZhiyuCharge.app`，统一整合以下 **10 项**高频功能：

1. **屏幕刷新率切换**：调用 CoreGraphics API（与系统设置同步），支持 `60 / 90 / 120 / 144 Hz`。
2. **自动旋屏 / 方向锁定**：通过 `SIGSTOP` / `SIGCONT` 控制用户态 `sm8750-rotated`，锁屏即停、解锁恢复，免 root 零延迟。
3. **虚拟键盘自动弹出开关（含锁屏自动保护）**：通过原生 `user.uid.<uid>.org.erhai.osk.mode` 协议控制 `ErhaiTouchKeyboard`；关闭自动弹出后日常手指点击输入框不再乱弹，**但在锁屏界面会自动临时恢复弹出以便输入密码，解锁后自动还原你的偏好**。
4. **双击亮屏待机时长调节（需 `v5.62+` 内核）**：直连 `Sm8750Policy` 的 `PowerKeySleepDelaySec`（免密码、无需终端实时生效），可选 **`关闭（按电源键立刻深睡）` / `30 秒` / `1 分钟` / `3 分钟` / `5 分钟` / `10 分钟`**。
   - **工作原理**：开启后，`ZhiyuControl` 自动向内核注册 `PowerKeyDisplaySleepHandler`；短按电源键时立刻通过 `/usr/bin/pmset displaysleepnow` 熄屏，设定时间内双击屏幕秒亮屏（并自动取消深睡），超时无人触碰则由内核自动下发 `kIOPMSleepNow` 进入真 `s2idle` 深睡（过夜仅掉 ~2% 电）；若退出 `ZhiyuControl`，短按电源键自动回退为原版立刻深睡，绝不失效。
5. **后置手电筒开关**：直连 `Sm8750Torch` IOKit 属性（默认 `100 mA`），实时显示亮灭状态。
6. **充电保护与旁路供电**：直连 `ZhiyuPower` IOKit，实时显示电量%、净电流、电压，支持原厂满速（`9.4A`）/ `80%` 限充 / `40%–60%` 插电 / 纯旁路供电，开机自动恢复上次模式。
7. **Wi-Fi 低延迟 / 省电切换**：直连 `sysctl machdep.sm8750_wifi_ps`。
8. **AirPlay 扩展屏 / 隔空播放接收器开关**：切换 `AirPlayRecieverEnabled`。
9. **TF 卡状态只读监控**：直连 `EldenSdhcDisk` 读取 `ZhiyuSdhcStatus`。
10. **一键重启切安卓**：弹二次确认后重启平板，在开机双系统选单按音量键切原厂安卓。

## 安装与开机自启指南（推荐做法）

1. 将解压后的 `ZhiyuControl.app` 拖入平板的 **`/Applications/`（应用程序）** 目录（覆盖旧版即可）。
2. 双击运行 `ZhiyuControl.app`，顶部菜单栏会出现控制中心图标。
3. **设置 100% 稳定的开机自启（推荐走 macOS 原生登录项）**：
   - 打开 **系统设置 → 通用 → 登录项与扩展**；
   - 在 **「登录时打开」** 点 `+`，选择「应用程序」里的 **`ZhiyuControl.app`**；
   - （若此前在菜单里勾过旧的「开机自动启动」，取消勾选即可，避免重复启动；新版也已修复 `LaunchAgent` 路径自动刷新与 `Aqua` 会话配置。）
4. 若此前单独装过 `ZhiyuRefresh` / `ZhiyuCharge`，建议退出并关闭它们的自启以避免菜单栏图标重复。

## 本地自行编译

在任意 ARM64 Mac（或小新平板本机）执行：

```bash
bash build_zhiyu_control.sh
```

编译产物位于 `build/ZhiyuControl.app`（已自动 ad-hoc 签名）。
