import CoreGraphics

/// The dot grid of the logo as the application icon shows it: cut from assets/logo-1280.png and put on a white canvas.
enum IconGrid {
    /// The grid within assets/logo-1280.png, in pixels from the top left.
    static let mark = CGRect(x: 4, y: 39, width: 200, height: 200)
    /// The middle of the first dot and the way from dot to dot, in the same pixels.
    static let firstDot = CGPoint(x: 20.02, y: 54.77), pitch = 56.24
    /// The mark keeps clear of the corners macOS rounds off a canvas of 1024.
    static let canvas = 1024.0, markSize = 640.0
}
