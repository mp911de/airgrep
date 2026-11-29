import SwiftUI

/// What a P4 Nano says about itself on its console, which a USB to UART bridge carries.
struct BridgeIdentity: Sendable {
    let mac: String
    let version: String
    let variant: String
    let factory: Range<Int>
    let tzdata: Range<Int>

    var name: String { "airgrep-\(mac)" }

    init?(_ line: String) {
        let fields = line.split(separator: "\t", omittingEmptySubsequences: false)
        guard fields.count == 9, fields[0] == "AIRGREP/1", fields[1] == Chip.p4Board,
              fields[2].count == 12, fields[2].allSatisfy(\.isHexDigit) else { return nil }
        func range(_ at: Int) -> Range<Int>? {
            guard let start = Int(fields[at]), let size = Int(fields[at + 1]), start >= 0,
                  size > 0, start <= Int.max - size else { return nil }
            return start..<start + size
        }
        guard let factory = range(5), let tzdata = range(7) else { return nil }
        self.factory = factory
        self.tzdata = tzdata
        mac = String(fields[2])
        version = String(fields[3])
        variant = String(fields[4])
    }

    /// Asks until the firmware answers. One that restarts takes a few seconds to listen.
    static func read(_ port: SerialPort, within timeout: Duration) throws -> Self {
        port.discardInput()
        var nextRequest = ContinuousClock.now
        let deadline = ContinuousClock.now + timeout
        var line: [UInt8] = []
        var terminal = TerminalText()
        while ContinuousClock.now < deadline {
            if ContinuousClock.now >= nextRequest {
                try port.write(Array("\rhello\r".utf8))
                nextRequest = ContinuousClock.now + .milliseconds(600)
            }
            let bytes = try port.read(atMost: 256, within: .milliseconds(200))
            for byte in bytes {
                if byte == 10 || byte == 13 {
                    if let result = Self(String(decoding: line, as: UTF8.self)) { return result }
                    line.removeAll(keepingCapacity: true)
                } else if line.count < 512 { line.append(byte) }
            }
            // A line editor asks its terminal before each prompt and reads no command until it is answered.
            let answer = terminal.feed(bytes)
            if !answer.isEmpty {
                try port.write(answer + Array("hello\r".utf8))
            }
        }
        throw Failure("No airgrep firmware answers on this UART bridge.")
    }

    func partition(of kind: Maintenance.Kind) -> Range<Int> {
        switch kind {
        case .firmware: factory
        case .timeZones: tzdata
        }
    }
}

/// The bridge of the P4 Nano: its modem lines are the reset and boot pins of the chip.
enum Bridge {
    /// WCH CH343.
    static let usbIdentity = (vendor: 0x1A86, product: 0x55D3)
    /// The ROM is found at the speed the port opens with and writes at this one.
    static let installSpeed = 921_600
    private static let held = 0.1

    static func reset(_ link: SerialLink, intoBootloader: Bool) throws {
        try link.setModemLines(dtr: false, rts: true)
        Thread.sleep(forTimeInterval: held)
        try link.setModemLines(dtr: intoBootloader, rts: false)
        Thread.sleep(forTimeInterval: held)
        try link.setModemLines(dtr: false, rts: false)
    }

    private static let answers = Duration.seconds(3)
    private static let upgradeReply = "Ready for the firmware upgrade."

    /// Resets the device into the ROM. Firmware that answers shows its install screen and darkens the
    /// display first, as tools/airgrep.py has it do.
    static func enterBootloader(_ port: SerialPort) throws {
        if (try? BridgeIdentity.read(port, within: answers)) != nil {
            try prepareInstall(port)
        }
        try reset(port, intoBootloader: true)
    }

    private static func prepareInstall(_ port: SerialPort) throws {
        port.discardInput()
        try port.write(Array("\rprepare_firmware_upgrade\r".utf8))
        let deadline = ContinuousClock.now + answers
        var line: [UInt8] = []
        while ContinuousClock.now < deadline {
            for byte in try port.read(atMost: 256, within: .milliseconds(200)) {
                if byte == 10 || byte == 13 {
                    let text = String(decoding: line, as: UTF8.self)
                    if text == upgradeReply || text.hasSuffix("Unrecognized command") { return }
                    line.removeAll(keepingCapacity: true)
                } else if line.count < 512 { line.append(byte) }
            }
        }
        throw Failure("The firmware did not prepare the install.")
    }
}

struct BridgeView: View {
    @EnvironmentObject private var utility: Utility
    @Environment(\.openWindow) private var openWindow
    let device: Device
    @StateObject private var prompt = Prompt()
    @State private var state = BridgeState.asking
    @State private var identity: BridgeIdentity?
    @State private var installation: Installation?

    private enum BridgeState: Equatable {
        case asking, connected, restarting, bootloader
        case failed(String)
    }

    private static let answers = Duration.seconds(3), restarts = Duration.seconds(10)

    private var name: String { identity?.name ?? device.name }
    private var busy: Bool { state == .asking || state == .restarting }

    var body: some View {
        Form {
            Section {
                LabeledContent("Device ID", value: name)
                LabeledContent("State") { stateLabel }
            }
            if let identity {
                Section("Device") {
                    LabeledContent("Firmware", value: identity.version)
                    LabeledContent("Model", value: Chip.p4Board)
                    LabeledContent("Variant", value: identity.variant)
                }
            }
            Section("Maintenance") {
                LabeledContent("Console") {
                    Button("Open Console") {
                        utility.openConsole(of: device)
                        openWindow(id: ConsoleWindow.id)
                    }
                }
                LabeledContent("Restart") {
                    Button("Restart") { restart() }
                    Button("Enter Bootloader") { prompt.asking = .bootloader }
                }
                LabeledContent("Install") {
                    ForEach(Maintenance.Kind.allCases, id: \.self) { kind in
                        Button(kind.buttonTitle) { prompt.choose(kind) }
                    }
                }
                .disabled(identity == nil)
                .help(identity == nil ? "The firmware has to say where its partitions are" : "")
            }
            .disabled(busy)
            Section {
                Button("Disconnect") { utility.disconnect() }
            }
        }
        .formStyle(.grouped)
        .modifier(MaintenancePrompts(prompt: prompt, device: name, image: image, carryOut: carryOut))
        .sheet(item: $installation) { shown in
            InstallSheet(installation: shown) {
                // An install that ended otherwise left the device in its bootloader, which does not answer.
                let restarted = shown.phase == .restarting
                installation = nil
                if restarted { ask(within: Self.restarts) } else { state = .bootloader }
            }
        }
        .task { ask(within: Self.answers) }
    }

    @ViewBuilder private var stateLabel: some View {
        switch state {
        case .asking:
            HStack(spacing: 6) {
                ProgressView().controlSize(.small)
                Text("Connecting")
            }
        case .connected:
            Label("Connected", systemImage: "checkmark.circle.fill").foregroundStyle(.green)
        case .restarting:
            Label("Restarting", systemImage: "arrow.clockwise.circle").foregroundStyle(.secondary)
        case .bootloader:
            Label("In its bootloader", systemImage: "cpu").foregroundStyle(.secondary)
        case .failed(let reason):
            VStack(alignment: .trailing, spacing: 4) {
                Label("Disconnected", systemImage: "xmark.circle").foregroundStyle(.red)
                Text(reason).font(.callout).foregroundStyle(.secondary)
                    .textSelection(.enabled)
                Button("Connect Again") { ask(within: Self.answers) }
            }
        }
    }

    private func ask(within timeout: Duration) {
        use(.asking, then: .connected) { try BridgeIdentity.read($0, within: timeout) }
    }

    private func restart() {
        let restarts = Self.restarts
        use(.restarting, then: .connected) { port in
            try Bridge.reset(port, intoBootloader: false)
            return try BridgeIdentity.read(port, within: restarts)
        }
    }

    private func enterBootloader() {
        use(.restarting, then: .bootloader) { port in
            try Bridge.enterBootloader(port)
            try FlashUtil(port, clock: ContinuousClock()).connect(p4: true)
            return nil
        }
    }

    /// The console and this view share the one port of the bridge.
    private func use(_ during: BridgeState, then after: BridgeState, _ work: @escaping @Sendable (SerialPort) throws -> BridgeIdentity?) {
        state = during
        utility.closeConsole(of: device)
        let path = device.console
        Task {
            do {
                if let read = try await Task.detached(operation: { try work(SerialPort(path: path)) }).value {
                    identity = read
                }
                state = after
            } catch {
                state = .failed(error.localizedDescription)
            }
        }
    }

    private func image(_ file: URL, _ kind: Maintenance.Kind) throws -> Maintenance.Image {
        let image = try Maintenance.Image(file, kind, board: Chip.p4Board)
        guard image.partition == identity?.partition(of: kind) else {
            throw Failure("The partitions of this application differ from those of the device.")
        }
        return image
    }

    private func carryOut(_ confirmation: Confirmation) {
        switch confirmation {
        case .bootloader:
            enterBootloader()
        case .install(let image):
            utility.closeConsole(of: device)
            let installation = Installation(image, on: device)
            self.installation = installation
            installation.start()
        }
    }
}
