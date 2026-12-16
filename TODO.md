# TODO

Backlog of next steps for the Yanchy firmware. Add items as needed.

## Fastwave e-ink port: accelerate Sokoban refresh — PARKED (Sokoban on OTP)

Goal was to make Sokoban moves refresh in ~40-90 ms instead of ~458 ms, via a
**custom fast partial waveform** on the SSD1681 (port of
`bootdsc/Fastwave-Eink-Driver`). **Status: Sokoban reverted to the factory OTP
partial (0xFC) at v1.19.1 — clean, no ghost, but ~458 ms/move.** The fast
differential ghosted on this panel (leads below); the FastWave code stays in the
repo for other uses but is OFF for Sokoban.

### Bilan session 2026-08-24 (FastWave test option, circle sprite)

**Current symptom (FastWave test option, NOT Sokoban):**
- Circle sprite (SZ=24, radius 12) moves on a white background.
- Disk is **grey** (black drive WB/VSL partial), **ovalises** in direction of movement.
- STEP=4 (reduced from 8) → disk displayed entirely but grey.
- White drive (BW/VSH1) partial too — earlier: black screen → gray screen → white screen cumulatively.

**Exonerated (tested, no effect):**
- Parameters: reference VSH1=0x41/fr 0x05/drive 8 → glass stayed black. fr 100/drive 5/settle 1 (reference exact) → no change.
- Voltage: VSH1 0x41→0x4B (+15→+17V) → no change. VSL 0x32→0x3A (-15→-17V) → no change.
- Settle phase: settle_tp=0 → ghost unchanged.
- Drive time: drive_tp 5→8→14→20 → no change (disk grey at all).
- EOPT: 0x07 vs 0x22 (POR discharge scans) → 0x22 improved black→gray but never full white.
- Write path: 153 bytes, correct SPI framing, correct voltages logged at arm.
- Activate: 0x0C (rails-up 0xC0 + activate 0x0C) matches doc/reference.

**Found (progress this session):**
1. **Auto-isolation removed** → screen no longer black. The isolation test (all-BW drive) was desyncing the shadow (shadow says white, glass black). Without it, white drive works (screen white).
2. **Top-up OFF** → disk visible. The WW=12 top-up was re-driving the newly blackened disk through the white block, whitening it. **Fix for disk visibility: disable top-up** (or fix top-up to not re-drive WB pixels).
3. **STEP=4** → disk displayed entirely (less self-overlap). But still grey.

**Remaining hypotheses (for tomorrow):**
- **Black drive (WB/VSL) partial**: disk grey, ovalises. VSL=-15V or -17V, drive_tp=8, still grey. Maybe the WB block waveform is wrong, or the black drive needs a different structure.
- **Shadow/classification**: after moves, the shadow may desync (glass grey but shadow says black/white). The disk's old position may be misclassified.
- **Gate scanning / RAM window**: disk ovalises in direction of movement → asymmetric drive. Maybe the gate scanning or RAM window is not covering the disk correctly.
- **RAM LUT vs OTP LUT**: OTP whitens cleanly (Sokoban), RAM LUT doesn't. Maybe the RAM LUT's waveform structure is fundamentally different from what this panel needs.
- **EOPT latching**: 0x22 improved but didn't fully whiten. Maybe the EOPT needs a different value, or the latch is incomplete.

**Next steps (tomorrow):**
1. **Inspect the WB block waveform** — the disk is grey, so the black drive is partial. Compare the WB block's VS levels and TP with the OTP LUT's black drive.
2. **Test the top-up fix** — instead of disabling the top-up, fix it to not re-drive WB pixels. The top-up should only re-drive BW pixels (white), not WB (black).
3. **Resync the shadow after each move** — if the glass is grey but the shadow says black/white, the shadow is desynced. Add a shadow resync mechanism.
4. **Test the RAM LUT against the OTP LUT** — compare the waveforms byte-by-byte. Maybe the RAM LUT's black drive is structurally different.
5. **Consider a hybrid approach** — use the OTP LUT for the initial full refresh (clean white), then the RAM LUT for differential moves. But the OTP is slow (458 ms).
6. **Consider giving up on the RAM LUT** — if the white drive can't be made to work, the FastWave differential is not viable for this panel. Fall back to the OTP partial (458 ms) or find a different approach.

**Files to inspect tomorrow:**
- `src/Watchy/Display.cpp` — `_fastDifferential()`, `loadFastWaveform()`, `_fastWriteLut()`, `_fastUpdateActivate()`.
- `src/Watchy/wave1681.cpp` — `wave1681_build()`, the LUT builder.
- `src/Yanchy.cpp` — `runFastWaveLoop()`, the FastWave test loop.
- `/tmp/fastwave/ports_ssd1681-154_firmware_ssd1681.cpp` — reference driver.
- `/tmp/fastwave/docs_WAVEFORM-LAW.md` — waveform documentation.
- `/tmp/fastwave/docs_panels_SSD1681-1.54.md` — panel documentation.

**Current git state:** HEAD `b1d2ea1` (v1.22.16), working tree has uncommitted changes in `src/Watchy/Display.cpp` (VSH1=0x4B, VSL=0x3A, drive_tp=8) and `src/Yanchy.cpp` (STEP=4, top-up OFF, auto-isolation removed). Build sizes: RAM 24.9%, Flash 64.2%.

**Commit convention:** separate feat/docs/chore; `install.sh` bumps RELEASE in its own `chore: bump RELEASE to vX.Y.Z` commit, flashes, tags only on successful flash.

### Investigation leads (FastWave — make it fast AND clean)

The differential ghosted: the short partial drive does not complete on this panel,
old content stays grey (player trail), menu exit artifact-ridden. Tried drive 6
(v1.18.x), then drive 8 + VSH1 `0x4B`/+17 V (v1.18.5, v1.19.0) — black only
slightly darker, ghost persisted. Root cause is structural, not just drive
strength. Leads, in order of promise:

1. **Top-up `bb_tp` / `ww_tp` (most promising)** — the documented fix for clean
   continuous content. Reclassify "fresh" pixels (changed within the last N
   updates) through the OLD plane (RAM2 / 0x26) so they take extra drives, then
   age out and are never touched again. `bb_tp` reinforces black; `ww_tp`
   reinforces white (this is what fixes the player trail). **Costs ZERO waveform
   time.** `bb_mask_build()` lives in the reference's `inkvideo_154.cpp` (NOT
   ported) — must be implemented here. Needs a per-pixel change-history buffer
   (~40 KB age counter; ESP32 has 520 KB RAM).
2. **Previous-image tracking** — does the SSD1681 partial compare RAM1 vs RAM2
   (explicit 0x26 write) or an internal displayed-image record? GxEPD2 never
   writes 0x26 between OTP partials, yet its fast partial works → suggests
   internal tracking. FastWave writes both planes explicitly. Verify which the
   mode-2 LUT actually uses; a wrong "previous" misclassifies pixels → ghost.
3. **Settle phase / VCOM** — only 1 settle frame (VSS); may be too short for the
   ink to complete. VCOM `0x2C=0x08` (-0.2 V) already in place (cures DC creep).
4. **Shadow vs real glass** — the shadow assumes glass == new frame. If a drive
   is incomplete, the ghost pixel reads "unchanged" next move → never re-driven →
   ghost accumulates. The top-up (lead 1) fixes this by re-driving fresh pixels.

### Measured facts on the EXACT Watchy panel (GDEH0154D67 / SSD1681, 200x200)

Source: `bootdsc/Fastwave-Eink-Driver` → `docs/panels/SSD1681-1.54.md` (measured
on glass 2026-08-20, same controller/panel as Watchy V2).

| refresh                | frames | busy    | contrast |
|------------------------|--------|---------|----------|
| OTP `0xfc` (GxEPD2 now)| ~44    | **458 ms** | 97 |
| OTP `0x1c` (rails up)  | ~44    | 363 ms  | 97 |
| **custom drive 3, fr 0x04** | 4  | **40 ms**  | 116 |
| custom drive 8, fr 0x05 | 9     | 72 ms   | 121 (saturated) |

Custom waveform beats the OTP on **speed AND contrast**. For Sokoban (solid
graphics, not dithered photo) → **drive 3-4, fr 0x04** is the sweet spot.

### Timing law

```
group bytes = [TPA, TPB, SR_AB, TPC, TPD, SR_CD, RP]   (TP-FIRST order)
frames      = (RP+1) * ( (SR_AB+1)*(TPA+TPB) + (SR_CD+1)*(TPC+TPD) )
busy        = frames * frame_period
```
Every repeat field is **n+1** (stored 0 = run once). LUT = 153 bytes to reg `0x32`:
bytes 0..59 VS levels (5 blocks x 12 group bytes), 60..143 TP/RP/SR (12 groups x 7),
144..149 FR, 150..152 XON. Block order: 0=VCOM, 1=WW, 2=BW, 3=WB, 4=BB. The two
CHANGING classes are **3 (ends black) + 2 (ends white)**; 1/4 must stay zero or
static content gets driven (grey field).

### FR codes (measured, SSD1681 shares SSD1683 table)

`0x01`=25Hz(40.3ms) `0x09`=37.5 `0x02`=50Hz(20.2) `0x0A`=62.5 `0x03`=75 `0x0B`=87.5
**`0x04`=100Hz(10.08ms, default)** `0x0C`=112.5 `0x05`=125Hz(8.06ms). `0x06..0x08` NA.
Frame period does NOT scale with gate count; `fr` is the only lever (`0x3A`/`0x3B` vestigial).

### CRITICAL pitfalls (each cost real time or break the display)

1. **EOPT `0x3F` must be `0x07`**, not POR `0x22`. POR = +40 ms on EVERY update
   (discharge scan frames). Every stock driver pays it. One register write removes it.
2. **Activate byte `0x0C` or `0x04` only.** `0xfc`/`0x1c` carry bit b4 → **reload OTP
   LUT and discard the custom RAM LUT**. Run custom waveform with `0x0C` (display,
   mode-2 select) / `0x04` (display only), rails held up.
3. **Hold the analog rails up** (ramp once, `0x22=0xC0`+`0x20`). Per-update rail ramp
   (b6) = +91 ms; ramp down (b1+b0) = +141 ms. Never per frame.
4. **VCOM `0x2C=0x08`** (-0.2 V) — cures DC creep (short waveform darkens whole panel).
   `0x00` is NOT defined; register starts at `0x08`.
5. **First update after arming is weak** (contrast 55 vs 95): VCOM/EOPT take effect on
   the update AFTER written. Arm at boot / throw the first frame away.
6. **Voltages**: VSH1 `0x41`(+15V), VSH2 `0xA8`(+5V), VSL `0x32`(-15V) via `0x03`/`0x04`.
   ±17 V is the datasheet ceiling (more contrast, still safe); **±18 V+ = fast permanent
   damage**. Headroom `0x4B`/`0x3A` (±17V) = +13% impulse, untested.
7. **Burn-in**: driving hard/continuously stains the glass. For **occasional Sokoban**
   (a few moves/session, ≤±15-17V) risk is LOW. The « glass will stain » disclaimer is
   about video streaming (tens updates/sec for minutes), not this use.

### Files to port (downloaded to `/tmp/fastwave/`)

From `bootdsc/Fastwave-Eink-Driver` → `ports/ssd1681-154/firmware/`:
- `wave1681.h` / `wave1681.cpp` — **LUT builder** (`wave1681_build`, `wave1681_build_null`,
  `wave1681_frames`, `wave1681_defaults`). Self-contained (Arduino.h + string.h). Port to
  `src/Watchy/wave1681.{h,cpp}`.
- `ssd1681.cpp` — register-level driver reference: `EPD_WriteLut`(0x32), `EPD_WriteVoltages`
  (0x03/0x04/0x2C), `EPD_AnalogPower`(0x22=0xC0), `EPD_UpdateKick`/`EPD_Update`(0x22 seq + 0x20),
  `EPD_WriteNew`(0x24)/`EPD_WriteOld`(0x26)/`EPD_WriteOldMasked`.
- `board.h` — XIAO ESP32-S3 pins (RST1 CS2 BUSY3 DC4 SCK7 MOSI9). **Different from Watchy**
  (CS5 RES9 DC10 BUSY19, VSPI SCK18/MOSI23 @20MHz) — but driver is register-level → pin swap only.

`wave1681_defaults()` in the code: fr=0x04, drive_tp=5, settle_tp=1, reset_tp=0, rp=0,
bb_tp=10, vsh1=0x41, vsh2=0xA8, vsl=0x32, vcom=0x08. Doc says current best = drive 3
(4 frames, 40.3 ms). For Sokoban start drive_tp=3 or 4.

### Architecture facts (Yanchy side)

- `WatchyDisplay` (`src/Watchy/Display.h/.cpp`) extends `GxEPD2_EPD`. Overrides
  `_Update_Part()` (uses `0xfc`, ~457ms), `_PowerOn()` (`0xf8`), `_PowerOff()` (`0x83`),
  `_InitDisplay()`, `_transferCommand()`. Has `_startTransfer`/`_endTransfer`/`_transfer`/
  `_writeCommand`/`_writeData`/`_waitWhileBusy` (GxEPD2_EPD protected → accessible from
  WatchyDisplay). Members `_power_is_on`, `_using_partial_mode`, `_initial_write`,
  `_initial_refresh`, `_dc`, `_rst`, `_busy` accessible.
- `GxEPD2_BW::display(partial)` = `epd2.writeImage(_buffer→0x24)` + `epd2.refresh(partial)`
  + (if hasFastPartialUpdate) `epd2.writeImageAgain(_buffer→0x24)`. **`_buffer` is PRIVATE**
  in GxEPD2_BW → cannot read it directly from WatchyDisplay/Screen.
- `writeImageToPrevious` (0x26) exists in `GxEPD2_154_D67` but NOT in the EPD base nor
  WatchyDisplay. WatchyDisplay has private `_writeImage(uint8_t command, ...)` → can add a
  public method calling `_writeImage(0x26, ...)` to write the previous plane.
- `Screen::update(bool partial)` (`src/Screen.cpp`): sets `epd2.invertOutput`, `setFullWindow`,
  `fillScreen(BLACK)`, draws watchface + menu title/desc, `_display->display(partial)`. Does
  NOT powerOff/hibernate after a partial → display stays powered between moves.
- `Yanchy::runSokobanLoop()` (`src/Yanchy.cpp` ~L825-925, inside `#if YANCHY_FEATURE_GAME_SOKOBAN`):
  awake polling loop, per move calls `updateMenu()` + `_screen.update(true)` (~457ms). Pins
  RIGHT4/LEFT26/SELECT35/BACK25, chord debounce delay(30), repeat throttle 130ms.
- `Yanchy.cpp:188`: `_display.epd2.selectSPI(SPI, SPISettings(20000000, MSBFIRST, SPI_MODE0))`.
- Hardware pins (`src/defines.h`): DISPLAY_CS 5, DISPLAY_RES 9, DISPLAY_DC 10, DISPLAY_BUSY 19.

### The blocker: differential needs 2 planes, buffer is private

A true differential update (drive only changed pixels, no ghosting) needs the NEW frame
in 0x24 AND the OLD (previously displayed) frame in 0x26. GxEPD2's `_buffer` is private,
so reading it from WatchyDisplay/Screen is blocked. Options to get the old frame:
- (a) shadow-buffer maintained by re-rendering Sokoban into a buffer we control;
- (b) add a public accessor / friend hack on GxEPD2_BW (lib is vendored — avoid editing);
- (c) rely on the controller's internal displayed-image record (unverified — Fastwave writes
  both planes explicitly, suggesting 0x26 IS needed for classification).

### Proposed 2-phase plan (pending user choice)

**Phase 1 — foundation + safe diagnostic — DONE (v1.17.0, flashed + tagged):**
- Ported `wave1681.{h,cpp}` to `src/Watchy/` (commit `7e4362e`, `feat:`).
- `WatchyDisplay`: `loadFastWaveform()`, `fastUpdate()`, `fastUpdateNull()`.
- Null-LUT probe in `runSokobanLoop()` at loop start, busy logged to serial.
- **Measured on glass: `busy 10126 us` for 1 frame @ fr 0x04 (expected 10080
  us, +46 us SPI/poll overhead).** Timing law confirmed; OTP partial = 458 ms.
  Drive 3 + settle 1 = 4 frames ≈ 40 ms. Image untouched (null LUT).

**Phase 2 — real differential + gameplay — IMPLEMENTED (v1.18.0); first glass test
showed GREY ink, fixed drive 3→6 (v1.18.1), AWAITING RETEST:**
- Shadow planes via writeImage/writeImageForFullRefresh capture (GxEPD2_BW
  `_buffer` is private — the override is the clean hook, vendored lib untouched).
- `_fastDifferential()`: previous→0x26, kick 0x0C with the real LUT (drive 3,
  fr 0x04); rails raised with 0xC0 only (0xF8 carries b4 → OTP reload).
- Shadow synced after every OTP/full refresh; armed inside runSokobanLoop,
  disabled on exit. writeImageAgain no-ops after a differential.
- **First glass test (v1.18.0, drive 3):** null probe `busy 10136 us` (1 frame ✓),
  differential `busy ~40 500 us` (4 frames ✓ — timing perfect). But the photo
  shows GREY ink: white ≈142 (OK, ref 141.0) but **black ≈79 instead of 31.7** —
  black never completes. Diagnosis (docs §6b): drive 3 is tuned for SINGLE-SHOT
  transitions; gameplay is CONTINUOUS (each move re-drives changed pixels with one
  short partial drive that may not complete). Continuous content needs more drive
  (drive 4 = 118 graphics, drive 8 = video default). **Fix: drive 3→6** (7 frames,
  ~70 ms, still 6.5× faster than the 458 ms OTP partial) — commit `31c889e`,
  bumped `a477211`, **v1.18.1** flashed + tagged. Retest: expect clean black/white;
  if still soft, raise to 8 (9 frames ≈ 90 ms); if black now overshoots/darkens,
  the black top-up (bb_tp via OLD-plane reclassification) is the next lever.
- **Unverified risk: RAM bit polarity.** Fastwave docs don't state their fb
  bit convention; GxEPD2 is bit1=white / bit0=black. If moved pixels come out
  inverted, flip `invert` in the Wave1681 (one line in loadFastWaveform).
- Expected log per move: `Fast differential: busy ~70000 us` (7 frames ×
  10.08 ms). Ghosting/mis-calibration recoverable via full refresh.

**Decision made**: Phase 1 proven on hardware (busy 10126 us ≈ 1 frame @ 10.08
ms). Phase 2 implemented and flashed (v1.18.0); awaiting glass test
(polarity/ghosting tuning).

### Git state

- FastWave Phase 1: `7e4362e` + `7f4417f` → **v1.17.0** flashed + tagged.
- FastWave Phase 2 (differential): `01ed3b3`+`54336e0` → v1.18.0; drive 3→6
  `31c889e`+`a477211` → v1.18.1; VSH1 +17 V `535cf5e` → v1.18.5; drive 6→8
  `0880c03`+`19a88a4` → v1.19.0. Ghost persisted throughout.
- **Revert to OTP partial for Sokoban**: `80bd131` (fix) + `ec68d8a` → **v1.19.1**
  flashed + tagged. Clean, no ghost, ~458 ms/move. **Current state.**
- `RELEASE=v1.19.1` in platformio.ini, latest tag v1.19.1, tree clean.
- This TODO update is **docs-only** → commit `docs:` with **no bump, no flash**.
- Commit convention: separate feat/docs/chore; `install.sh` bumps RELEASE in its own
  `chore: bump RELEASE to vX.Y.Z` commit, flashes, tags only on successful flash.
- Verify `/dev/ttyACM0` before flashing; flash via `printf 'Y\n' | ./install.sh` (timeout 300);
  finish with ONE verification command (`git log --oneline -2`, `grep RELEASE= platformio.ini`,
  `git status --short`). Avoid dead code. clang-format auto-formats after edits. CRLF must stay 0.

---

## Sokoban: upgrade player sprite 8x8 -> 16x16 — DONE (v1.16.0)

Done and exceeded: 16x16 sprite (cf8b803, refined 7e62664), then 8 directional
sprites (idle/push per facing, v1.16.0). Playability follow-ups: awake loop with
repeat on all directions incl. the down chord (v1.16.1), Select move-up repeat
(v1.16.2), chord debounce so P+S undo fires reliably (v1.16.3).

## Dice Roll: animate the dice roll — DONE (v1.14.0)

Implemented in `DiceOption::onSelectButtonPressed`: 3 intermediate faces
with a zig-zag tumble offset, partial refresh per frame, landing on the
caller's redraw. `getDescription` shows "Rolling..." while animating.