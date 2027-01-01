import Foundation
import CoreGraphics
import CoreText
import ImageIO
import UniformTypeIdentifiers

let W = 1752
let H = 1095

func rgba(_ r: CGFloat, _ g: CGFloat, _ b: CGFloat, _ a: CGFloat = 1.0) -> CGColor {
    CGColor(colorSpace: CGColorSpaceCreateDeviceRGB(), components: [r/255.0, g/255.0, b/255.0, a])!
}

func rr(_ rect: CGRect, _ r: CGFloat) -> CGPath {
    CGPath(roundedRect: rect, cornerWidth: r, cornerHeight: r, transform: nil)
}

func drawText(_ ctx: CGContext, _ text: String, x: CGFloat, yFromTop: CGFloat, size: CGFloat, weight: String = "Regular", color: CGColor, centerX: Bool = false) {
    let fontName: String
    switch weight {
    case "Bold":   fontName = "PingFangSC-Semibold"
    case "Medium": fontName = "PingFangSC-Medium"
    default:       fontName = "PingFangSC-Regular"
    }
    let font = CTFontCreateWithName(fontName as CFString, size, nil)
    let attrs: [CFString: Any] = [kCTFontAttributeName: font, kCTForegroundColorAttributeName: color]
    let line = CTLineCreateWithAttributedString(CFAttributedStringCreate(nil, text as CFString, attrs as CFDictionary)!)
    var a: CGFloat = 0, d: CGFloat = 0, l: CGFloat = 0
    let w = CGFloat(CTLineGetTypographicBounds(line, &a, &d, &l))
    let dx = centerX ? (x - w / 2.0) : x
    let dy = CGFloat(H) - yFromTop - a
    ctx.saveGState()
    ctx.textMatrix = .identity
    ctx.textPosition = CGPoint(x: dx, y: dy)
    CTLineDraw(line, ctx)
    ctx.restoreGState()
}

func drawGlow(_ ctx: CGContext, cx: CGFloat, cyTop: CGFloat, rx: CGFloat, ry: CGFloat, color: CGColor) {
    let cs = CGColorSpaceCreateDeviceRGB()
    let comps = color.components ?? [1, 1, 1, 1]
    let c0 = CGColor(colorSpace: cs, components: [comps[0], comps[1], comps[2], comps[3]])!
    let c1 = CGColor(colorSpace: cs, components: [comps[0], comps[1], comps[2], 0.0])!
    let grad = CGGradient(colorsSpace: cs, colors: [c0, c1] as CFArray, locations: [0.0, 1.0])!
    ctx.saveGState()
    ctx.translateBy(x: cx, y: CGFloat(H) - cyTop)
    ctx.scaleBy(x: rx, y: ry)
    ctx.drawRadialGradient(grad, startCenter: .zero, startRadius: 0, endCenter: .zero, endRadius: 1.0, options: [])
    ctx.restoreGState()
}

func drawLiquidGlassCard(_ ctx: CGContext, x: CGFloat, yTop: CGFloat, w: CGFloat, h: CGFloat, r: CGFloat, style: String) {
    let cs = CGColorSpaceCreateDeviceRGB()
    let rect = CGRect(x: x, y: CGFloat(H) - yTop - h, width: w, height: h)

    // Physical shadow + refractive caustics
    ctx.saveGState()
    ctx.setShadow(offset: CGSize(width: 0, height: -18), blur: 36, color: rgba(35, 45, 65, 0.16))
    ctx.setFillColor(rgba(232, 236, 242, 0.6))
    ctx.addPath(rr(rect, r))
    ctx.fillPath()
    ctx.restoreGState()

    if style == "mac" {
        drawGlow(ctx, cx: x + w * 0.35, cyTop: yTop + h + 14, rx: w * 0.48, ry: 42, color: rgba(56, 130, 246, 0.45))
        drawGlow(ctx, cx: x + w * 0.72, cyTop: yTop + h + 10, rx: w * 0.36, ry: 34, color: rgba(56, 189, 248, 0.40))
    } else if style == "android" {
        drawGlow(ctx, cx: x + w * 0.38, cyTop: yTop + h + 14, rx: w * 0.48, ry: 42, color: rgba(245, 158, 11, 0.44))
        drawGlow(ctx, cx: x + w * 0.72, cyTop: yTop + h + 10, rx: w * 0.36, ry: 34, color: rgba(251, 146, 60, 0.38))
    } else {
        // Signature prism rainbow caustics under clear crystal glass!
        drawGlow(ctx, cx: x + w * 0.22, cyTop: yTop + h + 8,  rx: w * 0.30, ry: 28, color: rgba(96, 185, 255, 0.28))
        drawGlow(ctx, cx: x + w * 0.80, cyTop: yTop + h + 10, rx: w * 0.28, ry: 26, color: rgba(255, 148, 77, 0.30))
        drawGlow(ctx, cx: x + w * 0.54, cyTop: yTop + h + 12, rx: w * 0.24, ry: 22, color: rgba(192, 132, 252, 0.16))
    }

    ctx.saveGState()
    ctx.addPath(rr(rect, r))
    ctx.clip()

    let bodyGrad: CGGradient
    if style == "mac" {
        bodyGrad = CGGradient(
            colorsSpace: cs,
            colors: [rgba(110, 178, 255, 0.94), rgba(37, 99, 235, 0.95), rgba(14, 165, 233, 0.90)] as CFArray,
            locations: [0.0, 0.52, 1.0]
        )!
    } else if style == "android" {
        bodyGrad = CGGradient(
            colorsSpace: cs,
            colors: [rgba(253, 211, 95, 0.94), rgba(245, 158, 11, 0.95), rgba(234, 88, 12, 0.90)] as CFArray,
            locations: [0.0, 0.52, 1.0]
        )!
    } else {
        bodyGrad = CGGradient(
            colorsSpace: cs,
            colors: [rgba(255, 255, 255, 0.86), rgba(235, 240, 247, 0.64), rgba(248, 250, 252, 0.82)] as CFArray,
            locations: [0.0, 0.55, 1.0]
        )!
    }
    ctx.drawLinearGradient(bodyGrad, start: CGPoint(x: x, y: CGFloat(H) - yTop), end: CGPoint(x: x + w * 0.3, y: CGFloat(H) - yTop - h), options: [])

    if style == "clear" {
        drawGlow(ctx, cx: x + w * 0.16, cyTop: yTop + h * 0.84, rx: w * 0.45, ry: h * 0.45, color: rgba(125, 211, 252, 0.26))
        drawGlow(ctx, cx: x + w * 0.86, cyTop: yTop + h * 0.82, rx: w * 0.40, ry: h * 0.40, color: rgba(251, 146, 60, 0.24))
    } else {
        let rimCol = (style == "mac") ? rgba(186, 230, 253, 0.55) : rgba(254, 240, 138, 0.58)
        drawGlow(ctx, cx: x + w * 0.5, cyTop: yTop + h - 8, rx: w * 0.55, ry: h * 0.36, color: rimCol)
    }

    // Top glossy glass specular reflection
    let specRect = CGRect(x: x + 10, y: CGFloat(H) - yTop - h * 0.44 - 6, width: w - 20, height: h * 0.44)
    ctx.saveGState()
    ctx.addPath(rr(specRect, max(r - 8, 8)))
    ctx.clip()
    let specGrad = CGGradient(
        colorsSpace: cs,
        colors: [rgba(255, 255, 255, style == "clear" ? 0.88 : 0.58), rgba(255, 255, 255, 0.0)] as CFArray,
        locations: [0.0, 1.0]
    )!
    ctx.drawLinearGradient(specGrad, start: CGPoint(x: x, y: CGFloat(H) - yTop - 4), end: CGPoint(x: x, y: CGFloat(H) - yTop - h * 0.46), options: [])
    ctx.restoreGState()

    ctx.restoreGState()

    // Double crystal rim
    ctx.saveGState()
    ctx.setStrokeColor(style == "clear" ? rgba(175, 185, 200, 0.55) : rgba(255, 255, 255, 0.58))
    ctx.setLineWidth(2.0)
    ctx.addPath(rr(rect, r))
    ctx.strokePath()

    let innerRect = rect.insetBy(dx: 2.0, dy: 2.0)
    ctx.setStrokeColor(rgba(255, 255, 255, style == "clear" ? 0.94 : 0.76))
    ctx.setLineWidth(1.8)
    ctx.addPath(rr(innerRect, max(r - 2, 4)))
    ctx.strokePath()
    ctx.restoreGState()
}

// Clean minimalist Mac laptop glyph
func drawMacGlyph(_ ctx: CGContext, cx: CGFloat, cyTop: CGFloat, color: CGColor) {
    let screenRect = CGRect(x: cx - 28, y: CGFloat(H) - (cyTop - 22) - 36, width: 56, height: 36)
    ctx.saveGState()
    ctx.setStrokeColor(color)
    ctx.setLineWidth(3.6)
    ctx.addPath(rr(screenRect, 7))
    ctx.strokePath()
    let baseRect = CGRect(x: cx - 36, y: CGFloat(H) - (cyTop + 20) - 4, width: 72, height: 4)
    ctx.setFillColor(color)
    ctx.addPath(rr(baseRect, 2))
    ctx.fillPath()
    ctx.restoreGState()
}

// Clean minimalist Android robot head glyph
func drawAndroidGlyph(_ ctx: CGContext, cx: CGFloat, cyTop: CGFloat, color: CGColor, eyeColor: CGColor) {
    ctx.saveGState()
    // Antennae
    ctx.setStrokeColor(color)
    ctx.setLineWidth(3.4)
    ctx.setLineCap(.round)
    let cy = CGFloat(H) - cyTop
    ctx.move(to: CGPoint(x: cx - 14, y: cy + 16))
    ctx.addLine(to: CGPoint(x: cx - 22, y: cy + 28))
    ctx.move(to: CGPoint(x: cx + 14, y: cy + 16))
    ctx.addLine(to: CGPoint(x: cx + 22, y: cy + 28))
    ctx.strokePath()

    // Dome head
    ctx.setFillColor(color)
    ctx.addArc(center: CGPoint(x: cx, y: cy - 8), radius: 28, startAngle: 0, endAngle: .pi, clockwise: false)
    ctx.closePath()
    ctx.fillPath()

    // Eyes
    ctx.setFillColor(eyeColor)
    ctx.fillEllipse(in: CGRect(x: cx - 13, y: cy + 2, width: 6, height: 6))
    ctx.fillEllipse(in: CGRect(x: cx + 7,  y: cy + 2, width: 6, height: 6))
    ctx.restoreGState()
}

func renderScreen(selectedMac: Bool, outPng: String, outRgb565: String) {
    let cs = CGColorSpaceCreateDeviceRGB()
    let bytesPerRow = W * 4
    var pixels = [UInt8](repeating: 0, count: H * bytesPerRow)
    guard let ctx = CGContext(
        data: &pixels, width: W, height: H, bitsPerComponent: 8, bytesPerRow: bytesPerRow,
        space: cs, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue
    ) else { fatalError("CGContext failed") }

    ctx.setAllowsAntialiasing(true)
    ctx.setShouldAntialias(true)
    ctx.setAllowsFontSmoothing(true)
    ctx.setShouldSmoothFonts(true)

    // 1. Ultra-clean Apple Studio Light Frosted Backdrop
    let bgGrad = CGGradient(
        colorsSpace: cs,
        colors: [rgba(241, 243, 247), rgba(232, 236, 242), rgba(238, 241, 246)] as CFArray,
        locations: [0.0, 0.5, 1.0]
    )!
    ctx.drawLinearGradient(bgGrad, start: CGPoint(x: 0, y: CGFloat(H)), end: CGPoint(x: CGFloat(W), y: 0), options: [])
    drawGlow(ctx, cx: CGFloat(W) * 0.5, cyTop: CGFloat(H) * 0.48, rx: 640, ry: 360, color: rgba(255, 255, 255, 0.72))

    // 2. Just TWO sleek, compact Liquid Glass Cards dead-center (268 x 196 each, zero progress bar)
    let cw: CGFloat = 268, ch: CGFloat = 196, cy: CGFloat = 438
    let gap: CGFloat = 68
    let lx: CGFloat = (CGFloat(W) - (cw * 2 + gap)) / 2.0
    let rx: CGFloat = lx + cw + gap

    // Left: macOS
    drawLiquidGlassCard(ctx, x: lx, yTop: cy, w: cw, h: ch, r: 42, style: selectedMac ? "mac" : "clear")
    drawMacGlyph(ctx, cx: lx + cw/2, cyTop: cy + 72, color: selectedMac ? rgba(255,255,255) : rgba(48,56,70))
    drawText(ctx, "macOS", x: lx + cw/2, yFromTop: cy + 124, size: 28, weight: "Bold",
             color: selectedMac ? rgba(255, 255, 255) : rgba(38, 44, 56), centerX: true)

    // Right: Android
    drawLiquidGlassCard(ctx, x: rx, yTop: cy, w: cw, h: ch, r: 42, style: !selectedMac ? "android" : "clear")
    drawAndroidGlyph(ctx, cx: rx + cw/2, cyTop: cy + 76,
                     color: !selectedMac ? rgba(255,255,255) : rgba(48,56,70),
                     eyeColor: !selectedMac ? rgba(234,138,12) : rgba(242,245,250))
    drawText(ctx, "Android", x: rx + cw/2, yFromTop: cy + 124, size: 28, weight: "Bold",
             color: !selectedMac ? rgba(255, 255, 255) : rgba(38, 44, 56), centerX: true)

    // Tiny subtle key hint (below countdown digit with zero overlap)
    drawText(ctx, "音量键 切换  ·  电源键 确认", x: CGFloat(W)/2, yFromTop: cy + ch + 106, size: 14, weight: "Regular", color: rgba(135, 142, 156), centerX: true)

    if let cgImg = ctx.makeImage(),
       let dest = CGImageDestinationCreateWithURL(URL(fileURLWithPath: outPng) as CFURL, UTType.png.identifier as CFString, 1, nil) {
        CGImageDestinationAddImage(dest, cgImg, nil)
        CGImageDestinationFinalize(dest)
    }

    var rgb565 = Data(count: W * H * 2)
    rgb565.withUnsafeMutableBytes { rawBuf in
        let dst = rawBuf.bindMemory(to: UInt16.self)
        for i in 0..<(W * H) {
            let r = UInt16(pixels[i * 4 + 0])
            let g = UInt16(pixels[i * 4 + 1])
            let b = UInt16(pixels[i * 4 + 2])
            dst[i] = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
        }
    }
    try! rgb565.write(to: URL(fileURLWithPath: outRgb565))
    print("Rendered Minimal Liquid Glass \(outPng)")
}

let dir = ProcessInfo.processInfo.environment["STAGE0_OUT_DIR"] ?? FileManager.default.currentDirectoryPath
renderScreen(selectedMac: true,  outPng: "\(dir)/preview_glass_macos.png",   outRgb565: "\(dir)/menu_macos.rgb565")
renderScreen(selectedMac: false, outPng: "\(dir)/preview_glass_android.png", outRgb565: "\(dir)/menu_android.rgb565")
