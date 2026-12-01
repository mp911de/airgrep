import AppKit

@MainActor
enum DockStatus {
    static func show(progress: Double?) {
        let tile = NSApp.dockTile
        let share = progress.map { (min(max($0, 0), 1) * 100).rounded() / 100 }
        let shown = (tile.contentView as? DockTileView)?.share
        guard share != shown else { return }
        if let share {
            let view = tile.contentView as? DockTileView ?? DockTileView(frame: NSRect(origin: .zero, size: tile.size))
            view.share = share
            tile.contentView = view
        } else {
            tile.contentView = nil
        }
        tile.display()
    }
}

extension NSImage {
    static var dockIcon: NSImage { NSWorkspace.shared.icon(forFile: Bundle.main.bundlePath) }
}

final class DockTileView: NSView {
    var share = 0.0
    var icon = NSImage.dockIcon

    private static let inset = 0.19, height = 0.055, bottom = 0.17, outline = 0.008

    override func draw(_ dirtyRect: NSRect) {
        icon.draw(in: bounds)
        let side = bounds.width
        let track = NSRect(x: side * Self.inset, y: side * Self.bottom,
                           width: side * (1 - 2 * Self.inset), height: side * Self.height)
        let radius = track.height / 2
        NSColor(white: 0, alpha: 0.55).setFill()
        NSBezierPath(roundedRect: track, xRadius: radius, yRadius: radius).fill()
        let inner = track.insetBy(dx: side * Self.outline, dy: side * Self.outline)
        var filled = inner
        filled.size.width = max(inner.height, inner.width * share)
        NSColor.white.setFill()
        NSBezierPath(roundedRect: filled, xRadius: inner.height / 2, yRadius: inner.height / 2).fill()
    }
}
