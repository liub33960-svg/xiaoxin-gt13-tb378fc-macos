// SPDX-License-Identifier: BSD-2-Clause-Patent
// foxshuoControl.app — 联想小新 Pad Pro GT 13（TB378FC）菜单栏控制中心
// 纯用户态、零内核风险：整合刷新率、自动旋屏/方向锁定、80%限充/旁路供电、后置手电筒、TF卡状态与重启切安卓。

import AppKit
import CoreGraphics
import Darwin
import Foundation
import IOKit
import SwiftUI
import notify

// MARK: - 1. 充电保护与旁路供电 (IOKit: ZhiyuPower)

enum ChargeMode: Int, CaseIterable {
    case stock = 0
    case limit80 = 2
    case window4060 = 3
    case bypass = 1

    var title: String {
        switch self {
        case .stock: return "原厂满速充电（9.4A）"
        case .limit80: return "80% 限充保护（76%–80%）"
        case .window4060: return "40%–60% 插电模式"
        case .bypass: return "纯旁路供电（不充不放）"
        }
    }

    var shortBadge: String {
        switch self {
        case .stock: return ""
        case .limit80: return "80%"
        case .window4060: return "60%"
        case .bypass: return "旁路"
        }
    }
}

struct PowerTelemetry {
    var available = false
    var ctrlEnabled = false
    var modeCode = 0
    var held = false
    var socPct = 0
    var netMa = 0
    var voltV = 0.0
    var fwLimitA = 0.0
    var online = false
}

enum PowerDriver {
    static func findService() -> (io_service_t, Bool) {
        let z = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("ZhiyuPower"))
        if z != 0 { return (z, false) }
        let e = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("ErhaiPower"))
        return (e, true)
    }

    static func readTelemetry() -> PowerTelemetry {
        var t = PowerTelemetry()
        let (svc, isErhai) = findService()
        guard svc != 0 else { return t }
        defer { IOObjectRelease(svc) }
        var propsRef: Unmanaged<CFMutableDictionary>?
        guard IORegistryEntryCreateCFProperties(svc, &propsRef, kCFAllocatorDefault, 0) == KERN_SUCCESS,
              let dict = propsRef?.takeRetainedValue() as? [String: Any] else { return t }
        t.available = true
        if isErhai {
            t.ctrlEnabled = true
            let cm = dict["ChargeModel"] as? [String: Any]
            let limit = (cm?["ChargeLimit"] as? Int)
                ?? (dict["ChargeLimit"] as? Int)
                ?? (dict["erhai-charge-limit"] as? Int)
                ?? 0
            if limit == 0 || limit >= 100 { t.modeCode = ChargeMode.stock.rawValue }
            else if limit >= 75 { t.modeCode = ChargeMode.limit80.rawValue }
            else if limit >= 58 { t.modeCode = ChargeMode.window4060.rawValue }
            else { t.modeCode = ChargeMode.bypass.rawValue }
            if let cm = cm {
                t.held = (cm["Held"] as? Bool) ?? (cm["BypassMode"] as? Bool) ?? false
            }
        } else {
            t.ctrlEnabled = (dict["ZhiyuChargeCtrlEnabled"] as? Bool) ?? false
            t.modeCode = (dict["ZhiyuChargeModeCode"] as? Int) ?? 0
            t.held = (dict["ZhiyuChargeHeld"] as? Bool) ?? false
        }
        if let cap = dict["PackCapacityHundredthPercent"] as? Int { t.socPct = cap / 100 }
        else if let cap = dict["CurrentCapacity"] as? Int { t.socPct = cap }
        if let ma = dict["NetChargeCurrentUA"] as? Int64 { t.netMa = Int(ma / 1000) }
        else if let ma = dict["NetChargeCurrentUA"] as? Int { t.netMa = ma / 1000 }
        else if let ma = dict["InstantAmperage"] as? Int { t.netMa = ma }
        if let uv = dict["PackVoltageUV"] as? Int { t.voltV = Double(uv) / 1_000_000.0 }
        else if let mv = dict["Voltage"] as? Int { t.voltV = Double(mv) / 1000.0 }
        if let ua = dict["FirmwareChargeLimitUA"] as? Int { t.fwLimitA = Double(ua) / 1_000_000.0 }
        if let on = dict["ExternalOnline"] as? Int { t.online = (on != 0) }
        else if let on = dict["ExternalConnected"] as? Bool { t.online = on }
        return t
    }

    static func setMode(_ mode: ChargeMode) -> kern_return_t {
        let (svc, isErhai) = findService()
        guard svc != 0 else { return KERN_FAILURE }
        defer { IOObjectRelease(svc) }
        if isErhai {
            // ErhaiPower (26C91): erhai-charge-limit (0 = 100% stock, 80 = 80% protect, 60 = 40-60%, 55 = bypass/hold)
            let pct: Int
            switch mode {
            case .stock: pct = 0
            case .limit80: pct = 80
            case .window4060: pct = 60
            case .bypass: pct = 55
            }
            let dict: [String: Any] = ["erhai-charge-limit": NSNumber(value: pct)]
            return IORegistryEntrySetCFProperties(svc, dict as CFDictionary)
        }
        let dict: [String: Any] = ["zhiyu-charge-mode": NSNumber(value: mode.rawValue)]
        return IORegistryEntrySetCFProperties(svc, dict as CFDictionary)
    }
}

// MARK: - 2. 后置手电筒 (IOKit: Sm8750Torch)

struct TorchState {
    var available = false
    var lit = false
    var writable = false
    var summary = ""
}

enum TorchDriver {
    static func findService() -> io_service_t {
        IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("Sm8750Torch"))
    }

    static func readState() -> TorchState {
        var st = TorchState()
        let svc = findService()
        guard svc != 0 else { return st }
        defer { IOObjectRelease(svc) }
        var propsRef: Unmanaged<CFMutableDictionary>?
        guard IORegistryEntryCreateCFProperties(svc, &propsRef, kCFAllocatorDefault, 0) == KERN_SUCCESS,
              let dict = propsRef?.takeRetainedValue() as? [String: Any] else { return st }
        st.available = true
        st.lit = (dict["sm8750-torch-lit"] as? Bool) ?? false
        if let lvl = dict["sm8750-torch"] as? Int { st.writable = lvl >= 2 }
        else if let lvlStr = dict["sm8750-torch"] as? String { st.writable = (Int(lvlStr) ?? 0) >= 2 }
        else { st.writable = true }
        st.summary = (dict["sm8750-torch-state"] as? String) ?? ""
        return st
    }

    static func setLit(_ on: Bool, ma: Int = 100) -> kern_return_t {
        let svc = findService()
        guard svc != 0 else { return KERN_FAILURE }
        defer { IOObjectRelease(svc) }
        let val: Any = on ? NSNumber(value: ma) : NSNumber(value: 0)
        let dict: [String: Any] = ["sm8750-torch-set": val]
        return IORegistryEntrySetCFProperties(svc, dict as CFDictionary)
    }
}

// MARK: - 2.5 短按电源键熄屏延迟深睡 (IOKit: Sm8750Policy PowerKeySleepDelaySec)

enum PowerKeyDelayController {
    static let prefKey = "ZhiyuControlPowerKeyDelaySec"
    static let options: [(title: String, sec: Int)] = [
        ("关闭（按电源键立刻深睡）", 0),
        ("30 秒后深睡", 30),
        ("1 分钟后深睡", 60),
        ("3 分钟后深睡", 180),
        ("5 分钟后深睡", 300),
        ("10 分钟后深睡", 600),
    ]

    private static var notifyPort: IONotificationPortRef?
    private static var interestNotif: io_object_t = 0
    private static var lastHandledReq: UInt32 = 0

    private static func findService() -> io_service_t {
        IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("Sm8750Policy"))
    }

    static func readDisplaySleepReq() -> UInt32 {
        let svc = findService()
        guard svc != 0 else { return 0 }
        defer { IOObjectRelease(svc) }
        guard let ref = IORegistryEntryCreateCFProperty(svc, "PowerKeyDisplaySleepReq" as CFString, kCFAllocatorDefault, 0),
              let num = ref.takeRetainedValue() as? NSNumber else {
            return 0
        }
        return num.uint32Value
    }

    static func setHandlerReady(_ ready: Bool) {
        let svc = findService()
        guard svc != 0 else { return }
        defer { IOObjectRelease(svc) }
        let dict: [String: Any] = ["PowerKeyDisplaySleepHandler": ready]
        _ = IORegistryEntrySetCFProperties(svc, dict as CFDictionary)
    }

    static func triggerDisplaySleepNow() {
        let task = Process()
        task.executableURL = URL(fileURLWithPath: "/usr/bin/pmset")
        task.arguments = ["displaysleepnow"]
        task.standardOutput = FileHandle.nullDevice
        task.standardError = FileHandle.nullDevice
        try? task.run()
    }

    static func startListening() {
        let svc = findService()
        guard svc != 0 else { return }
        defer { IOObjectRelease(svc) }
        lastHandledReq = readDisplaySleepReq()
        setHandlerReady(true)

        guard let port = IONotificationPortCreate(kIOMainPortDefault) else { return }
        notifyPort = port
        let src = IONotificationPortGetRunLoopSource(port).takeUnretainedValue()
        CFRunLoopAddSource(CFRunLoopGetMain(), src, .defaultMode)

        let cb: IOServiceInterestCallback = { _, _, _, _ in
            let req = PowerKeyDelayController.readDisplaySleepReq()
            if req != 0 && req != PowerKeyDelayController.lastHandledReq {
                PowerKeyDelayController.lastHandledReq = req
                PowerKeyDelayController.triggerDisplaySleepNow()
            }
        }
        _ = IOServiceAddInterestNotification(port, svc, kIOGeneralInterest, cb, nil, &interestNotif)
    }

    static func stopListening() {
        setHandlerReady(false)
        if interestNotif != 0 {
            IOObjectRelease(interestNotif)
            interestNotif = 0
        }
        if let port = notifyPort {
            IONotificationPortDestroy(port)
            notifyPort = nil
        }
    }

    static func readSeconds() -> Int? {
        let svc = findService()
        guard svc != 0 else { return nil }
        defer { IOObjectRelease(svc) }
        guard let ref = IORegistryEntryCreateCFProperty(svc, "PowerKeySleepDelaySec" as CFString, kCFAllocatorDefault, 0),
              let num = ref.takeRetainedValue() as? NSNumber else {
            return nil
        }
        return num.intValue
    }

    static func setSeconds(_ sec: Int) -> kern_return_t {
        let svc = findService()
        guard svc != 0 else { return KERN_FAILURE }
        defer { IOObjectRelease(svc) }
        let dict: [String: Any] = ["PowerKeySleepDelaySec": NSNumber(value: max(0, min(3600, sec)))]
        return IORegistryEntrySetCFProperties(svc, dict as CFDictionary)
    }

    static func shortLabel(for sec: Int) -> String {
        if sec <= 0 { return "关闭（立刻深睡）" }
        if sec % 60 == 0 { return "\(sec / 60) 分钟" }
        return "\(sec) 秒"
    }
}

// MARK: - 3. TF 卡状态只读读取 (IOKit: EldenSdhcDisk)

enum SdhcReader {
    static func readSummary() -> String? {
        let svc = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("EldenSdhcDisk"))
        guard svc != 0 else { return nil }
        defer { IOObjectRelease(svc) }
        guard let ref = IORegistryEntryCreateCFProperty(svc, "ZhiyuSdhcStatus" as CFString, kCFAllocatorDefault, 0),
              let raw = ref.takeRetainedValue() as? String else {
            return nil
        }
        // 解析例如: "READY mode=rw mid=0x03 pnm=SN128 sec=249737216 4bit 202MHz mbr=0xaa55"
        if raw.hasPrefix("READY") {
            let parts = raw.split(separator: " ")
            var pnm = ""
            var mode = ""
            var mhz = ""
            for p in parts {
                if p.hasPrefix("pnm=") { pnm = String(p.dropFirst(4)) }
                else if p.hasPrefix("mode=") { mode = p == "mode=rw" ? "读写" : "只读" }
                else if p.hasSuffix("MHz") { mhz = String(p) }
            }
            let detail = [pnm, mode, mhz].filter { !$0.isEmpty }.joined(separator: " · ")
            return detail.isEmpty ? "已挂载" : detail
        }
        if raw.hasPrefix("EJECTED") { return "已弹出" }
        if raw.hasPrefix("NO_CARD") { return "未插卡" }
        return "已就绪"
    }
}

// MARK: - 3.5 Wi-Fi 低延迟切换 (sysctl: machdep.sm8750_wifi_ps)

enum WifiController {
    private static let key = "machdep.sm8750_wifi_ps"

    static func readPowerSave() -> Int? {
        var value: Int32 = 0
        var size = MemoryLayout<Int32>.size
        guard sysctlbyname(key, &value, &size, nil, 0) == 0 else { return nil }
        return Int(value)
    }

    static func setPowerSave(_ value: Int) -> Bool {
        let v = (value == 0) ? 0 : 1
        let src = "do shell script \"/usr/sbin/sysctl -w \(key)=\(v)\" with administrator privileges"
        let script = NSAppleScript(source: src)
        var err: NSDictionary?
        _ = script?.executeAndReturnError(&err)
        return err == nil
    }
}

// MARK: - 3.6 AirPlay 扩展屏 / 隔空播放接收器开关

enum AirPlayReceiverController {
    private static let domain = "com.apple.controlcenter"
    private static let prefKey = "AirPlayRecieverEnabled" // Apple 历史拼写如此

    static func isEnabled() -> Bool {
        let task = Process()
        task.executableURL = URL(fileURLWithPath: "/usr/bin/defaults")
        task.arguments = ["-currentHost", "read", domain, prefKey]
        let pipe = Pipe()
        task.standardOutput = pipe
        task.standardError = FileHandle.nullDevice
        do {
            try task.run()
            task.waitUntilExit()
            guard task.terminationStatus == 0 else { return false }
            let out = String(data: pipe.fileHandleForReading.readDataToEndOfFile(), encoding: .utf8)?
                .trimmingCharacters(in: .whitespacesAndNewlines) ?? ""
            return out == "1" || out.lowercased() == "true"
        } catch {
            return false
        }
    }

    static func setEnabled(_ enabled: Bool) {
        let writeTask = Process()
        writeTask.executableURL = URL(fileURLWithPath: "/usr/bin/defaults")
        writeTask.arguments = ["-currentHost", "write", domain, prefKey, "-bool", enabled ? "true" : "false"]
        try? writeTask.run()
        writeTask.waitUntilExit()

        let kick = Process()
        kick.executableURL = URL(fileURLWithPath: "/usr/bin/killall")
        kick.arguments = ["ControlCenter"]
        kick.standardError = FileHandle.nullDevice
        try? kick.run()
        kick.waitUntilExit()
    }
}

// MARK: - 4. 自动旋屏与方向锁定 (sm8750-rotated SIGSTOP/SIGCONT)

enum RotateController {
    private static let processName = "sm8750-rotated"
    private static let prefKey = "ZhiyuControlRotationLocked"

    static var isLocked: Bool {
        get { UserDefaults.standard.bool(forKey: prefKey) }
        set { UserDefaults.standard.set(newValue, forKey: prefKey) }
    }

    static func findPid() -> pid_t? {
        let task = Process()
        task.executableURL = URL(fileURLWithPath: "/usr/bin/pgrep")
        task.arguments = ["-x", processName]
        let pipe = Pipe()
        task.standardOutput = pipe
        task.standardError = FileHandle.nullDevice
        do {
            try task.run()
            task.waitUntilExit()
            guard task.terminationStatus == 0 else { return nil }
            let data = pipe.fileHandleForReading.readDataToEndOfFile()
            let str = String(data: data, encoding: .utf8)?.trimmingCharacters(in: .whitespacesAndNewlines) ?? ""
            return str.split(whereSeparator: { $0.isNewline }).first.flatMap { pid_t($0) }
        } catch {
            return nil
        }
    }

    static func apply(locked: Bool) -> Bool {
        isLocked = locked
        guard let pid = findPid() else { return false }
        let sig: Int32 = locked ? SIGSTOP : SIGCONT
        return kill(pid, sig) == 0
    }
}

// MARK: - 5. 虚拟键盘自动弹出开关 (ErhaiTouchKeyboard 原生 ERHAI_OSK_MODE notify 协议)

enum KeyboardController {
    private static let oskProcessName = "erhai-osk"
    private static let prefKey = "ZhiyuControlKbdAutoShow"
    private static let modeBits: UInt64 = 7          // 26C91 ERHAI_OSK_MODE_BITS (OskPolicy.h)
    private static let modeManual: UInt64 = 1        // ERHAI_OSK_MANUAL: 桌面仅点菜单栏图标弹出/收起
    private static let modeAuto: UInt64 = 2          // ERHAI_OSK_AUTO: 桌面聚焦输入框自动弹出
    private static let modeFinger: UInt64 = 3        // ERHAI_OSK_FINGER: 锁屏手指点按即可弹出输入密码
    private static var modeToken: Int32 = 0
    private static var modeRegistered = false
    private static var lastAppliedMode: UInt64? = nil

    static var isAutoShowEnabled: Bool {
        get {
            // 默认关闭桌面自动乱弹；锁屏时仍自动切 modeFinger 弹出输入密码
            if UserDefaults.standard.object(forKey: prefKey) == nil { return false }
            return UserDefaults.standard.bool(forKey: prefKey)
        }
        set {
            UserDefaults.standard.set(newValue, forKey: prefKey)
        }
    }

    static var isScreenLocked: Bool {
        guard let dict = CGSessionCopyCurrentDictionary() as? [String: Any] else { return false }
        if let locked = dict["CGSSessionScreenIsLocked"] as? Bool { return locked }
        if let num = dict["CGSSessionScreenIsLocked"] as? NSNumber { return num.boolValue }
        return false
    }

    static func findOskPid() -> pid_t? {
        let task = Process()
        task.executableURL = URL(fileURLWithPath: "/usr/bin/pgrep")
        task.arguments = ["-x", oskProcessName]
        let pipe = Pipe()
        task.standardOutput = pipe
        task.standardError = FileHandle.nullDevice
        do {
            try task.run()
            task.waitUntilExit()
            guard task.terminationStatus == 0 else { return nil }
            let data = pipe.fileHandleForReading.readDataToEndOfFile()
            let str = String(data: data, encoding: .utf8)?.trimmingCharacters(in: .whitespacesAndNewlines) ?? ""
            return str.split(whereSeparator: { $0.isNewline }).first.flatMap { pid_t($0) }
        } catch {
            return nil
        }
    }

    private static func postTouchKeyboardMode(_ mode: UInt64) -> Bool {
        let name = "user.uid.\(getuid()).org.erhai.osk.mode"
        if !modeRegistered {
            if notify_register_check(name, &modeToken) != NOTIFY_STATUS_OK {
                return false
            }
            modeRegistered = true
        }
        let now = clock_gettime_nsec_np(CLOCK_UPTIME_RAW)
        let state = (now & ~modeBits) | (mode & modeBits)
        let s1 = notify_set_state(modeToken, state)
        let s2 = notify_post(name)
        return s1 == NOTIFY_STATUS_OK && s2 == NOTIFY_STATUS_OK
    }

    @discardableResult
    static func applyEffectiveMode(screenLocked: Bool? = nil) -> Bool {
        let locked = screenLocked ?? isScreenLocked
        if locked {
            if let pid = findOskPid() {
                _ = kill(pid, SIGCONT)
            }
            let ok = postTouchKeyboardMode(modeFinger)
            if ok { lastAppliedMode = modeFinger }
            return ok
        }
        if !isAutoShowEnabled {
            if let pid = findOskPid() {
                _ = kill(pid, SIGSTOP)
            }
            let ok = postTouchKeyboardMode(modeManual)
            if ok { lastAppliedMode = modeManual }
            return ok
        }
        let ok = postTouchKeyboardMode(modeAuto)
        if let pid = findOskPid() {
            _ = kill(pid, SIGCONT)
        }
        if ok { lastAppliedMode = modeAuto }
        return ok
    }

    static func syncIfLockStateChanged() {
        let locked = isScreenLocked
        let wantMode: UInt64 = locked ? modeFinger : (isAutoShowEnabled ? modeAuto : modeManual)
        if lastAppliedMode != wantMode {
            _ = applyEffectiveMode(screenLocked: locked)
        }
    }

    static func setAutoShow(enabled: Bool) -> Bool {
        isAutoShowEnabled = enabled
        // 锁屏时临时保持自动弹出，避免无法输入密码；解锁后自动恢复为用户偏好。
        return applyEffectiveMode(screenLocked: isScreenLocked)
    }
}

// MARK: - 6. 内屏刷新率切换 (CoreGraphics)

enum DisplayController {
    static func targetDisplayID() -> CGDirectDisplayID {
        let maxDisplays: UInt32 = 8
        var active = [CGDirectDisplayID](repeating: 0, count: Int(maxDisplays))
        var count: UInt32 = 0
        if CGGetActiveDisplayList(maxDisplays, &active, &count) == .success {
            let list = active.prefix(Int(count))
            if let builtin = list.first(where: { CGDisplayIsBuiltin($0) != 0 }) {
                return builtin
            }
        }
        return CGMainDisplayID()
    }

    static func currentHz(for id: CGDirectDisplayID) -> Int {
        guard let mode = CGDisplayCopyDisplayMode(id) else { return 0 }
        return Int(llround(mode.refreshRate))
    }

    static func availableRates(for id: CGDirectDisplayID) -> [Int] {
        guard let current = CGDisplayCopyDisplayMode(id) else { return [] }
        let opts = [kCGDisplayShowDuplicateLowResolutionModes: kCFBooleanTrue as Any] as CFDictionary
        guard let modes = CGDisplayCopyAllDisplayModes(id, opts) as? [CGDisplayMode] else { return [] }
        let w = current.width, h = current.height
        let pw = current.pixelWidth, ph = current.pixelHeight
        var rates = Set<Int>()
        for m in modes where m.width == w && m.height == h && m.pixelWidth == pw && m.pixelHeight == ph {
            let hz = Int(llround(m.refreshRate))
            if hz > 0 { rates.insert(hz) }
        }
        return rates.sorted()
    }

    @discardableResult
    static func switchDisplay(id: CGDirectDisplayID, toHz targetHz: Int) -> Bool {
        guard let current = CGDisplayCopyDisplayMode(id) else { return false }
        let opts = [kCGDisplayShowDuplicateLowResolutionModes: kCFBooleanTrue as Any] as CFDictionary
        guard let modes = CGDisplayCopyAllDisplayModes(id, opts) as? [CGDisplayMode] else { return false }
        let w = current.width, h = current.height
        let pw = current.pixelWidth, ph = current.pixelHeight
        guard let desired = modes.first(where: {
            $0.width == w && $0.height == h &&
            $0.pixelWidth == pw && $0.pixelHeight == ph &&
            Int(llround($0.refreshRate)) == targetHz
        }) else { return false }

        var cfg: CGDisplayConfigRef?
        guard CGBeginDisplayConfiguration(&cfg) == .success, let cfg else { return false }
        guard CGConfigureDisplayWithDisplayMode(cfg, id, desired, nil) == .success else {
            CGCancelDisplayConfiguration(cfg)
            return false
        }
        return CGCompleteDisplayConfiguration(cfg, .permanently) == .success
    }
}

// MARK: - 6. 控制中心数据模型 (ObservableObject)

@MainActor
final class ControlCenterModel: ObservableObject {
    @Published var curHz: Int = 120
    @Published var rates: [Int] = []
    @Published var pwr: PowerTelemetry = PowerTelemetry()
    @Published var curCharge: ChargeMode = .stock
    @Published var torch: TorchState = TorchState()
    @Published var hasRotate: Bool = false
    @Published var rotLocked: Bool = false
    @Published var kbdAuto: Bool = false
    @Published var delaySec: Int? = nil
    @Published var wifiPs: Int? = nil
    @Published var airplayOn: Bool = false
    @Published var sdhcSummary: String? = nil
    @Published var launchAtLogin: Bool = false

    weak var appDelegate: ZhiyuControlApp?

    func refresh() {
        let dispId = DisplayController.targetDisplayID()
        curHz = DisplayController.currentHz(for: dispId)
        rates = DisplayController.availableRates(for: dispId)
        pwr = PowerDriver.readTelemetry()
        curCharge = ChargeMode(rawValue: pwr.modeCode) ?? .stock
        torch = TorchDriver.readState()
        hasRotate = (RotateController.findPid() != nil)
        rotLocked = RotateController.isLocked
        kbdAuto = KeyboardController.isAutoShowEnabled
        delaySec = PowerKeyDelayController.readSeconds()
        wifiPs = WifiController.readPowerSave()
        airplayOn = AirPlayReceiverController.isEnabled()
        sdhcSummary = SdhcReader.readSummary()
        launchAtLogin = appDelegate?.isLaunchAtLoginEnabled ?? false
    }
}

// MARK: - 7. 控制中心 Bento UI (macOS Control Center 风格)

private struct BentoCard<Content: View>: View {
    let content: Content
    init(@ViewBuilder content: () -> Content) { self.content = content() }

    var body: some View {
        content
            .padding(10)
            .background(
                RoundedRectangle(cornerRadius: 13, style: .continuous)
                    .fill(Color.primary.opacity(0.055))
            )
            .overlay(
                RoundedRectangle(cornerRadius: 13, style: .continuous)
                    .strokeBorder(Color.primary.opacity(0.085), lineWidth: 0.6)
            )
    }
}

private struct BentoTileButton: View {
    let title: String
    let subtitle: String
    let systemImage: String
    let active: Bool
    let accent: Color
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            HStack(spacing: 9) {
                ZStack {
                    Circle()
                        .fill(active ? accent : Color.primary.opacity(0.10))
                        .frame(width: 28, height: 28)
                    Image(systemName: systemImage)
                        .font(.system(size: 13, weight: .semibold))
                        .foregroundStyle(active ? Color.white : Color.primary.opacity(0.85))
                }
                VStack(alignment: .leading, spacing: 1) {
                    Text(title)
                        .font(.system(size: 12, weight: .semibold))
                        .foregroundStyle(.primary)
                        .lineLimit(1)
                    Text(subtitle)
                        .font(.system(size: 10, weight: .regular))
                        .foregroundStyle(active ? accent : Color.secondary)
                        .lineLimit(1)
                }
                Spacer(minLength: 0)
            }
            .padding(.horizontal, 10)
            .padding(.vertical, 9)
            .frame(maxWidth: .infinity)
            .background(
                RoundedRectangle(cornerRadius: 13, style: .continuous)
                    .fill(active ? accent.opacity(0.14) : Color.primary.opacity(0.055))
            )
            .overlay(
                RoundedRectangle(cornerRadius: 13, style: .continuous)
                    .strokeBorder(active ? accent.opacity(0.35) : Color.primary.opacity(0.085), lineWidth: 0.7)
            )
            .contentShape(RoundedRectangle(cornerRadius: 13, style: .continuous))
        }
        .buttonStyle(.plain)
    }
}

private struct PillSegment<Item: Hashable>: View {
    let items: [(label: String, value: Item)]
    let selected: Item
    let accent: Color
    let onSelect: (Item) -> Void

    var body: some View {
        HStack(spacing: 4) {
            ForEach(items, id: \.value) { item in
                let isSel = (item.value == selected)
                Button {
                    onSelect(item.value)
                } label: {
                    Text(item.label)
                        .font(.system(size: 11, weight: isSel ? .semibold : .medium))
                        .foregroundStyle(isSel ? Color.white : Color.primary.opacity(0.85))
                        .frame(maxWidth: .infinity)
                        .padding(.vertical, 5)
                        .background(
                            RoundedRectangle(cornerRadius: 8, style: .continuous)
                                .fill(isSel ? accent : Color.primary.opacity(0.06))
                        )
                        .contentShape(RoundedRectangle(cornerRadius: 8, style: .continuous))
                }
                .buttonStyle(.plain)
            }
        }
    }
}

struct ControlCenterView: View {
    @ObservedObject var model: ControlCenterModel

    private var batteryIcon: String {
        if model.pwr.held { return "powerplug.fill" }
        if model.pwr.online { return "bolt.batteryblock.fill" }
        if model.pwr.socPct >= 75 { return "battery.100" }
        if model.pwr.socPct >= 50 { return "battery.75" }
        if model.pwr.socPct >= 25 { return "battery.50" }
        return "battery.25"
    }

    private var batteryColor: Color {
        if model.pwr.held { return .orange }
        if model.pwr.online { return .green }
        if model.pwr.socPct <= 20 { return .red }
        return .secondary
    }

    var body: some View {
        VStack(spacing: 9) {
            // 顶部标题与电池遥测胶囊
            HStack(spacing: 8) {
                HStack(spacing: 6) {
                    Image(systemName: "ipad.landscape")
                        .font(.system(size: 13, weight: .semibold))
                        .foregroundStyle(.secondary)
                    Text("小新 GT 13")
                        .font(.system(size: 13, weight: .semibold))
                }
                Spacer()
                if model.pwr.available {
                    HStack(spacing: 4) {
                        Image(systemName: batteryIcon)
                            .font(.system(size: 11, weight: .semibold))
                            .foregroundStyle(batteryColor)
                        Text("\(model.pwr.socPct)%")
                            .font(.system(size: 11, weight: .semibold).monospacedDigit())
                        Text("·")
                            .foregroundStyle(.tertiary)
                        Text("\(model.pwr.netMa >= 0 ? "+" : "")\(model.pwr.netMa) mA")
                            .font(.system(size: 10.5, weight: .medium).monospacedDigit())
                            .foregroundStyle(.secondary)
                    }
                    .padding(.horizontal, 8)
                    .padding(.vertical, 3.5)
                    .background(Capsule().fill(Color.primary.opacity(0.065)))
                }
            }
            .padding(.horizontal, 2)

            // 2x2 核心功能控制瓷砖
            LazyVGrid(columns: [GridItem(.flexible(), spacing: 8), GridItem(.flexible(), spacing: 8)], spacing: 8) {
                if model.torch.available && model.torch.writable {
                    BentoTileButton(
                        title: "手电筒",
                        subtitle: model.torch.lit ? "已开启" : "已关闭",
                        systemImage: model.torch.lit ? "flashlight.on.fill" : "flashlight.off.fill",
                        active: model.torch.lit,
                        accent: .orange
                    ) { model.appDelegate?.toggleTorch() }
                }

                if model.hasRotate {
                    BentoTileButton(
                        title: "旋屏锁定",
                        subtitle: model.rotLocked ? "已锁定" : "自动旋转",
                        systemImage: model.rotLocked ? "lock.rotation" : "rectangle.portrait.rotate",
                        active: model.rotLocked,
                        accent: .indigo
                    ) { model.appDelegate?.toggleRotationLock() }
                }

                BentoTileButton(
                    title: "桌面键盘",
                    subtitle: model.kbdAuto ? "自动弹出" : "仅锁屏弹出",
                    systemImage: model.kbdAuto ? "keyboard.fill" : "keyboard",
                    active: model.kbdAuto,
                    accent: .blue
                ) { model.appDelegate?.toggleKeyboardAutoShow() }

                BentoTileButton(
                    title: "AirPlay 副屏",
                    subtitle: model.airplayOn ? "接收开启" : "已关闭",
                    systemImage: "airplayvideo",
                    active: model.airplayOn,
                    accent: .cyan
                ) { model.appDelegate?.toggleAirPlayReceiver() }
            }

            // 屏幕刷新率
            if !model.rates.isEmpty {
                BentoCard {
                    VStack(alignment: .leading, spacing: 7) {
                        HStack {
                            Label("刷新率", systemImage: "display")
                                .font(.system(size: 11.5, weight: .semibold))
                                .foregroundStyle(.secondary)
                            Spacer()
                            Text(model.curHz > 0 ? "\(model.curHz) Hz" : "未知")
                                .font(.system(size: 11, weight: .semibold).monospacedDigit())
                                .foregroundStyle(.primary)
                        }
                        PillSegment(
                            items: model.rates.map { ("\($0) Hz", $0) },
                            selected: model.curHz,
                            accent: .accentColor
                        ) { hz in model.appDelegate?.selectRateValue(hz) }
                    }
                }
            }

            // 电池充电保护 / 旁路供电
            if model.pwr.available && model.pwr.ctrlEnabled {
                BentoCard {
                    VStack(alignment: .leading, spacing: 7) {
                        HStack {
                            Label("充电保护", systemImage: "battery.100.bolt")
                                .font(.system(size: 11.5, weight: .semibold))
                                .foregroundStyle(.secondary)
                            Spacer()
                            Text(model.curCharge == .stock ? "原厂满速" : model.curCharge.shortBadge)
                                .font(.system(size: 11, weight: .semibold))
                                .foregroundStyle(model.curCharge == .stock ? Color.secondary : Color.green)
                        }
                        PillSegment(
                            items: [
                                ("满速", ChargeMode.stock),
                                ("80%", ChargeMode.limit80),
                                ("60%", ChargeMode.window4060),
                                ("旁路", ChargeMode.bypass),
                            ],
                            selected: model.curCharge,
                            accent: .green
                        ) { mode in model.appDelegate?.selectChargeModeValue(mode) }
                    }
                }
            }

            // 双击亮屏待机时长
            if let sec = model.delaySec {
                BentoCard {
                    VStack(alignment: .leading, spacing: 7) {
                        HStack {
                            Label("双击亮屏待机", systemImage: "hand.tap.fill")
                                .font(.system(size: 11.5, weight: .semibold))
                                .foregroundStyle(.secondary)
                            Spacer()
                            Text(PowerKeyDelayController.shortLabel(for: sec))
                                .font(.system(size: 11, weight: .semibold))
                                .foregroundStyle(sec > 0 ? Color.accentColor : Color.secondary)
                        }
                        PillSegment(
                            items: [
                                ("关", 0), ("30s", 30), ("1m", 60),
                                ("3m", 180), ("5m", 300), ("10m", 600),
                            ],
                            selected: sec,
                            accent: .accentColor
                        ) { val in model.appDelegate?.selectPowerKeyDelayValue(val) }
                    }
                }
            }

            // Wi-Fi 低延迟 & TF 卡状态（紧凑单行）
            if model.wifiPs != nil || model.sdhcSummary != nil {
                HStack(spacing: 8) {
                    if let ps = model.wifiPs {
                        let low = (ps == 0)
                        Button {
                            model.appDelegate?.toggleWifiLowLatency()
                        } label: {
                            HStack(spacing: 5) {
                                Image(systemName: "wifi")
                                    .font(.system(size: 11, weight: .semibold))
                                    .foregroundStyle(low ? Color.white : Color.primary)
                                Text(low ? "Wi-Fi 低延迟" : "Wi-Fi 省电")
                                    .font(.system(size: 11, weight: .medium))
                                    .foregroundStyle(low ? Color.white : Color.primary)
                            }
                            .padding(.horizontal, 10)
                            .padding(.vertical, 6)
                            .background(
                                RoundedRectangle(cornerRadius: 10, style: .continuous)
                                    .fill(low ? Color.blue : Color.primary.opacity(0.06))
                            )
                        }
                        .buttonStyle(.plain)
                    }
                    if let sdhc = model.sdhcSummary {
                        HStack(spacing: 5) {
                            Image(systemName: "sdcard.fill")
                                .font(.system(size: 10.5))
                                .foregroundStyle(.secondary)
                            Text(sdhc)
                                .font(.system(size: 10.5, weight: .medium).monospacedDigit())
                                .foregroundStyle(.secondary)
                                .lineLimit(1)
                        }
                        .frame(maxWidth: .infinity, alignment: .leading)
                        .padding(.horizontal, 9)
                        .padding(.vertical, 6)
                        .background(
                            RoundedRectangle(cornerRadius: 10, style: .continuous)
                                .fill(Color.primary.opacity(0.05))
                        )
                    }
                }
            }

            Divider().opacity(0.5)

            // 底部极简快捷栏
            HStack(spacing: 6) {
                if !FileManager.default.fileExists(atPath: "/System/Library/LaunchAgents/org.foxshuo.control.plist") {
                    FooterPill(
                        title: "自启",
                        icon: model.launchAtLogin ? "checkmark.circle.fill" : "circle",
                        tint: model.launchAtLogin ? .accentColor : .secondary
                    ) { model.appDelegate?.toggleLaunchAtLogin() }
                }

                FooterPill(title: "检查更新", icon: "arrow.triangle.2.circlepath", tint: .secondary) {
                    model.appDelegate?.checkForUpdates()
                }

                FooterPill(title: "重启 / 切安卓", icon: "power", tint: .orange) {
                    model.appDelegate?.promptReboot()
                }

                FooterPill(title: "退出", icon: "xmark.circle", tint: .secondary) {
                    model.appDelegate?.quitApp()
                }
            }
        }
        .padding(12)
        .frame(width: 308)
    }
}

private struct FooterPill: View {
    let title: String
    let icon: String
    let tint: Color
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            HStack(spacing: 3.5) {
                Image(systemName: icon)
                    .font(.system(size: 10.5, weight: .semibold))
                    .foregroundStyle(tint)
                Text(title)
                    .font(.system(size: 10.5, weight: .medium))
                    .foregroundStyle(.primary.opacity(0.88))
            }
            .frame(maxWidth: .infinity)
            .padding(.vertical, 5.5)
            .background(
                RoundedRectangle(cornerRadius: 8, style: .continuous)
                    .fill(Color.primary.opacity(0.055))
            )
            .contentShape(RoundedRectangle(cornerRadius: 8, style: .continuous))
        }
        .buttonStyle(.plain)
    }
}

// MARK: - 8. 菜单栏主程序 (NSPopover 控制中心宿主)

@MainActor
final class ZhiyuControlApp: NSObject, NSApplicationDelegate {
    private var statusItem: NSStatusItem!
    private var popover: NSPopover!
    private let model = ControlCenterModel()
    private var timer: Timer?
    private let chargePrefKey = "ZhiyuControlSavedChargeMode"
    private let launchAgentLabel = "com.foxshuo.control"

    private var launchAgentURL: URL {
        FileManager.default.homeDirectoryForCurrentUser
            .appendingPathComponent("Library/LaunchAgents/\(launchAgentLabel).plist")
    }

    var isLaunchAtLoginEnabled: Bool {
        FileManager.default.fileExists(atPath: launchAgentURL.path)
            || FileManager.default.fileExists(atPath: "/System/Library/LaunchAgents/org.foxshuo.control.plist")
    }

    func applicationDidFinishLaunching(_ notification: Notification) {
        // 单实例防重：避免系统级 LaunchAgent 与用户手动打开同时出现双图标
        if let bid = Bundle.main.bundleIdentifier {
            let others = NSRunningApplication.runningApplications(withBundleIdentifier: bid)
                .filter { $0.processIdentifier != ProcessInfo.processInfo.processIdentifier }
            if !others.isEmpty {
                NSApp.terminate(nil)
                return
            }
        }
        model.appDelegate = self

        statusItem = NSStatusBar.system.statusItem(withLength: NSStatusItem.variableLength)
        if let btn = statusItem.button {
            btn.target = self
            btn.action = #selector(togglePopover(_:))
        }

        let pop = NSPopover()
        pop.behavior = .transient
        pop.animates = true
        let hosting = NSHostingController(rootView: ControlCenterView(model: model))
        hosting.sizingOptions = .preferredContentSize
        pop.contentViewController = hosting
        popover = pop

        // 恢复上次保存的限充/旁路模式
        if UserDefaults.standard.object(forKey: chargePrefKey) != nil {
            let saved = UserDefaults.standard.integer(forKey: chargePrefKey)
            if let m = ChargeMode(rawValue: saved), m != .stock {
                _ = PowerDriver.setMode(m)
            }
        }
        // 恢复上次保存的旋屏锁定状态
        if RotateController.isLocked {
            _ = RotateController.apply(locked: true)
        }
        // 恢复上次保存的键盘自动弹出状态（默认 false：桌面不乱弹，锁屏自动弹）
        _ = KeyboardController.applyEffectiveMode()

        // 恢复上次保存的双击亮屏延迟深睡秒数，并注册熄屏处理器
        if UserDefaults.standard.object(forKey: PowerKeyDelayController.prefKey) != nil {
            let savedSec = UserDefaults.standard.integer(forKey: PowerKeyDelayController.prefKey)
            _ = PowerKeyDelayController.setSeconds(savedSec)
        }
        if FileManager.default.fileExists(atPath: launchAgentURL.path) {
            writeLaunchAgentPlist()
        }
        PowerKeyDelayController.startListening()

        let dnc = DistributedNotificationCenter.default()
        dnc.addObserver(
            self, selector: #selector(handleScreenLocked),
            name: NSNotification.Name("com.apple.screenIsLocked"), object: nil
        )
        dnc.addObserver(
            self, selector: #selector(handleScreenUnlocked),
            name: NSNotification.Name("com.apple.screenIsUnlocked"), object: nil
        )
        NSWorkspace.shared.notificationCenter.addObserver(
            self, selector: #selector(handleScreenLocked),
            name: NSWorkspace.screensDidSleepNotification, object: nil
        )
        NotificationCenter.default.addObserver(
            self, selector: #selector(refreshAll),
            name: NSApplication.didChangeScreenParametersNotification, object: nil
        )
        NSWorkspace.shared.notificationCenter.addObserver(
            self, selector: #selector(refreshAll),
            name: NSWorkspace.didWakeNotification, object: nil
        )

        refreshAll()
        timer = Timer.scheduledTimer(withTimeInterval: 3.0, repeats: true) { [weak self] _ in
            Task { @MainActor in
                KeyboardController.syncIfLockStateChanged()
                self?.refreshAll()
            }
        }
    }

    @objc private func togglePopover(_ sender: AnyObject?) {
        guard let btn = statusItem.button else { return }
        if popover.isShown {
            popover.performClose(sender)
        } else {
            refreshAll()
            NSApp.activate(ignoringOtherApps: true)
            popover.show(relativeTo: btn.bounds, of: btn, preferredEdge: .minY)
        }
    }

    @objc private func handleScreenLocked() {
        _ = KeyboardController.applyEffectiveMode(screenLocked: true)
    }

    @objc private func handleScreenUnlocked() {
        _ = KeyboardController.applyEffectiveMode(screenLocked: false)
        refreshAll()
    }

    @objc private func refreshAll() {
        KeyboardController.syncIfLockStateChanged()
        model.refresh()
        updateStatusButton()
    }

    private func updateStatusButton() {
        guard let btn = statusItem.button else { return }
        let sym: String
        if model.torch.lit {
            sym = "flashlight.on.fill"
        } else if model.pwr.held {
            sym = "powerplug.fill"
        } else if model.rotLocked {
            sym = "lock.rotation"
        } else {
            sym = "switch.2"
        }
        btn.image = NSImage(systemSymbolName: sym, accessibilityDescription: "foxshuoControl")
        var tags: [String] = []
        if model.curHz > 0 { tags.append("\(model.curHz)") }
        if !model.curCharge.shortBadge.isEmpty { tags.append(model.curCharge.shortBadge) }
        btn.title = tags.isEmpty ? "" : " " + tags.joined(separator: "·")
        btn.toolTip = "小新 GT 13 控制中心"
    }

    func selectRateValue(_ hz: Int) {
        let id = DisplayController.targetDisplayID()
        if !DisplayController.switchDisplay(id: id, toHz: hz) {
            NSSound.beep()
        }
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.15) { [weak self] in
            self?.refreshAll()
        }
    }

    func toggleRotationLock() {
        let next = !RotateController.isLocked
        if !RotateController.apply(locked: next) {
            NSSound.beep()
        }
        refreshAll()
    }

    func toggleKeyboardAutoShow() {
        let next = !KeyboardController.isAutoShowEnabled
        if !KeyboardController.setAutoShow(enabled: next) {
            NSSound.beep()
        }
        refreshAll()
    }

    func selectPowerKeyDelayValue(_ sec: Int) {
        let kr = PowerKeyDelayController.setSeconds(sec)
        if kr == KERN_SUCCESS {
            UserDefaults.standard.set(sec, forKey: PowerKeyDelayController.prefKey)
        } else {
            NSSound.beep()
        }
        refreshAll()
    }

    func toggleTorch() {
        let st = TorchDriver.readState()
        let kr = TorchDriver.setLit(!st.lit, ma: 100)
        if kr != KERN_SUCCESS {
            NSSound.beep()
        }
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.2) { [weak self] in
            self?.refreshAll()
        }
    }

    func toggleWifiLowLatency() {
        guard let cur = WifiController.readPowerSave() else {
            NSSound.beep()
            return
        }
        let target = (cur == 0) ? 1 : 0
        if !WifiController.setPowerSave(target) {
            NSSound.beep()
        }
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.3) { [weak self] in
            self?.refreshAll()
        }
    }

    func toggleAirPlayReceiver() {
        let next = !AirPlayReceiverController.isEnabled()
        AirPlayReceiverController.setEnabled(next)
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.3) { [weak self] in
            self?.refreshAll()
        }
    }

    func selectChargeModeValue(_ mode: ChargeMode) {
        let kr = PowerDriver.setMode(mode)
        if kr == KERN_SUCCESS {
            UserDefaults.standard.set(mode.rawValue, forKey: chargePrefKey)
        } else {
            let alert = NSAlert()
            alert.messageText = "切换充电模式失败"
            alert.informativeText = String(format: "IORegistryEntrySetCFProperties 返回 0x%08x", kr)
            alert.runModal()
        }
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.4) { [weak self] in
            self?.refreshAll()
        }
    }

    func checkForUpdates() {
        popover.performClose(nil)
        let currentVer = (Bundle.main.infoDictionary?["CFBundleShortVersionString"] as? String) ?? "1.2.3"
        let apiURL = URL(string: "https://api.github.com/repos/liub33960-svg/xiaoxin-gt13-tb378fc-macos/releases/latest")!
        var req = URLRequest(url: apiURL)
        req.setValue("foxshuoControl/\(currentVer)", forHTTPHeaderField: "User-Agent")
        req.timeoutInterval = 15

        URLSession.shared.dataTask(with: req) { data, _, err in
            DispatchQueue.main.async {
                NSApp.activate(ignoringOtherApps: true)
                if let err {
                    let a = NSAlert()
                    a.messageText = "检查更新失败"
                    a.informativeText = err.localizedDescription
                    a.runModal()
                    return
                }
                guard let data,
                      let json = try? JSONSerialization.jsonObject(with: data) as? [String: Any],
                      let tag = json["tag_name"] as? String,
                      let assets = json["assets"] as? [[String: Any]] else {
                    let a = NSAlert()
                    a.messageText = "未解析到发布信息"
                    a.runModal()
                    return
                }
                let latestVer = tag.hasPrefix("v") ? String(tag.dropFirst()) : tag
                let asset = assets.first { ($0["name"] as? String) == "foxshuoControl.app.zip" }
                guard let dlStr = asset?["browser_download_url"] as? String, let dlURL = URL(string: dlStr) else {
                    let a = NSAlert()
                    a.messageText = "当前版本 v\(currentVer)"
                    a.informativeText = "最新 Release（\(tag)）未包含 foxshuoControl.app.zip。"
                    a.runModal()
                    return
                }
                if latestVer.compare(currentVer, options: .numeric) != .orderedDescending {
                    let a = NSAlert()
                    a.messageText = "foxshuoControl 已是最新版本"
                    a.informativeText = "当前版本：v\(currentVer)（GitHub 最新：\(tag)）"
                    a.runModal()
                    return
                }
                let body = (json["body"] as? String) ?? ""
                let alert = NSAlert()
                alert.messageText = "发现新版本 \(tag)（当前 v\(currentVer)）"
                alert.informativeText = String(body.prefix(360)) + (body.count > 360 ? "\n…" : "")
                alert.addButton(withTitle: "立即下载并自动更新")
                alert.addButton(withTitle: "稍后")
                if alert.runModal() == .alertFirstButtonReturn {
                    self.downloadAndInstallUpdate(from: dlURL, appName: "foxshuoControl.app")
                }
            }
        }.resume()
    }

    private func downloadAndInstallUpdate(from url: URL, appName: String) {
        URLSession.shared.downloadTask(with: url) { tmpZip, _, err in
            guard let tmpZip, err == nil else {
                DispatchQueue.main.async {
                    let a = NSAlert()
                    a.messageText = "下载更新包失败"
                    a.informativeText = err?.localizedDescription ?? "未知错误"
                    a.runModal()
                }
                return
            }
            let fm = FileManager.default
            let stage = URL(fileURLWithPath: NSTemporaryDirectory()).appendingPathComponent("foxshuo_upd_\(UUID().uuidString)")
            try? fm.createDirectory(at: stage, withIntermediateDirectories: true)
            let zipDst = stage.appendingPathComponent("pkg.zip")
            try? fm.moveItem(at: tmpZip, to: zipDst)

            let unzip = Process()
            unzip.executableURL = URL(fileURLWithPath: "/usr/bin/ditto")
            unzip.arguments = ["-xk", zipDst.path, stage.path]
            try? unzip.run()
            unzip.waitUntilExit()

            let newApp = stage.appendingPathComponent(appName)
            guard unzip.terminationStatus == 0, fm.fileExists(atPath: newApp.path) else {
                DispatchQueue.main.async {
                    let a = NSAlert()
                    a.messageText = "解压更新包失败"
                    a.runModal()
                }
                return
            }

            let curApp = Bundle.main.bundlePath
            let script = """
            sleep 0.6
            rm -rf "\(curApp)"
            mv "\(newApp.path)" "\(curApp)"
            rm -rf "\(stage.path)"
            open "\(curApp)"
            """
            let sh = Process()
            sh.executableURL = URL(fileURLWithPath: "/bin/sh")
            sh.arguments = ["-c", script]
            try? sh.run()
            DispatchQueue.main.async { NSApp.terminate(nil) }
        }.resume()
    }

    func promptReboot() {
        popover.performClose(nil)
        NSApp.activate(ignoringOtherApps: true)
        let alert = NSAlert()
        alert.messageText = "重启小新 GT 13？"
        alert.informativeText = "重启后会在极简蓝黄液态玻璃选单停留 5 秒，按音量键即可切换进原厂安卓。"
        alert.addButton(withTitle: "立即重启")
        alert.addButton(withTitle: "取消")
        if alert.runModal() == .alertFirstButtonReturn {
            let script = NSAppleScript(source: "tell application \"System Events\" to restart")
            var err: NSDictionary?
            script?.executeAndReturnError(&err)
        }
    }

    private func writeLaunchAgentPlist() {
        let dir = launchAgentURL.deletingLastPathComponent()
        try? FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
        let execPath = Bundle.main.executablePath ?? "/Applications/foxshuoControl.app/Contents/MacOS/foxshuoControl"
        let plist: [String: Any] = [
            "Label": launchAgentLabel,
            "ProgramArguments": [execPath],
            "RunAtLoad": true,
            "KeepAlive": false,
            "LimitLoadToSessionType": "Aqua",
            "ProcessType": "Interactive",
        ]
        if let data = try? PropertyListSerialization.data(fromPropertyList: plist, format: .xml, options: 0) {
            try? data.write(to: launchAgentURL)
        }
    }

    func toggleLaunchAtLogin() {
        let fm = FileManager.default
        if fm.fileExists(atPath: launchAgentURL.path) {
            try? fm.removeItem(at: launchAgentURL)
        } else {
            writeLaunchAgentPlist()
        }
        refreshAll()
    }

    func applicationWillTerminate(_ notification: Notification) {
        PowerKeyDelayController.stopListening()
    }

    func quitApp() {
        NSApp.terminate(nil)
    }
}

@main
enum Main {
    static func main() {
        let app = NSApplication.shared
        app.setActivationPolicy(.accessory)
        let delegate = ZhiyuControlApp()
        app.delegate = delegate
        app.run()
    }
}
