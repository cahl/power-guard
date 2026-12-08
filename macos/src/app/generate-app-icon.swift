import AppKit
import Foundation

guard CommandLine.arguments.count == 2 else {
    fputs("Usage: generate-app-icon.swift <Resources directory>\n", stderr)
    exit(2)
}

let resources = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
let iconset = resources.appendingPathComponent("AppIcon.iconset", isDirectory: true)
try FileManager.default.createDirectory(at: iconset, withIntermediateDirectories: true)

func renderIcon(pixelSize: Int, to url: URL) throws {
    guard let bitmap = NSBitmapImageRep(
        bitmapDataPlanes: nil,
        pixelsWide: pixelSize,
        pixelsHigh: pixelSize,
        bitsPerSample: 8,
        samplesPerPixel: 4,
        hasAlpha: true,
        isPlanar: false,
        colorSpaceName: .deviceRGB,
        bytesPerRow: 0,
        bitsPerPixel: 0
    ), let graphics = NSGraphicsContext(bitmapImageRep: bitmap) else {
        throw NSError(domain: "PowerGuardIcon", code: 1,
                      userInfo: [NSLocalizedDescriptionKey: "Could not create icon bitmap"])
    }

    NSGraphicsContext.saveGraphicsState()
    NSGraphicsContext.current = graphics
    graphics.imageInterpolation = .high
    graphics.cgContext.scaleBy(x: CGFloat(pixelSize) / 64.0,
                               y: CGFloat(pixelSize) / 72.0)
    NSColor.clear.setFill()
    NSBezierPath(rect: NSRect(x: 0, y: 0, width: 64, height: 72)).fill()

    let shield = NSBezierPath()
    shield.move(to: NSPoint(x: 32, y: 70))
    shield.line(to: NSPoint(x: 59, y: 60))
    shield.line(to: NSPoint(x: 59, y: 38))
    shield.curve(to: NSPoint(x: 32, y: 2),
                 controlPoint1: NSPoint(x: 59, y: 21),
                 controlPoint2: NSPoint(x: 49, y: 9))
    shield.curve(to: NSPoint(x: 5, y: 38),
                 controlPoint1: NSPoint(x: 15, y: 9),
                 controlPoint2: NSPoint(x: 5, y: 21))
    shield.line(to: NSPoint(x: 5, y: 60))
    shield.close()

    let gradient = NSGradient(colors: [
        NSColor(calibratedRed: 0.51, green: 0.94, blue: 0.73, alpha: 1),
        NSColor(calibratedRed: 0.22, green: 0.74, blue: 0.51, alpha: 1)
    ])!
    gradient.draw(in: shield, angle: -45)

    let paragraph = NSMutableParagraphStyle()
    paragraph.alignment = .center
    let attributes: [NSAttributedString.Key: Any] = [
        .font: NSFont.systemFont(ofSize: 43, weight: .black),
        .foregroundColor: NSColor(calibratedRed: 0.027, green: 0.082,
                                  blue: 0.059, alpha: 1),
        .paragraphStyle: paragraph
    ]
    ("P" as NSString).draw(
        in: NSRect(x: 7, y: 10, width: 50, height: 53),
        withAttributes: attributes
    )

    NSGraphicsContext.restoreGraphicsState()
    guard let png = bitmap.representation(using: .png, properties: [:]) else {
        throw NSError(domain: "PowerGuardIcon", code: 2,
                      userInfo: [NSLocalizedDescriptionKey: "Could not encode icon PNG"])
    }
    try png.write(to: url, options: .atomic)
}

let variants: [(String, Int)] = [
    ("icon_16x16.png", 16),
    ("icon_16x16@2x.png", 32),
    ("icon_32x32.png", 32),
    ("icon_32x32@2x.png", 64),
    ("icon_128x128.png", 128),
    ("icon_128x128@2x.png", 256),
    ("icon_256x256.png", 256),
    ("icon_256x256@2x.png", 512),
    ("icon_512x512.png", 512),
    ("icon_512x512@2x.png", 1024)
]

for (name, size) in variants {
    try renderIcon(pixelSize: size, to: iconset.appendingPathComponent(name))
}

let output = resources.appendingPathComponent("AppIcon.icns")
let process = Process()
process.executableURL = URL(fileURLWithPath: "/usr/bin/iconutil")
process.arguments = ["-c", "icns", iconset.path, "-o", output.path]
try process.run()
process.waitUntilExit()
guard process.terminationStatus == 0 else {
    throw NSError(domain: "PowerGuardIcon", code: Int(process.terminationStatus),
                  userInfo: [NSLocalizedDescriptionKey: "iconutil failed to create AppIcon.icns"])
}
try FileManager.default.removeItem(at: iconset)
print("Generated macOS application icon: \(output.path)")
