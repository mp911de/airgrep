import AppKit

/// Pictures in one colour, for the system to tint as it tints a symbol.
enum Artwork {
    /// An airgrep on a cable: the paper plane of the logo, and the plug of `cable.connector` in plug.svg.
    @MainActor static let device = template(NSSize(width: 100, height: 100), draw: drawDevice)
    @MainActor static let logo: NSImage = {
        let image = Bundle.main.url(forResource: "logo-words", withExtension: "svg").flatMap(NSImage.init(contentsOf:))
            ?? NSImage()
        image.isTemplate = true
        return image
    }()

    /// The tuning knobs of the device picture, in parts of its side.
    private static let stroke = 0.075, plugWidth = 0.20, plugAngle = CGFloat.pi / 6
    private static let cableEnd = CGPoint(x: 0.36, y: 0.57)

    /// The picture is drawn anew at every size it is shown in.
    private static func template(_ size: NSSize, draw: @escaping @Sendable (CGContext, NSSize) -> Void) -> NSImage {
        let image = NSImage(size: size, flipped: true) { rect in
            guard let context = NSGraphicsContext.current?.cgContext else { return false }
            draw(context, rect.size)
            return true
        }
        image.isTemplate = true
        return image
    }

    private static func plane(_ context: CGContext, _ box: CGRect) {
        let s = box.width
        func point(_ x: CGFloat, _ y: CGFloat) -> CGPoint { CGPoint(x: box.minX + x * s, y: box.minY + y * s) }
        context.move(to: point(1, 0))
        context.addLine(to: point(0, 0.39))
        context.addLine(to: point(0.439, 0.561))
        context.addLine(to: point(0.61, 1))
        context.closePath()
        context.move(to: point(0.439, 0.561))
        context.addLine(to: point(1, 0))
        context.strokePath()
    }

    private static func drawDevice(_ context: CGContext, _ size: NSSize) {
        let s = size.width
        context.setLineWidth(stroke * s)
        context.setLineJoin(.round)
        context.setLineCap(.round)
        plane(context, CGRect(x: 0.36 * s, y: 0.05 * s, width: 0.59 * s, height: 0.59 * s))
        let end = CGPoint(x: cableEnd.x * s, y: cableEnd.y * s)
        context.move(to: CGPoint(x: 0.60 * s, y: 0.40 * s))
        context.addCurve(
            to: end, control1: CGPoint(x: 0.52 * s, y: 0.56 * s),
            control2: CGPoint(x: end.x + sin(plugAngle) * 0.19 * s, y: end.y - cos(plugAngle) * 0.19 * s))
        context.strokePath()

        guard let plug = Bundle.main.url(forResource: "plug", withExtension: "svg").flatMap(NSImage.init(contentsOf:))
        else { return }
        // The plug hangs on the cable with its tip away from the plane.
        let width = plugWidth * s, height = width * plug.size.height / plug.size.width
        context.translateBy(x: end.x, y: end.y)
        context.rotate(by: plugAngle + .pi)
        plug.draw(in: NSRect(x: -width / 2, y: -height + 0.01 * s, width: width, height: height), from: .zero,
                  operation: .sourceOver, fraction: 1, respectFlipped: true, hints: nil)
    }
}
