// Draws vector symbols into alpha bitmaps. One job per line on stdin:
//   size <kind> <name>                              prints "size <name> <w> <h>", the natural size in points
//   draw <kind> <name> <W> <H> <scale> <x> <y> <out.png>   the symbol at scale, its top left corner at x, y
// kind is "sf" for a system symbol, semibold, a name ending in ":hierarchical" keeps its layers, or "svg" for a file.
import AppKit

func image(_ kind: String, _ name: String) -> NSImage? {
	if kind == "svg" { return NSImage(contentsOf: URL(fileURLWithPath: name)) }
	let plain = name.replacingOccurrences(of: ":hierarchical", with: "")
	var cfg = kind == "sf-zoom"
		? NSImage.SymbolConfiguration(pointSize: 96, weight: .regular, scale: .medium)
		: NSImage.SymbolConfiguration(pointSize: 96, weight: .semibold)
	if plain != name { cfg = cfg.applying(NSImage.SymbolConfiguration(hierarchicalColor: .black)) }
	return NSImage(systemSymbolName: plain, accessibilityDescription: nil)?.withSymbolConfiguration(cfg)
}

while let line = readLine() {
	let f = line.split(separator: " ").map(String.init)
	guard f.count >= 3, let img = image(f[1], f[2]) else { print("MISSING \(line)"); continue }
	if f[0] == "size" { print("size \(f[2]) \(img.size.width) \(img.size.height)"); continue }
	let w = Int(f[3])!, h = Int(f[4])!, scale = Double(f[5])!, x = Double(f[6])!, y = Double(f[7])!
	let rep = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: w, pixelsHigh: h, bitsPerSample: 8, samplesPerPixel: 4,
		hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
	rep.size = NSSize(width: w, height: h)
	NSGraphicsContext.saveGraphicsState()
	let context = NSGraphicsContext(bitmapImageRep: rep)!
	context.imageInterpolation = .high
	context.shouldAntialias = true
	NSGraphicsContext.current = context
	let dw = img.size.width * scale, dh = img.size.height * scale
	img.draw(in: NSRect(x: x, y: Double(h) - y - dh, width: dw, height: dh))
	NSGraphicsContext.restoreGraphicsState()
	try! rep.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: f[8]))
	print("ok \(f[2])")
}
