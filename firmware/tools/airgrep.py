#!/usr/bin/env python3
"""AIRGREP USB control via PyUSB/libusb, console via pyserial and picocom.
"""

import argparse
import binascii
from contextlib import contextmanager
import math
import os
from pathlib import Path
import plistlib
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
from types import SimpleNamespace


VERSION = 1
TIMEOUT = 3.0
TIMEOUT_MS = int(TIMEOUT * 1000)
APP_USB = (0xFA00, 0xFA01)
COMMANDS = {"hello": 0x01, "read": 0x02, "write": 0x03, "reboot": 0x06, "dfu": 0x07}
STATUS = 0x80
COMPONENTS = {
    "adsbee": 0x01, "traffic": 0x02, "barometer": 0x03, "battery": 0x04, "charger": 0x05, "expander": 0x06,
    "usb_c": 0x07, "wifi": 0x08, "adsbee_clock": 0x09,
}
WRITE = struct.Struct("<BHH")


def colors(file=sys.stdout):
    if os.environ.get("NO_COLOR"):
        return False
    if os.environ.get("FORCE_COLOR"):
        return True
    return os.environ.get("TERM") != "dumb" and file.isatty()


GREEN, ORANGE, BLUE, RESET = ("\033[32m", "\033[38;5;208m", "\033[38;2;146;179;244m", "\033[0m") if colors() else ("",) * 4
YELLOW, RED = ("\033[33m", "\033[31m") if colors() else ("", "")
STATUS_NAMES = (
    "OK", "CRC_MISMATCH", "VERSION_MISMATCH", "UNKNOWN_COMMAND",
    "UNKNOWN_COMPONENT", "INVALID_LENGTH", "INVALID_RANGE", "INTERNAL_ERROR",
    "UNKNOWN_SETTINGS",
)
HELLO = struct.Struct("<Q32s32s7I5B7x128s128s128s")
# Whether READ and WRITE exist.
SERVICE_NAMES = ("UNAVAILABLE", "AVAILABLE")
HEALTH_NAMES = (
    "i2c", "adsbee", "adsbee_timeout", "gnss", "gnss_antenna_open",
    "gnss_backup_battery", "antenna_short", "charger_overvoltage", "charger_overheated", "battery_overheated",
    "battery_low", "battery_cold", "barometer", "gauge", "usb_c",
    "memory", "cpu", "conflict_engine",
)
HEALTH_FAILURES = sum(1 << HEALTH_NAMES.index(name) for name in (
    "i2c", "gnss", "antenna_short", "charger_overvoltage", "charger_overheated",
    "battery_overheated", "conflict_engine", "adsbee_timeout",
))


class ProtocolError(Exception):
    pass


def crc(frame):
    return binascii.crc_hqx(frame[:4] + frame[6:], 0xFFFF)


def request(command, payload=b""):
    frame = bytearray(struct.pack("<BHBH", VERSION, 6 + len(payload), command, 0) + payload)
    struct.pack_into("<H", frame, 4, crc(frame))
    return bytes(frame)


def hexdump(data, start=0):
    lines = []
    for at in range(0, len(data), 16):
        chunk = data[at:at + 16]
        lines.append(f"{start + at:5d}  {start + at:04x}  {chunk.hex(' ')}")
    return "\n".join(lines)


def decode_response(frame, command):
    if len(frame) < 7 or struct.unpack_from("<H", frame, 1)[0] != len(frame):
        raise ProtocolError("Invalid response length")
    if crc(frame) != struct.unpack_from("<H", frame, 4)[0]:
        raise ProtocolError("Response CRC mismatch")
    device_version, response, status = frame[0], frame[3], frame[6]
    if response == STATUS:
        if len(frame) != 7:
            raise ProtocolError("STATUS response contains unexpected payload")
        if status:
            name = STATUS_NAMES[status] if status < len(STATUS_NAMES) else f"status {status}"
            raise ProtocolError(f"Device replied {name}, device protocol {device_version}, client {VERSION}")
    elif response != command or status:
        raise ProtocolError("Unexpected response command or status")
    if device_version != VERSION:
        raise ProtocolError(f"Protocol version mismatch: device {device_version}, client {VERSION}")
    if command == COMMANDS["hello"]:
        if response != command or len(frame) - 7 != HELLO.size:
            raise ProtocolError(f"HELLO response is missing its {HELLO.size}-byte payload")
    elif command == COMMANDS["read"]:
        if response != command or len(frame) == 7:
            raise ProtocolError("READ response is missing its State")
    elif response != STATUS:
        raise ProtocolError("Expected STATUS acknowledgement")
    return frame[7:]


def read_response(port, command, deadline):
    timed_out = ProtocolError(f"Response timed out after {TIMEOUT:g} seconds, command outcome unknown")
    frame = bytearray()
    expected = 7
    while len(frame) < expected:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise timed_out
        port.timeout = remaining
        chunk = port.read(expected - len(frame))
        if not chunk and time.monotonic() >= deadline:
            raise timed_out
        frame.extend(chunk)
        if len(frame) >= 3:
            expected = struct.unpack_from("<H", frame, 1)[0]
            if expected < 7:
                raise ProtocolError("Response frame length is smaller than its header")
    return decode_response(frame, command)


class UsbChannel:
    def __init__(self, device, vendor, timeout_error):
        self.device = device
        self.interface, self.input, self.output = vendor
        self.timeout_error = timeout_error
        self.timeout = TIMEOUT
        self.buffer = bytearray()

    def reset(self):
        self.buffer.clear()
        self.device.ctrl_transfer(0x41, 1, 0, self.interface, b"", timeout=TIMEOUT_MS)

    def read(self, size):
        deadline = time.monotonic() + self.timeout
        while not self.buffer:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                return b""
            try:
                # USB packets cannot be split by a short host read. Buffer complete packets.
                self.buffer.extend(self.device.read(
                    self.input.bEndpointAddress, self.input.wMaxPacketSize,
                    timeout=max(1, math.ceil(remaining * 1000))))
            except self.timeout_error:
                return b""
        chunk = bytes(self.buffer[:size])
        del self.buffer[:size]
        return chunk

    def write(self, frame):
        return self.device.write(self.output.bEndpointAddress, frame, timeout=TIMEOUT_MS)


def drain_stale(port):
    # Session reset cannot cancel in-flight USB transfers. Drain before the next request.
    deadline = time.monotonic() + TIMEOUT
    while True:
        remaining = deadline - time.monotonic()
        if remaining < 0.1:
            raise ProtocolError("Data port did not become quiet after connection reset")
        port.timeout = 0.1
        if not port.read(1024):
            return


def converse(port, command, payload=b""):
    frame = request(command, payload)
    if port.write(frame) != len(frame):
        raise ProtocolError("Incomplete request write, command outcome unknown")
    return read_response(port, command, time.monotonic() + TIMEOUT)


def session(core, util, record, work):
    """Runs work(send) in one data session. The device restores session state on the reset that opens it."""
    if record.vendor is None:
        raise ProtocolError(f"Vendor bulk data interface unavailable: {record.error}")
    device = record.device
    channel = UsbChannel(device, record.vendor, core.USBTimeoutError)

    def send(command, payload=b""):
        payload = converse(channel, command, payload)
        if channel.buffer:
            raise ProtocolError("Unexpected bytes after the response frame")
        return payload

    claimed = False
    try:
        util.claim_interface(device, channel.interface)
        claimed = True
        channel.reset()
        drain_stale(channel)
        return work(send)
    except (ProtocolError, OSError, KeyboardInterrupt):
        if claimed:
            try:
                channel.reset()
            except OSError:
                pass
        raise
    finally:
        if claimed:
            try:
                util.release_interface(device, channel.interface)
            except OSError:
                pass
        util.dispose_resources(device)


def vendor_interface(configuration):
    matches = []
    for interface in configuration:
        if interface.bInterfaceClass != 0xFF or interface.bAlternateSetting != 0:
            continue
        bulk = [ep for ep in interface if ep.bmAttributes & 3 == 2]
        inputs = [ep for ep in bulk if ep.bEndpointAddress & 0x80]
        outputs = [ep for ep in bulk if not ep.bEndpointAddress & 0x80]
        if len(inputs) == len(outputs) == 1:
            matches.append((interface.bInterfaceNumber, inputs[0], outputs[0]))
    if len(matches) != 1:
        raise ProtocolError("Expected one vendor interface with bulk IN and OUT endpoints")
    return matches[0]


def is_airgrep(product):
    return re.fullmatch(r"airgrep(?:-[0-9a-fA-F]{12})?", product or "") is not None


def identity(value):
    """Factory MAC as twelve lowercase hex digits, from a serial number, Device ID or colon form."""
    value = (value or "").lower().removeprefix("airgrep-")
    if re.fullmatch(r"(?:[0-9a-f]{2}:){5}[0-9a-f]{2}", value):
        value = value.replace(":", "")
    return value if re.fullmatch(r"[0-9a-f]{12}", value) else None


def selects(selector, serial_number):
    if selector is None or selector == serial_number:
        return True
    return identity(selector) is not None and identity(selector) == identity(serial_number)


LIBUSB_MISSING = "libusb is required. Install it with brew install libusb or your package manager"


def load_backend(libusb1):
    backend = libusb1.get_backend()
    if backend is None and sys.platform == "darwin":
        for path in ("/opt/homebrew/lib/libusb-1.0.dylib", "/usr/local/lib/libusb-1.0.dylib"):
            if Path(path).exists():
                backend = libusb1.get_backend(find_library=lambda name: path)
                if backend is not None:
                    break
    if backend is None:
        raise ProtocolError(LIBUSB_MISSING)
    return backend


def load_usb(error="PyUSB is required. Install it in your Python environment with python3 -m pip install pyusb"):
    try:
        import usb.core
        import usb.util
        import usb.backend.libusb1
    except ImportError:
        raise ProtocolError(error) from None
    return SimpleNamespace(core=usb.core, util=usb.util, backend=load_backend(usb.backend.libusb1))


def load_serial(error="pyserial is required. Activate ESP-IDF, source ~/.espressif/tools/activate_idf_v6.1.sh, or install it with python3 -m pip install pyserial"):
    try:
        import serial
        from serial.tools import list_ports
    except ImportError:
        raise ProtocolError(error) from None
    return serial, list_ports


def usb_devices(core, backend=None):
    records = []
    try:
        devices = core.find(find_all=True, backend=backend)
        for device in devices:
            # Reading strings opens the device. Leave unrelated USB devices untouched.
            if (device.idVendor, device.idProduct) != APP_USB:
                continue
            try:
                product = device.product
            except (OSError, ValueError):
                continue
            if not is_airgrep(product):
                continue
            try:
                serial_number = device.serial_number
            except (OSError, ValueError):
                serial_number = None
            vendor, error = None, None
            try:
                vendor = vendor_interface(device.get_active_configuration())
            except (ProtocolError, OSError, ValueError) as exception:
                error = str(exception)
            records.append(SimpleNamespace(device=device, product=product,
                                           serial_number=serial_number, vendor=vendor, error=error))
    except core.NoBackendError:
        raise ProtocolError(LIBUSB_MISSING) from None
    return records


def select_usb(records, serial_number=None):
    matches = [record for record in records if selects(serial_number, record.serial_number)]
    if len(matches) == 1:
        return matches[0]
    if len(matches) > 1:
        choices = ", ".join(record.serial_number or "serial unavailable" for record in matches)
        raise ProtocolError(f"Multiple AIRGREP devices: {choices}. Select --serial")
    raise ProtocolError("No AIRGREP USB device found")


def macos_interfaces(roots):
    result = {}

    def visit(node, interface=None):
        interface = node.get("bInterfaceNumber", interface)
        device = node.get("IOCalloutDevice")
        if device is not None and isinstance(interface, int):
            result[device] = interface
        for child in node.get("IORegistryEntryChildren", []):
            visit(child, interface)

    for root in roots:
        visit(root)
    return result


def interface_numbers(ports):
    if sys.platform == "darwin":
        try:
            output = subprocess.check_output(
                ["/usr/sbin/ioreg", "-a", "-r", "-c", "IOUSBHostDevice", "-l"],
                stderr=subprocess.DEVNULL, timeout=TIMEOUT,
            )
            return macos_interfaces(plistlib.loads(output))
        except (OSError, subprocess.SubprocessError, ValueError, plistlib.InvalidFileException):
            return {}
    result = {}
    if sys.platform.startswith("linux"):
        for port in ports:
            path = (Path("/sys/class/tty") / Path(port.device).name / "device").resolve()
            for parent in (path, *path.parents):
                try:
                    result[port.device] = int((parent / "bInterfaceNumber").read_text().strip(), 16)
                    break
                except (OSError, ValueError):
                    continue
    return result


def airgrep_ports(ports, serial_number=None):
    return [port for port in ports if is_airgrep(port.product)
            and selects(serial_number, port.serial_number)]


def port_role(interface):
    # Hosts associate the serial node with either the CDC control or data interface.
    return "console" if interface in (0, 1) else "unknown role"


def console_ports(ports, interfaces, serial_number=None):
    return [port for port in airgrep_ports(ports, serial_number)
            if port_role(interfaces.get(port.device)) == "console"]


BRIDGE_BAUD = 921600


def uart_bridges(ports, serial_number=None):
    return [port for port in ports if (port.vid, port.pid) == (0x1A86, 0x55D3)
            and selects(serial_number, port.serial_number)]


def bridge_command(port, command, arguments, force=False):
    if command not in ("hello", "reboot", "dfu", "flash", "flash-tzdata"):
        raise ProtocolError(f"{command} requires the native USB service")
    serial, _ = load_serial()
    link = serial.Serial(port=None, baudrate=115200, timeout=0.2, exclusive=True)
    link.port = port.device
    link.dtr = link.rts = True
    with link:
        link.reset_input_buffer()
        next_request = 0
        deadline = time.monotonic() + TIMEOUT
        while time.monotonic() < deadline:
            if time.monotonic() >= next_request:
                link.write(b"\rhello\r")
                next_request = time.monotonic() + 0.6
            reply = link.readline(512).strip().decode("ascii", errors="replace")
            fields = reply.split("\t")
            if (len(fields) == 9 and fields[:2] == ["AIRGREP/1", "P4 Nano"]
                    and re.fullmatch("[0-9a-fA-F]{12}", fields[2])
                    and all(value.isdecimal() for value in fields[5:])):
                break
        else:
            raise ProtocolError("No AIRGREP P4 Nano HELLO on the selected UART bridge")
        print(f"{fields[1]}, {fields[2]}, {fields[3]}, {fields[4]}", flush=True)
        if command == "hello":
            return
        if command == "reboot":
            link.dtr = False
            time.sleep(0.1)
            link.dtr = True
            return
    if command == "dfu":
        bridge_hand_over(link)
        esptool(port.device, "--after=no-reset", "read-mac", chip="esp32p4", rom=True)
        return
    image = Path(arguments[0])
    if command == "flash":
        data = image.read_bytes()
        if image_board(image, data, chip=18) != fields[1]:
            raise ProtocolError("The firmware declares another board")
        name, location = "factory", fields[5:7]
    else:
        data = tzdata_table(image)
        name, location = "tzdata", fields[7:9]
    offset, size = partition(name)
    if tuple(map(int, location)) != (offset, size) or len(data) > size:
        raise ProtocolError(f"Image or installed {name} partition does not match the board layout")
    bridge_hand_over(link)
    before = "default-reset"
    if name == "tzdata" and not force:
        with tempfile.TemporaryDirectory() as folder:
            header = Path(folder) / "header.bin"
            esptool(port.device, "--after=no-reset", "read-flash", hex(offset), str(TZDATA_HEADER),
                    str(header), chip="esp32p4", before=before)
            before = "no-reset"
            if header.read_bytes() == data[:TZDATA_HEADER]:
                # Any command leaves the ROM with the reset after it.
                esptool(port.device, "--after=hard-reset", "read-mac", chip="esp32p4", before=before)
                print("The device already holds this time zone table.")
                return
    esptool(port.device, "--after=hard-reset", "write-flash", hex(offset), str(image), chip="esp32p4",
            baud=BRIDGE_BAUD, before=before)


UPGRADE_REPLY = "Ready for the firmware upgrade."


def bridge_hand_over(link):
    """Has the firmware show its install screen and darken the display before esptool resets it into the ROM."""
    with link:
        link.reset_input_buffer()
        link.write(b"\rprepare_firmware_upgrade\r")
        deadline = time.monotonic() + TIMEOUT
        while time.monotonic() < deadline:
            reply = link.readline(512).strip().decode("ascii", errors="replace")
            if reply == UPGRADE_REPLY or reply.endswith("Unrecognized command"):
                return
    raise ProtocolError("The firmware on the selected UART bridge did not prepare the install")


def print_devices(records, ports, interfaces, serial_number=None):
    records = [record for record in records if selects(serial_number, record.serial_number)]
    bridges = uart_bridges(ports, serial_number)
    if not records and not bridges:
        print("No AIRGREP USB devices found.")
    for record in sorted(records, key=lambda r: r.serial_number or r.product):
        selector = f"--serial {record.serial_number}" if record.serial_number else "Serial unavailable"
        print_device(record, ports, interfaces, selector)
    for port in sorted(bridges, key=lambda p: p.device):
        selector = f"  --serial {port.serial_number}" if port.serial_number else ""
        print(f"UART bridge (P4 Nano compatible){selector}")
        print(f"  Console {port.device}")
        print("  Maintenance: hello, reboot, dfu, flash, flash-tzdata")


def print_device(record, ports, interfaces, selector=None):
    print(f"Device    {record.product}" + (f"  {selector}" if selector else ""))
    matched_ports = airgrep_ports(ports, record.serial_number) if record.serial_number else []
    if not matched_ports:
        print("  Console Path unavailable")
    for port in sorted(matched_ports, key=lambda p: p.device):
        interface = interfaces.get(port.device)
        role = port_role(interface).capitalize()
        detail = f"Interface {interface}" if interface is not None else "Interface unavailable"
        print(f"  {role:7} {port.device} ({detail})")
    if record.vendor:
        interface, input_ep, output_ep = record.vendor
        print(f"  {'Data':7} Vendor interface {interface}, bulk OUT 0x{output_ep.bEndpointAddress:02x}, IN 0x{input_ep.bEndpointAddress:02x}")
    else:
        print(f"  {'Data':7} Vendor interface unavailable ({record.error})")


def select_port(ports, interfaces, serial_number=None):
    devices = airgrep_ports(ports, serial_number)
    matches = console_ports(devices, interfaces) + uart_bridges(ports, serial_number)
    if len(matches) == 1:
        return matches[0].device
    if len(matches) > 1:
        choices = ", ".join(f"{p.device} (serial {p.serial_number})" for p in matches)
        raise ProtocolError(f"Multiple console ports: {choices}. Select --serial or --port")
    if devices:
        choices = ", ".join(port.device for port in devices)
        raise ProtocolError(f"Cannot identify CDC console port among {choices}. Use --port")
    raise ProtocolError("No AIRGREP USB device found. Connect the device or select --port")


def decode_hello(payload):
    uptime, _firmware_version, variant, *values = HELLO.unpack(bytes(payload))
    variant, firmware, board, chip = (value.split(b"\0", 1)[0].decode("utf-8", errors="replace")
                                      for value in (variant, *values[12:15]))
    health, mode, core0, core1, overall, service = values[6:12]
    return SimpleNamespace(uptime=uptime, internal=values[:3], psram=values[3:6], health=health,
                           mode=mode, load=(core0, core1, overall), service=service, firmware=firmware,
                           variant=variant, board=board, chip=chip)


def require_picocom():
    if not shutil.which("picocom"):
        raise ProtocolError("picocom is required. Install it with brew install picocom or your package manager")


def open_console(device):
    """Replace this process with picocom. Ctrl+A then Ctrl+X exits.

    The console of the UART bridge runs without line editing and erases only on BS, not on the DEL a terminal sends.
    """
    os.execvp("picocom", ["picocom", "--baud", "115200", "--omap", "delbs", device])


def print_hello(payload, serial_number=None):
    hello = decode_hello(payload)
    uptime, health, mode = hello.uptime, hello.health, hello.mode
    core0, core1, overall = hello.load
    modes = ("UNKNOWN", "ON", "CHARGER", "OFF")
    mode_name = modes[mode] if mode < len(modes) else "UNKNOWN"
    percent = lambda n: "UNAVAILABLE" if n == 0xFF else f"{n} %"
    failures = [name for bit, name in enumerate(HEALTH_NAMES) if health & (1 << bit)]
    print(f"{'Firmware':20} {hello.firmware}")
    print(f"{'Variant':20} {hello.variant}")
    print(f"{'Board':20} {hello.board}")
    print(f"{'Chip':20} {hello.chip}")
    print(f"{'Protocol':20} {VERSION}")
    mac = identity(serial_number)
    if mac:
        print(f"{'MAC':20} {':'.join(mac[i:i + 2].upper() for i in range(0, 12, 2))}")
        print(f"{'Device ID':20} airgrep-{mac}")
    print(f"{'Uptime':20} {uptime // 86400}d {uptime // 3600 % 24:02}:{uptime // 60 % 60:02}:{uptime % 60:02}")
    color = {"ON": GREEN, "CHARGER": BLUE, "UNKNOWN": ORANGE}.get(mode_name, "")
    print(f"{'Mode':20} {color}{mode_name}{RESET if color else ''}")
    color = RED if health & HEALTH_FAILURES else YELLOW if health else GREEN
    level = "ALERT" if health & HEALTH_FAILURES else "CAUTION" if health else "OK"
    status = f"{level} (0x{health:X}{' ' + ', '.join(failures) if failures else ''})"
    print(f"{'Health':20} {color}{status}{RESET}")
    service = SERVICE_NAMES[hello.service] if hello.service < len(SERVICE_NAMES) else str(hello.service)
    print(f"{'Service commands':20} {service}")
    print(f"{'Load':20} core0 {percent(core0)}, core1 {percent(core1)}, overall {percent(overall)}")
    for label, memory in (("Internal RAM", hello.internal), ("PSRAM", hello.psram)):
        print(f"{label:20} {memory[0] // 1024} KB free, {memory[1] // 1024} KB minimum, {memory[2] // 1024} KB total")
    return hello


def read_state(send, component):
    state = send(COMMANDS["read"], bytes([COMPONENTS[component]]))
    return f"{component}: {len(state)} bytes\n{hexdump(state)}"


def write_state(send, component, offset, data):
    """Replaces bytes of a State and shows them as read before and after. A poll may replace them again."""
    before = send(COMMANDS["read"], bytes([COMPONENTS[component]]))
    # WRITE carries the complete State. The device copies length bytes of it at offset.
    state = before[:offset] + data + before[offset + len(data):]
    send(COMMANDS["write"], WRITE.pack(COMPONENTS[component], offset, len(data)) + state)
    after = send(COMMANDS["read"], bytes([COMPONENTS[component]]))
    end = offset + len(data)
    return (f"{component}: wrote {len(data)} bytes at offset {offset}\n"
            f"before\n{hexdump(before[offset:end], offset)}\nafter\n{hexdump(after[offset:end], offset)}")


# Espressif's identity, shared by the ROM download port and the USB Serial/JTAG console of a build
# without TinyUSB.
ESPRESSIF_USB = (0x303A, 0x1001)
FLASH_TIMEOUT = 15
# An Espressif port this long after the reset, with no AIRGREP console, is the console of a build without TinyUSB.
USJ_CONSOLE_AFTER = 3
FIRMWARE = Path(__file__).resolve().parents[1]
TZDATA_HEADER = 128


def flash_usb():
    install = "Install pyusb and pyserial in the ESP-IDF Python environment"
    usb = load_usb(install)
    _, list_ports = load_serial(install)
    return SimpleNamespace(core=usb.core, util=usb.util, backend=usb.backend, ports=list_ports.comports)


@contextmanager
def usb_snapshot(core, util, backend):
    records = usb_devices(core, backend)
    try:
        yield records
    finally:
        for record in records:
            util.dispose_resources(record.device)


@contextmanager
def snapshot(usb):
    with usb_snapshot(usb.core, usb.util, usb.backend) as records:
        yield records, list(usb.ports())


def flash_target(usb, selector, board, force):
    """The first matching device, or None when nothing enumerates.

    A confirmed device is flashed without asking: an AIRGREP whose HELLO reports the image's board,
    an Espressif port named by the selector, or with force any device that gives no HELLO, an empty
    one or one in its ROM. A board mismatch against HELLO stays an error.
    """
    selected = identity(selector) if selector else None
    if selector and selected is None:
        raise ProtocolError("--serial must be a factory MAC, with optional airgrep- prefix or colons")
    with snapshot(usb) as (records, ports):
        candidates = [(identity(record.serial_number), record, True) for record in records]
        candidates.extend((identity(port.serial_number), port, False) for port in ports
                          if (port.vid, port.pid) == ESPRESSIF_USB)
        if selector:
            candidates = [candidate for candidate in candidates if candidate[0] == selected]
        if not candidates:
            return None
        mac, record, is_usb = candidates[0]
        if mac is None:
            raise ProtocolError("The first device has no recognized factory MAC serial number")
        others = sorted({other for other, _, _ in candidates[1:] if other not in (mac, None)})
        if others:
            print(f"Using the first of {len(others) + 1} devices. Others: {', '.join(others)}. Select --serial")
        if not is_usb:
            print(f"Device    ESP32-S3 {mac}\n  {'Port':7} {record.device} (ROM or USB Serial/JTAG)\n", flush=True)
            return SimpleNamespace(mac=mac, confirmed=bool(selector) or force)
        print_device(record, ports, interface_numbers(ports))
        print(flush=True)
        try:
            payload = session(usb.core, usb.util, record, lambda send: send(COMMANDS["hello"]))
        except (ProtocolError, OSError) as error:
            print(f"No HELLO reply: {error}\n", flush=True)
            return SimpleNamespace(mac=mac, confirmed=force)
        hello = print_hello(payload, record.serial_number)
        print(flush=True)
        if board and hello.board and hello.board != board:
            raise ProtocolError(
                f"Device reports board {hello.board}, the image is for {board}. "
                "To flash regardless, hold BOOT while connecting for ROM download mode")
        return SimpleNamespace(mac=mac, confirmed=True)


def confirm(question):
    if not sys.stdin.isatty():
        print(f"{question} Not asked without a terminal.")
        return False
    return input(f"{question} [y/N] ").strip().lower() in ("y", "yes")


def enter_bootloader(usb, selected):
    with snapshot(usb) as (records, ports):
        espressif = [port for port in ports
                     if (port.vid, port.pid) == ESPRESSIF_USB and identity(port.serial_number) == selected]
        if len(espressif) > 1:
            raise ProtocolError("Multiple Espressif ports report the selected factory MAC")
        if espressif:
            return
        matches = [record for record in records if identity(record.serial_number) == selected]
        if len(matches) != 1:
            raise ProtocolError("Selected AIRGREP device disappeared or has ambiguous USB identity")
        print(f"Entering bootloader on {selected}.", flush=True)
        session(usb.core, usb.util, matches[0], lambda send: send(COMMANDS["dfu"]))


def wait_rom_port(usb, selected):
    deadline = time.monotonic() + FLASH_TIMEOUT
    while True:
        ports = list(usb.ports())
        matches = [port.device for port in ports if (port.vid, port.pid) == ESPRESSIF_USB
                   and identity(port.serial_number) == selected]
        if len(matches) > 1:
            raise ProtocolError("Multiple ports report the selected factory MAC")
        if matches:
            return matches[0]
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise ProtocolError(f"Timed out waiting for {selected} Espressif port")
        time.sleep(min(0.2, remaining))


def enter_rom(usb, selector, board, image, force):
    target = flash_target(usb, selector, board, force)
    if target is None:
        raise ProtocolError("Not flashed. Connect the device, or hold BOOT while connecting for ROM download mode")
    if not target.confirmed and not confirm(f"Flash {target.mac} with {image}?"):
        print("Not flashed.")
        return None
    enter_bootloader(usb, target.mac)
    return target.mac, wait_rom_port(usb, target.mac)


def esptool(port, *arguments, chip="esp32s3", rom=False, baud=None, before="default-reset"):
    subprocess.run([sys.executable, "-m", "esptool", "--chip", chip, "-p", port, *(["--no-stub"] if rom else []),
                    *([f"--baud={baud}"] if baud else []), f"--before={before}", *arguments], check=True)


def partition(name):
    """Offset and size of a partition in partitions.csv, the same table the Utility reads."""
    for line in (FIRMWARE / "partitions.csv").read_text().splitlines():
        fields = [field.strip() for field in line.split(",")]
        if fields[0] == name:
            return int(fields[3], 0), int(fields[4], 0)
    raise ProtocolError(f"partitions.csv has no {name} partition")


def tzdata_table(path):
    data = path.read_bytes()
    if len(data) < TZDATA_HEADER or data[:4] != b"TZL2" or int.from_bytes(data[40:44], "little") != len(data):
        raise ProtocolError(f"{path} is no TZL2 time zone table")
    return data


def image_board(image, data, chip=9):
    """The board an application image declares, after the checks of the Utility's Maintenance.Image."""
    if len(data) < 112 or data[0] != 0xE9 or data[32:36] != bytes((0x32, 0x54, 0xCD, 0xAB)):
        raise ProtocolError(f"{image} is no ESP application image")
    project = data[80:112].split(b"\0")[0].decode(errors="replace")
    if project != "airgrep":
        raise ProtocolError(f"{image} is firmware of another project, {project}")
    if data[12:14] != bytes((chip, 0)):
        raise ProtocolError(f"{image} is firmware for another chip")
    # device_info.c places "airgrep-board:" BOARD_NAME at the start of the first segment's data.
    descriptor = b"airgrep-board:"
    if not data[288:].startswith(descriptor):
        raise ProtocolError(f"{image} declares no board")
    board = data[288 + len(descriptor):].split(b"\0")[0].decode(errors="replace")
    if not board:
        raise ProtocolError(f"{image} declares no board")
    return board


def wait_console(usb, selected):
    """The console after a reset: the AIRGREP console, or the USB Serial/JTAG port of a build without TinyUSB."""
    started = time.monotonic()
    while True:
        ports = list(usb.ports())
        interfaces = interface_numbers(ports)
        mine = [port for port in ports if identity(port.serial_number) == selected]
        airgrep = [port.device for port in console_ports(mine, interfaces)]
        espressif = [port.device for port in mine if (port.vid, port.pid) == ESPRESSIF_USB]
        if len(airgrep) > 1 or len(espressif) > 1:
            raise ProtocolError("Multiple ports report the selected factory MAC")
        if airgrep:
            return airgrep[0]
        elapsed = time.monotonic() - started
        if espressif and elapsed > USJ_CONSOLE_AFTER:
            return espressif[0]
        if elapsed > FLASH_TIMEOUT:
            raise ProtocolError(f"Timed out waiting for the console of {selected}")
        time.sleep(0.2)


def flash(image, selector, force):
    """Writes an application image into the factory partition, then opens the console."""
    offset, size = partition("factory")
    data = image.read_bytes()
    if len(data) > size:
        raise ProtocolError(f"{image} has {len(data)} bytes, the factory partition {size}")
    board = image_board(image, data)
    require_picocom()
    usb = flash_usb()
    target = enter_rom(usb, selector, board, image.name, force)
    if target is None:
        return
    mac, port = target
    esptool(port, "--after=hard-reset", "write-flash", hex(offset), str(image))
    console = wait_console(usb, mac)
    print(f"Console on {console}. Ctrl+A then Ctrl+X exits.", flush=True)
    open_console(console)


def flash_tzdata(table, selector, force):
    """Writes a time zone table into the tzdata partition unless the device holds the same one.

    The TZL2 header names release, dataset, cell size and length, so an equal header is an equal table.
    """
    offset, size = partition("tzdata")
    data = tzdata_table(table)
    if len(data) > size:
        raise ProtocolError(f"{table} has {len(data)} bytes, the tzdata partition {size}")
    usb = flash_usb()
    target = enter_rom(usb, selector, None, table.name, force)
    if target is None:
        return
    _, port = target
    if not force:
        with tempfile.TemporaryDirectory() as folder:
            header = Path(folder) / "header.bin"
            esptool(port, "--after=no-reset", "read-flash", hex(offset), str(TZDATA_HEADER), str(header))
            if header.read_bytes() == data[:TZDATA_HEADER]:
                # Any command leaves the ROM with the reset after it.
                esptool(port, "--after=hard-reset", "read-mac")
                print(f"The device holds this table already, {table} not written.")
                return
    esptool(port, "--after=hard-reset", "write-flash", hex(offset), str(table))
    print(f"Time zone table written, {len(data)} bytes at {hex(offset)}.")


BRICKED = """\

🧱🧱🧱🧱🧱🧱🧱🧱🧱🧱🧱🧱🧱🧱
My device is 🧱. What now?
🧱🧱🧱🧱🧱🧱🧱🧱🧱🧱🧱🧱🧱🧱

    0. Activate ESP-IDF (source ~/.espressif/tools/activate_idf_….sh)
       Also, build the images as per README.adoc or download them.

    1. Hold BOOT while connecting the device

    2. $ python -m esptool --chip esp32s3 --after no-reset erase-flash

    3. $ python -m esptool --chip esp32s3 --after no-reset write-flash \\
           0x0 build/s3/bootloader/bootloader.bin 0x8000 build/s3/partition_table/partition-table.bin

    4. $ tools/airgrep.py flash build/images/airgrep-s3-${VERSION}.bin --force

    5. $ tools/airgrep.py flash-tzdata tzdb/build/tzdata.bin --force

    6. Done 🛩️

 ℹ️ erase-flash also clears the stored settings, skip it when only the image is broken.
"""


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    serial = {"help": "Select an AIRGREP device by its USB serial number"}
    parser.add_argument("--serial", **serial)
    parser.set_defaults(port=None, force=False, file=None)
    commands = parser.add_subparsers(dest="command", help="Command to execute, or omit to list connected devices")
    for name in ("hello", "reboot", "dfu"):
        commands.add_parser(name).add_argument("--serial", default=argparse.SUPPRESS, **serial)
    read = commands.add_parser("read", help="Print a State as hex. Needs firmware with service commands")
    write = commands.add_parser("write", help="Replace bytes of a State. Needs firmware with service commands")
    for command in (read, write):
        command.add_argument("--serial", default=argparse.SUPPRESS, **serial)
        command.add_argument("component", choices=COMPONENTS)
    write.add_argument("offset", type=lambda text: int(text, 0))
    write.add_argument("data", nargs="+", type=bytes.fromhex, metavar="HEX")
    console = commands.add_parser("console").add_mutually_exclusive_group()
    console.add_argument("--port", help="Explicit console serial device")
    console.add_argument("--serial", default=argparse.SUPPRESS, **serial)
    for name, file in (("flash", "IMAGE"), ("flash-tzdata", "TABLE")):
        command = commands.add_parser(name)
        command.add_argument("--serial", default=argparse.SUPPRESS, **serial)
        command.add_argument("file", type=Path, metavar=file)
        command.add_argument("--force", action="store_true",
                             help="Write without asking a device that gives no HELLO, empty or in its ROM. "
                                  "flash-tzdata also writes a table the device holds already")
    commands.add_parser("bricked")
    args = parser.parse_args(argv)
    if args.command == "bricked":
        print(BRICKED)
        return 0
    selector = args.serial or os.environ.get("AIRGREP_SERIAL") or None
    if args.command is None:
        parser.print_usage()
    try:
        ports, interfaces = [], {}
        serial_missing = None
        if not args.port:
            try:
                _, list_ports = load_serial()
            except ProtocolError as missing:
                if args.command in (None, "console"):
                    raise
                serial_missing = missing
            else:
                ports = list(list_ports.comports())
                if args.command not in ("flash", "flash-tzdata"):
                    interfaces = interface_numbers(ports)
        if args.command not in (None, "console"):
            bridge_ports = uart_bridges(ports, selector)
            if bridge_ports:
                if len(bridge_ports) != 1 or (not selector and any(
                        (p.vid, p.pid) in (APP_USB, ESPRESSIF_USB) for p in ports)):
                    raise ProtocolError("Multiple devices connected, select one with --serial")
                if not selector:
                    usb = load_usb()
                    with usb_snapshot(usb.core, usb.util, usb.backend) as records:
                        if records:
                            raise ProtocolError("Multiple devices connected, select one with --serial")
                bridge_command(bridge_ports[0], args.command, [args.file], args.force)
                return 0
        if args.command == "flash":
            if args.file.read_bytes()[12:14] == bytes((18, 0)):
                raise ProtocolError(f"{args.file} is firmware for the ESP32-P4, which is flashed over a UART bridge: "
                                    + (str(serial_missing) if serial_missing else "none is connected"))
            flash(args.file, selector, args.force)
            return 0
        if args.command == "flash-tzdata":
            flash_tzdata(args.file, selector, args.force)
            return 0
        if args.command == "console":
            require_picocom()
            open_console(args.port or select_port(ports, interfaces, selector))
        usb = load_usb()
        with usb_snapshot(usb.core, usb.util, usb.backend) as records:
            if args.command is None:
                print_devices(records, ports, interfaces, selector)
                return 0
            record = select_usb(records, selector)
            print_device(record, ports, interfaces)
            print(flush=True)
            if args.command == "read":
                print(session(usb.core, usb.util, record, lambda send: read_state(send, args.component)))
                return 0
            if args.command == "write":
                print(session(usb.core, usb.util, record,
                              lambda send: write_state(send, args.component, args.offset, b"".join(args.data))))
                return 0
            payload = session(usb.core, usb.util, record, lambda send: send(COMMANDS[args.command]))
            if args.command == "hello":
                print_hello(payload, record.serial_number)
            elif args.command == "dfu":
                print("Bootloader entry acknowledged. The ROM download port may have a different path.")
            else:
                print("Reboot acknowledged.")
        return 0
    except (ProtocolError, OSError, struct.error) as error:
        print(f"airgrep: {error}", file=sys.stderr)
        return 1
    except subprocess.CalledProcessError as error:
        print(f"airgrep: esptool failed with exit code {error.returncode}", file=sys.stderr)
        return error.returncode if error.returncode > 0 else 1
    except KeyboardInterrupt:
        return 130


if __name__ == "__main__":
    sys.exit(main())
