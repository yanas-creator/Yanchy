# Screenshot capture

Dump the watch's 200×200 e-ink framebuffer to a PNG on the PC over the serial
port. Useful to review what is actually on the display (watchfaces, menu
screens, games) without photographing the watch.

The gesture everywhere is the same: **hold Back + Select for 2 s**. Back+Select
is unused by every screen and game, so it never conflicts with the FastWave
chord (Prev+Select) or the game chords (Prev+Next, Prev+Select, Next+Select).

## Out of game (capture mode)

From any screen that is not a game loop:

1. Hold **Back + Select** for 2 s. The watch enters capture mode: it stays
   awake and listens on the serial port (115200 baud).
2. On the PC, run `./tools/ScreenShot.py`. It opens the port,
   sends `S`, waits for the dump and rebuilds the PNG.
3. One dump per wake: right after the dump the watch leaves capture mode and
   goes back to deep sleep, so it stays responsive. For another screen,
   navigate there and repeat the chord.

Capture mode also exits on `Q`/`X` over serial, a Back tap, or after a 2-minute
timeout.

## In game (no deep sleep)

The real-time game loops (Snake, Vault, Pong, Breakout, Flappy, BubbleLevel,
Tetris, Sokoban) and the FastWave tuning app never return to the wake
dispatcher, so the chord is detected inside each loop instead. Holding
**Back + Select** for 2 s dumps the framebuffer the loop is currently drawing
and **the game keeps running afterwards** — the game state stays in RAM,
nothing is committed or quit. Snake and Tetris refresh their delta-time anchor
so the hold does not jump gravity. A short tap of Back+Select is swallowed (no
capture, no Back/Select action fires).

Turn-based games (Connect4, Minesweeper, Lights Out, Awale, Blackjack, 2048)
need nothing special: every move is its own wake, so the out-of-game capture
mode works there too.

## PC script

`tools/ScreenShot.py` reads the port directly (no pasted string), waits
for the `BEGIN_BMP` / `END_BMP` markers and writes a PNG into `tools/ScreenShots/`
named `Yanchy_YYYY-MM-DD_HH-MM-SS.png`.

```bash
./tools/ScreenShot.py                 # auto-detect the port, loop, native 200x200
./tools/ScreenShot.py --once          # capture one and exit
./tools/ScreenShot.py -o DIR          # choose the output directory
./tools/ScreenShot.py --scale 4       # nearest-neighbour upscale (800x800)
./tools/ScreenShot.py --invert        # flip black/white
./tools/ScreenShot.py --flip-h        # mirror horizontally
```

It retries up to 6 times (5 s per attempt); on the watch, enter capture mode
(with the chord) while it is waiting. Orientation and polarity fixes are done
here on the PC, never on the watch.

## Framebuffer format

- 200×200 px, 1 bit per pixel, MSB-first, 25 bytes per row, 5000 bytes total.
- Bit `1` = white, bit `0` = black (`GxEPD_WHITE` sets the bit in `drawPixel`).
- The raw bytes are base64-encoded (ASCII-safe, 72 chars per line) between the
  `BEGIN_BMP` and `END_BMP` markers.

## See also

- `tools/screenshot/` — a host harness that renders the watchface code to PNG
  without a watch (visual review of faces only).