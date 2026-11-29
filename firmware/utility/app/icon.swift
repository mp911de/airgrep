// Makes the application icon from the logo: its dot grid with the plane, on
// a white square that fills the canvas. macOS gives an icon its shape.
//
//   swiftc -parse-as-library icon.swift IconGrid.swift -o icon && ./icon logo-1280.png AppIcon.icns

import AppKit

@main
enum Icon {
    static func main() throws {
        let arguments = CommandLine.arguments
        guard arguments.count == 3,
              let logo = NSImage(contentsOfFile: arguments[1])?.cgImage(forProposedRect: nil, context: nil, hints: nil),
              let grid = logo.cropping(to: IconGrid.mark)
        else {
            FileHandle.standardError.write(Data("usage: icon logo.png AppIcon.icns\n".utf8))
            exit(2)
        }
        exit(try buildIcon(grid, into: arguments[2]))
    }
}

func render(_ grid: CGImage, _ pixels: Int) -> Data {
    let canvas = IconGrid.canvas, markSize = IconGrid.markSize
    let bitmap = NSBitmapImageRep(
        bitmapDataPlanes: nil, pixelsWide: pixels, pixelsHigh: pixels, bitsPerSample: 8, samplesPerPixel: 4,
        hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
    let context = NSGraphicsContext(bitmapImageRep: bitmap)!.cgContext
    context.scaleBy(x: Double(pixels) / canvas, y: Double(pixels) / canvas)
    context.setFillColor(.white)
    context.fill(CGRect(x: 0, y: 0, width: canvas, height: canvas))
    context.interpolationQuality = .high
    let offset = (canvas - markSize) / 2
    context.draw(grid, in: CGRect(x: offset, y: offset, width: markSize, height: markSize))
    return bitmap.representation(using: .png, properties: [:])!
}

func buildIcon(_ grid: CGImage, into icon: String) throws -> Int32 {
    let set = FileManager.default.temporaryDirectory.appendingPathComponent("airgrep-\(getpid()).iconset")
    try FileManager.default.createDirectory(at: set, withIntermediateDirectories: true)
    defer { try? FileManager.default.removeItem(at: set) }
    for points in [16, 32, 128, 256, 512] {
        try render(grid, points).write(to: set.appendingPathComponent("icon_\(points)x\(points).png"))
        try render(grid, points * 2).write(to: set.appendingPathComponent("icon_\(points)x\(points)@2x.png"))
    }
    let iconutil = Process()
    iconutil.executableURL = URL(fileURLWithPath: "/usr/bin/iconutil")
    iconutil.arguments = ["--convert", "icns", "--output", icon, set.path]
    try iconutil.run()
    iconutil.waitUntilExit()
    return iconutil.terminationStatus
}
