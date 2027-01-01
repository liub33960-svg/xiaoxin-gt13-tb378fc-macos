import Cocoa
import AVFoundation
import IOKit
import CoreImage

// MARK: - Sm8750Torch IOKit Controller (no sudo required)
final class TorchController {
    enum Mode: Int {
        case off = 0
        case on = 1
        case autoFlash = 2

        var title: String {
            switch self {
            case .off: return "闪光: 关"
            case .on: return "补光: 开"
            case .autoFlash: return "拍照闪光"
            }
        }
        var symbol: String {
            switch self {
            case .off: return "bolt.slash.fill"
            case .on: return "flashlight.on.fill"
            case .autoFlash: return "bolt.fill"
            }
        }
    }

    private var service: io_service_t = 0
    private(set) var available: Bool = false

    init() {
        let matching = IOServiceMatching("Sm8750Torch")
        service = IOServiceGetMatchingService(kIOMainPortDefault, matching)
        available = (service != 0)
    }

    deinit {
        setLevel(0)
        if service != 0 {
            IOObjectRelease(service)
        }
    }

    @discardableResult
    func setCurrentMA(_ ma: Int) -> Bool {
        let matching = IOServiceMatching("Sm8750Torch")
        let svc = IOServiceGetMatchingService(kIOMainPortDefault, matching)
        guard svc != 0 else {
            available = false
            return false
        }
        defer { IOObjectRelease(svc) }
        available = true
        let clamped = max(0, min(200, ma))
        let dict: [String: Any] = ["sm8750-torch-set": NSNumber(value: clamped)]
        let kr = IORegistryEntrySetCFProperties(svc, dict as CFDictionary)
        return kr == KERN_SUCCESS
    }

    @discardableResult
    func setLevel(_ percent: Int) -> Bool {
        // Map 0..100% -> 0..180 mA (Sm8750Torch max 200 mA)
        let ma = percent <= 0 ? 0 : max(20, min(180, (percent * 180) / 100))
        return setCurrentMA(ma)
    }
}

// MARK: - Grid Overlay View
final class GridOverlayView: NSView {
    var showGrid: Bool = false {
        didSet { needsDisplay = true }
    }

    override var isOpaque: Bool { false }
    override func hitTest(_ point: NSPoint) -> NSView? { nil }

    override func draw(_ dirtyRect: NSRect) {
        guard showGrid else { return }
        NSColor(white: 1.0, alpha: 0.32).setStroke()
        let path = NSBezierPath()
        path.lineWidth = 1.0
        let w = bounds.width
        let h = bounds.height
        for i in 1...2 {
            let x = round(w * CGFloat(i) / 3.0) + 0.5
            path.move(to: NSPoint(x: x, y: 0))
            path.line(to: NSPoint(x: x, y: h))
            let y = round(h * CGFloat(i) / 3.0) + 0.5
            path.move(to: NSPoint(x: 0, y: y))
            path.line(to: NSPoint(x: w, y: y))
        }
        path.stroke()
    }
}

// MARK: - Pass-through Overlay View (never blocks touch/click)
final class PassThroughView: NSView {
    override func hitTest(_ point: NSPoint) -> NSView? { nil }
}

// MARK: - Focus Reticle View
final class FocusBoxView: NSView {
    override func hitTest(_ point: NSPoint) -> NSView? { nil }
    override init(frame frameRect: NSRect) {
        super.init(frame: frameRect)
        wantsLayer = true
        layer?.borderColor = NSColor.systemYellow.cgColor
        layer?.borderWidth = 2.0
        layer?.cornerRadius = 6.0
        alphaValue = 0
    }
    required init?(coder: NSCoder) { fatalError() }

    func animateAt(_ point: NSPoint, in container: NSView) {
        let size: CGFloat = 78
        frame = NSRect(x: point.x - size / 2, y: point.y - size / 2, width: size, height: size)
        alphaValue = 1.0
        layer?.setAffineTransform(CGAffineTransform(scaleX: 1.35, y: 1.35))
        NSAnimationContext.runAnimationGroup { ctx in
            ctx.duration = 0.18
            ctx.timingFunction = CAMediaTimingFunction(name: .easeOut)
            self.layer?.setAffineTransform(.identity)
        } completionHandler: {
            DispatchQueue.main.asyncAfter(deadline: .now() + 0.9) {
                NSAnimationContext.runAnimationGroup { ctx in
                    ctx.duration = 0.25
                    self.animator().alphaValue = 0.0
                }
            }
        }
    }
}

// MARK: - Interactive Preview Container
final class PreviewContainerView: NSView {
    var onTap: ((NSPoint) -> Void)?
    override func mouseDown(with event: NSEvent) {
        let pt = convert(event.locationInWindow, from: nil)
        onTap?(pt)
    }
}

// MARK: - Main Camera Window Controller
final class CameraWindowController: NSWindowController, AVCaptureVideoDataOutputSampleBufferDelegate, AVCaptureFileOutputRecordingDelegate {

    enum CaptureMode: Int {
        case photo = 0
        case video = 1
    }

    private let session = AVCaptureSession()
    private let sessionQueue = DispatchQueue(label: "com.foxshuo.camera.session")
    private let videoDataOutput = AVCaptureVideoDataOutput()
    private let movieOutput = AVCaptureMovieFileOutput()
    private let ciContext = CIContext(options: [.useSoftwareRenderer: false])

    private var videoDevices: [AVCaptureDevice] = []
    private var currentDeviceIndex: Int = 0
    private var currentVideoInput: AVCaptureDeviceInput?
    private var currentAudioInput: AVCaptureDeviceInput?

    private let latestFrameLock = NSLock()
    private var latestPixelBuffer: CVPixelBuffer?

    private var captureMode: CaptureMode = .photo
    private var zoomFactor: CGFloat = 1.0
    private var timerSeconds: Int = 0
    private var isMirrored: Bool = false
    private var torchMode: TorchController.Mode = .off
    private let torch = TorchController()

    private var isRecording: Bool = false
    private var recordingStartDate: Date?
    private var recordingTimer: Timer?
    private var countdownTimer: Timer?
    private var countdownRemaining: Int = 0
    private var lastSavedURL: URL?

    // UI Elements
    private let previewContainer = PreviewContainerView()
    private var previewLayer: AVCaptureVideoPreviewLayer!
    private let gridView = GridOverlayView()
    private let focusBox = FocusBoxView()
    private let flashOverlay = PassThroughView()

    private let topBar = NSVisualEffectView()
    private let rightBar = NSVisualEffectView()
    private let cameraLabel = NSTextField(labelWithString: "正在连接摄像头…")
    private let recPill = NSTextField(labelWithString: "● 00:00")
    private let toastLabel = NSTextField(labelWithString: "")
    private let countdownLabel = NSTextField(labelWithString: "")

    private let torchBtn = NSButton()
    private let gridBtn = NSButton()
    private let timerBtn = NSButton()
    private let mirrorBtn = NSButton()
    private let openFolderBtn = NSButton()

    private let modeSegment = NSSegmentedControl(labels: ["拍照", "录像"], trackingMode: .selectOne, target: nil, action: nil)
    private let shutterBtn = NSButton()
    private let switchBtn = NSButton()
    private let thumbBtn = NSButton()
    private var zoomButtons: [NSButton] = []

    private var saveDirectory: URL {
        let pics = FileManager.default.urls(for: .picturesDirectory, in: .userDomainMask).first!
        let dir = pics.appendingPathComponent("foxshuoCamera", isDirectory: true)
        try? FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
        return dir
    }

    init() {
        let win = NSWindow(
            contentRect: NSRect(x: 0, y: 0, width: 1180, height: 740),
            styleMask: [.titled, .closable, .miniaturizable, .resizable, .fullSizeContentView],
            backing: .buffered,
            defer: false
        )
        win.title = "foxshuoCamera"
        win.titleVisibility = .hidden
        win.titlebarAppearsTransparent = true
        win.backgroundColor = .black
        win.minSize = NSSize(width: 820, height: 520)
        win.center()
        super.init(window: win)
        setupUI()
        requestPermissionsAndStart()
    }

    required init?(coder: NSCoder) { fatalError() }

    private func setupUI() {
        guard let root = window?.contentView else { return }
        root.wantsLayer = true
        root.layer?.backgroundColor = NSColor.black.cgColor

        // Preview container
        previewContainer.translatesAutoresizingMaskIntoConstraints = false
        previewContainer.wantsLayer = true
        previewContainer.layer?.backgroundColor = NSColor.black.cgColor
        previewContainer.layer?.masksToBounds = true
        previewContainer.onTap = { [weak self] pt in
            self?.handlePreviewTap(at: pt)
        }
        root.addSubview(previewContainer)

        previewLayer = AVCaptureVideoPreviewLayer(session: session)
        previewLayer.videoGravity = .resizeAspectFill
        previewLayer.autoresizingMask = [.layerWidthSizable, .layerHeightSizable]
        previewLayer.frame = previewContainer.bounds
        previewContainer.layer?.addSublayer(previewLayer)

        // Grid overlay
        gridView.translatesAutoresizingMaskIntoConstraints = false
        previewContainer.addSubview(gridView)

        // Focus box
        previewContainer.addSubview(focusBox)

        // Shutter flash overlay
        flashOverlay.translatesAutoresizingMaskIntoConstraints = false
        flashOverlay.wantsLayer = true
        flashOverlay.layer?.backgroundColor = NSColor.white.cgColor
        flashOverlay.alphaValue = 0
        previewContainer.addSubview(flashOverlay)

        // Countdown label
        countdownLabel.translatesAutoresizingMaskIntoConstraints = false
        countdownLabel.font = NSFont.systemFont(ofSize: 112, weight: .bold)
        countdownLabel.textColor = .white
        countdownLabel.alignment = .center
        countdownLabel.isHidden = true
        countdownLabel.shadow = {
            let s = NSShadow()
            s.shadowBlurRadius = 16
            s.shadowColor = NSColor.black.withAlphaComponent(0.75)
            return s
        }()
        previewContainer.addSubview(countdownLabel)

        // Toast label
        toastLabel.translatesAutoresizingMaskIntoConstraints = false
        toastLabel.font = NSFont.systemFont(ofSize: 13, weight: .medium)
        toastLabel.textColor = .white
        toastLabel.wantsLayer = true
        toastLabel.layer?.backgroundColor = NSColor.black.withAlphaComponent(0.65).cgColor
        toastLabel.layer?.cornerRadius = 12
        toastLabel.alignment = .center
        toastLabel.alphaValue = 0
        previewContainer.addSubview(toastLabel)

        // Recording pill
        recPill.translatesAutoresizingMaskIntoConstraints = false
        recPill.font = NSFont.monospacedDigitSystemFont(ofSize: 14, weight: .semibold)
        recPill.textColor = .white
        recPill.wantsLayer = true
        recPill.layer?.backgroundColor = NSColor.systemRed.withAlphaComponent(0.9).cgColor
        recPill.layer?.cornerRadius = 13
        recPill.alignment = .center
        recPill.isHidden = true
        previewContainer.addSubview(recPill)

        // Zoom bar at bottom center of preview
        let zoomStack = NSStackView()
        zoomStack.translatesAutoresizingMaskIntoConstraints = false
        zoomStack.orientation = .horizontal
        zoomStack.spacing = 8
        zoomStack.wantsLayer = true
        zoomStack.layer?.backgroundColor = NSColor.black.withAlphaComponent(0.45).cgColor
        zoomStack.layer?.cornerRadius = 18
        zoomStack.edgeInsets = NSEdgeInsets(top: 5, left: 10, bottom: 5, right: 10)
        for z in [1.0, 1.5, 2.0, 3.0] {
            let b = NSButton(title: z == floor(z) ? "\(Int(z))x" : String(format: "%.1fx", z), target: self, action: #selector(zoomClicked(_:)))
            b.tag = Int(z * 10)
            b.isBordered = false
            b.font = NSFont.systemFont(ofSize: 12, weight: .semibold)
            b.wantsLayer = true
            b.layer?.cornerRadius = 13
            b.translatesAutoresizingMaskIntoConstraints = false
            NSLayoutConstraint.activate([
                b.widthAnchor.constraint(equalToConstant: 42),
                b.heightAnchor.constraint(equalToConstant: 26),
            ])
            zoomButtons.append(b)
            zoomStack.addArrangedSubview(b)
        }
        previewContainer.addSubview(zoomStack)
        updateZoomButtons()

        // Top translucent bar
        topBar.translatesAutoresizingMaskIntoConstraints = false
        topBar.material = .hudWindow
        topBar.blendingMode = .withinWindow
        topBar.state = .active
        topBar.appearance = NSAppearance(named: .darkAqua)
        root.addSubview(topBar)

        cameraLabel.translatesAutoresizingMaskIntoConstraints = false
        cameraLabel.font = NSFont.systemFont(ofSize: 13, weight: .semibold)
        cameraLabel.textColor = .white
        topBar.addSubview(cameraLabel)

        configureTopButton(torchBtn, title: torchMode.title, symbol: torchMode.symbol, action: #selector(cycleTorch))
        configureTopButton(timerBtn, title: "定时: 关", symbol: "timer", action: #selector(cycleTimer))
        configureTopButton(gridBtn, title: "九宫格", symbol: "grid", action: #selector(toggleGrid))
        configureTopButton(mirrorBtn, title: "镜像", symbol: "arrow.left.and.right.righttriangle.left.righttriangle.right", action: #selector(toggleMirror))
        configureTopButton(openFolderBtn, title: "相册", symbol: "folder.fill", action: #selector(openSaveFolder))

        let topBtnStack = NSStackView(views: [torchBtn, timerBtn, gridBtn, mirrorBtn, openFolderBtn])
        topBtnStack.translatesAutoresizingMaskIntoConstraints = false
        topBtnStack.orientation = .horizontal
        topBtnStack.spacing = 10
        topBar.addSubview(topBtnStack)

        // Right control bar (tablet ergonomic shutter side)
        rightBar.translatesAutoresizingMaskIntoConstraints = false
        rightBar.material = .hudWindow
        rightBar.blendingMode = .withinWindow
        rightBar.state = .active
        rightBar.appearance = NSAppearance(named: .darkAqua)
        root.addSubview(rightBar)

        modeSegment.translatesAutoresizingMaskIntoConstraints = false
        modeSegment.selectedSegment = 0
        modeSegment.target = self
        modeSegment.action = #selector(modeChanged)
        modeSegment.segmentStyle = .capsule
        rightBar.addSubview(modeSegment)

        // Big round shutter button
        shutterBtn.translatesAutoresizingMaskIntoConstraints = false
        shutterBtn.title = ""
        shutterBtn.isBordered = false
        shutterBtn.wantsLayer = true
        shutterBtn.layer?.cornerRadius = 38
        shutterBtn.layer?.borderWidth = 4
        shutterBtn.layer?.borderColor = NSColor.white.cgColor
        shutterBtn.layer?.backgroundColor = NSColor.white.cgColor
        shutterBtn.target = self
        shutterBtn.action = #selector(shutterClicked)
        rightBar.addSubview(shutterBtn)

        // Switch front/rear camera button
        switchBtn.translatesAutoresizingMaskIntoConstraints = false
        switchBtn.title = ""
        switchBtn.isBordered = false
        switchBtn.wantsLayer = true
        switchBtn.layer?.cornerRadius = 25
        switchBtn.layer?.backgroundColor = NSColor(white: 1.0, alpha: 0.16).cgColor
        switchBtn.image = NSImage(systemSymbolName: "arrow.triangle.2.circlepath.camera.fill", accessibilityDescription: "切换摄像头")
        switchBtn.contentTintColor = .white
        switchBtn.symbolConfiguration = NSImage.SymbolConfiguration(pointSize: 20, weight: .medium)
        switchBtn.target = self
        switchBtn.action = #selector(switchCamera)
        rightBar.addSubview(switchBtn)

        // Last photo thumbnail button
        thumbBtn.translatesAutoresizingMaskIntoConstraints = false
        thumbBtn.title = ""
        thumbBtn.isBordered = false
        thumbBtn.wantsLayer = true
        thumbBtn.layer?.cornerRadius = 10
        thumbBtn.layer?.borderWidth = 1.5
        thumbBtn.layer?.borderColor = NSColor(white: 1.0, alpha: 0.45).cgColor
        thumbBtn.layer?.backgroundColor = NSColor(white: 1.0, alpha: 0.08).cgColor
        thumbBtn.layer?.masksToBounds = true
        thumbBtn.imageScaling = .scaleProportionallyUpOrDown
        thumbBtn.image = NSImage(systemSymbolName: "photo.on.rectangle", accessibilityDescription: "最近照片")
        thumbBtn.contentTintColor = NSColor(white: 1.0, alpha: 0.65)
        thumbBtn.target = self
        thumbBtn.action = #selector(openLastCaptured)
        rightBar.addSubview(thumbBtn)

        NSLayoutConstraint.activate([
            topBar.topAnchor.constraint(equalTo: root.topAnchor),
            topBar.leadingAnchor.constraint(equalTo: root.leadingAnchor),
            topBar.trailingAnchor.constraint(equalTo: rightBar.leadingAnchor),
            topBar.heightAnchor.constraint(equalToConstant: 52),

            cameraLabel.leadingAnchor.constraint(equalTo: topBar.leadingAnchor, constant: 82),
            cameraLabel.centerYAnchor.constraint(equalTo: topBar.centerYAnchor),

            topBtnStack.trailingAnchor.constraint(equalTo: topBar.trailingAnchor, constant: -16),
            topBtnStack.centerYAnchor.constraint(equalTo: topBar.centerYAnchor),

            rightBar.topAnchor.constraint(equalTo: root.topAnchor),
            rightBar.trailingAnchor.constraint(equalTo: root.trailingAnchor),
            rightBar.bottomAnchor.constraint(equalTo: root.bottomAnchor),
            rightBar.widthAnchor.constraint(equalToConstant: 124),

            previewContainer.topAnchor.constraint(equalTo: topBar.bottomAnchor),
            previewContainer.leadingAnchor.constraint(equalTo: root.leadingAnchor),
            previewContainer.trailingAnchor.constraint(equalTo: rightBar.leadingAnchor),
            previewContainer.bottomAnchor.constraint(equalTo: root.bottomAnchor),

            gridView.topAnchor.constraint(equalTo: previewContainer.topAnchor),
            gridView.leadingAnchor.constraint(equalTo: previewContainer.leadingAnchor),
            gridView.trailingAnchor.constraint(equalTo: previewContainer.trailingAnchor),
            gridView.bottomAnchor.constraint(equalTo: previewContainer.bottomAnchor),

            flashOverlay.topAnchor.constraint(equalTo: previewContainer.topAnchor),
            flashOverlay.leadingAnchor.constraint(equalTo: previewContainer.leadingAnchor),
            flashOverlay.trailingAnchor.constraint(equalTo: previewContainer.trailingAnchor),
            flashOverlay.bottomAnchor.constraint(equalTo: previewContainer.bottomAnchor),

            countdownLabel.centerXAnchor.constraint(equalTo: previewContainer.centerXAnchor),
            countdownLabel.centerYAnchor.constraint(equalTo: previewContainer.centerYAnchor),

            recPill.topAnchor.constraint(equalTo: previewContainer.topAnchor, constant: 16),
            recPill.centerXAnchor.constraint(equalTo: previewContainer.centerXAnchor),
            recPill.widthAnchor.constraint(equalToConstant: 106),
            recPill.heightAnchor.constraint(equalToConstant: 28),

            toastLabel.bottomAnchor.constraint(equalTo: zoomStack.topAnchor, constant: -12),
            toastLabel.centerXAnchor.constraint(equalTo: previewContainer.centerXAnchor),
            toastLabel.heightAnchor.constraint(equalToConstant: 28),
            toastLabel.widthAnchor.constraint(greaterThanOrEqualToConstant: 140),

            zoomStack.bottomAnchor.constraint(equalTo: previewContainer.bottomAnchor, constant: -18),
            zoomStack.centerXAnchor.constraint(equalTo: previewContainer.centerXAnchor),

            modeSegment.centerXAnchor.constraint(equalTo: rightBar.centerXAnchor),
            modeSegment.topAnchor.constraint(equalTo: rightBar.topAnchor, constant: 62),

            switchBtn.centerXAnchor.constraint(equalTo: rightBar.centerXAnchor),
            switchBtn.bottomAnchor.constraint(equalTo: shutterBtn.topAnchor, constant: -34),
            switchBtn.widthAnchor.constraint(equalToConstant: 50),
            switchBtn.heightAnchor.constraint(equalToConstant: 50),

            shutterBtn.centerXAnchor.constraint(equalTo: rightBar.centerXAnchor),
            shutterBtn.centerYAnchor.constraint(equalTo: rightBar.centerYAnchor, constant: 16),
            shutterBtn.widthAnchor.constraint(equalToConstant: 76),
            shutterBtn.heightAnchor.constraint(equalToConstant: 76),

            thumbBtn.centerXAnchor.constraint(equalTo: rightBar.centerXAnchor),
            thumbBtn.bottomAnchor.constraint(equalTo: rightBar.bottomAnchor, constant: -32),
            thumbBtn.widthAnchor.constraint(equalToConstant: 54),
            thumbBtn.heightAnchor.constraint(equalToConstant: 54),
        ])

        refreshTorchUI()
        loadLatestSavedThumbnail()
    }

    private func configureTopButton(_ btn: NSButton, title: String, symbol: String, action: Selector) {
        btn.title = " " + title
        btn.image = NSImage(systemSymbolName: symbol, accessibilityDescription: title)
        btn.imagePosition = .imageLeading
        btn.isBordered = false
        btn.font = NSFont.systemFont(ofSize: 12, weight: .medium)
        btn.contentTintColor = .white
        btn.wantsLayer = true
        btn.layer?.backgroundColor = NSColor(white: 1.0, alpha: 0.12).cgColor
        btn.layer?.cornerRadius = 12
        btn.target = self
        btn.action = action
        btn.translatesAutoresizingMaskIntoConstraints = false
        NSLayoutConstraint.activate([
            btn.heightAnchor.constraint(equalToConstant: 28),
            btn.widthAnchor.constraint(greaterThanOrEqualToConstant: 74),
        ])
    }

    // MARK: - Permissions & Camera Session
    private func requestPermissionsAndStart() {
        AVCaptureDevice.requestAccess(for: .video) { [weak self] granted in
            DispatchQueue.main.async {
                if !granted {
                    self?.cameraLabel.stringValue = "请在系统设置中允许 foxshuoCamera 访问相机"
                    return
                }
                AVCaptureDevice.requestAccess(for: .audio) { _ in }
                self?.discoverAndStartCamera()
            }
        }
    }

    private func discoverAndStartCamera() {
        let discovery = AVCaptureDevice.DiscoverySession(
            deviceTypes: [.builtInWideAngleCamera, .external],
            mediaType: .video,
            position: .unspecified
        )
        videoDevices = discovery.devices
        guard !videoDevices.isEmpty else {
            cameraLabel.stringValue = "未检测到可用摄像头"
            return
        }
        // Prefer rear camera by default
        if let rearIdx = videoDevices.firstIndex(where: { $0.localizedName.lowercased().contains("rear") || $0.localizedName.lowercased().contains("back") || $0.localizedName.contains("后") }) {
            currentDeviceIndex = rearIdx
        } else {
            currentDeviceIndex = 0
        }
        configureSession(deviceIndex: currentDeviceIndex)
    }

    private func isFrontCamera(_ device: AVCaptureDevice) -> Bool {
        let n = device.localizedName.lowercased()
        return device.position == .front || n.contains("front") || n.contains("前")
    }

    private func configureSession(deviceIndex: Int) {
        guard deviceIndex >= 0 && deviceIndex < videoDevices.count else { return }
        let device = videoDevices[deviceIndex]
        let front = isFrontCamera(device)

        sessionQueue.async { [weak self] in
            guard let self else { return }
            self.session.beginConfiguration()
            self.session.sessionPreset = .high

            if let old = self.currentVideoInput {
                self.session.removeInput(old)
            }
            if let input = try? AVCaptureDeviceInput(device: device), self.session.canAddInput(input) {
                self.session.addInput(input)
                self.currentVideoInput = input
            }

            if self.currentAudioInput == nil, let mic = AVCaptureDevice.default(for: .audio),
               let aIn = try? AVCaptureDeviceInput(device: mic), self.session.canAddInput(aIn) {
                self.session.addInput(aIn)
                self.currentAudioInput = aIn
            }

            if !self.session.outputs.contains(self.videoDataOutput) {
                self.videoDataOutput.videoSettings = [
                    kCVPixelBufferPixelFormatTypeKey as String: kCVPixelFormatType_32BGRA
                ]
                self.videoDataOutput.alwaysDiscardsLateVideoFrames = true
                self.videoDataOutput.setSampleBufferDelegate(self, queue: DispatchQueue(label: "com.foxshuo.camera.frames"))
                if self.session.canAddOutput(self.videoDataOutput) {
                    self.session.addOutput(self.videoDataOutput)
                }
            }

            if !self.session.outputs.contains(self.movieOutput) && self.session.canAddOutput(self.movieOutput) {
                self.session.addOutput(self.movieOutput)
            }

            self.session.commitConfiguration()
            if !self.session.isRunning {
                self.session.startRunning()
            }

            DispatchQueue.main.async {
                self.isMirrored = front
                self.applyPreviewTransform()
                let tag = front ? "前置摄像头" : "后置摄像头 · 自动对焦"
                self.cameraLabel.stringValue = "\(tag)（\(device.localizedName)）"
                self.switchBtn.isEnabled = self.videoDevices.count > 1
                self.updateMirrorButton()
            }
        }
    }

    // MARK: - Frame Capture Delegate
    func captureOutput(_ output: AVCaptureOutput, didOutput sampleBuffer: CMSampleBuffer, from connection: AVCaptureConnection) {
        guard let pb = CMSampleBufferGetImageBuffer(sampleBuffer) else { return }
        latestFrameLock.lock()
        latestPixelBuffer = pb
        latestFrameLock.unlock()
    }

    // MARK: - Actions
    @objc private func switchCamera() {
        guard videoDevices.count > 1, !isRecording else { return }
        currentDeviceIndex = (currentDeviceIndex + 1) % videoDevices.count
        zoomFactor = 1.0
        updateZoomButtons()
        configureSession(deviceIndex: currentDeviceIndex)
        showToast("已切换摄像头")
    }

    @objc private func modeChanged() {
        if isRecording {
            modeSegment.selectedSegment = 1
            return
        }
        captureMode = CaptureMode(rawValue: modeSegment.selectedSegment) ?? .photo
        updateShutterAppearance()
    }

    @objc private func shutterClicked() {
        if captureMode == .video {
            if isRecording {
                stopVideoRecording()
            } else {
                startVideoRecording()
            }
            return
        }
        if timerSeconds > 0 {
            startCountdownAndCapture()
        } else {
            capturePhotoNow()
        }
    }

    @objc private func cycleTorch() {
        guard torch.available else {
            showToast("未检测到补光灯驱动")
            return
        }
        let nextRaw = (torchMode.rawValue + 1) % 3
        torchMode = TorchController.Mode(rawValue: nextRaw) ?? .off
        if torchMode == .on {
            torch.setCurrentMA(100)
        } else {
            torch.setCurrentMA(0)
        }
        refreshTorchUI()
        showToast(torchMode.title)
    }

    @objc private func cycleTimer() {
        let cycle = [0, 3, 10]
        let idx = cycle.firstIndex(of: timerSeconds) ?? 0
        timerSeconds = cycle[(idx + 1) % cycle.count]
        timerBtn.title = timerSeconds == 0 ? " 定时: 关" : " 定时: \(timerSeconds)s"
        timerBtn.layer?.backgroundColor = (timerSeconds > 0 ? NSColor.systemYellow.withAlphaComponent(0.32) : NSColor(white: 1.0, alpha: 0.12)).cgColor
        showToast(timerSeconds == 0 ? "已关闭倒计时" : "倒计时 \(timerSeconds) 秒")
    }

    @objc private func toggleGrid() {
        gridView.showGrid.toggle()
        gridBtn.layer?.backgroundColor = (gridView.showGrid ? NSColor.systemYellow.withAlphaComponent(0.32) : NSColor(white: 1.0, alpha: 0.12)).cgColor
    }

    @objc private func toggleMirror() {
        isMirrored.toggle()
        applyPreviewTransform()
        updateMirrorButton()
        showToast(isMirrored ? "已开启镜像" : "已关闭镜像")
    }

    @objc private func zoomClicked(_ sender: NSButton) {
        zoomFactor = CGFloat(sender.tag) / 10.0
        updateZoomButtons()
        applyPreviewTransform()
    }

    @objc private func openSaveFolder() {
        NSWorkspace.shared.open(saveDirectory)
    }

    @objc private func openLastCaptured() {
        if let url = lastSavedURL, FileManager.default.fileExists(atPath: url.path) {
            NSWorkspace.shared.open(url)
        } else {
            NSWorkspace.shared.open(saveDirectory)
        }
    }

    private func handlePreviewTap(at point: NSPoint) {
        focusBox.animateAt(point, in: previewContainer)
        // Forward normalized point of interest if camera device supports it
        let norm = previewLayer.captureDevicePointConverted(fromLayerPoint: point)
        if let dev = currentVideoInput?.device {
            do {
                try dev.lockForConfiguration()
                var applied = false
                if dev.isFocusPointOfInterestSupported {
                    dev.focusPointOfInterest = norm
                    if dev.isFocusModeSupported(.autoFocus) {
                        dev.focusMode = .autoFocus
                    } else if dev.isFocusModeSupported(.continuousAutoFocus) {
                        dev.focusMode = .continuousAutoFocus
                    }
                    applied = true
                }
                if dev.isExposurePointOfInterestSupported {
                    dev.exposurePointOfInterest = norm
                    if dev.isExposureModeSupported(.continuousAutoExposure) {
                        dev.exposureMode = .continuousAutoExposure
                    }
                }
                dev.unlockForConfiguration()
                showToast(applied ? "已选定对焦点" : "连续自动对焦跟踪中（中心测焦）")
                return
            } catch {}
        }
        showToast("连续自动对焦跟踪中")
    }

    // MARK: - Photo Capture
    private func startCountdownAndCapture() {
        countdownTimer?.invalidate()
        countdownRemaining = timerSeconds
        countdownLabel.stringValue = "\(countdownRemaining)"
        countdownLabel.isHidden = false
        shutterBtn.isEnabled = false

        countdownTimer = Timer.scheduledTimer(withTimeInterval: 1.0, repeats: true) { [weak self] t in
            guard let self else { t.invalidate(); return }
            self.countdownRemaining -= 1
            if self.countdownRemaining <= 0 {
                t.invalidate()
                self.countdownLabel.isHidden = true
                self.shutterBtn.isEnabled = true
                self.capturePhotoNow()
            } else {
                self.countdownLabel.stringValue = "\(self.countdownRemaining)"
            }
        }
    }

    private func capturePhotoNow() {
        let doSnap = { [weak self] in
            guard let self else { return }
            self.latestFrameLock.lock()
            let pb = self.latestPixelBuffer
            self.latestFrameLock.unlock()

            guard let pixelBuffer = pb else {
                self.showToast("尚未获取到画面")
                if self.torchMode == .autoFlash { self.torch.setLevel(0) }
                return
            }

            // Shutter flash feedback
            self.flashOverlay.alphaValue = 0.85
            NSAnimationContext.runAnimationGroup { ctx in
                ctx.duration = 0.22
                self.flashOverlay.animator().alphaValue = 0.0
            }

            var ciImage = CIImage(cvPixelBuffer: pixelBuffer)
            if self.isMirrored {
                ciImage = ciImage.oriented(.upMirrored)
            }
            if self.zoomFactor > 1.01 {
                let ext = ciImage.extent
                let newW = ext.width / self.zoomFactor
                let newH = ext.height / self.zoomFactor
                let crop = CGRect(
                    x: ext.midX - newW / 2,
                    y: ext.midY - newH / 2,
                    width: newW,
                    height: newH
                )
                ciImage = ciImage.cropped(to: crop)
            }

            let outURL = self.makeOutputURL(prefix: "IMG", ext: "jpg")
            if let cgImg = self.ciContext.createCGImage(ciImage, from: ciImage.extent) {
                let rep = NSBitmapImageRep(cgImage: cgImg)
                if let data = rep.representation(using: .jpeg, properties: [.compressionFactor: 0.92]) {
                    try? data.write(to: outURL)
                    self.lastSavedURL = outURL
                    self.thumbBtn.image = NSImage(cgImage: cgImg, size: NSSize(width: 54, height: 54))
                    self.showToast("已保存 \(outURL.lastPathComponent)")
                }
            }
            if self.torchMode == .autoFlash {
                DispatchQueue.main.asyncAfter(deadline: .now() + 0.15) {
                    self.torch.setLevel(0)
                }
            }
        }

        if torchMode == .autoFlash && torch.available {
            torch.setLevel(90)
            DispatchQueue.main.asyncAfter(deadline: .now() + 0.22, execute: doSnap)
        } else {
            doSnap()
        }
    }

    // MARK: - Video Recording
    private func startVideoRecording() {
        let outURL = makeOutputURL(prefix: "VID", ext: "mov")
        if torchMode == .autoFlash && torch.available {
            torch.setLevel(75)
        }
        isRecording = true
        recordingStartDate = Date()
        recPill.stringValue = "● 00:00"
        recPill.isHidden = false
        updateShutterAppearance()

        recordingTimer?.invalidate()
        recordingTimer = Timer.scheduledTimer(withTimeInterval: 0.5, repeats: true) { [weak self] _ in
            guard let self, let start = self.recordingStartDate else { return }
            let sec = Int(Date().timeIntervalSince(start))
            self.recPill.stringValue = String(format: "● %02d:%02d", sec / 60, sec % 60)
        }

        sessionQueue.async { [weak self] in
            guard let self else { return }
            self.movieOutput.startRecording(to: outURL, recordingDelegate: self)
        }
    }

    private func stopVideoRecording() {
        sessionQueue.async { [weak self] in
            self?.movieOutput.stopRecording()
        }
    }

    func fileOutput(_ output: AVCaptureFileOutput, didFinishRecordingTo outputFileURL: URL, from connections: [AVCaptureConnection], error: Error?) {
        DispatchQueue.main.async { [weak self] in
            guard let self else { return }
            self.isRecording = false
            self.recordingTimer?.invalidate()
            self.recPill.isHidden = true
            self.updateShutterAppearance()
            if self.torchMode == .autoFlash {
                self.torch.setLevel(0)
            }
            if let error {
                self.showToast("录像出错: \(error.localizedDescription)")
            } else {
                self.lastSavedURL = outputFileURL
                self.generateVideoThumbnail(for: outputFileURL)
                self.showToast("已保存 \(outputFileURL.lastPathComponent)")
            }
        }
    }

    // MARK: - Helpers & UI Sync
    private func makeOutputURL(prefix: String, ext: String) -> URL {
        let df = DateFormatter()
        df.dateFormat = "yyyyMMdd_HHmmss"
        return saveDirectory.appendingPathComponent("\(prefix)_\(df.string(from: Date())).\(ext)")
    }

    private func applyPreviewTransform() {
        CATransaction.begin()
        CATransaction.setDisableActions(false)
        CATransaction.setAnimationDuration(0.18)
        let sx = (isMirrored ? -1.0 : 1.0) * zoomFactor
        let sy = zoomFactor
        previewLayer.setAffineTransform(CGAffineTransform(scaleX: sx, y: sy))
        CATransaction.commit()
    }

    private func updateZoomButtons() {
        for b in zoomButtons {
            let active = abs(CGFloat(b.tag) / 10.0 - zoomFactor) < 0.05
            b.contentTintColor = active ? .black : .white
            b.layer?.backgroundColor = (active ? NSColor.systemYellow : NSColor.clear).cgColor
        }
    }

    private func updateMirrorButton() {
        mirrorBtn.layer?.backgroundColor = (isMirrored ? NSColor.systemYellow.withAlphaComponent(0.32) : NSColor(white: 1.0, alpha: 0.12)).cgColor
    }

    private func refreshTorchUI() {
        torchBtn.title = " " + torchMode.title
        torchBtn.image = NSImage(systemSymbolName: torchMode.symbol, accessibilityDescription: torchMode.title)
        torchBtn.layer?.backgroundColor = (torchMode == .off ? NSColor(white: 1.0, alpha: 0.12) : NSColor.systemYellow.withAlphaComponent(0.32)).cgColor
    }

    private func updateShutterAppearance() {
        if captureMode == .photo {
            shutterBtn.layer?.backgroundColor = NSColor.white.cgColor
            shutterBtn.layer?.cornerRadius = 38
        } else {
            shutterBtn.layer?.backgroundColor = NSColor.systemRed.cgColor
            shutterBtn.layer?.cornerRadius = isRecording ? 16 : 38
        }
    }

    private func showToast(_ text: String) {
        toastLabel.stringValue = "  \(text)  "
        toastLabel.alphaValue = 1.0
        NSObject.cancelPreviousPerformRequests(withTarget: self, selector: #selector(hideToast), object: nil)
        perform(#selector(hideToast), with: nil, afterDelay: 1.8)
    }

    @objc private func hideToast() {
        NSAnimationContext.runAnimationGroup { ctx in
            ctx.duration = 0.25
            self.toastLabel.animator().alphaValue = 0.0
        }
    }

    private func loadLatestSavedThumbnail() {
        guard let files = try? FileManager.default.contentsOfDirectory(at: saveDirectory, includingPropertiesForKeys: [.contentModificationDateKey], options: .skipsHiddenFiles) else { return }
        let sorted = files.sorted {
            let d0 = (try? $0.resourceValues(forKeys: [.contentModificationDateKey]).contentModificationDate) ?? .distantPast
            let d1 = (try? $1.resourceValues(forKeys: [.contentModificationDateKey]).contentModificationDate) ?? .distantPast
            return d0 > d1
        }
        guard let first = sorted.first else { return }
        lastSavedURL = first
        if first.pathExtension.lowercased() == "mov" {
            generateVideoThumbnail(for: first)
        } else if let img = NSImage(contentsOf: first) {
            thumbBtn.image = img
        }
    }

    private func generateVideoThumbnail(for url: URL) {
        let asset = AVAsset(url: url)
        let gen = AVAssetImageGenerator(asset: asset)
        gen.appliesPreferredTrackTransform = true
        if let cg = try? gen.copyCGImage(at: CMTime(seconds: 0.2, preferredTimescale: 600), actualTime: nil) {
            thumbBtn.image = NSImage(cgImage: cg, size: NSSize(width: 54, height: 54))
        }
    }

    func handleKeyDown(_ event: NSEvent) -> Bool {
        if event.charactersIgnoringModifiers == " " {
            shutterClicked()
            return true
        }
        if event.keyCode == 48 { // Tab
            switchCamera()
            return true
        }
        if event.charactersIgnoringModifiers?.lowercased() == "g" {
            toggleGrid()
            return true
        }
        return false
    }

    func shutdown() {
        torch.setLevel(0)
        if isRecording { movieOutput.stopRecording() }
        sessionQueue.async { [weak self] in
            self?.session.stopRunning()
        }
    }
}

// MARK: - App Delegate
final class AppDelegate: NSObject, NSApplicationDelegate {
    private var controller: CameraWindowController?
    private var keyMonitor: Any?

    func applicationDidFinishLaunching(_ notification: Notification) {
        NSApp.setActivationPolicy(.regular)
        controller = CameraWindowController()
        controller?.showWindow(nil)
        NSApp.activate(ignoringOtherApps: true)

        keyMonitor = NSEvent.addLocalMonitorForEvents(matching: .keyDown) { [weak self] ev in
            if self?.controller?.handleKeyDown(ev) == true { return nil }
            return ev
        }
    }

    func applicationWillTerminate(_ notification: Notification) {
        if let keyMonitor { NSEvent.removeMonitor(keyMonitor) }
        controller?.shutdown()
    }

    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool {
        true
    }
}

let app = NSApplication.shared
let delegate = AppDelegate()
app.delegate = delegate
app.run()
