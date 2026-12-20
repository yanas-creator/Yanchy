#!/usr/bin/env python3
"""Capture real screenshots from the Watchy over the serial port.

The script runs a capture loop: it keeps sending 'S' and saving every
framebuffer dump the watch answers with, until you stop it with Ctrl+C. Each
capture is written to its own timestamped PNG.

Two ways to feed it a screen:
  - In a game / FastWave loop: hold Back+Select 2 s. The dump goes out and the
    game keeps running, so you can hold the chord again for the next screen.
  - Out of game: hold Back+Select 2 s to enter capture mode (the watch stays
    awake and answers 'S'), but it sleeps right after one dump — wake it and
    re-enter capture mode for the next screen.

Framebuffer layout (matches lib/GxEPD2/src/GxEPD2_BW.h drawPixel):
  - 200x200, 1 bit per pixel, MSB-first (bit 7 = leftmost pixel).
  - 25 bytes per row, 200 rows = 5000 bytes.
  - bit=1 -> white, bit=0 -> black (GxEPD_WHITE=0xFFFF sets the bit).

Usage:
  python3 tools/screenshot_capture.py                 # auto-detect port, loop
  python3 tools/screenshot_capture.py /dev/ttyUSB0    # explicit port
  python3 tools/screenshot_capture.py --invert        # swap black/white
  python3 tools/screenshot_capture.py --flip-h        # mirror horizontally
  python3 tools/screenshot_capture.py --scale 3       # upscale (default 1 = native)
  python3 tools/screenshot_capture.py --once          # capture one and exit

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


def read_framebuffer(ser, timeout=5.0):
    """Collect one base64 payload between the BEGIN_BMP / END_BMP markers.

    The watch interleaves log lines with the dump, so we scan for BEGIN_BMP,
    gather only the base64 lines, and stop at END_BMP. Returns the concatenated
    base64 string, or None if no complete dump arrives within `timeout` seconds.
    """
    buf = []
    in_dump = False
    deadline = time.time() + timeout
    while time.time() < deadline:
        try:
            line = ser.readline().decode("ascii", errors="ignore").strip()
        except serial.SerialException as e:
            sys.exit(f"serial error: {e}")
        if not line:
            continue
        if "BEGIN_BMP" in line:
            in_dump = True
            buf = []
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
    return None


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
    ap.add_argument("-o", "--output", default=None, help="output PNG path (loop mode: used as a prefix)")
    ap.add_argument("--once", action="store_true", help="capture a single screenshot and exit")
    args = ap.parse_args()

    port = args.port or find_port()
    if not port:
        sys.exit("no serial port found; pass one explicitly (e.g. /dev/ttyACM0)")
    if not os.path.exists(port) and not port.startswith("COM"):
        sys.exit(f"port {port} does not exist")

    # Base name for the PNGs. In loop mode each capture gets its own timestamp.
    base = args.output
    if base is None:
        base = "watchy_capture"
    # If --output ends with .png and we are in loop mode, strip it so we do not
    # produce watchy.png_20260101.png style names.
    if base.lower().endswith(".png") and not args.once:
        base = base[:-4]

    print(f"opening {port} at {BAUD} baud...")
    ser = open_port(port)
    print("watch ready. Hold Back+Select 2 s on the watch to dump a screen.")
    print("  in a game/FastWave: hold the chord again for the next screen (game keeps running).")
    print("  out of game: the watch sleeps after one dump — wake it and re-enter capture mode.")
    print("press Ctrl+C to stop.\n")

    count = 0
    try:
        while True:
            ser.reset_input_buffer()
            ser.write(b"S")
            raw_b64 = read_framebuffer(ser, timeout=5.0)
            if raw_b64 is None:
                continue  # nothing answered yet; keep looping
            count += 1
            raw = base64.b64decode(raw_b64)
            img = build_image(raw, invert=args.invert, flip_h=args.flip_h)
            if args.scale > 1:
                img = img.resize((WIDTH * args.scale, HEIGHT * args.scale), Image.NEAREST)
            if args.once:
                out = base if base.lower().endswith(".png") else f"{base}.png"
            else:
                out = f"{base}_{time.strftime('%Y%m%d_%H%M%S')}.png"
            img.save(out)
            print(f"[{count}] saved {out} ({img.width}x{img.height})")
            if args.once:
                break
    except KeyboardInterrupt:
        print(f"\nstopped — {count} screenshot(s) captured.")
    finally:
        ser.close()


if __name__ == "__main__":
    main()