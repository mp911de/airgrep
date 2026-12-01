import SwiftUI

@main
struct UtilityApp: App {
    @StateObject private var utility = Utility()

    var body: some Scene {
        Window("airgrep Utility", id: "devices") {
            DevicesView()
                .environmentObject(utility)
                .onOpenURL { utility.offer($0) }
                .onAppear { DockRipple.playOnce() }
        }
        .defaultSize(width: 780, height: 640)
        .commands {
            CommandGroup(replacing: .appInfo) {
                Button("About airgrep Utility") {
                    NSApp.orderFrontStandardAboutPanel(options: [.applicationVersion: "", .version: utilityVersion])
                }
            }
            TerminalCommands(utility: utility)
        }

        Window("Remote Display", id: RemoteDisplayWindow.id) {
            RemoteDisplayWindow()
                .environmentObject(utility)
        }
        .windowResizability(.contentSize)
        .restorationBehavior(.disabled)
        .defaultLaunchBehavior(.suppressed)
        .commandsRemoved()

        Window("Device Data", id: DataWindow.id) {
            DataWindow()
                .environmentObject(utility)
        }
        .defaultSize(width: 760, height: 720)
        .restorationBehavior(.disabled)
        .defaultLaunchBehavior(.suppressed)
        .commandsRemoved()

        Window("Console", id: ConsoleWindow.id) {
            ConsoleWindow()
                .environmentObject(utility)
        }
        .windowResizability(.contentSize)
        .restorationBehavior(.disabled)
        .defaultLaunchBehavior(.suppressed)
        .commandsRemoved()
    }
}

struct TerminalCommands: Commands {
    @ObservedObject var utility: Utility
    @FocusedObject private var console: Console?
    @FocusedObject private var reading: Reading?

    var body: some Commands {
        CommandGroup(before: .toolbar) {
            Button("Bigger") { utility.terminalFont = utility.terminalFont.bigger }
                .keyboardShortcut("+", modifiers: .command)
            Button("Smaller") { utility.terminalFont = utility.terminalFont.smaller }
                .keyboardShortcut("-", modifiers: .command)
            Button("Default Size") { utility.terminalFont = utility.terminalFont.standard }
                .keyboardShortcut("0", modifiers: .command)
            Divider()
            Menu("Font") {
                Toggle("System Monospaced", isOn: Binding(
                    get: { utility.terminalFont.name.isEmpty },
                    set: { _ in utility.terminalFont.name = "" }))
                ForEach(TerminalFont.families, id: \.self) { family in
                    Toggle(family, isOn: Binding(
                        get: { utility.terminalFont.isOf(family: family) },
                        set: { _ in utility.terminalFont = utility.terminalFont.of(family: family) }))
                }
                Divider()
                Button("Other…") { utility.chooseFont() }
            }
            Divider()
            Button("Clear") { console?.clear() }
                .keyboardShortcut("k", modifiers: .command)
                .disabled(console == nil)
            Button("Export…") {
                if let console { console.export() } else { reading?.export() }
            }
            .keyboardShortcut("s", modifiers: .command)
            .disabled(console == nil && reading == nil)
            Divider()
        }
    }
}

@MainActor
final class FontChooser: NSObject {
    static let sizes = 8.0...36.0

    private var current = NSFont.monospacedSystemFont(ofSize: 12, weight: .regular)
    private var chosen: (NSFont) -> Void = { _ in }

    func show(_ font: NSFont, chosen: @escaping (NSFont) -> Void) {
        current = font
        self.chosen = chosen
        let manager = NSFontManager.shared
        manager.target = self
        manager.action = #selector(changeFont(_:))
        manager.setSelectedFont(font, isMultiple: false)
        manager.orderFrontFontPanel(nil)
    }

    @objc func changeFont(_ sender: NSFontManager?) {
        guard let sender else { return }
        let font = sender.convert(current)
        current = NSFont(descriptor: font.fontDescriptor, size: min(max(font.pointSize, Self.sizes.lowerBound), Self.sizes.upperBound)) ?? font
        chosen(current)
    }
}

@MainActor
final class Utility: ObservableObject {
    @Published private(set) var devicesOnBus: [Device] = []
    @Published private(set) var listingProblem = ""
    @Published var selected: Device.ID?
    @Published private(set) var session: Session?
    @Published private(set) var bridge: Device.ID?
    @Published var variant: String {
        didSet { UserDefaults.standard.set(variant, forKey: "variant") }
    }
    @Published var pictureInterval = Duration.milliseconds(500) {
        didSet { session?.rewatch(every: pictureInterval) }
    }
    @Published var clickSound: Bool {
        didSet { UserDefaults.standard.set(clickSound, forKey: "clicks") }
    }
    @Published var terminalFont: TerminalFont {
        didSet {
            UserDefaults.standard.set(terminalFont.name, forKey: "terminalFont")
            UserDefaults.standard.set(Double(terminalFont.size), forKey: "terminalFontSize")
        }
    }
    @Published var offeredFile: URL?
    @Published var refusal: (title: String, text: String)?
    @Published private(set) var console: Console?
    @Published private(set) var displayLibrary: Result<DisplayLibrary, DisplayLibrary.Failure>?

    private var listing = false
    private var timer: Timer?
    private var presence = Presence()

    init() {
        let stored = UserDefaults.standard.string(forKey: "variant")
        variant = stored.flatMap { DisplayLibrary.variants.contains($0) ? $0 : nil }
            ?? DisplayLibrary.variants.first ?? ""
        clickSound = UserDefaults.standard.object(forKey: "clicks") as? Bool ?? true
        let size = UserDefaults.standard.double(forKey: "terminalFontSize")
        terminalFont = TerminalFont(
            name: UserDefaults.standard.string(forKey: "terminalFont") ?? "",
            size: FontChooser.sizes.contains(size) ? CGFloat(size) : TerminalFont.standardSize)
        list()
        timer = Timer.scheduledTimer(withTimeInterval: 1, repeats: true) { [weak self] _ in
            Task { @MainActor in self?.list() }
        }
    }

    var selectedDevice: Device? {
        listed.first { $0.id == selected }
            ?? session.flatMap { $0.device.id == selected ? $0.device : nil }
    }

    var listed: [Device] { [Device.demo] + devicesOnBus }

    func connect(_ device: Device) {
        guard device.hasDataInterface || device.bridge else { return }
        disconnect()
        if device.bridge {
            bridge = device.id
        } else {
            session = Session(device)
        }
    }

    func disconnect() {
        bridge = nil
        session?.close()
        session = nil
        presence = Presence()
    }

    func offer(_ file: URL) {
        let name = file.lastPathComponent
        guard Maintenance.Image.kind(of: file) != nil else {
            refusal = ("Cannot Install", "\(name) is neither airgrep firmware nor a time zone table.")
            return
        }
        guard let session, session.details.phase == .connected else {
            refusal = ("Connect an airgrep First", "\(name) is installed on a connected device.")
            return
        }
        guard !session.device.isEmulated else {
            refusal = ("Cannot Install", "The demo device takes no files.")
            return
        }
        guard session.installation == nil else {
            refusal = ("Cannot Install", "An installation is already in progress.")
            return
        }
        selected = session.device.id
        offeredFile = file
    }

    private let fontChooser = FontChooser()

    func chooseFont() {
        fontChooser.show(terminalFont.font) { [weak self] in
            self?.terminalFont = TerminalFont(name: $0.fontName, size: $0.pointSize)
        }
    }

    func loadDisplay() {
        displayLibrary = DisplayLibrary.load(variant)
    }

    func openConsole(of device: Device) {
        if console?.device != device {
            console?.close()
            console = Console(device)
        } else if console?.isOpen == false {
            console?.open()
        }
    }

    func closeConsole(of device: Device) {
        if console?.device == device { console?.close() }
    }

    private func list() {
        guard !listing else { return }
        listing = true
        Task.detached(priority: .utility) {
            let (found, problem) = Device.connected()
            await MainActor.run {
                self.listing = false
                if found != self.devicesOnBus {
                    self.devicesOnBus = found
                }
                if problem != self.listingProblem {
                    self.listingProblem = problem
                }
                if let session = self.session, !session.device.isEmulated, problem.isEmpty,
                   self.presence.isOver(
                       ended: session.details.phase == .ended, asked: session.requestedEnding != nil,
                       listed: found.contains { $0.id == session.device.id }, held: session.isHeld) {
                    self.disconnect()
                }
                if let bridge = self.bridge, problem.isEmpty, !found.contains(where: { $0.id == bridge }) {
                    self.disconnect()
                }
                if self.selectedDevice == nil, let first = found.first {
                    self.selected = first.id
                }
            }
        }
    }
}
