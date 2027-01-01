
import Cocoa
let size = CGSize(width: 1024, height: 1024)
let img = NSImage(size: size)
img.lockFocus()
let ctx = NSGraphicsContext.current!.cgContext

// Rounded squircle dark titanium background
let rect = CGRect(x: 40, y: 40, width: 944, height: 944)
let bgPath = NSBezierPath(roundedRect: rect, xRadius: 215, yRadius: 215)
let grad = NSGradient(colors: [
    NSColor(calibratedRed: 0.16, green: 0.17, blue: 0.20, alpha: 1.0),
    NSColor(calibratedRed: 0.06, green: 0.07, blue: 0.09, alpha: 1.0)
])!
grad.draw(in: bgPath, angle: -90)

// Outer metallic lens ring
let outerRing = NSBezierPath(ovalIn: CGRect(x: 202, y: 202, width: 620, height: 620))
NSGradient(colors: [
    NSColor(calibratedWhite: 0.55, alpha: 1),
    NSColor(calibratedWhite: 0.18, alpha: 1)
])!.draw(in: outerRing, angle: -45)

// Inner barrel
let barrel = NSBezierPath(ovalIn: CGRect(x: 242, y: 242, width: 540, height: 540))
NSColor(calibratedRed: 0.05, green: 0.06, blue: 0.08, alpha: 1).setFill()
barrel.fill()

// Deep sapphire glass optics
let glass = NSBezierPath(ovalIn: CGRect(x: 292, y: 292, width: 440, height: 440))
NSGradient(colors: [
    NSColor(calibratedRed: 0.07, green: 0.20, blue: 0.42, alpha: 1),
    NSColor(calibratedRed: 0.02, green: 0.05, blue: 0.14, alpha: 1)
])!.draw(in: glass, angle: -60)

// Center aperture core
let core = NSBezierPath(ovalIn: CGRect(x: 392, y: 392, width: 240, height: 240))
NSColor(calibratedRed: 0.01, green: 0.02, blue: 0.05, alpha: 1).setFill()
core.fill()

// Specular lens highlights
let hi1 = NSBezierPath(ovalIn: CGRect(x: 380, y: 540, width: 96, height: 68))
NSColor(calibratedRed: 0.45, green: 0.78, blue: 1.0, alpha: 0.45).setFill()
hi1.fill()

let hi2 = NSBezierPath(ovalIn: CGRect(x: 545, y: 395, width: 44, height: 44))
NSColor(calibratedRed: 0.85, green: 0.94, blue: 1.0, alpha: 0.32).setFill()
hi2.fill()

// Warm gold LED flash dot (top right)
let led = NSBezierPath(ovalIn: CGRect(x: 750, y: 760, width: 82, height: 82))
NSColor(calibratedRed: 1.0, green: 0.82, blue: 0.28, alpha: 1.0).setFill()
led.fill()

img.unlockFocus()
let rep = NSBitmapImageRep(data: img.tiffRepresentation!)!
let png = rep.representation(using: .png, properties: [:])!
try! png.write(to: URL(fileURLWithPath: CommandLine.arguments[1]))
