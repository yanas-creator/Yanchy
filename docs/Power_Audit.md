# Power Consumption Audit (code analysis + estimation)

> Audit without physical instrumentation (no power profiler): code analysis
> + estimates from datasheets (ESP32-D0WDQ6, PCF8563, BMA423, GDEH0154D67).
> The figures are orders of magnitude, not measurements. Method: map the wake
> paths, estimate the budget per event, identify the waste.

## 1. Consumption architecture

The watch spends ~99.9% of its time in **deep sleep** (ESP32 ~10 µA + RTC +
sensors). Every interaction = a full wake (boot ~100-300 ms at 240 MHz) then
back to deep sleep. The average consumption is therefore dominated by:

1. **Deep sleep itself** (base consumption, permanent)
2. **Wake frequency** (each wake costs ~10-50 mA·s)
3. **Peaks** (WiFi, full e-ink refresh)

## 2. Deep sleep — base consumption

| Source | Estimate | Notes |
|---|---|---|
| ESP32 deep sleep | ~10 µA | `esp_deep_sleep_start()`, RTC only |
| PCF8563 (RTC) | ~0.25 µA | alarm timer active (RTC wake) |
| BMA423 (accelerometer) | **~2-3 µA** | `BMA4_CONTINUOUS_MODE` @ 200 Hz + step detector + tilt/wakeup IRQ **enabled permanently** |
| GDEH0154D67 (display) | ~1-5 µA | `hibernate()` sent before sleep (command 0x10) |
| Regulator + pull-ups | ~1-10 µA | GPIOs set to `INPUT` before sleep (already done, lot 1) |
| **Estimated total** | **~15-25 µA** | |

**Battery budget**: with a ~150 mAh battery (Watchy V2), 20 µA → ~312 days of
deep sleep alone. The advertised 5+ weeks are therefore comfortably met **as
long as wakes are rare**.

### ⚠️ Track 1: BMA423 in CONTINUOUS_MODE @ 200 Hz

`setupAccelerometer()` configures the accelerometer in `BMA4_CONTINUOUS_MODE`
at 200 Hz with step detector + tilt + wakeup IRQ. This is the most consuming
mode of the BMA423 (~130 µA in continuous @ 200 Hz per the datasheet, ~2-3 µA
in low-power @ 0.78 Hz with step detector only).

**Estimate**: if the BMA423 draws ~130 µA continuously instead of ~3 µA, it
represents **~85% of the base consumption** (130 µA vs ~20 µA for the rest).
On 150 mAh: 130 µA → ~48 days instead of ~312 days.

**Possible optimisation**: switch to `BMA4_LOW_POWER_MODE` (or
`BMA4_CYCLE_MODE`) with a reduced ODR (12.5-25 Hz is enough for the step
detector + tilt). Estimated gain: **~100 µA continuous** = the largest
potential gain of the whole audit. Risk: the step detector may lose accuracy
at low ODR (needs hardware testing).

## 3. Wakes — frequency and cost

### Wake sources (deepSleep())
- **EXT0**: RTC_INT (PCF8563 alarm) — system wakes (sleep start/end, user
  alarms) + meteo cron.
- **EXT1**: 4 buttons + ACC_INT (tilt/double-tap).
- **10 s timer**: only when `TimerOption` or `TripOption` is active.

### Cost per wake (estimate)

| Event | Awake duration | Average consumption | Energy |
|---|---|---|---|
| Button (partial refresh) | ~300-500 ms | ~50-80 mA | ~10-20 mA·s |
| Button (full refresh) | ~500-800 ms | ~60-90 mA | ~30-50 mA·s |
| Tilt/double-tap (menu visible) | ~300-500 ms | ~50-80 mA | ~10-20 mA·s |
| RTC wake (alarm/sleep start-end) | ~300-500 ms + refresh | ~50-80 mA | ~10-20 mA·s |
| Meteo cron (WiFi) | ~5-15 s | ~120-180 mA | ~600-2700 mA·s |

**Typical daily estimate** (moderate use):
- ~20 button interactions/day × 15 mA·s = 300 mA·s
- ~10 tilts/day × 15 mA·s = 150 mA·s
- ~3 RTC wakes/day × 15 mA·s = 45 mA·s
- 1 meteo cron/day × 1500 mA·s = 1500 mA·s
- **Total ~2000 mA·s/day = ~0.55 mAh/day**

On 150 mAh: ~270 days. Consistent with the advertised 5+ weeks (safety margin
+ battery ageing).

### ⚠️ Track 2: the meteo cron is the biggest peak

`CRON_METEO_HOUR=7, CRON_METEO_MINUTE=0`: a daily WiFi wake at 7:00. WiFi
(scan + connection + DNS + HTTP) costs ~120-180 mA for 5-15 s =
**600-2700 mA·s per day**, i.e. **~30-90% of the daily wake budget**.

**Possible optimisations**:
- Reduce the frequency (1×/day → 1×/2 days?) — but weather usage probably
  justifies it.
- Reduce connection duration: `WiFi.setSleep(false)` is enabled (lower latency
  but higher consumption during the connection). Setting it back to `true`
  would save ~20-30 mA during the few seconds of connection. Risk: longer
  connection timeout.
- `setTxPower(19.5dBm)` = max power. Reducing to ~11-15 dBm would save
  ~20-40 mA during the connection (reduced range, needs testing).

**Estimated gain**: ~100-500 mA·s/day (5-25% of the wake budget).

## 4. E-ink refresh — partial vs full

`Screen::update(partial)`:
- **Partial** (`bPartial=true`, menu navigation): `_Update_Part()` ~500 ms
  busy, but the busy callback does `esp_light_sleep_start()` → CPU asleep
  during the busy (lot 2). Real cost: ~10-20 mA for ~500 ms.
- **Full** (`bPartial=false`, BACK on the main item, first boot):
  `_Update_Full()` ~2600 ms busy + `powerOff()` afterwards. Cost: ~20-40 mA
  for ~2.6 s = ~50-100 mA·s.

**Finding**: the full refresh is ~5× more expensive than the partial, but it is
already reserved for the cases where it is necessary (first display, return to
the main menu). No obvious waste here.

**Track 3 (minor)**: the `powerOff()` after a full refresh cuts the display
power — good. But the `hibernate()` before deep sleep also sends a 0x10
command — redundant but negligible.

## 5. WiFi — usage

- **NTP**: short connection (~3-10 s), then `WIFI_OFF`.
- **Meteo cron**: see track 2.
- **AP portals** (WiFi Setup, Settings, QR): active user, occasional.
- `WiFi.persistent(false)` + `setAutoReconnect(false)`: already good (lot 1).
- Radio off ~99.9% of the time: confirmed by the code (everything ends with
  `WIFI_OFF`/`disconnect()`).

**Finding**: no WiFi leak. The only significant item is connection duration
(track 2).

## 6. Serial / logs

- `Serial.begin(115200)` always active (lot 1: marginal cost kept for field
  debugging).
- `ESP_LOGD/V` gated behind `YANCHY_LOG_VERBOSE` (lot 1): no-op in release.
- `ESP_LOGI/E/W` active: a few printf per wake (~1-5 ms). Negligible.

**Finding**: nothing to do.

## 7. Summary of tracks

| # | Track | Estimated gain | Risk | Effort | Status |
|---|---|---|---|---|---|
| 1 | **BMA423: CONTINUOUS @ 200 Hz → LOW_POWER @ 50 Hz** | **~100 µA continuous** (largest gain) | Medium (step detector accuracy) | Medium | **Implemented + hardware-validated** (`52d77bb`) ✅ |
| 2 | **Meteo cron: `setSleep(true)` + reduced tx power** | ~100-500 mA·s/day | Low (connection latency) | Low | **Partially reverted**: modem sleep kept, tx power back to 19.5 dBm (15 dBm fails on hardware, v1.7.1) |
| 3 | E-ink refresh | Negligible (already optimised) | — | — | — |
| 4 | WiFi / Serial / logs | Nothing (already good) | — | — | — |

## 8. Recommendation

**Track 1 (BMA423) is by far the most interesting**: ~100 µA continuous =
~2.4 mAh/day = ~16% of the daily budget. **Implemented and hardware-validated**
in `52d77bb` (LOW_POWER_MODE @ 50 Hz): double-tap and step counting verified OK
by the user.

**Track 2 (meteo)**: modem sleep (`setSleep(true)`) is kept, but the reduced tx
power at 15 dBm (`071c285`) **fails on hardware** (connection impossible) — put
back to 19.5 dBm in v1.7.1. The tx power gain of this track is therefore lost;
modem sleep remains.

**Limits of this audit**: without physical measurement, the estimates carry a
±50% margin. A power profiler (PPK2 ~€60) would allow validating the real base
consumption and prioritising precisely.