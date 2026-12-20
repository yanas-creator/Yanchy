# Changelog

All notable changes to Yanchy firmware. Format based on
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), versions follow
[Semantic Versioning](https://semver.org/spec/v2.0.0.html) (see `AGENTS.md` → Versioning).

Every entry below is a git tag that marks firmware flashed to a watch.
Versions `v1.18.2`, `v1.18.3` and `v1.23.0` were bumped but never tagged;
their changes are folded into the next tagged release.

## [1.59.0] - 2026-12-20

### Added
- OpenWeatherMap API key is now a setting: it is entered through the Settings
  portal (Menu > Yanchy > Settings, SoftAP "Yanchy") and stored in NVS, instead
  of a compile-time `#define OPENWEATHERMAP_API_KEY` in `defines_private.h`
  (`89c360c`). The portal field is a password input and is never pre-filled;
  leaving it blank keeps the currently stored key, and "Reset to defaults"
  clears it. `UpdateMeteoOption::fetchAndSave()` reads the key at runtime, so
  both the manual fetch and the daily weather cron use it.

## [1.58.1] - 2026-12-20

### Fixed
- The full-screen About and QR-code views now survive deep sleep: their `_active`
  flag is `RTC_DATA_ATTR` (same pattern as Meteo/Tide/SolarCompass), so a
  screenshot capture taken on the capture wake renders the view instead of the
  default watchface (`3523b9d`).

## [1.58.0] - 2026-12-20

### Added
- In-game screenshot capture: holding Back+Select for 2 s inside any real-time
  game loop (Snake, Vault, Pong, Breakout, Flappy, BubbleLevel, Tetris, Sokoban)
  and the FastWave tuning app dumps the framebuffer, and the game keeps running
  afterwards (`1cf1f6d`). Turn-based games already worked (one wake per move).
  Shared detection/dump helper in `src/CaptureChord.h`; Snake/Tetris refresh
  their delta-time anchor so the hold does not jump gravity.

## [1.57.1] - 2026-12-20

### Fixed
- Capture mode: exit right after a dump so the watch is responsive again — it
  previously stayed awake ignoring every button but Back until a tap or the
  2-minute timeout. PC script now defaults to native 200×200 (`ca57f19`).

## [1.57.0] - 2026-12-20

### Added
- Serial framebuffer screenshot capture: hold Back+Select for 2 s to enter
  capture mode, send `S` to dump the 200×200 1-bit framebuffer as base64
  (BEGIN_BMP/END_BMP markers); `tools/screenshot_capture.py` rebuilds the PNG
  with `--invert`/`--flip-h` (`dc0d865`).
- Host screenshot harness (`tools/screenshot/`) rendering the watchfaces to PNG
  for visual review without flashing the watch (`83920da`).

## [1.56.3] - 2026-12-20

### Fixed
- RemindMedic: reorder the edit display to `<letter> <ON/OFF> <HH:MM>` and hide
  the time when the slot is disabled; the `>` cursor sits in front of the active
  field and skips the time fields of disabled slots (`c070116`).

## [1.56.2] - 2026-12-20

### Fixed
- Battery: map the usable range 3.6 V (empty) → 4.2 V (full) onto 0–100 %,
  so 100 % now reads at 4.2 V instead of 4.1 V (`6c506ed`).

## [1.56.1] - 2026-12-20

### Changed
- Alarm: static `bell_ring` image (96×96); the ringing animation is dropped.
  The alarm loop now only polls for a button press (`adf9620`).
- Docs: `tools/resources.sh` interactive menu, Latin-1 picker, Notes/Vault
  portal (`71b8a9e`).

## [1.56.0] - 2026-12-20

### Added
- Notes: the Put-in-Notes SoftAP portal textarea is pre-filled with the
  current note (`8c8efc4`).
- `tools/resources.sh`: interactive TUI menu (`-i`), Latin-1 font picker,
  numeric sort of font-size directories, `[Latin-1]`/`[ascii]` marks in
  `--list` (`5962669`, `14ea6ad`, `9692a51`, `df604bb`).

### Changed
- Resources: generation consolidated into `tools/resources.sh` (`4bdc6b3`);
  `ext_fonts.txt` versioned (`3423546`); duplicate 8bitOperator TTFs dropped
  (`faf5e3a`); nested TinyWatchy copy and stale backup removed (`1b6e7b2`).
- `Bugs.log` marked as archived (historical, no active backlog) (`51c36ef`).

### Fixed
- Games: compact Connect4 labels, trimmed Lights Out banner (`8fe1641`).

## [1.55.0] - 2026-12-19

### Changed
- Storage: NVS enlarged to 128 KB with a factory partition layout (no OTA).

## [1.54.1] - 2026-12-19

### Fixed
- Storage: NVS enlarged to 128 KB for large Vault/Notes blobs. The earlier
  revert of the 128 KB change was itself reverted; the enlargement stands.

## [1.54.0] - 2026-12-19

### Added
- Notes/Vault: blob storage up to 15 KB; SELECT theme toggle on Notes.

## [1.53.2] - 2026-12-19

### Fixed
- Vault: text limit raised to 3900 bytes (NVS string max is 4000).

## [1.53.1] - 2026-12-19

### Fixed
- Vault: UTF-8 charset declared in the portal so accents are captured.

## [1.53.0] - 2026-12-19

### Added
- Fonts: Notes/Vault Roboto fonts extended to Latin-1 so accents render.
- Menu: Notes option added — a Vault clone without an access code.

## [1.52.0] - 2026-12-19

### Added
- Alarm: RemindMedic mirrors `AlarmSetOption` coarse/fine time entry.

## [1.51.0] - 2026-12-19

### Added
- Alarm: digit-by-digit time entry for RemindMedic slots.

## [1.50.2] - 2026-12-19

### Fixed
- Alarm: medication minutes step by 5 for faster time entry.

## [1.50.1] - 2026-12-19

### Fixed
- Alarm: the classic alarm wins over a same-time medication slot.

## [1.50.0] - 2026-12-19

### Added
- Alarm: RemindMedic wake times configurable per slot.

## [1.49.1] - 2026-12-19

### Fixed
- Alarm: only the pill is shown in the medication overlay (M/N/E letter dropped).

## [1.49.0] - 2026-12-19

### Added
- Alarm: RemindMedic medication reminder option.

### Removed
- Unused `bell_ring.png` removed from resources.

## [1.48.0] - 2026-12-19

### Removed
- UwUFace watchface removed.

## [1.47.2] - 2026-12-19

### Fixed
- Moon: icon kept identical in dark mode, text-coloured ring added.

## [1.47.1] - 2026-12-19

### Fixed
- Alarm: the alarm window is erased on button press with a full refresh.

## [1.47.0] - 2026-12-19

### Added
- Alarm: bell animation loops until a button is pressed.

## [1.46.0] - 2026-12-19

### Added
- Alarm: ringing bell image (124×124, 10px padding) replaces the ALARM text.

## [1.45.0] - 2026-12-19

### Added
- Alarm: alarm window matches the menu box style (194×72, 1px inset frame,
  centred).

## [1.44.0] - 2026-12-19

### Added
- Alarm: an ALARM window is shown on screen when the user alarm rings.

## [1.43.0] - 2026-12-19

### Added
- Games: top banner for Tetris/Pong/Snake/Breakout, 26px header everywhere.

## [1.42.0] - 2026-12-19

### Added
- Games: unified black/white banner, FastWave badge zone reserved.

## [1.41.1] - 2026-12-18

### Fixed
- Drift: "Select to save drift" shown once the measurement duration passes.

### Changed
- Menu: page 1 reordered — reboot after the Theme/FastWave toggles.
- Docs: session handoff, Features + Code_structure (theme, FastWave, toggles).

## [1.41.0] - 2026-12-18

### Added
- Theme: dark theme and FastWave persist in NVS (survive power-off).

## [1.40.0] - 2026-12-18

### Added
- Menu: Theme + FastWave off/on toggles in the Yanchy submenu.

## [1.39.0] - 2026-12-18

### Added
- Theme: games, options, faces and menu follow the theme (lots 2–4).
- Theme: global light/dark flag replaces the brute-force negative mode.

## [1.38.1] - 2026-12-18

### Changed
- Display: burst SPI plane write in `_writePlaneMasked` (backlog #4).
- Lib: GxEPD2 vendored into `lib/` (patched `buffer()`/`bufferSize()`).

## [1.38.0] - 2026-12-18

### Added
- FastWave: global flag, per-game arming removed.

### Fixed
- Watchy: `bma4.c` ASIC regs initialized to silence `-Wmaybe-uninitialized`
  (one-off vendor exception).
- Build: `src/` compiler warnings eliminated, suppression scoped to libs via
  `build_src_flags`.

## [1.37.1] - 2026-12-18

### Fixed
- Menu: 1px white frame around the FluxFace menu box.

## [1.37.0] - 2026-12-18

### Added
- Menu: dark menu theme via fg/bg params in `drawMenuEntry`.
- FastWave: differential watchface mode, Left+Select toggle, lightning-bolt
  badge (replaces the F badge).

### Fixed
- FastWave: invert at buffer level; differential works under inversion;
  bypass differential under `invertOutput`, fall back to OTP.
- Build: two build warnings silenced.

### Removed
- Dead code removed (unused methods, macros, YGAME shims).

## [1.35.0] - 2026-12-17

### Added
- Build: selectable meteo/weather cron job (`YANCHY_FEATURE_CRON_METEO`).
- Setup: cascade cronmeteo disable when weather is disabled.

### Changed
- Features: `meteo` renamed to `weather`.
- Docs: README links (index, performance plan, power + resources audits,
  FastWave); Power_Audit.md translated to English; RTC drift documented.

## [1.34.1] - 2026-12-16

### Fixed
- Drift: seconds/day displayed correctly.

## [1.34.0] - 2026-12-16

### Added
- Drift: configurable minimum measurement duration (Drift Min option, 6h–7d).

## [1.33.2] - 2026-12-16

### Fixed
- Drift: countdown shows minutes under 1h; keep-measuring message unstuck.

## [1.33.1] - 2026-12-16

### Fixed
- Flappy: wings beat up/down only while flapping, medium at rest.

## [1.33.0] - 2026-12-16

### Added
- Flappy: bird drawn with flap sprites (up/mid/down wing cycle).

## [1.32.0] - 2026-12-16

### Added
- Flappy: beat wings only on flap press.

## [1.32.1] – [1.32.11] - 2026-12-16

### Fixed
- Flappy: wing-beat iteration — single beat per press, visible amplitude,
  faster cycle, sprite-like cycle, triangular pivoting wing, rounded-rect
  bird redesign, bigger bird, one cycle per flap, wings beat while held,
  wider protruding wing.

## [1.31.0] - 2026-12-16

### Added
- Flappy: animate the bird's wing flap.

## [1.30.0] - 2026-12-16

### Added
- Flappy: top banner with score, like the other games.

## [1.29.2] - 2026-12-16

### Fixed
- Flappy: reduced gravity so it is playable.

## [1.29.1] - 2026-12-16

### Fixed
- Breakout: damaged tough-brick crack made visible.

## [1.29.0] - 2026-12-16

### Added
- Breakout: grey 2-hit bricks.

## [1.28.0] - 2026-12-16

### Added
- Breakout: hidden power-up bonuses behind bricks.
- Docs: `docs/FASTWAVE.md` — full FastWave write-up.

## [1.27.1] - 2026-12-16

### Fixed
- Level: accel axes swapped — tilt up/down moved the bubble left/right.

## [1.27.0] - 2026-12-16

### Added
- Level: bubble level on the FastWave differential.

## [1.26.2] - 2026-12-16

### Fixed
- Snake: rising-edge + latch for left/right instead of repeat-while-held.

## [1.26.1] - 2026-12-16

### Changed
- Games: partial seed at FastWave entry instead of a full refresh.

## [1.26.0] - 2026-12-16

### Added
- Snake, Flappy: run on the FastWave differential.

## [1.25.0] - 2026-12-16

### Added
- Pong, Breakout: run on the FastWave differential.

## [1.24.0] - 2026-12-16

### Added
- Tetris: run on the FastWave differential.

## [1.23.3] - 2026-12-16

### Fixed
- Sokoban: full OTP refresh on entry and exit.

## [1.23.2] - 2026-12-16

### Changed
- Sokoban: 240 MHz game loop, skip per-move serial diagnostics.

## [1.23.1] - 2026-12-16

_Folds in untagged `v1.23.0`._

### Added
- Sokoban: run moves on the FastWave differential (~152 ms/move vs 458 ms OTP).

## [1.22.0] - 2026-12-15

### Added
- FastWave: drive sweep (chord cycles 8/4/2/6).

## [1.22.1] – [1.22.21] - 2026-12-15/16

### Fixed
- FastWave: extensive ghosting/white-drive tuning — drive 6 default + top-up,
  deepened top-up ring, fr 50 Hz, RAM LUT re-arm per cycle, BB top-up for the
  stalled black transition, shallow WW top-up, drive 6/10 for the white trail,
  W→B / B→W pixel counters; chord debounce so Left+Select doesn't fire a stray
  left move.

### Changed
- `v1.22.4` – `v1.22.10`: release flashes, no code change.
- Diagnostics: double differential, top-up WW full ring, VSH1 back to POR,
  white-drive isolation test, circle-sprite test loop.

## [1.21.0] - 2026-12-15

### Added
- Display: top-up ghost-fix mechanism, tested via FastWave.

## [1.20.0] - 2026-12-15

### Added
- Menu: FastWave test option (sprite + frame rate).

### Changed
- FastWave parked — Sokoban on OTP; investigation leads recorded.

## [1.19.1] - 2026-12-15

### Fixed
- Sokoban: use factory OTP partial instead of fast differential — ghost-free.

## [1.19.0] - 2026-12-15

### Added
- Display: FastWave drive 6 → 8 frames — saturated contrast, true black/white.

## [1.18.5] - 2026-12-15

### Fixed
- Display: FastWave VSH1 +15V → +17V — to-white drive lands short, grey ghosts.

## [1.18.4] - 2026-12-15

_Folds in untagged `v1.18.2` and `v1.18.3` (release flashes)._

### Fixed
- Display: FastWave ghosting on intro→board transition — shadow clobbered by
  the initial clear.

## [1.18.1] - 2026-12-15

### Fixed
- Display: FastWave Sokoban drive 3 → 6 — grey ink on continuous updates.

## [1.18.0] - 2026-12-15

### Added
- Display: FastWave phase 2 — differential Sokoban refresh via shadow planes.

## [1.17.0] - 2026-12-15

### Added
- Display: FastWave phase 1 — port SSD1681 waveform builder, arm custom RAM
  LUT, null-LUT timing probe in Sokoban.

## [1.16.3] - 2026-12-15

### Fixed
- Sokoban: chord debounce so P+S undo fires instead of a stray left move.

## [1.16.2] - 2026-12-15

### Fixed
- Sokoban: repeat move-up while Select held during play.

## [1.16.1] - 2026-12-15

### Fixed
- Sokoban: awake polling loop so every direction (incl. down chord) repeats
  while held.

## [1.16.0] - 2026-12-15

### Added
- Sokoban: directional worker sprites with idle/push poses.

## [1.15.2] - 2026-12-15

### Fixed
- Menu: refresh per step during hold scroll for visible feedback.

## [1.15.1] - 2026-12-15

### Fixed
- Menu: scroll index without per-step refresh, refresh once on release.

## [1.15.0] - 2026-12-15

### Added
- Menu: hold NEXT/PREV to scroll options with acceleration.

## [1.14.4] - 2026-12-15

### Added
- Sokoban: refine 16×16 worker sprite.

### Changed
- Resources: Oxanium 6pt font sources added; dice menu position tweaked.

## [1.14.3] - 2026-12-15

### Added
- Sokoban: 16×16 player sprite with finer detail.

## [1.14.2] - 2026-12-15

_Release flash, no code change._

## [1.14.1] - 2026-12-15

### Added
- Dice: flat die-roll animation with random faces.

## [1.14.0] - 2026-12-15

### Added
- Dice: animate the dice roll on Select.

## [1.13.3] - 2026-12-15

### Changed
- Sokoban: player sprite modeled on the elf character.

## [1.13.2] - 2026-12-14

### Fixed
- Sokoban: worker sprite v2 (full-width brim, thick legs).

## [1.13.1] - 2026-12-14

### Fixed
- Sokoban: worker sprite as 8×8 pixel-art bitmap (cap, face, arms, legs).

## [1.13.0] - 2026-12-14

### Added
- Sokoban: 18 new harder levels + worker player sprite.

## [1.12.0] - 2026-12-14

### Changed
- Revert "feat(flux): outline digits" and "feat(flux): thicker outline".

## [1.11.0] - 2026-12-14

### Added
- Flux: thicker outline (±2px, 24 offsets).

## [1.10.0] - 2026-12-14

### Added
- Flux: outline digits (white outline, black core).

## [1.9.1] - 2026-12-14

### Fixed
- Flux: `drawTime` sets text color on GreyStyle, not `_display`.
- Menu: Dice Roll clears its area and drops the double screen refresh.

## [1.9.0] - 2026-12-14

### Added
- Flux: FluxFace text uses Oxanium instead of Roboto Condensed; bold text uses
  Oxanium Bold; top/bottom swap every refresh, left/right every other.
- Resources: Oxanium font family sources added.

## [1.8.5] - 2026-12-14

### Added
- Flux: columns swap narrow/wide styles on every refresh; columns use
  pre-scaled fonts (left 75%, right 125%); digits rescaled horizontally;
  alternates top/bottom and left/right swaps on refreshes.

### Fixed
- Flux: narrow the crushed Condensed digits (base sx 1.45 → 1.25); lower date
  band text (y 18 → 22).

### Removed
- `APPEND_SYSTEM.md` removed (redundant with the pi-caveman extension).

## [1.8.4] - 2026-12-14

### Changed
- Flux screen corrected.

## [1.8.3] - 2026-12-14

_Release flash, no code change._

## [1.8.2] - 2026-12-14

### Fixed
- Menu: use `PRIu32` for the uint32_t drift value in DriftOption log.

## [1.8.1] - 2026-12-14

### Added
- Flux: menu draws option graphics like DefaultFace/AnalogFace; Flux swaps
  digit sizes instead of columns on each refresh; digit columns swap on every
  refresh; steps fill covers the whole screen + alarm bell; invert Flux colors
  (dark background, light ink); grey zone becomes a steps progress bar;
  rework with stretched Roboto Flex digits; date band at the top reflecting
  battery level; digits at 56pt/52pt packed toward the center; condensed font
  shorter and narrow; staggered 2×2 layout; Roboto Flex digits-only fonts for
  the snap effect.

### Fixed
- Flux: drop `RTC_DATA_ATTR` from `FluxFace::_swapSizes`; alarm bell drawn in
  white on the dark background; digit fonts regenerated (shorter, no horizontal
  stretch); date band text in white, band 24px tall; hour units digit lowered;
  snap effect via two font sizes / alternating digit sizes; matches reference
  (dark digits on light background).

### Changed
- Flux: digits switched to Oxanium; font resources reorganized; digit fonts
  regenerated.

## [1.8.0] - 2026-12-13

### Added
- Faces: Flux face with stacked giant digits (hours over minutes);
  Flux-inspired watchface added.

## [1.7.3] - 2026-12-13

### Fixed
- Install: strip the leading `v` from RELEASE before parsing version parts.
- Menu: French log message translated to English (convention).

### Changed
- Perf: remove unnecessary String allocations, use `std::string` in helpers.

## [1.7.2] - 2026-12-13

### Added
- Install: automated release workflow (bump + commit + flash + tag), bump type
  auto-detected from the last commit (conventional commits).
- Perf (power audit leads): BMA423 LOW_POWER_MODE @ 50 Hz (lead 1); WiFi tx
  power 15 dBm + modem sleep (lead 2).

### Fixed
- WiFi: tx power reverted to 19.5 dBm (15 dBm fails on hardware).
- Static analysis: cppcheck findings in core code.

### Changed
- Menu: lazy instantiation of options (lot 4c, `742b00c`); the 'Menu / Select
  option' header item removed.
- Perf: remove unused temperature read (dead code).
- Docs: install.sh workflow + changelog; power consumption audit; perf lot 4
  marked done.

## [1.7.0] - 2026-12-12

### Added
- Menu: compile-time feature selection (`tools/setup.sh`, renamed from
  `select_features.sh`); photos in README.
- Build: versioning policy (SemVer + git tags) and `CHANGELOG.md` added.

### Fixed
- Log: `getCpuFrequencyMhz()` cast to `int` for the `%d` format specifier
  (pre-existing `-Wformat` warnings).
- Setup: help footer restored below the menu.

### Changed
- Menu: lot 4a virtual game hooks in `AbstractOption`; lot 4b eager option
  registry + virtual game dispatch; lot 4b-3 `Menu.h` include cycle broken.
- Perf: lot 1+2 power optimizations (CPU freq, log gating, NVS alarm size,
  busy callback); lot 3 resources cleanup (45 unused TTFs + 4 unused PNGs
  removed); images converted to WebP (5.6 MB → 540 KB, −90%).
- Style: image contrast increased (+30); game screens unified (consistent
  banner font and preview layout).
- Docs: README rewritten (feature list, setup guide, screenshots gallery);
  AGENTS.md Execution & Stop Rules; perf lot 2/3 audits.

### Removed
- Vendored `get-platformio.py` installer script; `src.zip` archive containing
  private credentials; v3 backup script.

## [1.6.0] - 2026-12-07

### Changed
- All code comments translated to English.

### Fixed
- Flappy: pipe recycling fixed (spacing was drifting).

## [1.5.5] - 2026-12-07

### Added
- Global WIP commit: games, weather, fonts and configuration.

### Fixed
- Date/time coherence (RTC/NTP/ESP32); `Yanchy.cpp` cleanup.

### Removed
- Unnecessary files removed.

## [1.5.4] - 2026-11-15

### Added
- Initial commit: Watchy V2 firmware derived from TinyWatchy.