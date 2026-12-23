# Yanchy Repo Audit

One-shot senior-dev review of the whole repository (no code changed).
Build baseline verified: `pio run` from clean — exit 0, 0 warnings, RAM 24.9%, flash 57.6%.

**What this repo does:** ESP32 firmware for Watchy V2 e-ink smartwatches —
deep-sleep-driven watch faces, menu options (weather, timer, trips, vault,
games), RTC/NTP timekeeping, BMA423 step counting.
**Assumed load:** one watch, one wearer; wakes a few hundred times/day via
buttons/RTC alarm; WiFi used only for user-triggered sync/weather. No server,
no fleet.

## Must fix

### 1. Step graph rolls at midnight, step counter resets at end-of-sleep — graph is wrong every morning
`src/Yanchy.cpp:1496` (`updateStepHistory`, rolls on Julian day change) vs
`src/Yanchy.cpp:1424` (counter reset only when `hour >= getSleepEnd()`, default 8).

**Problem:** Walk 5 000 steps on day D. Wake at 00:30 on D+1 (before sleep end):
history rolls, stamps today's slot with 5 000 — day D's count now appears as
*both* "today" and "yesterday". At 08:00 the counter resets and today's slot
drops back to 0. Every morning between midnight and sleep-end the 7-day graph
double-counts yesterday. Also: portal allows `sleepEnd=24`
(`SettingsHelper.cpp:143`), and then `hour >= 24` is never true — counter
*never* resets, steps accumulate forever.

**Fix:** Roll the history on the sensor's *effective day*: if `hour < sleepEnd`,
the effective day is yesterday. One place computes it, both the reset and the
roll use it. ~5 lines.

**If we skip it:** The steps graph — a headline feature — shows wrong numbers
for 8 hours every day, and can be permanently broken by one portal setting.

### 2. Vault/Notes/QR portals: open AP, no timeout
`VaultPutOption.cpp:33` (`AP_PASSWORD = nullptr`), `:211` (`while(true)`, exits
only on Back); same in `NotesPutOption.cpp:34,248` and `GetQRCodeOption.cpp:131,201`.
WiFiSetup/SettingsSetup already have `PORTAL_TIMEOUT_MS = 5 min`
(`WiFiSetupOption.cpp:35`) — these three don't.

**Problem:** User opens the Vault portal, puts the watch in a bag, walks away.
The open "Yanchy" AP stays up indefinitely; anyone in range joins and
reads/replaces/erases the stored secret (the Notes portal even pre-fills the
private text into the page). Battery drains while the watch sits awake.

**Fix:** Copy the 5-minute timeout check WiFiSetup already has into the three
loops. ~3 lines each.

**If we skip it:** A forgotten portal = open hotSpot + dead battery + exposed
private text.

## Should fix

### 3. OWM API key and your location sent over plaintext HTTP
`UpdateMeteoOption.cpp:130`: `http://api.openweathermap.org...?lat=...&lon=...&appid=<key>`.

**Problem:** The key (and your GPS coords) travel cleartext over whatever WiFi
the watch joins. On hotel/cafe WiFi, anyone sniffing captures the key and can
use your OWM quota; coords leak every fetch.

**Fix:** `https://` + `WiFiClientSecure` with `setInsecure()` (or a CA bundle).
~4 lines.

**If we skip it:** Your API key and location are sniffable on every network you use.

### 4. Vault unlock code is hardcoded in the firmware and brute-forceable
`VaultViewOption.cpp:45`: `VAULT_CODE = "PPNPSP"` — 6 keys over 3 buttons = 81
combos (the comment admits it). The code lives in the binary: any flash dump or
`strings firmware.bin` reveals it.

**Problem:** Someone with 2 minutes and the buttons, or 5 minutes with a USB
programmer, reads the "secret" vault. It's a speed bump, not a lock — but it's
marketed as one.

**Fix:** Move `VAULT_CODE` to `defines_private.h` (gitignored, per-user) so the
public build ships no universal code. 1-line move.

**If we skip it:** The vault's only protection is public knowledge in every
distributed binary.

### 5. Trip silently loses steps across the daily counter reset
`TripOption.cpp:128-131`: `if (currentSteps >= _lastStepCount) deltaSteps = ...`
else delta is dropped and the baseline resets.

**Problem:** Trip started 23:00 (counter at 3 000). At 08:00 the BMA423 counter
resets to 0; `currentSteps(0) < _lastStepCount(3000)` → the 3 000 steps walked
before the reset vanish from the trip total. A long walk/hike crossing sleep-end
undercounts distance.

**Fix:** On regression, bank the pre-reset count:
`_totalSteps += _lastStepCount; _lastStepCount = 0;`. ~3 lines.

**If we skip it:** Trips crossing 08:00 report wrong distance/speed with no warning.

## Nice to have

### 6. Alarm loop stays awake forever if nobody dismisses it — motor held vibrating
`Yanchy.cpp:1256-1268`: `runAlarmLoop` waits for any button; the vibration motor
was `gpio_hold_en`'d HIGH in `AlarmHandler.cpp:70` and only stops on a press.

**Problem:** Alarm fires while the watch is in a bag and no one presses a button
→ ESP32 stays awake + motor vibrates until the battery is dead (hours). For the
medic reminder, the alarm then silently never comes back.

**Fix:** Cap the awake window (e.g. 10 min): stop the motor, sleep. Accept that
an undismissed alarm is lost — or re-arm it. Your call on the tradeoff.

**If we skip it:** An ignored alarm kills the battery and disappears.

### 7. `readRegisterHelper` never reports I2C read failures
`Yanchy.cpp:1606-1616` always `return 0`; `bma4.c:read_regs` ORs the return into
the result, so the driver sees every read as success and keeps stale
`temp_buff` bytes on failure.

**Problem:** Transient I2C glitch during the chip-ID probe (`bma.cpp:49`) →
`chipId` stays 0 → cold-boot path → soft reset wipes today's step count. Rare,
but the failure is invisible by design.

**Fix:** `return (bytes_read == len) ? 0 : 1;` (non-zero = error to the driver). 1 line.

**If we skip it:** Sensor glitches silently corrupt the day's step count instead
of degrading gracefully.

### 8. `NTP::breakTime` and `NTP::doBreakTime` are identical
`NTP.cpp:144` vs `NTP.cpp:186` — same ~35 lines; `breakTime` is called only at
`NTP.cpp:66` (with `doBreakTime` commented out right below it), `doBreakTime`
only at `DriftOption.cpp:146`.

**Fix:** Delete `breakTime`, call `doBreakTime` at the one call site. −42 lines.

**If we skip it:** Two copies drift apart when one is fixed.

### 9. VaultPut and NotesPut are the same portal twice
`VaultPutOption.cpp` (232 lines) vs `NotesPutOption.cpp` (269 lines) — ~85%
identical (open AP, loop, NVS blob write, HTML); Notes only adds pre-fill +
escaping.

**Fix:** One shared text-portal helper parameterized by NVS key + HTML fragments.
~−200 lines.

**If we skip it:** Every portal fix (like #2's timeout) must be made three times
— which is exactly how the timeout ended up missing.

---

**Verdict:** Ship, but fix #1 and #2 first — #1 makes the steps graph wrong
daily, #2 is an open hotSpot with no expiry. #3–#5 are cheap and worth doing in
the same pass. Nothing here blocks flashing; the build is clean and the core
sleep/wake path is defensively written (clamped NVS indices, lazy menu registry,
graceful top-up alloc fallback).

**Lean:** −240 lines, −0 dependencies possible (all `lib_deps` are used; #8 and
#9 are pure deletions/merges).

**Not checked:** Hardware behavior (I2C glitch frequency, deep-sleep pin leakage
on the Watchy board, actual battery drain rates, e-paper ghosting under
FastWave); the 12 games (~7 500 lines, spot-checked only); `lib/SmallRTC` and
vendored GxEPD2/BMA4 internals (assumed intact per AGENTS.md); French-label
weather strings; DST correctness of `mktime` paths.