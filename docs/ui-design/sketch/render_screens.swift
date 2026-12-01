#!/usr/bin/swift
// Renders the screens of index.html with WebKit, for every display of DISPLAYS there:
// ../screens/<display>/<theme>-<number>-<name>.png in the pixels of the display, the same screens with their touch
// zones in ../touch-zones/<display>/, and the sheets beside this file. One process for all images.
import AppKit
import WebKit

struct Picture {
	let fragment: String, width: Int, height: Int, file: String
}

// A display of DISPLAYS in index.html: its name, its pixels, and the pixels of a point.
struct Display {
	let name: String, width: Int, height: Int, scale: Double
}

let displays = [Display(name: "800x480-touch", width: 800, height: 480, scale: 1),
	Display(name: "rpi-1280x720-touch", width: 1280, height: 720, scale: 1.5)]
let sketch = URL(fileURLWithPath: #filePath).absoluteURL.deletingLastPathComponent()
// The sketch reads the font files of the display from firmware/.
let repository = sketch.deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()

func pictures() -> [Picture] {
	var list: [Picture] = []
	for display in displays {
		func screen(_ fragment: String, _ theme: String, _ name: String, group: String = "", zones: Bool = false) -> Picture {
			let number = name.prefix(while: { $0 != "-" })
			return Picture(fragment: "display=\(display.name)&\(fragment)=\(theme),\(number)\(zones ? "&zones" : "")",
				width: display.width, height: display.height,
				file: "../\(zones ? "touch-zones" : "screens")/\(display.name)/\(theme)-\(group)\(name).png")
		}
		// Number and name of each screen, as SCREENS in index.html lists them.
		list += ["1-home", "2-home-alert", "3-home-no-gps-fix", "4-system", "5-wifi-battery", "6-home-scrolled",
			"7-home-swipe-mute", "8-home-swipe-ownship", "9-system-info", "10-licenses", "11-license-text", "12-icao-address",
			"13-callsign", "14-startup", "16-time-zone", "17-time-zone-america", "18-home-tracks", "19-home-range-16-busy",
			"20-system-causes", "21-altitude", "22-home-beyond", "23-home-conflict", "24-home-simple", "25-system-brightness",
			"26-system-brightness-auto", "28-home-muted", "29-home-altitude-std", "30-home-altitude-qnh", "31-home-altitude-inhg",
			"32-altimeter", "33-altimeter-typed", "34-altimeter-qfe", "35-altimeter-std", "36-altimeter-inhg", "37-altimeter-no-fix",
		].map { screen("shot", "light", $0) }
		// The themes differ in the values of their tokens and in nothing else. Two screens show every token in dark.
		// Charger mode is dark whatever the theme setting says. Dimmed for the night is a state of the dark theme.
		list += ["2-home-alert", "4-system", "15-charger", "27-system-brightness-dim", "28-home-muted"].map { screen("shot", "dark", $0) }
		// The touch zones: every screen with an interaction of its own.
		list += ["1-home", "2-home-alert", "4-system", "5-wifi-battery", "7-home-swipe-mute", "8-home-swipe-ownship",
			"9-system-info", "10-licenses", "11-license-text", "12-icao-address", "13-callsign", "16-time-zone",
			"17-time-zone-america", "21-altitude", "25-system-brightness", "26-system-brightness-auto", "28-home-muted",
			"31-home-altitude-inhg", "32-altimeter",
		].map { screen("shot", "light", $0, zones: true) }
		list += ["4-system", "27-system-brightness-dim"].map { screen("shot", "dark", $0, zones: true) }
		for theme in ["light", "dark"] {
			// The Bands of the Conflict Indicator, ../guidance-bands.md: BAND_SCREENS in index.html, and their sheet:
			// seven radars, the gaps between them and a margin.
			list += ["0-off", "1-preventive", "2-corrective", "3-warning", "4-recovery", "5-settings", "6-settings-de"]
				.map { screen("bands", theme, $0, group: "bands-") }
			let radar = Double(display.width) / display.scale - 400
			list.append(Picture(fragment: "display=\(display.name)&bands-sheet=\(theme)",
				width: Int(((7 * radar + 128) * display.scale).rounded()), height: Int(592 * display.scale),
				file: "../screens/\(display.name)/\(theme)-bands-sheet.png"))
		}
	}
	for theme in ["light", "dark"] {
		// The track rule: tail and dots of every kind of Target at every range.
		list.append(Picture(fragment: "track-rule=\(theme)", width: 1768, height: 864, file: "track-rule-\(theme).png"))
	}
	// The HEALTH section with all 16 causes on three stages.
	list.append(Picture(fragment: "health-many-rows=light", width: 2432, height: 528, file: "health-many-rows-light.png"))
	return list
}

final class Renderer: NSObject, WKNavigationDelegate {
	// Every animation is looked at this long after the page loaded.
	static let animationTimeMs = 500
	var pending = pictures()
	var view: WKWebView!
	var current: Picture!
	var failed = false

	func next() {
		guard !pending.isEmpty else { exit(failed ? 1 : 0) }
		current = pending.removeFirst()
		// index.html reads the fragment once, while it loads. A fresh view gives a full load for each image.
		view = WKWebView(frame: NSRect(x: 0, y: 0, width: current.width, height: current.height))
		view.navigationDelegate = self
		var page = URLComponents(url: sketch.appendingPathComponent("index.html"), resolvingAgainstBaseURL: false)!
		page.fragment = current.fragment
		view.loadFileURL(page.url!, allowingReadAccessTo: repository)
	}

	func fail(_ message: String) {
		FileHandle.standardError.write(Data("\(current.file): \(message)\n".utf8))
		failed = true
		next()
	}

	func webView(_ webView: WKWebView, didFail navigation: WKNavigation!, withError error: Error) { fail("\(error)") }
	func webView(_ webView: WKWebView, didFailProvisionalNavigation navigation: WKNavigation!, withError error: Error) {
		fail("\(error)")
	}

	func webView(_ webView: WKWebView, didFinish navigation: WKNavigation!) {
		let settle = """
			await document.fonts.ready;
			for (const animation of document.getAnimations()) { animation.pause(); animation.currentTime = time; }
			return window.devicePixelRatio;
			"""
		webView.callAsyncJavaScript(settle, arguments: ["time": Self.animationTimeMs], in: nil, in: .page) { result in
			guard case .success(let value) = result, let scale = value as? Double else { return self.fail("\(result)") }
			let snapshot = WKSnapshotConfiguration()
			snapshot.rect = NSRect(x: 0, y: 0, width: self.current.width, height: self.current.height)
			// snapshotWidth is in points: divided by the scale of the display, one pixel of the file is one CSS pixel.
			snapshot.snapshotWidth = NSNumber(value: Double(self.current.width) / scale)
			snapshot.afterScreenUpdates = true
			webView.takeSnapshot(with: snapshot) { image, error in
				guard let pixels = image?.cgImage(forProposedRect: nil, context: nil, hints: nil) else {
					return self.fail("\(String(describing: error))")
				}
				guard pixels.width == self.current.width, pixels.height == self.current.height else {
					return self.fail("is \(pixels.width)x\(pixels.height)")
				}
				self.write(pixels) ? self.next() : self.fail("cannot write the file")
			}
		}
	}

	// Plain 8 bit sRGB, so the file does not depend on the colour profile of the display.
	func write(_ image: CGImage) -> Bool {
		let plain = CGContext(data: nil, width: image.width, height: image.height, bitsPerComponent: 8, bytesPerRow: 0,
			space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue)!
		plain.draw(image, in: CGRect(x: 0, y: 0, width: image.width, height: image.height))
		let file = sketch.appendingPathComponent(current.file) as CFURL
		guard let png = CGImageDestinationCreateWithURL(file, "public.png" as CFString, 1, nil) else { return false }
		CGImageDestinationAddImage(png, plain.makeImage()!, nil)
		return CGImageDestinationFinalize(png)
	}
}

let application = NSApplication.shared
// No Dock icon and no menu bar.
application.setActivationPolicy(.prohibited)
let renderer = Renderer()
DispatchQueue.main.async { renderer.next() }
application.run()
