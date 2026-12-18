# FastWave — custom RAM-LUT waveform for fast e-ink updates

FastWave replaces the controller's factory (OTP) partial-update waveform with a
**custom waveform loaded into controller RAM** (register `0x32`). On the Watchy
V2 glass this cuts a move from **~458 ms (OTP partial) to ~120–152 ms**. It is a
**global** feature: a single RTC flag (default OFF, opt-in via the Prev+Select
chord) controls FastWave for **every partial update** — games, watchface and menu
all run on the fast path when the flag is ON. Games no longer arm FastWave
individually; they rely on this global flag (sections 9 and 10).

It is a port of [bootdsc/Fastwave-Eink-Driver](https://github.com/bootdsc/Fastwave-Eink-Driver)
(`ports/ssd1681-154/firmware/`), adapted to the Yanchy `WatchyDisplay` driver.

- **Status**: validated on glass (v1.22.21 test loop), deployed to the games
  (Sokoban, Tetris, Pong, Breakout, Snake, Flappy, Bubble Level, v1.23.x → v1.27.x)
  and to the watchface/menu (v1.36.0). As of v1.38.0 FastWave is **global**: one
  RTC flag (default OFF, opt-in) arms it for every partial update; the games no
  longer arm it individually.
- **Code**: `src/Watchy/wave1681.{h,cpp}` (LUT builder), `src/Watchy/Display.{h,cpp}`
  (arming, differential, top-up). Single arm point: `Yanchy::applyFastWave()` (called
  on every wake + on toggle); `src/MenuOptions/FastWaveOption.cpp` is a separate
  tunable test loop.

---

## 1. Hardware context

| Item | Value |
|---|---|
| Panel | GDEH0154D67, 1.54", 200×200, monochrome |
| Controller | SSD1681 (shares the SSD1683 LUT/timing table) |
| MCU | ESP32-D0WDQ6 (Watchy V2) — **no PSRAM**, internal SRAM only |
| SPI | 20 MHz, mode 0, MSBFIRST (`Display.cpp` `selectSPI`) |
| Frame buffer | `EPD_PLANE_BYTES = 5000` (200×200/8) |
| Pins | `src/defines.h`: CS 5, RES 9, DC 10, BUSY 19 |

Bit convention (GxEPD2): `GxEPD_BLACK = 0x0000`, `GxEPD_WHITE = 0xFFFF` →
**bit 1 = white, bit 0 = black**. The top-up mask is built from the **raw** plane
(black = bit 0), like the reference.

---

## 2. The problem: OTP partial is too slow

The stock path (`GxEPD2` + Watchy driver) does a partial update with the
**factory OTP waveform**: `0x22 = 0xFC` (display + load LUT mode 1), a fixed
vendor frame count, EOPT at its POR value (discharge scan on every update), and
the analog rails ramped **per update**. Measured on this glass: **~458 ms/move**
(`partial_refresh_time = 500 ms`, busy ≈ 457 ms). Unusable for a game loop.

FastWave attacks every one of those costs:
- custom RAM LUT (drive-sized, not the vendor's fixed count);
- EOPT `0x07` (keep pixel voltage, **no discharge scan**);
- rails held up **once** (no per-update ramp: +91 ms up / +141 ms down saved);
- activate `0x0C` (display only, rails already up) instead of `0xFC`.

---

## 3. Discovery and the reference port

The reference firmware was compared against the Yanchy port; three desync bugs
were fixed first (v1.22.17):
1. `invertOutput` desync between the shadow and the controller encoding.
2. `_fastDriveTp` desync (the cached drive value diverged from the built LUT).
3. RAM option `0x21` was never written (must be `0x00 0x00`, no bypass/inverse).

After that the waveform worked but produced artefacts (grey disk, grey trail),
which took several iterations to cure (sections 6–8).

---

## 4. The LUT — register `0x32`, 153 bytes

Built by `wave1681_build()` in `wave1681.cpp`. Layout:

| Bytes | Content |
|---|---|
| `0..59` | **VS levels** — 5 LUTs × 12 group bytes. LUT0..3 = source levels for the four transition classes, LUT4 = VCOM. Each byte packs 4 phases at 2 bits: `[7:6]=A [5:4]=B [3:2]=C [1:0]=D`. |
| `60..143` | **TP/RP/SR** — 12 groups × 7 bytes. |
| `144..149` | **FR** frame rate — 4 bits/group, two groups/byte. |
| `150..152` | **XON** — 2 bits/group. |

**Voltages are NOT in this block** — they go via `0x03` (VGH), `0x04`
(VSH1/VSH2/VSL, one three-byte register), `0x2C` (VCOM).

### Transition classes and block order

Block order: `0 = LUTC (VCOM)`, `1 = WW`, `2 = BW`, `3 = WB`, `4 = BB`.
Only the **two changing classes** get source levels: block 2 (BW, ends white) and
block 3 (WB, ends black). **WW (1) and BB (4) stay at zero** — driving them would
hit static content every frame (DC → grey field). The reference measured this
order on the SSD1681; `setFastBlockOrder()` can swap blocks 2/3 at runtime as a
diagnostic (triple chord) if a residual trail appears.

### The three-phase waveform (`wave1681_build`)

Only group 0 is used (phase A reset, B drive, C settle, D unused). A phase with
`TP = 0` is skipped whatever its VS says, so a zero reset costs nothing.

```
out1681[blk_black*12 + 0] = vs_pack(reset_tp ? to_white : VSS, to_black, VSS, VSS)
out1681[blk_white*12 + 0] = vs_pack(reset_tp ? to_black : VSS, to_white, VSS, VSS)
```

- **Phase A (reset)**: opposite-polarity kick, helps pigment let go. **Must be 0
  when trail chasing is on** (a re-driven pixel replays the whole LUT → dark flash
  on already-clean pixels).
- **Phase B (drive)**: target polarity — this sets contrast.
- **Phase C (settle)**: VSS hold, lets the stack relax before power-down.

The BB class is **deliberately not given a level** in the LUT: driving it hits
every black pixel every frame (DC on static content, darkens the field). Black
compensation is done by the **top-up** instead (section 7), which fires only
while a pixel is fresh.

### Timing law (measured on the panel)

Group bytes in TP-first order: `[TPA, TPB, SRAB, TPC, TPD, SRCD, RP]`.

```
frames = (RP+1) * ( (SRAB+1)*(TPA+TPB) + (SRCD+1)*(TPC+TPD) )
busy   = frames * frame_period        (no extra frame)
```

**Every repeat field is n+1**: a stored `0` runs the group ONCE. Getting this
wrong makes a waveform run 2×–4× longer while BUSY stays perfectly linear, so
the error hides. `wave1681_frames()` decodes this; 0 means the order is wrong.

### FR codes (SSD1681 shares the SSD1683 table; `0x06..0x08` are NA)

| Code | Rate | Period |
|---|---|---|
| `0x04` (`WV_FR_100`) | 100 Hz | **10.08 ms** (default) |
| `0x05` (`WV_FR_125`) | 125 Hz | 8.06 ms |
| `0x09..0x0C` | 37.5 / 62.5 / 87.5 / 112.5 Hz | half-step rates |

`fr 0x04` was picked on glass: the 25% longer pulse switches the ink visibly
harder for the same total time, and beats `fr 5` on contrast at useful drive
counts.

---

## 5. Arming — `loadFastWaveform()`

Runs once per session (idempotent: returns early if already armed). Sequence:

1. Build the LUT (`wave1681_defaults` then override `drive_tp=10`, `settle_tp=1`,
   `vsh1=0x4B`, `vsl=0x3A`).
2. **EOPT `0x3F = 0x07`** — keep pixel voltage, no discharge scan (reference uses 0x07).
3. **RAM option `0x21 = 0x00 0x00`** — no bypass/inverse on either plane.
4. **Voltages** (written separately, never bundled with EOPT):
   - `0x04 = VSH1 0x4B (+17 V) / VSH2 0xA8 (+5 V) / VSL 0x3A (−17 V)`
   - `0x2C = 0x08` (VCOM −0.2 V — the DC-creep cure, see section 8).
5. **Write the RAM LUT** (`0x32`, 153 bytes) — before any activate carrying b4.
6. **Hold the analog rails up ONCE**: `0x22 = 0xC0` (clock + analog on), `0x20`
   (start), wait busy. Per-update rail ramp would cost +91 ms up / +141 ms down.
7. Re-write the RAM LUT, reset the differential shadow (`_prevFrame`/`_newFrame`
   filled with `_frameFillValue()`), `fastWaveformArmed = true`.

> **Pitfall — no throwaway null update.** An earlier version ran a throwaway
> null-LUT update after arming "to let VCOM/EOPT take effect". Its `0x0C`
> activate (with no field) **locks the controller onto its OTP LUT**, so the real
> RAM LUT written afterwards was ignored and every update ran the fixed ~324 ms
> OTP sequence. Removed — without it the RAM LUT is honoured.

---

## 6. The differential update — `_fastDifferential()`

Triggered by `refresh(partial=true)` when `fastDiffEnabled && fastWaveformArmed`
(`Display.cpp` `refresh()`). Otherwise it falls back to the OTP partial.

Per move:
1. Raise rails if needed with `0xC0` (never `_PowerOn`, which uses `0xF8` → b4 →
   OTP reload, discarding the RAM LUT).
2. If top-up enabled: `_topupPush(_newFrame, _prevFrame)` (push this frame's
   change map), `_topupBuild(_newFrame)` (build the re-drive mask), then
   `_writePlaneMasked(0x26, _newFrame, _topupMask)` → **RAM2 = NEW ^ mask**.
   Else: `_writePlaneMasked(0x26, _prevFrame, nullptr)` (previous frame to 0x26).
3. (Optional diagnostic, gated by `fastDiagEnabled`: VS dump + W→B/B→W popcount.)
4. **Re-write the RAM LUT** (`0x32`) — any `0x22` carrying a load-LUT bit (or a
   reset) can restore the LUT to POR, so re-write every cycle (~60 µs, cheaper
   than a clobbered LUT falling back to ~324 ms OTP).
5. **Activate `0x0C`** — b3 (load LUT mode 2) + b2 (display), rails already up.
   **Must NOT carry b4** (`0xFC`/`0x1C` reload the OTP LUT and discard the RAM one).
6. `_prevFrame = _newFrame` (the glass now shows the new frame → shadow for next time).

Measured busy: **111 404 µs** (11 frames × 10.08 ms); wall **~152 ms/move** in the
test loop, **~120 ms** in gameplay at 240 MHz with diagnostics off.

### Shadow capture

`writeImage` / `writeImageForFullRefresh` capture full-frame writes into
`_newFrame` via `_captureNewFrame()` **after** `_writeImage` (so the initial
clear doesn't clobber the shadow). The shadow stores the **controller encoding**
(`invertOutput` applied, matching what goes to `0x24`), or the differential
would classify every pixel as changed. `writeImageAgain` becomes a no-op once a
differential ran (`_fastDiffUsed`), because the OTP fast-partial re-write would
clobber the `0x26` previous plane.

---

## 7. Top-up ghost fix (trail chasing)

**The problem**: a pixel that goes black→white and then sits still is abandoned
mid-transition — it parks **grey**. `NEW == OLD` is classified as unchanged, so
the pixel is never driven again and the trail lasts forever. The controller
**cannot see the glass**; OLD/NEW RAM is the only model.

**The fix (zero waveform time)**: keep recently-changed pixels asserted as
*changed* in the OLD plane. `RAM2 = NEW ^ mask`, where `mask` is the OR of the
last N frames' changes. Each changed pixel gets N drives instead of one, then
ages out of the ring. Same LUT, same frame count — the only cost is the extra
OLD-plane write.

Implementation (`Display.cpp`, port of the reference `topup_mask_build`):
- **Ring**: `TOPUP_RING = 12` slots × `PLANE_BYTES = 5000` ≈ 70 KB, plus 2 masks.
  Allocated in **internal SRAM** (`MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL`) — the
  ESP32-D0WDQ6 has no PSRAM, so the reference's `MALLOC_CAP_SPIRAM` is replaced.
  Allocated lazily (`_topupAlloc`); on failure the caller falls back to the plain
  shadow differential (graceful degradation on a tight heap).
- `_topupPush(cur, prev)`: store `cur ^ prev` (this frame's change map) in the next slot.
- `_topupOr(dst, n)`: OR the most recent n change maps.
- `_topupBuild(cur)`: mask = (changed-in-last-`topupBb` frames AND black now) OR
  (changed-in-last-`topupWw` frames AND white now). Black = bit 0 (`~cur`), white = bit 1 (`cur`).
- `_writePlaneMasked(0x26, fb, mask)`: full-frame plane write with `fb XOR mask`
  per byte. A masked pixel differs between RAM1 and RAM2 → the controller drives it again.
- `resetTopUp()`: clear the ring on fresh game entry (no stale re-drive history
  from a previous FastWave session). No-op if the ring was never allocated.

**`reset_tp` must stay 0 whenever trail chasing is active** — a re-driven pixel
replays the whole LUT including the opposite-polarity kick, which flashes dark on
already-clean pixels (a multi-frame history staggers those into a pulse behind
the moving content). Dropping the kick also saved 16 ms/mode.

---

## 8. Pitfalls found on the glass (the tuning journey)

These cost iterations; none announce themselves. (Full list in the reference
`docs/PITFALLS.md`.)

| Symptom | Cause | Fix |
|---|---|---|
| Grey disk / ovalised field | Unbalanced black drive (VSL −15 V vs VSH1 +17 V) | `vsl = 0x3A` (−17 V) to balance |
| Grey trail at old position | White drive lands short + WW top-up re-drives weak white = grey | `drive_tp = 10` (global white impulse); **`topupWw = 0`** |
| Cumulative grey / panel creeps dark | Skipped LUT phase parks source at VSS against negative VCOM → small DC field every update, accumulates | **`0x2C = 0x08`** (VCOM −0.2 V). `0x78` (−3 V) makes it dramatically worse (confirms the mechanism) |
| RAM LUT ignored, fixed ~324 ms OTP runs | Throwaway null update locked the OTP LUT | Removed the throwaway (section 5) |
| RAM LUT discarded mid-run | An activate byte carrying **b4** (`0xFC`/`0x1C`, or `_PowerOn`'s `0xF8`) reloads the OTP LUT | Use `0x0C` only; raise rails with `0xC0`, never `_PowerOn` |
| Waveform runs 2–4× longer, BUSY still linear | Repeat fields are n+1, a stored 0 = one pass | Decode with `wave1681_frames()`; trust the law |

### Validated configuration (do not regress)

Identical for the test loop, all games and the bubble level:

| Parameter | Value | Effect |
|---|---|---|
| `drive_tp` | 10 (+ `settle_tp` 1 = 11 frames) | white saturated, trail clear |
| `topupBb` | 12 (ring full) | black disk, no deformation |
| `topupWw` | 0 | WW re-drive → grey (measured) |
| `reset_tp` | 0 | required with trail chasing |
| `fr` | `WV_FR_100` = `0x04` → 10 080 µs/frame (100 Hz) | — |
| VSH1/VSH2/VSL | `0x04 = 4B A8 3A` (+17 / +5 / −17 V) | — |
| VCOM | `0x2C = 0x08` (−0.2 V) | DC-creep cure |
| EOPT | `0x3F = 0x07` | keep pixel voltage |
| RAM opt | `0x21 = 0x00 0x00` | no bypass/inverse |
| activate | `0x0C` (never `0xFC`/`0x1C`) | no OTP reload |
| busy | 111 404 µs (11 × 10.08 ms) | — |
| wall | ~152 ms/move (test); ~120 ms in game (240 MHz, diag off) | vs OTP 458 ms |

---

## 9. Deployment pattern (games + bubble level)

As of v1.38.0 the game loops no longer arm FastWave themselves — they rely on the
**global flag** (`applyFastWave`, section 10). Each loop in `src/Yanchy.cpp`
(`runSokobanLoop`, `runTetrisLoop`, `runPongLoop`, `runBreakoutLoop`,
`runSnakeLoop`, `runFlappyLoop`, `runBubbleLevelLoop`) follows this template:

```cpp
void Yanchy::runXLoop() {
    setCpuFrequencyMhz(240);                 // differential loops are CPU-bound
    _display.epd2.fastDiagEnabled = false;   // skip per-move UART/popcount
    // ... pinMode, waitButtonsReleased ...

    updateMenu();
    _screenInfo.menuVisible = true;
    _screen.update(true);                    // partial seed (seeds the shadow)
    // FastWave armed globally by applyFastWave (no per-loop loadFastWaveform)

    while (XOption::isActive()) { /* poll buttons, tick, _screen.update(true) */ }

    _screen.update(false);                   // full refresh on exit (cleanup)
}
```

Notes:
- **240 MHz**: the differential's mask/popcount loops are CPU-bound; the
  dispatcher restores 240 MHz after awake loops anyway, and a session is seconds
  before deep sleep.
- **Partial seed at entry** (v1.26.1): the entry full refresh (~1–2 s) is not
  needed under FastWave — a partial seed seeds the shadow and is much faster.
  (Earlier versions used a full refresh at entry to clear OTP residue; the
  partial seed proved fine.)
- **Full OTP refresh on exit**: a single `_screen.update(false)`, clean watchface. A
  double full refresh and a `_PowerOff()` discharge were tried to clear differential
  residue (v1.36.1) and **rejected** — the double refresh flashes visibly (~900 ms);
  see section 11.
- **Snake controls** (v1.26.2): left/right use **rising-edge + latch**, not
  repeat-while-held — the differential's ~120 ms BUSY spin overlapped short taps
  and the repeat missed them. Rising-edge is timing-robust like Select/Back.
- **Bubble level axes** (v1.27.1): `accel.x`/`accel.y` were swapped (tilt
  up/down moved the bubble left/right); swapped in `BubbleLevelOption::drawLevel`.

---

## 10. Global FastWave flag (v1.36.0, globalized in v1.38.0, menu toggle + NVS in v1.40–41)

A single flag arms the fast differential for **every partial update** — games,
watchface and menu — so the whole UI runs on the fast path when enabled.
`Screen::applyFastWave()` re-arms on every wake, so the flag stays effective across
deep sleeps. As of v1.38.0 the game loops no longer arm FastWave themselves; they
rely on this global flag (section 9), so it is **sticky across game exits**.

- **Flag**: `Screen::_fastWaveEnabled` — **persisted in NVS** (v1.41.0), default OFF.
  Survives deep sleep **and power-off** (loaded by `Screen::loadSettings()` at boot, written
  by `Screen::toggleFastWave()`; previously `RTC_DATA_ATTR`, power-off reset it).
- **Toggle**: Left(Prev)+Select held together, only outside the game chords
  (`!selectChordGame`) — **or** the menu **`>FastWave`** option (Off/On, v1.40.0).
  Both go through `Screen::toggleFastWave()`. The toggle forces a full refresh
  (`_forceFullRefresh`) for a clean transition (seeds the differential).
- **Badge**: a lightning-bolt icon (`resources::FAST_IMAGE`, 18×18 at (2,6)) drawn by
  `Screen::update()` in `GxEPD_WHITE` while armed (replaced the earlier "F" box in
  v1.36.2, `6eb9be4`).
- **Apply**: `Screen::applyFastWave()` runs on every wake (single arm/disarm point):
  if the flag is ON it calls `loadFastWaveform()` + `resetTopUp()` + sets
  `fastDiffEnabled`/`topupBb`/`topupWw`/`fastTopUpEnabled`; if OFF it sets
  `fastDiffEnabled = false`. **Screen is the source of truth** (v1.40.0): the old
  `Yanchy::applyFastWave`/`toggleFastWave` are gone; Yanchy delegates to `_screen`.
  The game loops rely on this (no per-loop arming).
- **Default OFF behavior (intentional)**: with the flag OFF, games run on the OTP
  partial waveform (~458 ms/move); toggling ON switches every update to FastWave
  (~120–152 ms). The OFF default is deliberate — it lets you toggle to **demonstrate
  the FastWave gain** side by side (this is the intended v1.38.0 behavior, not a
  regression).
- **EXT1 latch fix**: the EXT1 status register is read-to-clear, so the wake bits are
  latched once early in `setup()` (`_ext1StatusEarly`) and reused in `handleWakeUp` —
  this fixes the "first press does nothing" bug on the chord.

**Resolved (v1.38.0): game exits no longer override the flag.** Previously each game
loop set `fastDiffEnabled = false` on exit ("back to OTP outside X"), which dropped
the watchface back to OTP after a game even when the flag was ON. As of v1.38.0 the
loops no longer touch `fastDiffEnabled`, so the global flag stays sticky across game
exits. (The separate tunable test loop `FastWaveOption` still disarms on exit — it is
a debug tool, not a game.)

---

## 11. Ghosting on game exit — investigation and rejected fixes (v1.36.1, reverted)

**Symptom**: after leaving a game with FastWave armed, ghosting appears after ~1 min
(previous screens reappear). FastWave only — the differential leaves the controller in
a fast-waveform state (RAM LUT + EOPT `0x3F = 0x07` keep-pixel-voltage), so changed
pixels are left mid-driven. A `0xF4` full refresh drives them to the new value but does
not release the residual charge.

Attempts (all inside `WatchyDisplay::refresh(false)`):

| # | Approach | Result |
|---|---|---|
| 1 | force `_Init_Full()` before every full refresh | works (traces cleared) |
| 2 | drop the second `_screen.update(false)` at game exits | fixes the "two flashes" |
| 3 | `_power_is_on = false` | ineffective |
| 4 | `restorePORVoltages()` | ineffective |
| 5 | `_reset()` | ineffective |
| 6 | `_PowerOff()` (0x83) after `_Update_Full()` | helps, ghosting back after ~1 min |
| 7 | double full refresh | effective but **REJECTED**: visible double flash (~900 ms), catastrophic on game exit (Tetris white/black screen) |

The whole lot was reverted (`927ee7a`). Current code: a single full refresh on game
exit, no discharge. Ghosting is unprotected again; `_PowerOff()` alone (#6, no visible
flash) is the candidate if ghosting returns.

**`0x22` display-update control bits** (decoded): b4 = OTP LUT reload, b3 = RAM LUT,
b2 = display.

| Code | Meaning |
|---|---|
| `0xF8` | power-on (reloads OTP LUT + rails) |
| `0xF4` | full refresh (reloads OTP LUT + display) |
| `0xFC` / `0x1C` | partial (reloads OTP LUT) |
| `0x0C` | FastWave activate (RAM LUT, no OTP reload) |
| `0x83` | power-off (rails down) |
| `0xC0` | rails up (used by `_fastDifferential`) |

**`0x3F` EOPT** (Option for LUT end): `0x07` = keep pixel voltage (no discharge scan,
used by the differential); `0x00` = POR normal (discharge scan on every update).

---

## 12. Inversion → light/dark theme (v1.36.4 inverted at buffer, superseded by the theme in v1.39.0)

The old negative mode (Prev+Next chord, `Screen::toggleInverted`, v1.36.4) broke the
FastWave differential: the RAM LUT and shadow classification assume **normal polarity**
(bit 0 = black, bit 1 = white). Under `invertOutput` the frame is stored inverted, so
the controller drives the wrong transitions and pixels park mid-driven → ghosting.

Early attempts that failed or were rejected:

| Approach | Result |
|---|---|
| LUT rail swap (`w.invert` in `wave1681_build`) | ghosting, not a clean swap — **insufficient** |
| OTP fallback under inversion (`fdcb24d`, gate `!invertOutput`) | works but **~458 ms** — rejected as a regression |
| Double full refresh | visible flash ~900 ms — rejected |

**v1.36.4 fix: invert at the framebuffer/content level, not the controller.** `Screen::update`
inverted the GFX buffer after the watchface drew, so the controller received the inverted
image in normal encoding and the differential worked. This was a brute-force negative
flip, not a real theme: it inverted every pixel, turning the already-dark full-screen
renders (Meteo, Tide, Vault, …) light and mangling GREY dither and the game headers.

**Superseded (v1.39.0, `bff39b1`): a real light/dark theme replaced the XOR flip.**
The framebuffer XOR loop is **gone**. The theme is a flag (`g_darkTheme`, persisted in
NVS) plus per-render colours chosen by each draw via `themeBg()`/`themeFg()`
(`src/Theme.h`). `invertOutput` stays **off** (no controller bit flip), the RAM LUT stays
in normal polarity, and the differential classifies and drives correctly under the theme.
Dark-by-design apps (Meteo, Tide, SolarCompass, BubbleLevel, Vault, FluxFace) now follow
the theme uniformly. GREY dither is preserved as-is in both modes.

- Toggle: Prev+Next chord → `Screen::toggleDarkTheme()` — **or** the menu **`>Theme`**
  option (Light/Dark, v1.40.0). Both force one full refresh (`_forceFullRefresh`) so the
  transition is clean and the differential shadows re-sync.
- Persistence: `g_darkTheme` is stored in NVS (v1.41.0), so the theme survives a power-off.
- The vendored `buffer()`/`bufferSize()` accessors are **no longer used** (the XOR loop is
  gone) but the patch is **kept** (do not edit vendored code).

Validated on the watch (v1.41.0): light/dark renders clean, differential FastWave works
under the theme, no ghosting.

---

## 13. API reference (`WatchyDisplay`, `Display.h`)

| Member | Role |
|---|---|
| `fastWaveformArmed` | LUT armed (set by `loadFastWaveform`) |
| `fastDiffEnabled` | differential path on partial refreshes |
| `fastDiagEnabled` (default `true`) | per-move VS dump + popcount; off in games |
| `loadFastWaveform()` | arm; returns true |
| `fastTopUpEnabled`, `topupBb`, `topupWw` | top-up on/off + depths |
| `resetTopUp()` | clear the top-up change-history ring |
| `setFastDrive(uint8_t)` | sweep drive_tp (rebuilds LUT) |
| `setFastBlockOrder(bool)`, `fastBlockSwapped()` | diagnostic: swap LUT blocks 2/3 |
| `fastDoubleDrive` | diagnostic: run the differential twice |
| `invertOutput` | negative output — **always false**; the dark theme is applied per-render via `themeBg()`/`themeFg()` (`src/Theme.h`, v1.39.0), not as a controller bit flip or a buffer XOR |

Private: `TOPUP_RING = 12`, `PLANE_BYTES = 5000`, `_topupRing/_topupMask/_topupScratch`,
`_topupPos`, `_topupAllocated`, `_fastDriveTp`, `_fastBlockSwap`, `_fastLut[153]`,
`_prevFrame/_newFrame` (shadow), `_fastDiffUsed`, `_topupAlloc/_topupPush/_topupOr/_topupBuild`,
`_writePlaneMasked`, `_captureNewFrame`, `_frameFillValue`, `_fastWriteLut`,
`_fastDifferential`, `_fastUpdateActivate`.

### Debug chords
- **Left+Select**: FastWave toggle — sets `Screen::_fastWaveEnabled` via
  `Screen::toggleFastWave()` (v1.36.0, section 10); outside the game chords. The menu
  `>FastWave` option (v1.40.0) does the same.
- **Triple chord**: `setFastBlockOrder(!…)` (swap LUT blocks 2/3).
- **Prev+Next**: dark-theme toggle — `Screen::toggleDarkTheme()` (v1.39.0, section 12).

---

## 14. Version history (FastWave)

| Version | Change |
|---|---|
| v1.22.17 | Port desync fixes (invertOutput, `_fastDriveTp`, `0x21`) |
| v1.22.18 | BB top-up 12, WW 0, drive 3 — grey disk/deformation cured |
| v1.22.19–20 | WW top-up 4 (grey trail returned) → drive 6 |
| **v1.22.21** | drive 10 + W→B/B→W counters — **validated on glass** (~152 ms/move) |
| v1.23.0–1 | Sokoban on FastWave (+ `resetTopUp()` API) |
| v1.23.2 | 240 MHz game loop + `fastDiagEnabled` gate |
| v1.23.3 | Sokoban full refresh entry/exit (grey seed fix) |
| v1.24.0 | Tetris on FastWave |
| v1.25.0 | Pong + Breakout on FastWave |
| v1.26.0 | Snake + Flappy on FastWave |
| v1.26.1 | Partial seed at entry (drop entry full refresh) |
| v1.26.2 | Snake rising-edge left/right (tap fix) |
| v1.27.0 | Bubble Level on FastWave |
| v1.27.1 | Bubble Level accel axes swap |
| **v1.36.0** | Differential watchface mode, Left+Select toggle, F badge, EXT1 latch fix |
| v1.36.1 (attempt) | Double full refresh discharge + FastWave global — **REJECTED** (double flash on game exit), reverted by `927ee7a` |
| v1.36.2 (`6eb9be4`) | F badge replaced by lightning-bolt icon (`resources::FAST_IMAGE`) |
| v1.36.3 (`fdcb24d`) | OTP fallback under inversion — works but slow (~458 ms), superseded |
| **v1.36.4** (`cafbc12`) | Invert at buffer level — differential works under inversion, fast path unconditional |
| **v1.38.0** (`78ca4b2`) | FastWave **global**: single flag (default OFF) for every partial update; per-game arming removed from the 7 loops; flag sticky across game exits |
| **v1.38.1** (`bd08dff`) | Burst SPI plane write (`SPIClass::writeBytes`) — subtle gain, kept |
| **v1.39.0** (`bff39b1`…`230d7be`) | **Light/dark theme** replaces the buffer XOR flip: `g_darkTheme` flag + `themeBg()`/`themeFg()` per-render; faces/options/12 games follow the theme |
| **v1.40.0** (`250d3b7`) | Menu toggles **`>Theme`** (Light/Dark) + **`>FastWave`** (Off/On) in the ">Yanchy…" page; Screen becomes the FastWave source of truth |
| **v1.41.0** (`6330ac9`) | Theme + FastWave **persisted in NVS** (survive power-off); `Screen::loadSettings()` at boot, `setInt` on toggle |

---

## 15. Open work / levers not yet used

- **Ghosting on game exit** — unprotected after the revert (section 11). Watch for it;
  if it returns, re-add `_PowerOff()` (fix #6) alone — one command, no visible flash.
- **FastWave ON by default** — on hold (user decision: wait).
- **`whiteDriveIsolation`** — only useful if a grey trail reappears.
- ~~**Burst SPI write**~~ — **DONE (v1.38.1, `bd08dff`)**: `_writePlaneMasked` now uses
  `SPIClass::writeBytes` (single transaction) for the plane write; top-up case XORs into
  `_topupScratch` then bursts. Subtle gain (~5-10 ms) — SPI was not the bottleneck (the
  driving waveform dominates); kept as a clean micro-optimisation.
- **Skip-if-unchanged** — Tetris/Level redraw every iteration, so ~111 ms of
  waveform runs even on a static screen (CPU/battery, no visual impact). A
  "no change → skip activate" guard would save power on static frames.
- **Windowing** — does NOT save waveform time (gate scan is full-panel) and was
  not trusted on these panels; NEW plane can be windowed freely but anything
  needing OLD ≠ NEW must go full-plane.