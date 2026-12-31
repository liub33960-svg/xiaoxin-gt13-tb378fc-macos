# ZhiyuControl.app — 小新 GT 13 菜单栏一键控制中心

纯用户态、零内核风险，替代零散的 `ZhiyuRefresh.app` 与 `ZhiyuCharge.app`，统一整合以下 8 项高频功能：

1. **屏幕刷新率切换**：调用 CoreGraphics API（与系统设置同步），支持 `60 / 90 / 120 / 144 Hz`。
2. **自动旋屏 / 方向锁定**：通过 `SIGSTOP` / `SIGCONT` 控制用户态 `sm8750-rotated`，锁屏即停、解锁恢复，免 root 零延迟。
3. **后置手电筒开关**：直连 `Sm8750Torch` IOKit 属性（默认 `100 mA`），实时显示亮灭状态。
4. **充电保护与旁路供电**：直连 `ZhiyuPower` IOKit，实时显示电量%、净电流、电压，支持原厂满速（`9.4A`）/ `80%` 限充 / `40%–60%` 插电 / 纯旁路供电，开机自动恢复上次模式。
5. **Wi-Fi 低延迟 / 省电切换**：直连 `sysctl machdep.sm8750_wifi_ps`。
6. **AirPlay 扩展屏 / 隔空播放接收器开关**：切换 `AirPlayRecieverEnabled`。
7. **TF 卡状态只读监控**：直连 `EldenSdhcDisk` 读取 `ZhiyuSdhcStatus`。
8. **一键重启切安卓**：弹二次确认后重启平板，在开机双系统选单按音量键切原厂安卓。

## 安装到平板
将 `ZhiyuControl.app` 拖入平板的 `/Applications/`，双击运行并在菜单栏勾选 **「开机自动启动」** 即可（若此前单独装过 `ZhiyuRefresh` / `ZhiyuCharge`，建议先退出并关闭它们的自启避免图标重复）。

## 本地编译
```bash
bash build_zhiyu_control.sh
```
