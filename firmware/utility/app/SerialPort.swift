import Foundation
import IOKit
import IOKit.serial
import Synchronization

/// Bytes to and from a device, and its modem control lines.
protocol SerialLink: AnyObject {
    func write(_ bytes: [UInt8]) throws
    /// What arrived within the time, at most count bytes. Empty when nothing did.
    func read(atMost count: Int, within timeout: Duration) throws -> [UInt8]
    func discardInput()
    func setModemLines(dtr: Bool, rts: Bool) throws
    func setSpeed(_ baud: Int) throws
    /// Wakes any in-flight read or write so the link can be closed promptly.
    func cancel()
}

extension SerialLink {
    func cancel() {}
    func setSpeed(_ baud: Int) throws {}
}

/// A serial port of this computer, open for as long as the object lives.
final class SerialPort: SerialLink, @unchecked Sendable {
    let path: String
    private let descriptor: Int32
    private let wakeRead: Int32
    private let wakeWrite: Int32
    private let cancelled = Atomic<Bool>(false)

    private static let writeTimeout = Duration.seconds(10)

    init(path: String) throws {
        self.path = path
        // Without O_NONBLOCK opening waits for a carrier that a USB port never raises.
        descriptor = open(path, O_RDWR | O_NOCTTY | O_NONBLOCK)
        guard descriptor >= 0 else {
            throw Failure("\(path) cannot be opened: \(Self.reason(errno)).")
        }
        var settings = termios()
        guard tcgetattr(descriptor, &settings) == 0 else {
            let err = errno
            close(descriptor)
            throw Failure("\(path) is not a serial port: \(Self.reason(err)).")
        }
        cfmakeraw(&settings)
        cfsetspeed(&settings, speed_t(B115200))
        settings.c_cflag |= tcflag_t(CLOCAL | CREAD)
        guard tcsetattr(descriptor, TCSANOW, &settings) == 0 else {
            let err = errno
            close(descriptor)
            throw Failure("\(path) cannot be configured: \(Self.reason(err)).")
        }
        var pipeFds: [Int32] = [-1, -1]
        guard pipe(&pipeFds) == 0 else {
            let err = errno
            close(descriptor)
            throw Failure("\(path) cannot be initialized: \(Self.reason(err)).")
        }
        _ = fcntl(pipeFds[0], F_SETFL, O_NONBLOCK)
        _ = fcntl(pipeFds[1], F_SETFL, O_NONBLOCK)
        wakeRead = pipeFds[0]
        wakeWrite = pipeFds[1]
    }

    deinit {
        close(wakeRead)
        close(wakeWrite)
        close(descriptor)
    }

    func cancel() {
        if cancelled.exchange(true, ordering: .acquiringAndReleasing) == false {
            var byte: UInt8 = 0
            _ = Darwin.write(wakeWrite, &byte, 1)
        }
    }

    func write(_ bytes: [UInt8]) throws {
        let deadline = ContinuousClock.now + Self.writeTimeout
        var sent = 0
        while sent < bytes.count {
            if cancelled.load(ordering: .acquiring) {
                throw CancellationError()
            }
            let (count, err) = bytes[sent...].withUnsafeBytes { buffer -> (Int, Int32) in
                let result = Darwin.write(descriptor, buffer.baseAddress, buffer.count)
                return (result, errno)
            }
            if count > 0 {
                sent += count
            } else if err == EINTR {
                continue
            } else if err == EAGAIN {
                let left = ContinuousClock.now.duration(to: deadline)
                guard left > .zero else {
                    throw Failure("Writing to \(path) timed out.")
                }
                try wait(for: Int16(POLLOUT), within: min(left, .milliseconds(100)))
            } else {
                throw Failure("Writing to \(path) failed: \(Self.reason(err)).")
            }
        }
    }

    func read(atMost count: Int, within timeout: Duration) throws -> [UInt8] {
        guard try wait(for: Int16(POLLIN), within: timeout) else { return [] }
        var bytes = [UInt8](repeating: 0, count: count)
        while true {
            if cancelled.load(ordering: .acquiring) {
                throw CancellationError()
            }
            let received = Darwin.read(descriptor, &bytes, count)
            let err = errno
            if received > 0 {
                return Array(bytes.prefix(received))
            }
            if received < 0, err == EINTR {
                continue
            }
            if received < 0, err == EAGAIN {
                return []
            }
            // A port that is readable and has nothing is one whose device left.
            throw Failure("\(path) closed: \(received == 0 ? "the device is gone" : Self.reason(err)).")
        }
    }

    func discardInput() {
        tcflush(descriptor, TCIFLUSH)
    }

    func setSpeed(_ baud: Int) throws {
        guard airgrep_set_speed(descriptor, speed_t(baud)) == 0 else {
            throw Failure("\(path) does not take \(baud) baud: \(Self.reason(errno)).")
        }
    }

    func setModemLines(dtr: Bool, rts: Bool) throws {
        guard airgrep_set_modem_lines(descriptor, (dtr ? TIOCM_DTR : 0) | (rts ? TIOCM_RTS : 0)) == 0 else {
            throw Failure("\(path) does not take a reset: \(Self.reason(errno)).")
        }
    }

    @discardableResult
    private func wait(for events: Int16, within timeout: Duration) throws -> Bool {
        let deadline = ContinuousClock.now + timeout
        while true {
            if cancelled.load(ordering: .acquiring) {
                throw CancellationError()
            }
            let left = ContinuousClock.now.duration(to: deadline)
            let waitMs = left > .zero ? max(Int64(1), left.milliseconds) : 0
            var fds = [
                pollfd(fd: descriptor, events: events, revents: 0),
                pollfd(fd: wakeRead, events: Int16(POLLIN), revents: 0),
            ]
            let ready = poll(&fds, 2, Int32(clamping: waitMs))
            let err = errno
            if ready < 0 {
                if err == EINTR {
                    if ContinuousClock.now < deadline { continue }
                    return false
                }
                throw Failure("\(path) failed: \(Self.reason(err)).")
            }
            if cancelled.load(ordering: .acquiring) || fds[1].revents != 0 {
                throw CancellationError()
            }
            if fds[0].revents & Int16(POLLNVAL) != 0 {
                throw Failure("\(path) closed: the device is gone.")
            }
            return ready > 0
        }
    }

    private static func reason(_ code: Int32) -> String { String(cString: strerror(code)) }

    /// The serial port of the USB device with this identity, or nil while this computer shows none.
    /// macOS names the port of a bootloader after the place of the device on the bus, so the port is
    /// found by what the device says about itself.
    static func path(vendor: Int, product: Int, serial: String) -> String? {
        ports(vendor: vendor, product: product).first { $0.serial.lowercased().filter(\.isHexDigit) == serial.lowercased() }?.path
    }

    static func ports(vendor: Int, product: Int) -> [(serial: String, path: String)] {
        var matches: [(String, String)] = []
        var ports: io_iterator_t = 0
        guard IOServiceGetMatchingServices(kIOMainPortDefault, IOServiceMatching(kIOSerialBSDServiceValue), &ports) == KERN_SUCCESS
        else { return [] }
        defer { IOObjectRelease(ports) }
        while case let port = IOIteratorNext(ports), port != 0 {
            defer { IOObjectRelease(port) }
            func property<Value>(_ key: String, ofParents parents: Bool) -> Value? {
                let options = parents ? IOOptionBits(kIORegistryIterateRecursively | kIORegistryIterateParents) : 0
                return IORegistryEntrySearchCFProperty(port, kIOServicePlane, key as CFString, kCFAllocatorDefault, options) as? Value
            }
            let number: String = property("USB Serial Number", ofParents: true) ?? ""
            if property("idVendor", ofParents: true) == vendor, property("idProduct", ofParents: true) == product,
               !number.isEmpty,
               let path: String = property(kIOCalloutDeviceKey, ofParents: false) {
                matches.append((number, path))
            }
        }
        return matches
    }
}

extension Duration {
    var milliseconds: Int64 {
        components.seconds * 1000 + components.attoseconds / 1_000_000_000_000_000
    }

    var seconds: Double {
        Double(components.seconds) + Double(components.attoseconds) / 1e18
    }
}
