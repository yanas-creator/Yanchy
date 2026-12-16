# TODO

Backlog of next steps for the Yanchy firmware. Add items as needed.

## FastWave e-ink port: accelerate Sokoban refresh — WORKING (display validated v1.22.21)

Custom fast partial waveform on the SSD1681 (port of `bootdsc/Fastwave-Eink-Driver`).
**Status: the FastWave test loop (circle sprite) is validated on glass at v1.22.21 —
disk black, trail clear, no deformation, display satisfactory.** Sokoban is still on
the factory OTP partial (0xFC, ~458 ms/move); re-enabling it on FastWave is the next step.

### Validated config (v1.22.21, FastWave test loop)

| param | value | effect |
|---|---|---|
| drive_tp | 10 (+ settle 1) = 11 frames | white drive saturates, trail clears |
| bb_tp (top-up) | 12 (ring depth) | disk black, no deformation |
| ww_tp (top-up) | 0 | weak white drive re-driven = grey, kept off |
| reset_tp | 0 | required with trail chasing |
| VSH1 / VSL | 0x4B (+17 V) / 0x3A (-17 V) | ±17 V, datasheet ceiling |
| VCOM | 0x08 (-0.2 V) | cures DC creep |
| EOPT | 0x07 | no POR discharge scan |
| activate | 0x0C | rails held up, no OTP reload (b4 absent) |
| fr | 0x04 (100 Hz, 10.08 ms/frame) | |

**Measured: busy 111 404 µs/move (11 × 10.08 ms ✓), wall ~152 ms/move**
(overhead ~41 ms: 2 plane writes byte-par-byte + top-up mask OR + diagnostics, CPU 80 MHz).
**3× faster than the OTP partial (458 ms).** Shadow diff per move: W→B 100, B→W 100 px.

### What was broken and how it was fixed (session 2026-08-25)

1. **Grey disk + deformation** = W→B transition **abandoned mid-drive**. The driver
   compares RAM1 vs RAM2; a pixel that changed once then sits still reads NEW==OLD →
   classified "unchanged" → never re-driven → parks grey (PITFALLS.md). **Fix: BB
   top-up** — `RAM2 = NEW ^ mask` re-drives every pixel that changed within the last
   `bb_tp` frames and is black now, through the black block, at zero waveform cost.
   Disk black + deformation gone (v1.22.18).
2. **Residual trail** = stalled B→W at the sprite's old position, same mechanism.
   WW top-up made it **worse** (weak to-white drive re-driven = grey, wave1681.h).
   **Fix: global drive frames** — the white drive is not compensated by top-up, so buy
   its impulse with drive_tp. Drive 3 → 6 attenuated, **drive 10 clears** (v1.22.21).
3. **invertOutput shadow desync** (fixed earlier): shadow now stores the controller
   encoding (`_captureNewFrame`), plain path writes 0x26 without re-inverting, arm-time
   seed and fill respect invertOutput.
4. **`_fastDriveTp` desync**: was hardcoded 5 while `w.drive_tp = 8` → setFastDrive()
   rebuilt at the wrong drive. Now `_fastDriveTp = w.drive_tp`.
5. **0x21 missing**: written to 0x00 (RAM_NORMAL/RAM_NORMAL) at arm, like the reference.

### Exonerated (tested, no effect) on this glass

- Drive time for the **black** disk (5→8→14→20 all grey without top-up — top-up is the fix).
- Voltages ±15→±17 V (VSH1 0x41→0x4B, VSL 0x32→0x3A) alone.
- Settle phase (settle_tp 0 vs 1), EOPT 0x07 vs 0x22, activate byte, write path framing.
- WW top-up (makes the trail worse — white drive too weak to re-drive).

### Next steps

1. **Re-enable Sokoban on FastWave** — validate on real content. Sokoban moves change
   ~100-200 px/move (box + trail), same profile as the test sprite. Drive 10 + BB top-up
   should carry it; ~152 ms/move vs 458 ms OTP.
2. **Perf overhead** — 41 ms outside the waveform. SPI burst transfer (instead of
   byte-par-byte, 2×5000 B) + CPU 240 MHz during the loop (instead of 80) could target
   ~120 ms/move.
3. **Top-up ring depth** — reference uses 24 slots / bb_tp 20; ours is 12 slots / bb 12.
   Only matters if a deeper re-drive is needed (ESP32 has RAM headroom).

### Reference facts (still valid)

**Timing law** (TP-FIRST group order):
```
group bytes = [TPA, TPB, SR_AB, TPC, TPD, SR_CD, RP]
frames      = (RP+1) * ( (SR_AB+1)*(TPA+TPB) + (SR_CD+1)*(TPC+TPD) )
busy        = frames * frame_period
```
Every repeat field is **n+1** (stored 0 = run once). LUT = 153 bytes to reg `0x32`:
bytes 0..59 VS levels (5 blocks x 12 group bytes, 2 bits/phase [7:6]=A [5:4]=B
[3:2]=C [1:0]=D), 60..143 TP/RP/SR (12 groups x 7), 144..149 FR, 150..152 XON.
Voltages NOT in the block: 0x03 VGH, 0x04 VSH1/VSH2/VSL, 0x2C VCOM, 0x3F EOPT.
Block order: 0=VCOM, 1=WW, 2=BW, 3=WB, 4=BB. Changing classes: **3 (ends black) +
2 (ends white)**; 1/4 must stay zero or static content gets driven (grey field).
Bit convention GxEPD2: **bit 1 = white, bit 0 = black**.

**FR codes** (SSD1681 shares SSD1683 table): `0x01`=25Hz(40.3ms) `0x02`=50Hz(20.2)
`0x03`=75 `0x04`=**100Hz(10.08ms, default)** `0x05`=125Hz(8.06ms) `0x09`..`0x0C` half-steps.
`0x06..0x08` NA. Frame period does NOT scale with gate count; `fr` is the only lever.

**Critical pitfalls:**
1. **EOPT `0x3F` = `0x07`**, not POR `0x22` (+40 ms every update).
2. **Activate `0x0C` or `0x04` only.** `0xfc`/`0x1c` carry b4 → reload OTP LUT, discard
   the custom RAM LUT. Re-arm after any b4 sequence.
3. **Hold analog rails up** (ramp once, `0x22=0xC0`+`0x20`). Per-update ramp = +91 ms.
4. **VCOM `0x2C=0x08`** (-0.2 V) cures DC creep. `0x00` is NOT defined.
5. **First update after arming is weak** (VCOM/EOPT latch on the next update).
6. **±18 V+ = permanent damage.** ±17 V (`0x4B`/`0x3A`) is the safe ceiling.
7. **reset_tp must be 0 with trail chasing** (re-driven pixel replays the opposite kick).
8. **NEW==OLD = no drive** — stalled transitions park grey; top-up is the fix.
9. **To-white drive lands short** at low frame counts — white re-drive (ww top-up) pulls
   the field grey/dark; keep ww_tp 0, buy white impulse with drive frames.

**Measured on the exact panel** (GDEH0154D67 / SSD1681, 200x200, ref glass):
OTP `0xfc` ~44 frames / 458 ms / contrast 97; custom drive 3 / 4 frames / 40 ms / 116;
drive 8 / 9 frames / 72 ms / 121. Custom beats OTP on speed AND contrast.

### Git state

- v1.22.17 `bb87028` fix(watch) invertOutput shadow + drive_tp sync + 0x21
- v1.22.18 `c714b61` fix(fastwave) BB top-up (stalled black transition)
- v1.22.19 `cbdf631` fix(fastwave) WW top-up=4 (trail) — **regression, reverted**
- v1.22.20 `6ab8ef6` fix(fastwave) drive 6 + WW back to 0
- v1.22.21 `d687108` fix(fastwave) drive 10 + W→B/B→W counters — **display validated**
- `RELEASE=v1.22.21`, latest tag v1.22.21.
- Commit convention: separate feat/docs/chore; `install.sh` bumps RELEASE in its own
  `chore:` commit, flashes, tags only on successful flash. Verify `/dev/ttyACM0` before
  flashing; flash via `printf 'Y\n' | ./install.sh` (timeout 300); finish with ONE
  verification command. Docs-only commits → no bump, no flash.

### Architecture facts (Yanchy side)

- `WatchyDisplay` (`src/Watchy/Display.h/.cpp`) extends `GxEPD2_EPD`. FastWave members:
  `loadFastWaveform()`, `_fastDifferential()`, `_fastWriteLut()`, `_fastUpdateActivate()`,
  `_captureNewFrame()`, `_frameFillValue()`, `_writePlaneMasked()`, top-up ring
  (`_topupAlloc/_topupPush/_topupOr/_topupBuild`), shadow `_prevFrame`/`_newFrame`.
- `wave1681.{h,cpp}` (`src/Watchy/`) — LUT builder ported from the reference
  (`wave1681_build`, `wave1681_defaults`, `wave1681_frames`).
- `Yanchy::runFastWaveLoop()` (`src/Yanchy.cpp`) — FastWave test loop (circle sprite).
  `Yanchy::runSokobanLoop()` — Sokoban, still on OTP partial.
- `Screen::update(bool partial)` sets `epd2.invertOutput`, full window, renders, displays.
- SPI 20 MHz, `Yanchy.cpp:188`. Pins (`src/defines.h`): CS 5, RES 9, DC 10, BUSY 19.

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