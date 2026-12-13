# Performance & Power Consumption Plan

Analysis of optimization opportunities for Yanchy firmware, ordered by
impact/risk ratio. Each lot is verified with `pio run` + hardware test
before moving to the next.

## Current State

**Already good:**
- Deep sleep architecture between interactions (main consumer eliminated)
- `WiFi.persistent(false)` + `setAutoReconnect(false)` + `WIFI_OFF` after use
- `-Ofast` already enabled in `platformio.ini`
- GPIOs set to `INPUT` before deep sleep (`Yanchy::deepSleep()`)

## Identified Opportunities

| # | Target | Impact | Risk |
|---|--------|--------|------|
| 1 | CPU 240 MHz in game loops (`runPongLoop`, `runTetrisLoop`…: `delay(5)` polling + continuous frames) | Power | Low |
| 2 | `Serial.begin(115200)` always on in `setup()` — UART + `ESP_LOG*` everywhere | Power | Low |
| 3 | WiFi: `setTxPower(19.5dBm)` + `setSleep(false)` always | Power | Medium (range) |
| 4 | `updateData()` reads NVS blob (`alarm`) on every wake — flash access | Power | Low |
| 5 | `resources.h` = 2.8 MB / 40 872 lines in the binary | Flash/RAM | Medium |
| 6 | `src <-> MenuOptions` cycle (200 edges): `Menu.cpp` instantiates everything, no lazy loading | Perf/RAM | High |

## Plan (lot by lot)

### Lot 1 — Quick power wins (low risk)

- [x] Reduce CPU to 80 MHz during game loops (plenty for 2D e-ink rendering)
      — single `setCpuFrequencyMhz(80)` in `Yanchy::setup()` before the
      awake-loop dispatch; no restore needed (every path ends in deep sleep
      → reboot restores 240 MHz). Verified with `getCpuFrequencyMhz()` log.
- [x] Gate verbose logs behind a debug flag — `ESP_LOGD`/`ESP_LOGV` become
      no-ops unless `YANCHY_LOG_VERBOSE=1` (see `src/log.h`). `Serial.begin()`
      kept (marginal cost, useful for field debug). `getLocalTime()` per-wake
      logs downgraded to `ESP_LOGD`.
- [x] WiFi power tuning — **skipped**: WiFi is only used in short bursts
      (NTP, meteo, AP portals), all ending in `WIFI_OFF`/`disconnect()`. The
      radio is off ~99.9% of the time; burst energy is negligible vs deep sleep.
      Note: `setTxPower(19.5dBm)` is max power (odd for battery) but impact is
      tiny given short connections — revisit only if WiFi usage grows.

### Lot 2 — Cheaper wake-ups

- [x] Cache alarm state (avoid NVS blob read on every wake)
      — `hasAlarm` now uses `getBlobSize("alarm")` instead of `getBlob()`:
      no vector allocation, no blob data read. Hardware-tested: alarm
      still fires correctly.
- [x] Verify the display busy callback does not wake the ESP32 unnecessarily
      — callback already used `esp_light_sleep_start()` per busy-loop call;
      GPIO wakeup is now armed once instead of re-armed on every call.
      Hardware-tested: full refresh (Back) is faster and no longer flickers.

### Lot 3 — Footprint (optional)

- [x] Audit `resources.h`: fonts/images actually used vs embedded
      — done, see `docs/Resources_Audit.md`: 49 of 73 resource families
      (~310 KB, 78.5% of the source header) were dead weight — 45 unused
      font TTFs + 4 unused images. Cleanup performed (assets deleted,
      `resources.h` regenerated: 2.8 MB → 663 KB). Note: **no flash/RAM
      saving** — the linker's `--gc-sections` already stripped unreferenced
      data; the win is a 4x smaller header and faster compiles.

### Lot 4 — Structural refactor (last, riskiest)

- [x] Break the `src <-> MenuOptions` cycle (200 edges):
      `Menu.cpp` constructor instantiates all options eagerly;
      consider lazy instantiation or a registry pattern.
      Lower direct power gain, higher maintainability gain.
      — Done as an eager registry (commits `54bd422` + `0eb67b9`, v1.7.0):
      `Menu` owns all options via `std::vector<std::unique_ptr<AbstractOption>>`
      built by `buildMenu()`; `tick()`/`onPrevNextPressed()`/`onSelectChord()`
      drive games through the `AbstractOption` virtuals (lot 4a, `f9c89db`);
      `Menu.h` reduced to `AbstractOption.h` + `MenuPage.h` + forward
      declarations (option headers moved to `Menu.cpp`/`Yanchy.cpp`).
      Lazy instantiation **done** (lot 4c, `742b00c`, v1.7.2): each menu entry
      stores a factory + a lazy `unique_ptr`; the option object is created on
      first access (`MenuEntry::get()`). Boot only builds the factories; the
      ~45 option objects are created when the user reaches them. `tick()` /
      `onPrevNextPressed()` / `onSelectChord()` instantiate the current item
      then dispatch only to instantiated options. `RTC_DATA_ATTR` game state
      untouched. Hardware-tested: menu navigation and games OK.

## Verification Rules

- One lot = one coherent change + `pio run` + hardware test before the next.
- Protected areas untouched: `src/resources.h` (generated), `lib/SmallRTC`
  (vendored + patched), `src/defines_private.h` (gitignored).
- No automated test suite: manual hardware testing required for each lot.