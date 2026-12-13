# Changelog

All notable changes to Yanchy firmware. Format based on
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), versions follow
[Semantic Versioning](https://semver.org/spec/v2.0.0.html) (see `AGENTS.md` → Versioning).

## [Unreleased]

### Changed
- Menu: lazy instantiation of options (lot 4c, commit `742b00c`): each menu
  entry stores a factory + a lazy `unique_ptr`; the option object is created
  on first access. Boot only builds the factories; the ~45 option objects are
  created when the user reaches them. `RTC_DATA_ATTR` game state untouched.
- `install.sh`: automated release workflow — detects the bump from the last
  commit (conventional commits), bumps `RELEASE`, commits, flashes, tags.

## [1.7.2] - 2026-12-13

### Changed
- Menu: lazy instantiation of options (lot 4c, commit `742b00c`).

## [1.7.1] - 2026-12-13

### Fixed
- WiFi: tx power reverted to 19.5 dBm (15 dBm failed on hardware,
  commit `f2da0b7`). Modem sleep (`setSleep(true)`) kept.

## [1.7.0] - 2026-12-12

### Changed
- Menu: eager option registry (`std::vector<std::unique_ptr<AbstractOption>>`
  built by `buildMenu()`) replaces ~48 typed member options and the static
  `_pages[8]` array (lot 4b-1/2, commit `54bd422`).
- Menu: `tick()` / `onPrevNextPressed()` / `onSelectChord()` now drive games
  through the `AbstractOption` virtuals added in lot 4a.
- Menu: `Menu.h` include cycle broken — option headers moved to `Menu.cpp`
  and `Yanchy.cpp` (lot 4b-3).

### Fixed
- `getCpuFrequencyMhz()` cast to `int` for `%d` format specifiers (9×,
  pre-existing `-Wformat` warnings, commit `8fa9007`).

## [1.6.0] - 2026-12-07

### Changed
- All code comments translated to English (commit `9b8bf06`).

## [1.5.5] - 2026-12-07

### Added
- Games (Tetris, Pong, Snake, Breakout, Flappy, 2048, Sokoban, Connect4,
  LightsOut, Minesweeper, Awale, Blackjack), weather (OpenWeatherMap),
  fonts and configuration WIP (commit `85fb077`).

## [1.5.4] - 2026-11-15

### Added
- Initial commit: Watchy V2 firmware derived from TinyWatchy (commit `e8ddfd0`).
