"""Shared helpers: find the board and read its lines."""
import json
import sys
import time


def open_port(port, baud=115200):
    import serial
    from serial.tools import list_ports
    if not port:
        found = [p.device for p in list_ports.comports() if p.vid in (0x10C4, 0x1A86, 0x0403, 0x303A)]
        if len(found) != 1:
            sys.exit(f"Found {len(found)} boards {found}. Choose one with --port, for example --port COM5")
        port = found[0]
    s = serial.Serial(port, baud, timeout=0.5)
    time.sleep(2.5)  # opening the port restarts the ESP32
    return s


def lines(s, seconds):
    """Yield complete text lines for the given time."""
    end = time.monotonic() + seconds
    buf = b""
    while time.monotonic() < end:
        buf += s.read(s.in_waiting or 1)
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1)
            yield line.decode("utf-8", "replace").strip()


def parse_json(line):
    """Gateway lines are JSON; everything else returns None."""
    if not line.startswith("{"):
        return None
    try:
        return json.loads(line)
    except ValueError:
        return None
