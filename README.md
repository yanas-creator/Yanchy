# Yanchy

**Weeks of battery. A display fast enough to play. A toolkit for every wrist.**

Yanchy is an alternative firmware for the **Watchy V2** e-ink smartwatch (ESP32) that refuses the usual trade-offs: it lasts for **weeks, not days**, its custom **FastWave** engine makes e-ink refresh fast enough for real-time games, and it packs a huge pile of genuinely useful options — medication reminders, a solar compass, a bubble level, an encrypted vault, notes, a shopping list, weather and tides, plus a dozen arcade classics.

> **Hardware**: Watchy V2 only (ESP32-D0WDQ6). Support for earlier versions is not planned.

<p align="center">
  <img src="images/photo_splash.webp" alt="Yanchy splash screen" width="240">
</p>

## Why Yanchy

- **Weeks of battery, not days.** Up to **5+ weeks** on a single 250 mAh cell. The watch deep-sleeps between interactions and wakes only on a button press, an alarm or a scheduled job — no always-on screen, no constant Wi-Fi.
- **E-ink that keeps up with you.** The custom **FastWave** engine cuts a partial refresh from ~458 ms down to **~120–152 ms**, so Snake, Pong, Breakout and Tetris animate smoothly instead of flashing full-screen.
- **One watch, a whole toolkit.** Themes, drift correction, medication reminders, solar compass, bubble level, encrypted vault, notes, a shopping list, weather, tides, step counting… and twelve games plus a dice roller.
- **Tweak it from the watch itself.** Wi-Fi, location, timezone and sleep window are configured through captive portals on the watch — no recompilation for daily settings.

## Highlights

### Battery life
Deep sleep by default, wake on demand (accelerometer double-tap, buttons, alarms, cron jobs). Integer-only math where it matters, minimal RAM/flash footprint. **5+ weeks** per charge on a 250 mAh cell.

### FastWave — fast e-ink refresh
A custom fast-differential waveform for the SSD1681 panel, with a top-up stage that clears ghost trails. Partial refreshes drop from ~458 ms to **~120–152 ms**, giving smooth, low-ghosting motion in the action games. Toggle with the Prev+Select chord or the `>FastWave` menu option (opt-in, persisted). See [FastWave](docs/FASTWAVE.md).

### Themes
A global light/dark theme. Toggle with the Next+Prev chord or the `>Theme` menu option; persisted in NVS so it survives a power-off. Every watchface, menu option and game picks its colours via `themeBg()`/`themeFg()` — even dark-by-design screens (weather, tide, vault) follow the theme.

### Clock accuracy without constant Wi-Fi
Yanchy measures the RTC quartz drift against NTP and applies a continuous correction (measurement window tunable 6 h–7 d). Time stays accurate with no constant sync. Menu options: **Drift** (start/end, live countdown), **Drift Min** (6 h–7 d), **Drift Info** (measured drift).

### Medication reminders — RemindMedic
Three slots — **Morning / Noon / Evening** — each with its own on/off flag and wake time. At the configured times the watch vibrates and shows a pill overlay. Stored in NVS and read by the alarm handler. See `>RemindMedic`.

### Solar compass
Point the watch at the sun and read your heading — a sun-position compass that needs no magnetic sensor. See `>Solar Compass`.

### Bubble level
A bubble level built on the accelerometer. See `>Level`.

### Secret vault
A text vault protected by an access code, for sensitive notes. Encrypted at rest, editable through the WiFi portal. See `>Put in Vault` / `>View Vault`.

### Notes
Keep up to ~15 KB of text on the watch. `>Put in Notes` opens a SoftAP web portal (SSID "Yanchy", http://192.168.4.1) that pre-fills the stored note; `>View Notes` renders it full-screen with lightweight Markdown (headings, **bold**, *italic*, rules), pagination and the light/dark theme.

### Shopping list
A list of items, one per line, entered through the same SoftAP portal (`>Put List`). `>View List` shows it full-screen with the active line on a grey band: Next moves down, Prev moves up (hold either to scroll smoothly), Select strikes an item off / back on. A line starting with `#` is a section header — shown inverted, starts a new page (unless it is the first line), and is skipped by the cursor (not selectable, not strikable). `>Reset List` clears every strike. Strike flags live in NVS, so they survive a power-off.

## Games — twelve classics and a dice roller

A full arcade playable with a single button: **Tetris, Pong, Snake, Breakout, Flappy Bird, 2048, Sokoban, Connect 4, Lights Out, Minesweeper, Awale (mancala) and Blackjack** — plus a **Dice roller**. The fast action games (Snake, Pong, Breakout, Flappy, Tetris, Sokoban) render through the **FastWave** fast-differential waveform for smooth, low-ghosting motion.

<p align="center">
  <img src="images/photo_game_tetris_play.webp" alt="Tetris" width="180"> &nbsp; <img src="images/photo_game_pong_play.webp" alt="Pong" width="180"> &nbsp; <img src="images/photo_game_snake_start.webp" alt="Snake" width="180">
  <br>
  <img src="images/photo_game_breakout_serve.webp" alt="Breakout" width="180"> &nbsp; <img src="images/photo_game_flappy_gameover.webp" alt="Flappy Bird" width="180"> &nbsp; <img src="images/photo_game_2048_play.webp" alt="2048" width="180">
  <br>
  <img src="images/photo_game_sokoban_play.webp" alt="Sokoban" width="180"> &nbsp; <img src="images/photo_game_connect4_play.webp" alt="Connect 4" width="180"> &nbsp; <img src="images/photo_game_lightsout_play.webp" alt="Lights Out" width="180">
  <br>
  <img src="images/photo_game_minesweeper_play.webp" alt="Minesweeper" width="180"> &nbsp; <img src="images/photo_game_awale_play.webp" alt="Awale (mancala)" width="180"> &nbsp; <img src="images/photo_game_blackjack_play.webp" alt="Blackjack" width="180">
</p>

## Watchfaces

Analog clock face, default digital face, and the Flux face — extensible, see the docs below.

<p align="center">
  <img src="images/photo_analog_face.webp" alt="Analog watchface" width="180"> &nbsp; <img src="images/photo_digital_face.webp" alt="Digital watchface" width="180"> &nbsp; <img src="images/photo_flux_face.webp" alt="Flux watchface" width="180">
</p>

## Weather & Tides

<p align="center">
  <img src="images/photo_weather_forecast.webp" alt="4-day weather forecast" width="180"> &nbsp; <img src="images/photo_tides.webp" alt="Tide clock option (Hi/Lo tides at Concarneau)" width="180">
</p>

## Menu options

| Category | Options |
|---|---|
| Time & date | NTP sync, Moon phase, Sunset/Sunrise, Solar compass, Tide clock |
| Clock accuracy | RTC drift measurement & correction: Drift (start/end, live countdown), Drift Min (6 h–7 d min duration), Drift Info (measured drift) |
| Weather | OpenWeatherMap fetch + offline cache (current conditions, 12 h and 4-day forecast) |
| Health | Step counter graph, Trip meter (speed/distance) |
| Alarms & reminders | Alarm set/clear, **RemindMedic** (Morning/Noon/Evening medication slots), countdown timer with vibration, cron-style scheduled jobs |
| QR codes | Generate vCard/Wi-Fi QR codes, view stored codes |
| Vault | Encrypted-at-rest text vault behind a key-sequence lock, editable via WiFi portal |
| Notes | ~15 KB text store with a SoftAP web portal and Markdown viewer |
| Shopping | Shopping list: SoftAP portal entry, full-screen viewer with strikethrough, `#` section headers, reset |
| Tools | Bubble level, solar compass |
| Connectivity | WiFi setup portal (WiFiManager-style), Settings portal, Reboot |
| Games | Tetris, Snake, Sokoban, Minesweeper, Lights Out, Pong, Connect 4, Game 2048, Breakout, Flappy Bird, Awale, Blackjack, Dice |

### More from the menu

<p align="center">
  <img src="images/photo_solar_compass.webp" alt="Solar compass" width="180"> &nbsp; <img src="images/photo_bubble_level.webp" alt="Bubble level" width="180"> &nbsp; <img src="images/photo_menu_timer.webp" alt="Menu: countdown timer" width="180">
  <br>
  <img src="images/photo_menu_dice.webp" alt="Menu: dice roller" width="180"> &nbsp; <img src="images/photo_menu_qrcode.webp" alt="Menu: QR code option" width="180"> &nbsp; <img src="images/photo_qrcode.webp" alt="QR code display" width="180">
  <br>
  <img src="images/photo_menu_watchface.webp" alt="Menu: watchface selection" width="180"> &nbsp; <img src="images/photo_about.webp" alt="About screen" width="180"> &nbsp; <img src="images/photo_menu_trip.webp" alt="Trip meter (speed/distance)" width="180">
  <br>
  <img src="images/photo_menu_system.webp" alt="Menu: Yanchy system options" width="180"> &nbsp; <img src="images/photo_menu_moon.webp" alt="Menu: moon phase option" width="180">
  <br>
  <img src="images/photo_menu_vault.webp" alt="Menu: vault option" width="180"> &nbsp; <img src="images/photo_menu_notes.webp" alt="Menu: notes option" width="180"> &nbsp; <img src="images/photo_menu_alarm.webp" alt="Menu: alarm option" width="180">
  <br>
  <img src="images/photo_menu_drift.webp" alt="Menu: RTC drift option" width="180">
</p>

## Installation

### Prerequisites

- [PlatformIO](https://platformio.org/) (`pio` command available)
- ImageMagick (`magick` or `convert`) and `xxd` for resource generation

### Install steps

```bash
# 1. Generate fonts/images bitmaps (creates src/resources.h)
cd resources && ./generate.sh && cd ..

# 2. Create your private config (Wi-Fi fallback, location, API key...)
cp src/defines_private.h.template src/defines_private.h
# edit it to your liking — or skip it and configure everything from the watch menu

# 3. Build & flash with the setup script (recommended)
./tools/setup.sh
```

### Using `tools/setup.sh`

The setup script lets you **select which features to compile** into your firmware, then builds and flashes it. Every feature is enabled by default; disable what you don't need to save flash space.

```bash
./tools/setup.sh                     # interactive menu (checkboxes)
./tools/setup.sh --list              # show all features and current state
./tools/setup.sh --no-games          # disable all games, then build
./tools/setup.sh --no-tetris         # disable a single game
./tools/setup.sh --no-tides --no-qr --no-vault --no-weather \
    --no-cron --no-level --no-solarcompass --no-trip --no-steps
./tools/setup.sh --reset             # re-enable everything
./tools/setup.sh --run               # build + upload to device
```

**Selectable features**: tides, QR code, vault, weather, cron jobs,
bubble level, solar compass, trip, steps graph, notes, shopping list,
FastWave, and each game individually (tetris, pong, snake, breakout, flappy,
2048, sokoban, connect4, lightsout, minesweeper, awale, blackjack).

The script writes `.pio/features_override.h` (picked up by `src/features.h`),
then runs `pio run`. No source file needs to be edited. Disabling a feature
also removes its code from the binary — disabling all games saves ~150 KB of flash.

> **Note**: the daily meteo auto-fetch on/off and time are a runtime setting
> (Weather menu > AutoFetch), not a compile flag. Disabling `--no-weather` also
> removes the auto-fetch job (it depends on `UpdateMeteoOption`). The Tides
> library is still compiled even when the tide option is disabled (PlatformIO
> `lib_deps` limitation).

### Manual build & flash

If you prefer not to use the setup script:

```bash
# Build
pio run

# Flash (or use ./flash)
pio run --target upload -e esp32dev
```

Most settings (Wi-Fi credentials, GPS location, timezone, sleep window, OpenWeatherMap key) can be configured directly from the watch: **Menu → Yanchy → WiFi Setup / Settings**. The `defines_private.h` file only provides fallback values.

## Documentation

- [Documentation index](docs/Index.md) — start here, links to everything below
- [Code structure](docs/Code_structure.md) — architecture overview
- [Adding a watchface](docs/Adding_watchface.md)
- [Adding a menu option](docs/Adding_option.md)
- [Resources & naming conventions](docs/Resources.md)
- [Features in detail](docs/Features.md)
- [FastWave](docs/FASTWAVE.md) — the fast-differential e-ink waveform and its test tool
- [Performance & power plan](docs/Performance_Plan.md) — optimization lots by impact/risk
- [Power consumption audit](docs/Power_Audit.md) — code analysis + datasheet estimates

## Contributing

Bug reports, feature requests and pull requests are welcome. Please keep code comments in English (see [AGENTS.md](AGENTS.md)).

## License

Yanchy is released under the [GPLv3](COPYING).

## Acknowledgements

Derived from [TinyWatchy](https://github.com/Michal-Szczepaniak/TinyWatchy) (GPLv3), which incorporates parts of the original [Watchy firmware](https://github.com/sqfmi/Watchy/) (MIT) and the Bosch BMA423 driver.