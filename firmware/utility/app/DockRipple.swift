import AppKit

/// The ripple of the startup logo of the device, once, on the icon in the Dock when the application
/// starts: the dots swell and turn green as a ring from the plane passes them.
@MainActor
enum DockRipple {
    /// The wait for the icon to stand still after its launch, and the time between two pictures. The tuning knobs.
    static let delay = Duration.milliseconds(300), frame = Duration.milliseconds(33)

    private static var played = false

    static func playOnce() {
        guard !played else { return }
        played = true
        guard !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion else { return }
        Task {
            try? await Task.sleep(for: delay)
            let tile = NSApp.dockTile
            // An install has the icon already.
            guard tile.contentView == nil else { return }
            let view = DockRippleView(frame: NSRect(origin: .zero, size: tile.size))
            tile.contentView = view
            let start = ContinuousClock.now
            while tile.contentView === view, view.ms < DockRippleView.length {
                view.ms = Int((ContinuousClock.now - start) / .milliseconds(1))
                tile.display()
                try? await Task.sleep(for: frame)
            }
            if tile.contentView === view {
                tile.contentView = nil
                tile.display()
            }
        }
    }
}

/// The icon of the application with its dots at one moment of the ripple.
final class DockRippleView: NSView {
    /// The time since the ring left the plane.
    var ms = 0
    var icon = NSImage.dockIcon

    private static let peakScale = Double(LOGO_PEAK_SCALE_256) / 256
    private static let plane = (column: Int(LOGO_PLANE_COLUMN), row: Int(LOGO_PLANE_ROW))
    /// One round reaches the last dot and lets it rest. The grid rests from then on.
    static let length = 1700

    /// The system shows the canvas of an icon in 13/16 of its tile, in the middle.
    private static let canvasInTile = 13.0 / 16
    /// A dot of the icon in parts of the tile, from its top left.
    private static func tilePart(_ fromMark: Double) -> Double {
        let canvas = (IconGrid.canvas - IconGrid.markSize) / 2 + fromMark * IconGrid.markSize / IconGrid.mark.width
        return (1 - canvasInTile) / 2 + canvasInTile * canvas / IconGrid.canvas
    }
    private static let first = CGPoint(x: tilePart(IconGrid.firstDot.x - IconGrid.mark.minX),
                                       y: tilePart(IconGrid.firstDot.y - IconGrid.mark.minY))
    private static let pitch = tilePart(IconGrid.pitch) - tilePart(0), radius = 0.033
    private static let resting = NSColor(srgbRed: 0.682, green: 0.682, blue: 0.698, alpha: 1)
    private static let green = NSColor(srgbRed: 0.188, green: 0.82, blue: 0.345, alpha: 1)

    override func draw(_ dirtyRect: NSRect) {
        icon.draw(in: bounds)
        let side = bounds.width
        for row in 0..<Int(LOGO_GRID) {
            for column in 0..<Int(LOGO_GRID) where (column, row) != Self.plane {
                let swell = Self.swell(column, row, at: ms)
                guard swell > 0 else { continue }
                let radius = side * Self.radius * (1 + (Self.peakScale - 1) * swell)
                let centre = CGPoint(x: side * (Self.first.x + Self.pitch * Double(column)),
                                     y: side * (1 - Self.first.y - Self.pitch * Double(row)))
                (Self.resting.blended(withFraction: swell, of: Self.green) ?? Self.green).setFill()
                NSBezierPath(ovalIn: NSRect(x: centre.x - radius, y: centre.y - radius, width: 2 * radius, height: 2 * radius)).fill()
            }
        }
    }

    /// How far a dot is swollen, 0 at rest and 1 at its peak.
    private static func swell(_ column: Int, _ row: Int, at ms: Int) -> Double {
        let since = ms - Int(logo_ripple_delay_ms(Int32(column), Int32(row)))
        return since < 0 ? 0 : Double(logo_ripple_swell_1024(Int32(since))) / 1024
    }
}
