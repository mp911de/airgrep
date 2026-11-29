"""Capture or decode the ten full-frame scenes from the S3 or P4 render comparison."""

import argparse
import csv
import hashlib
import re
import statistics
import sys
import time
import zlib
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--output", required=True, type=Path)
parser.add_argument("--from-log", type=Path)
ports = parser.add_mutually_exclusive_group()
ports.add_argument("--serial", help="Factory MAC when multiple boards are connected")
ports.add_argument("--port", help="UART device path for the P4 Nano")
args = parser.parse_args()
out = args.output.resolve()
out.mkdir(parents=True, exist_ok=True)
frames = out / "frames"
frames.mkdir(exist_ok=True)


def collect():
    import serial

    port = args.port
    if not port:
        sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
        import airgrep

        usb = airgrep.flash_usb()
        with airgrep.snapshot(usb) as (devices, _):
            board = airgrep.select_usb(devices, args.serial)
            mac = airgrep.identity(board.serial_number)
        port = airgrep.wait_console(usb, mac)
    path = out / "device.log"
    with (
        serial.Serial(port, 115200, timeout=0.05, exclusive=True) as con,
        path.open("wb") as log,
    ):

        def receive():
            data = con.read(16384)
            for _ in range(data.count(b"\x1b[6n")):
                con.write(b"\x1b[1;80R")
            return re.sub(rb"\x1b\[[0-9;?]*[ -/]*[@-~]", b"", data).replace(
                b"\x00", b""
            )

        def drain(seconds):
            deadline = time.monotonic() + seconds
            buffer = bytearray()
            while time.monotonic() < deadline:
                buffer.extend(receive())
            return buffer

        con.write(b"\x1b[1;80R")
        drain(0.4)
        con.write(b"\x03\r")
        ready_by = time.monotonic() + 30
        while b"airgrep>" not in drain(1):
            if time.monotonic() >= ready_by:
                raise TimeoutError("Console prompt")
            con.write(b"\r")
        con.reset_input_buffer()
        con.write(b"hwtest render_comparison\r" if args.port else b"hwtest 15\r")
        marker = b"HWTEST render_comparison" if args.port else b"HWTEST render_single"
        deadline = time.monotonic() + 600
        tail = b""
        while time.monotonic() < deadline:
            data = receive()
            if not data:
                continue
            log.write(data)
            log.flush()
            tail = (tail + data)[-3000:]
            if (
                marker in tail
                and b"airgrep>" in tail.split(marker)[-1]
            ):
                return path
        raise TimeoutError("Render comparison")


def csvfile(name, rows):
    with (out / name).open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=rows[0].keys())
        writer.writeheader()
        writer.writerows(rows)


source = args.from_log or collect()
raw = source.read_text()
config = re.search(
    r"final_config elf ([a-f0-9]{64}) cpu_mhz (\d+) psram_mhz (\d+) line_bytes (\d+) dcache_kib (\d+)",
    raw,
)
if (
    not config
    or config[2] not in {"240", "360", "400"}
    or not re.search(r"HWTEST render_(?:single|comparison) PASS final comparison", raw)
):
    raise RuntimeError("Unexpected configuration, clock or benchmark outcome")
if (out / "airgrep.elf").is_file() and config[1] != hashlib.sha256(
    (out / "airgrep.elf").read_bytes()
).hexdigest():
    raise RuntimeError("Unexpected running firmware")
records = []
for scene, step, us in re.findall(
    r"^final_sample (\S+) (\d+) (\d+)", raw, re.MULTILINE
):
    records.append({"scene": scene, "step": int(step), "draw_us": int(us)})
result = []
images = []
for m in re.finditer(
    r"^final_frame (\S+) ([a-f0-9]{8}) 1 (\d+) (\d+)\n(.*?)^final_end (\S+)",
    raw,
    re.MULTILINE | re.DOTALL,
):
    scene, crc, warm1, warm2, packets, end = m.groups()
    if end != scene:
        raise ValueError("Mismatched framebuffer trailer")
    pixels = bytearray()
    for line in packets.splitlines():
        if not line.startswith("pixels ") or len(line[7:]) % 8:
            raise ValueError(f"{scene}: invalid pixel packet: {line!r}")
        runs = bytes.fromhex(line[7:])
        for pos in range(0, len(runs), 4):
            count = int.from_bytes(runs[pos : pos + 2], "big")
            pixels.extend(runs[pos + 2 : pos + 4][::-1] * count)
    if len(pixels) != 768000 or f"{zlib.crc32(pixels):08x}" != crc:
        raise ValueError(f"{scene}: incomplete or unexpected framebuffer")
    (frames / (scene + ".rgb565")).write_bytes(pixels)
    images.append({"scene": scene, "crc32": crc})
    samples = [r for r in records if r["scene"] == scene]
    if [r["step"] for r in samples] != list(range(1, 11)):
        raise ValueError(f"{scene}: missing draws")
    times = [r["draw_us"] for r in samples]
    result.append(
        {
            "scene": scene,
            "n": len(times),
            "mean_ms": round(statistics.mean(times) / 1000, 3),
            "min_ms": min(times) / 1000,
            "max_ms": max(times) / 1000,
            "median_ms": statistics.median(times) / 1000,
            "warm1_ms": int(warm1) / 1000,
            "warm2_ms": int(warm2) / 1000,
            "crc32": crc,
        }
    )
if len({r["scene"] for r in images}) != 10 or len(result) != 10 or len(records) != 100:
    raise ValueError("Incomplete 10 x 10 matrix")
csvfile("samples.csv", records)
csvfile("frames.csv", images)
csvfile("summary.csv", result)
print("100 measured draws, 10 full physical framebuffer CRCs verified")
