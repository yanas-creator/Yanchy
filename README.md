# Yanchy

Yanchy is an alternative firmware for the **Watchy V2** e-ink smartwatch (ESP32), designed with a focus on power efficiency, simplicity and functionality. It aims to provide a lightweight yet powerful experience for users who prioritize extended battery life and a straightforward user interface.

> **Hardware**: Watchy V2 only (ESP32-D0WDQ6). Support for earlier versions is not planned.

<p align="center">
  <img src="images/photo_splash.png" alt="Yanchy splash screen" width="240">
</p>

## Features

- **Power Efficiency** — up to 5+ weeks of battery life on a 250 mAh cell. The watch deep-sleeps between interactions and wakes only on button presses, alarms or scheduled jobs.
- **Simple UI** — one button-driven menu (Prev / Select / Next / Back) with an e-ink face that stays readable at a glance.
- **Customization** — Wi-Fi, location, timezone and sleep window are configured from the watch itself through captive portals; no recompilation needed for daily settings.
- **Low Resource Consumption** — minimal RAM/flash footprint, integer-only math where it matters.

## What's inside

### Watchfaces
Analog clock face, default digital face, and more (extensible — see the docs below).

<p align="center">
  <img src="images/watchface_analog.png" alt="Analog watchface" width="180"> &nbsp; <img src="images/watchface_digital.png" alt="Digital watchface" width="180">
</p>

### Games
Tetris, Pong, Snake, Flappy Bird, 2048, Sokoban and more — all playable with a single button.

<p align="center">
  <img src="images/game_tetris.png" alt="Tetris" width="180"> &nbsp; <img src="images/game_pong.png" alt="Pong" width="180"> &nbsp; <img src="images/game_snake.png" alt="Snake" width="180">
  <br>
  <img src="images/game_flappy_bird.png" alt="Flappy Bird" width="180"> &nbsp; <img src="images/game_2048.png" alt="2048" width="180"> &nbsp; <img src="images/game_sokoban.png" alt="Sokoban" width="180">
  <br>
  <img src="images/game_breakout.png" alt="Breakout" width="180"> &nbsp; <img src="images/game_connect4.png" alt="Connect 4" width="180"> &nbsp; <img src="images/game_lights_out.png" alt="Lights Out" width="180">
  <br>
  <img src="images/game_minesweeper.png" alt="Minesweeper" width="180">
</p>

### Weather & Tides
<p align="center">
  <img src="images/weather_forecast.png" alt="4-day weather forecast" width="180"> &nbsp; <img src="images/tides.png" alt="Tide clock option (Hi/Lo tides at Concarneau)" width="180">
</p>

### Menu options
| Category | Options |
|---|---|
| Time & date | NTP sync, Moon phase, Sunset/Sunrise, Solar compass, Tide clock |
| Weather | OpenWeatherMap fetch + offline cache (current conditions, 12 h and 4-day forecast) |
| Health | Step counter graph, Trip meter (speed/distance) |
| Alarms & timers | Alarm set/clear, Countdown timer with vibration, Cron-style scheduled jobs |
| QR codes | Generate vCard/Wi-Fi QR codes, view stored codes |
| Vault | Encrypted-at-rest text vault behind a key-sequence lock, editable via WiFi portal |
| Connectivity | WiFi setup portal (WiFiManager-style), Settings portal, Reboot |
| Games | Tetris, Snake, Sokoban, Minesweeper, Lights Out, Pong, Connect 4, Game 2048, Breakout, Flappy Bird, Dice |

### More from the menu
<p align="center">
  <img src="images/trip_meter.png" alt="Trip meter (speed/distance)" width="180"> &nbsp; <img src="images/level.png" alt="Bubble Level" width="180">
</p>

## Photos

Real shots of the firmware running on a Watchy V2.

### Watchfaces & menus
<p align="center">
  <img src="images/photo_digital_face.png" alt="Digital watchface" width="180"> &nbsp; <img src="images/photo_analog_face.png" alt="Analog watchface" width="180">
  <br>
  <img src="images/photo_menu_system.png" alt="Menu: Yanchy system options" width="180"> &nbsp; <img src="images/photo_menu_moon.png" alt="Menu: moon phase option" width="180"> &nbsp; <img src="images/photo_menu_trip.png" alt="Menu: trip meter option" width="180">
</p>

### Games
<p align="center">
  <img src="images/photo_game_tetris_play.png" alt="Tetris in action" width="180"> &nbsp; <img src="images/photo_game_pong_play.png" alt="Pong in action" width="180"> &nbsp; <img src="images/photo_game_snake_start.png" alt="Snake start screen" width="180">
  <br>
  <img src="images/photo_game_breakout_serve.png" alt="Breakout serve screen" width="180"> &nbsp; <img src="images/photo_game_flappy_gameover.png" alt="Flappy Bird game over" width="180"> &nbsp; <img src="images/photo_game_2048_play.png" alt="2048 in action" width="180">
  <br>
  <img src="images/photo_game_sokoban_play.png" alt="Sokoban in action" width="180"> &nbsp; <img src="images/photo_game_connect4_play.png" alt="Connect 4 in action" width="180"> &nbsp; <img src="images/photo_game_lightsout_play.png" alt="Lights Out in action" width="180">
  <br>
  <img src="images/photo_game_minesweeper_play.png" alt="Minesweeper in action" width="180">
</p>

### Options
<p align="center">
  <img src="images/photo_weather_forecast.png" alt="Weather forecast screen" width="180"> &nbsp; <img src="images/photo_tides.png" alt="Tide clock (Hi/Lo tides at Concarneau)" width="180"> &nbsp; <img src="images/photo_solar_compass.png" alt="Solar compass option" width="180">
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
./tools/setup.sh --no-tides --no-qr --no-vault --no-meteo \
    --no-cron --no-level --no-solarcompass --no-trip --no-steps
./tools/setup.sh --reset             # re-enable everything
./tools/setup.sh --run               # build + upload to device
```

**Selectable features**: tides, QR code, vault, weather (meteo), cron jobs,
bubble level, solar compass, trip, steps graph, and each game individually
(tetris, pong, snake, breakout, flappy, 2048, sokoban, connect4, lightsout,
minesweeper).

The script writes `.pio/features_override.h` (picked up by `src/features.h`),
then runs `pio run`. No source file needs to be edited. Disabling a feature
also removes its code from the binary — disabling all games saves ~150 KB of flash.

> **Note**: disabling `--no-meteo` also removes the meteo cron job (it depends
> on `UpdateMeteoOption`). The Tides library is still compiled even when the
> tide option is disabled (PlatformIO `lib_deps` limitation).

### Manual build & flash

If you prefer not to use the setup script:

```bash
# Build
pio run

# Flash (or use ./install.sh)
pio run --target upload -e esp32dev
```

Most settings (Wi-Fi credentials, GPS location, timezone, sleep window, OpenWeatherMap key) can be configured directly from the watch: **Menu → Yanchy → WiFi Setup / Settings**. The `defines_private.h` file only provides fallback values.

## Documentation

- [Code structure](docs/Code_structure.md) — architecture overview
- [Adding a watchface](docs/Adding_watchface.md)
- [Adding a menu option](docs/Adding_option.md)
- [Resources & naming conventions](docs/Resources.md)
- [Features in detail](docs/Features.md)

## Contributing

Bug reports, feature requests and pull requests are welcome. Please keep code comments in English (see [AGENTS.md](AGENTS.md)).

## License

Yanchy is released under the [GPLv3](COPYING).

## Acknowledgements

Derived from [TinyWatchy](https://github.com/Michal-Szczepaniak/TinyWatchy) (GPLv3), which incorporates parts of the original [Watchy firmware](https://github.com/sqfmi/Watchy/) (MIT) and the Bosch BMA423 driver.
