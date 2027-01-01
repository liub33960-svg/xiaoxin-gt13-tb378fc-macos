// SPDX-License-Identifier: BSD-2-Clause-Patent
// foxshuoControl.app — 联想小新 Pad Pro GT 13（TB378FC）菜单栏控制中心
// 纯用户态、零内核风险：整合刷新率、自动旋屏/方向锁定、80%限充/旁路供电、后置手电筒、TF卡状态与重启切安卓。

import AppKit
import CoreGraphics
import Darwin
import Foundation
import IOKit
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
    static func findService() -> io_service_t {
        IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("ZhiyuPower"))
    }

    static func readTelemetry() -> PowerTelemetry {
        var t = PowerTelemetry()
        let svc = findService()
        guard svc != 0 else { return t }
        defer { IOObjectRelease(svc) }
        var propsRef: Unmanaged<CFMutableDictionary>?
        guard IORegistryEntryCreateCFProperties(svc, &propsRef, kCFAllocatorDefault, 0) == KERN_SUCCESS,
              let dict = propsRef?.takeRetainedValue() as? [String: Any] else { return t }
        t.available = true
        t.ctrlEnabled = (dict["ZhiyuChargeCtrlEnabled"] as? Bool) ?? false
        t.modeCode = (dict["ZhiyuChargeModeCode"] as? Int) ?? 0
        t.held = (dict["ZhiyuChargeHeld"] as? Bool) ?? false
        if let cap = dict["PackCapacityHundredthPercent"] as? Int { t.socPct = cap / 100 }
        if let ma = dict["NetChargeCurrentUA"] as? Int64 { t.netMa = Int(ma / 1000) }
        else if let ma = dict["NetChargeCurrentUA"] as? Int { t.netMa = ma / 1000 }
        if let uv = dict["PackVoltageUV"] as? Int { t.voltV = Double(uv) / 1_000_000.0 }
        if let ua = dict["FirmwareChargeLimitUA"] as? Int { t.fwLimitA = Double(ua) / 1_000_000.0 }
        if let on = dict["ExternalOnline"] as? Int { t.online = (on != 0) }
        return t
    }

    static func setMode(_ mode: ChargeMode) -> kern_return_t {
        let svc = findService()
        guard svc != 0 else { return KERN_FAILURE }
        defer { IOObjectRelease(svc) }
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
    private static let modeBits: UInt64 = 3          // ERHAI_OSK_MODE_BITS
    private static let modeManual: UInt64 = 0        // ERHAI_OSK_MANUAL: 仅点菜单栏图标弹出/收起
    private static let modeAuto: UInt64 = 1          // ERHAI_OSK_AUTO: 聚焦自动弹出
    private static var modeToken: Int32 = 0
    private static var modeRegistered = false
    private static var lastAppliedMode: UInt64? = nil

    static var isAutoShowEnabled: Bool {
        get {
            if UserDefaults.standard.object(forKey: prefKey) == nil { return true }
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
        let wantAuto = locked ? true : isAutoShowEnabled
        if !wantAuto {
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
        let wantMode: UInt64 = (isScreenLocked || isAutoShowEnabled) ? modeAuto : modeManual
        if lastAppliedMode != wantMode {
            _ = applyEffectiveMode(screenLocked: isScreenLocked)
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

// MARK: - 6. 菜单栏主程序

@MainActor
final class ZhiyuControlApp: NSObject, NSApplicationDelegate {
    private var statusItem: NSStatusItem!
    private var menu = NSMenu()
    private var timer: Timer?
    private let chargePrefKey = "ZhiyuControlSavedChargeMode"
    private let launchAgentLabel = "com.foxshuo.control"

    private var launchAgentURL: URL {
        FileManager.default.homeDirectoryForCurrentUser
            .appendingPathComponent("Library/LaunchAgents/\(launchAgentLabel).plist")
    }

    func applicationDidFinishLaunching(_ notification: Notification) {
        statusItem = NSStatusBar.system.statusItem(withLength: NSStatusItem.variableLength)
        statusItem.menu = menu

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
        // 恢复上次保存的键盘自动弹出状态
        if !KeyboardController.isAutoShowEnabled {
            _ = KeyboardController.applyEffectiveMode()
        }
        // 恢复上次保存的双击亮屏延迟深睡秒数，并注册熄屏处理器
        if UserDefaults.standard.object(forKey: PowerKeyDelayController.prefKey) != nil {
            let savedSec = UserDefaults.standard.integer(forKey: PowerKeyDelayController.prefKey)
            _ = PowerKeyDelayController.setSeconds(savedSec)
        }
        // 如果已开启开机自启，自动刷新 LaunchAgent 路径与 Aqua 会话配置（避免覆盖 App 后指向旧路径）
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
            self, selector: #selector(refreshUI),
            name: NSApplication.didChangeScreenParametersNotification, object: nil
        )
        NSWorkspace.shared.notificationCenter.addObserver(
            self, selector: #selector(refreshUI),
            name: NSWorkspace.didWakeNotification, object: nil
        )

        rebuildMenu()
        timer = Timer.scheduledTimer(withTimeInterval: 3.0, repeats: true) { [weak self] _ in
            Task { @MainActor in
                KeyboardController.syncIfLockStateChanged()
                self?.rebuildMenu()
            }
        }
    }

    @objc private func handleScreenLocked() {
        _ = KeyboardController.applyEffectiveMode(screenLocked: true)
    }

    @objc private func handleScreenUnlocked() {
        _ = KeyboardController.applyEffectiveMode(screenLocked: false)
        rebuildMenu()
    }

    @objc private func refreshUI() {
        KeyboardController.syncIfLockStateChanged()
        rebuildMenu()
    }

    private func rebuildMenu() {
        let dispId = DisplayController.targetDisplayID()
        let curHz = DisplayController.currentHz(for: dispId)
        let rates = DisplayController.availableRates(for: dispId)
        let pwr = PowerDriver.readTelemetry()
        let curCharge = ChargeMode(rawValue: pwr.modeCode) ?? .stock
        let torch = TorchDriver.readState()
        let rotPid = RotateController.findPid()
        let rotLocked = RotateController.isLocked

        // 顶栏标题与图标
        if let btn = statusItem.button {
            let sym: String
            if torch.lit {
                sym = "flashlight.on.fill"
            } else if pwr.held {
                sym = "powerplug.fill"
            } else if rotLocked {
                sym = "lock.rotation"
            } else {
                sym = "slider.horizontal.3"
            }
            btn.image = NSImage(systemSymbolName: sym, accessibilityDescription: "foxshuoControl")
            var tags: [String] = []
            if curHz > 0 { tags.append("\(curHz)") }
            if !curCharge.shortBadge.isEmpty { tags.append(curCharge.shortBadge) }
            btn.title = tags.isEmpty ? "" : " " + tags.joined(separator: "·")
            btn.toolTip = "小新 GT 13 控制中心"
        }

        menu.removeAllItems()
        menu.minimumWidth = 175

        // 头部紧凑状态
        if pwr.available {
            let stateText = pwr.held ? "旁路" : (pwr.online ? "外接" : "电池")
            let info = NSMenuItem(
                title: "\(stateText) \(pwr.socPct)% · \(pwr.netMa >= 0 ? "+" : "")\(pwr.netMa) mA",
                action: nil, keyEquivalent: ""
            )
            info.isEnabled = false
            menu.addItem(info)
            menu.addItem(.separator())
        }

        // 1. 刷新率
        if !rates.isEmpty {
            let hzSub = NSMenu()
            for hz in rates {
                let item = NSMenuItem(title: "\(hz) Hz", action: #selector(selectRate(_:)), keyEquivalent: "")
                item.target = self
                item.tag = hz
                item.state = (hz == curHz) ? .on : .off
                hzSub.addItem(item)
            }
            let hzMenuItem = NSMenuItem(title: "刷新率：\(curHz > 0 ? "\(curHz) Hz" : "未知")", action: nil, keyEquivalent: "")
            hzMenuItem.submenu = hzSub
            menu.addItem(hzMenuItem)
        }

        // 2. 旋屏方向锁定
        if rotPid != nil {
            let rotTitle = rotLocked ? "解锁旋屏" : "锁定旋屏"
            let rotItem = NSMenuItem(title: rotTitle, action: #selector(toggleRotationLock), keyEquivalent: "")
            rotItem.target = self
            rotItem.state = rotLocked ? .on : .off
            menu.addItem(rotItem)
        }

        // 2.5 虚拟键盘自动弹出开关
        let kbdAuto = KeyboardController.isAutoShowEnabled
        let kbdItem = NSMenuItem(title: "键盘自动弹出", action: #selector(toggleKeyboardAutoShow), keyEquivalent: "")
        kbdItem.target = self
        kbdItem.state = kbdAuto ? .on : .off
        menu.addItem(kbdItem)

        // 2.6 双击亮屏待机时长（短按电源键仅熄屏，超时自动进 s2idle 深睡）
        if let delaySec = PowerKeyDelayController.readSeconds() {
            let delaySub = NSMenu()
            for opt in PowerKeyDelayController.options {
                let mi = NSMenuItem(title: opt.title, action: #selector(selectPowerKeyDelay(_:)), keyEquivalent: "")
                mi.target = self
                mi.tag = opt.sec
                mi.state = (opt.sec == delaySec) ? .on : .off
                delaySub.addItem(mi)
            }
            let delayItem = NSMenuItem(
                title: "双击亮屏：\(PowerKeyDelayController.shortLabel(for: delaySec))",
                action: nil, keyEquivalent: ""
            )
            delayItem.submenu = delaySub
            menu.addItem(delayItem)
        }

        // 3. 后置手电筒（仅在驱动就绪时显示，不占多余宽度）
        if torch.available && torch.writable {
            let torchTitle = torch.lit ? "关闭手电筒" : "打开手电筒"
            let torchItem = NSMenuItem(title: torchTitle, action: #selector(toggleTorch), keyEquivalent: "")
            torchItem.target = self
            torchItem.state = torch.lit ? .on : .off
            menu.addItem(torchItem)
        }

        // 4. 充电保护 / 旁路供电
        if pwr.available && pwr.ctrlEnabled {
            let chgSub = NSMenu()
            for m in ChargeMode.allCases {
                let mi = NSMenuItem(title: m.title, action: #selector(selectChargeMode(_:)), keyEquivalent: "")
                mi.target = self
                mi.tag = m.rawValue
                mi.state = (m == curCharge) ? .on : .off
                chgSub.addItem(mi)
            }
            let chgLabel = curCharge == .stock ? "充电：满速" : "充电：\(curCharge.shortBadge)"
            let chgMenuItem = NSMenuItem(title: chgLabel, action: nil, keyEquivalent: "")
            chgMenuItem.submenu = chgSub
            menu.addItem(chgMenuItem)
        }

        // 4.5 Wi-Fi 低延迟 / AirPlay 扩展屏
        if let wifiPs = WifiController.readPowerSave() {
            let lowLatency = (wifiPs == 0)
            let wifiItem = NSMenuItem(
                title: lowLatency ? "Wi-Fi：低延迟" : "Wi-Fi：省电",
                action: #selector(toggleWifiLowLatency),
                keyEquivalent: ""
            )
            wifiItem.target = self
            wifiItem.state = lowLatency ? .on : .off
            menu.addItem(wifiItem)
        }

        let airplayOn = AirPlayReceiverController.isEnabled()
        let airplayItem = NSMenuItem(
            title: "AirPlay 扩展屏",
            action: #selector(toggleAirPlayReceiver),
            keyEquivalent: ""
        )
        airplayItem.target = self
        airplayItem.state = airplayOn ? .on : .off
        menu.addItem(airplayItem)

        // 5. TF 卡（精简可读）
        if let sdhc = SdhcReader.readSummary() {
            menu.addItem(.separator())
            let sdhcItem = NSMenuItem(title: "TF：\(sdhc)", action: nil, keyEquivalent: "")
            sdhcItem.isEnabled = false
            menu.addItem(sdhcItem)
        }

        menu.addItem(.separator())

        // 6. 快捷操作
        let rebootItem = NSMenuItem(title: "重启 / 切安卓…", action: #selector(promptReboot), keyEquivalent: "")
        rebootItem.target = self
        menu.addItem(rebootItem)

        let autoItem = NSMenuItem(title: "开机自启", action: #selector(toggleLaunchAtLogin), keyEquivalent: "")
        autoItem.target = self
        autoItem.state = FileManager.default.fileExists(atPath: launchAgentURL.path) ? .on : .off
        menu.addItem(autoItem)

        let quitItem = NSMenuItem(title: "退出", action: #selector(quitApp), keyEquivalent: "")
        quitItem.target = self
        menu.addItem(quitItem)
    }

    @objc private func selectRate(_ sender: NSMenuItem) {
        let id = DisplayController.targetDisplayID()
        if !DisplayController.switchDisplay(id: id, toHz: sender.tag) {
            NSSound.beep()
        }
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.15) { [weak self] in
            self?.rebuildMenu()
        }
    }

    @objc private func toggleRotationLock() {
        let next = !RotateController.isLocked
        if !RotateController.apply(locked: next) {
            NSSound.beep()
        }
        rebuildMenu()
    }

    @objc private func toggleKeyboardAutoShow() {
        let next = !KeyboardController.isAutoShowEnabled
        if !KeyboardController.setAutoShow(enabled: next) {
            NSSound.beep()
        }
        rebuildMenu()
    }

    @objc private func selectPowerKeyDelay(_ sender: NSMenuItem) {
        let sec = sender.tag
        let kr = PowerKeyDelayController.setSeconds(sec)
        if kr == KERN_SUCCESS {
            UserDefaults.standard.set(sec, forKey: PowerKeyDelayController.prefKey)
        } else {
            NSSound.beep()
        }
        rebuildMenu()
    }

    @objc private func toggleTorch() {
        let st = TorchDriver.readState()
        let kr = TorchDriver.setLit(!st.lit, ma: 100)
        if kr != KERN_SUCCESS {
            NSSound.beep()
        }
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.2) { [weak self] in
            self?.rebuildMenu()
        }
    }

    @objc private func toggleWifiLowLatency() {
        guard let cur = WifiController.readPowerSave() else {
            NSSound.beep()
            return
        }
        let target = (cur == 0) ? 1 : 0
        if !WifiController.setPowerSave(target) {
            NSSound.beep()
        }
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.3) { [weak self] in
            self?.rebuildMenu()
        }
    }

    @objc private func toggleAirPlayReceiver() {
        let next = !AirPlayReceiverController.isEnabled()
        AirPlayReceiverController.setEnabled(next)
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.3) { [weak self] in
            self?.rebuildMenu()
        }
    }

    @objc private func selectChargeMode(_ sender: NSMenuItem) {
        guard let mode = ChargeMode(rawValue: sender.tag) else { return }
        let kr = PowerDriver.setMode(mode)
        if kr == KERN_SUCCESS {
            UserDefaults.standard.set(mode.rawValue, forKey: chargePrefKey)
        } else {
            let alert = NSAlert()
            alert.messageText = "切换充电模式失败"
            alert.informativeText = String(format: "IORegistryEntrySetCFProperties 返回 0x%08x", kr)
            alert.runModal()
        }
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.5) { [weak self] in
            self?.rebuildMenu()
        }
    }

    @objc private func promptReboot() {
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

    @objc private func toggleLaunchAtLogin() {
        let fm = FileManager.default
        if fm.fileExists(atPath: launchAgentURL.path) {
            try? fm.removeItem(at: launchAgentURL)
        } else {
            writeLaunchAgentPlist()
        }
        rebuildMenu()
    }

    func applicationWillTerminate(_ notification: Notification) {
        PowerKeyDelayController.stopListening()
    }

    @objc private func quitApp() {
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
