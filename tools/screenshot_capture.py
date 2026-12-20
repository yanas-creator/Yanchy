#!/usr/bin/env python3
"""Capture a real screenshot from the Watchy over the serial port.

The watch must first be put in capture mode: hold Back+Select for 2 seconds on
the watch. It then stays awake and listens on the serial port. This script sends
'S', reads the 1-bit framebuffer dumped as base64 between BEGIN_BMP / END_BMP
markers, and rebuilds a PNG.

Framebuffer layout (matches lib/GxEPD2/src/GxEPD2_BW.h drawPixel):
  - 200x200, 1 bit per pixel, MSB-first (bit 7 = leftmost pixel).
  - 25 bytes per row, 200 rows = 5000 bytes.
  - bit=1 -> white, bit=0 -> black (GxEPD_WHITE=0xFFFF sets the bit).

Usage:
  python3 tools/screenshot_capture.py                 # auto-detect port
  python3 tools/screenshot_capture.py /dev/ttyUSB0    # explicit port
  python3 tools/screenshot_capture.py --invert        # swap black/white
  python3 tools/screenshot_capture.py --flip-h        # mirror horizontally
  python3 tools/screenshot_capture.py --scale 3       # upscale (default is 1 = native 200x200)

If the image comes out mirrored or inverted, fix it here with --flip-h/--invert
(not on the watch).
"""

import argparse
import base64
import glob
import os
import sys
import time

try:
    import serial
except ImportError:
    sys.exit("pyserial missing: pip install pyserial")

try:
    from PIL import Image
except ImportError:
    sys.exit("Pillow missing: pip install Pillow")

WIDTH = 200
HEIGHT = 200
BYTES_PER_ROW = WIDTH // 8  # 25
TOTAL_BYTES = BYTES_PER_ROW * HEIGHT  # 5000
BAUD = 115200


def find_port():
    """Pick the most likely Watchy serial port."""
    candidates = []
    candidates += sorted(glob.glob("/dev/ttyACM*"))
    candidates += sorted(glob.glob("/dev/ttyUSB*"))
    if sys.platform.startswith("win"):
        for i in range(10):
            candidates.append(f"COM{i}")
    # Prefer ACM (native USB / CDC) over USB (external bridge).
    for c in candidates:
        if "ACM" in c:
            return c
    return candidates[0] if candidates else None


def open_port(port):
    ser = serial.Serial()
    ser.port = port
    ser.baudrate = BAUD
    ser.timeout = 1
    # Keep DTR/RTX low so opening the port does not toggle the board's
    # auto-reset line (EN). The capture chord is sent after opening anyway.
    ser.dtr = False
    ser.rts = False
    ser.open()
    return ser


def read_framebuffer(ser, retries=6):
    """Send 'S' and collect the base64 payload between the markers.

    The watch interleaves log lines with the dump, so we scan for BEGIN_BMP,
    gather only the base64 lines, and stop at END_BMP. Retries give the user a
    window to enter capture mode (Back+Select held 2 s) after opening the port.
    """
    buf = []
    for attempt in range(1, retries + 1):
        ser.reset_input_buffer()
        ser.write(b"S")
        in_dump = False
        deadline = time.time() + 5.0
        while time.time() < deadline:
            try:
                line = ser.readline().decode("ascii", errors="ignore").strip()
            except serial.SerialException as e:
                sys.exit(f"serial error: {e}")
            if not line:
                continue
            if "BEGIN_BMP" in line:
                in_dump = True
                continue
            if "END_BMP" in line:
                if buf:
                    return "".join(buf)
                in_dump = False
                continue
            if in_dump:
                # Base64 lines only; skip any stray log text.
                cleaned = "".join(ch for ch in line if ch.isalnum() or ch in "+/=")
                if cleaned:
                    buf.append(cleaned)
        # Not answered: retry (user may still be entering capture mode).
        print(f"  no dump on attempt {attempt}/{retries} — "
              f"hold Back+Select 2 s on the watch, then wait...")
    sys.exit(
        "No framebuffer received. Check:\n"
        "  - the watch is in capture mode (Back+Select held 2 s);\n"
        "  - the correct port and baud (115200);\n"
        "  - that opening the port did not reset the watch (re-enter capture\n"
        "    mode and re-run if so)."
    )


def build_image(raw, invert=False, flip_h=False):
    """Rebuild a 200x200 grayscale image from the 5000-byte 1-bit framebuffer."""
    if len(raw) != TOTAL_BYTES:
        sys.exit(f"unexpected payload size: {len(raw)} bytes (expected {TOTAL_BYTES})")
    img = Image.new("L", (WIDTH, HEIGHT))
    px = img.load()
    for y in range(HEIGHT):
        row_off = y * BYTES_PER_ROW
        for x in range(WIDTH):
            byte = raw[row_off + x // 8]
            bit = (byte >> (7 - x % 8)) & 1  # MSB-first
            val = 255 if bit else 0  # bit=1 -> white
            px[x, y] = val
    if invert:
        img = Image.eval(img, lambda v: 255 - v)
    if flip_h:
        img = img.transpose(Image.FLIP_LEFT_RIGHT)
    return img


def main():
    ap = argparse.ArgumentParser(description="Capture a Watchy screenshot over serial")
    ap.add_argument("port", nargs="?", default=None, help="serial port (default: auto-detect)")
    ap.add_argument("--invert", action="store_true", help="swap black and white")
    ap.add_argument("--flip-h", action="store_true", help="mirror horizontally")
    ap.add_argument("--scale", type=int, default=1, help="nearest-neighbor upscale factor (1 = native 200x200)")
    ap.add_argument("-o", "--output", default=None, help="output PNG path")
    args = ap.parse_args()

    port = args.port or find_port()
    if not port:
        sys.exit("no serial port found; pass one explicitly (e.g. /dev/ttyACM0)")
    if not os.path.exists(port) and not port.startswith("COM"):
        sys.exit(f"port {port} does not exist")

    out = args.output or f"watchy_capture_{time.strftime('%Y%m%d_%H%M%S')}.png"

    print(f"opening {port} at {BAUD} baud...")
    ser = open_port(port)
    print("watch ready. Hold Back+Select 2 s on the watch to enter capture mode.")
    try:
        raw_b64 = read_framebuffer(ser)
    finally:
        ser.close()

    raw = base64.b64decode(raw_b64)
    img = build_image(raw, invert=args.invert, flip_h=args.flip_h)

    if args.scale > 1:
        img = img.resize((WIDTH * args.scale, HEIGHT * args.scale), Image.NEAREST)
    img.save(out)
    print(f"saved {out} ({img.width}x{img.height})")


if __name__ == "__main__":
    main()