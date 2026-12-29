/*
This file is part of Yanchy.
Copyright 2026, Yanas <sebastien.motala@gmail.com>

Yanchy is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Yanchy is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Yanchy. If not, see <http://www.gnu.org/licenses/>.
*/
#include "Yanchy.h"
#include "WiFiHelper.h"
#include "SettingsHelper.h"
#include "features.h"
#include "CaptureChord.h"
#include "Watchy/wave1681.h"
#if YANCHY_FEATURE_WEATHER
#include "MenuOptions/MeteoCache.h"
#endif
#include "CronJobs.h"
#include "Dmesg.h"
#include "log.h"
#include "resources.h" // fonts for the FastWave tuning app text
#include <ArduinoNvs.h>

// Lot 4b-3: Menu.h no longer includes the option headers transitively;
// include the ones used below for the static game/feature queries.
#include "MenuOptions/TimerOption.h"
#if YANCHY_FEATURE_TRIP
#include "MenuOptions/TripOption.h"
#endif
#if YANCHY_FEATURE_LEVEL
#include "MenuOptions/BubbleLevelOption.h"
#endif
#if YANCHY_FEATURE_VAULT
#include "MenuOptions/VaultViewOption.h"
#endif
#if YANCHY_FEATURE_GAME_TETRIS
#include "MenuOptions/TetrisOption.h"
#endif
#if YANCHY_FEATURE_GAME_PONG
#include "MenuOptions/PongOption.h"
#endif
#if YANCHY_FEATURE_GAME_SNAKE
#include "MenuOptions/SnakeOption.h"
#endif
#if YANCHY_FEATURE_GAME_BREAKOUT
#include "MenuOptions/BreakoutOption.h"
#endif
#if YANCHY_FEATURE_GAME_FLAPPY
#include "MenuOptions/FlappyOption.h"
#endif
#if YANCHY_FEATURE_GAME_2048
#include "MenuOptions/Game2048Option.h"
#endif
#if YANCHY_FEATURE_GAME_SOKOBAN
#include "MenuOptions/SokobanOption.h"
#endif
#if YANCHY_FEATURE_GAME_CONNECT4
#include "MenuOptions/Connect4Option.h"
#endif
#if YANCHY_FEATURE_GAME_LIGHTSOUT
#include "MenuOptions/LightsOutOption.h"
#endif
#if YANCHY_FEATURE_GAME_MINESWEEPER
#include "MenuOptions/MinesweeperOption.h"
#endif
#if YANCHY_FEATURE_GAME_AWALE
#include "MenuOptions/AwaleOption.h"
#endif
#if YANCHY_FEATURE_GAME_BLACKJACK
#include "MenuOptions/BlackjackOption.h"
#endif
#if YANCHY_FEATURE_FASTWAVE
#include "MenuOptions/FastWaveOption.h"
#endif


BMA423 Yanchy::_accelerometer;
bool Yanchy::_accelerometerStatus = false;
bool Yanchy::_displayFullInit = true;
// Day guard lives in .rtc_noinit (attribute on the header declaration only, as
// for the other RTC members): no initializer is re-applied at boot, so the
// stored day survives deep-sleep wakes. _lastResetDayInit is the magic sentinel.
int Yanchy::_lastResetDay;
uint32_t Yanchy::_lastResetDayInit;
bool Yanchy::_ismenuVisibleRTC = false;
StepHistory Yanchy::_stepHistory;
bool Yanchy::_stepHistoryLoaded = false;

SmallRTC Yanchy::_smallRTC;
static const char* TAG = "Yanchy";
// Magic written into _lastResetDayInit once the day guard has been seeded, so a
// deep-sleep wake recognises the stored day and a cold boot / power loss (garbage
// sentinel) re-seeds it. Mirrors CronScheduler's CRON_GUARD_MAGIC.
static constexpr uint32_t LAST_RESET_DAY_MAGIC = 0x59434822u; // "YCH!"+1

// Conversion to Julian day (number of days since a fixed epoch)
static int32_t getJulianDay(int year, int month, int day) {
    // Fast algorithm (based on Howard Hinnant's)
    if (month <= 2) {
        year--;
        month += 10;
    } else {
        month -= 2;
    }
    int32_t era = (year >= 0 ? year : year - 399) / 400;
    uint32_t yoe = static_cast<uint32_t>(year - era * 400);
    uint32_t doy = (153 * month + 2) / 5 + day - 1;
    uint32_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<int32_t>(doe) - 719468;
}

Yanchy::Yanchy() : _display(WatchyDisplay(DISPLAY_CS, DISPLAY_DC, DISPLAY_RES, DISPLAY_BUSY)),
        _screenInfo(), _screen(&_display, _screenInfo, &_nvs), _ntp(&_smallRTC),
        _alarmHandler(&_smallRTC, &_accelerometer, &_accelerometerStatus, &_nvs),
        _menu(&_ntp, &_accelerometer, &_smallRTC, &_screen, &_nvs, &_alarmHandler) { }


void Yanchy::setup() {
    esp_sleep_wakeup_cause_t wakeupReason = esp_sleep_get_wakeup_cause();

    Serial.begin(115200);

    // Read the EXT1 latch ONCE, as early as possible. The latch is read-to-clear:
    // a second esp_sleep_get_ext1_wakeup_status() call returns 0, which would make
    // handleWakeUp miss the button. Capturing it here (before the slow FastWave
    // arming / loadFastWaveform, which can also let a short tap release) and
    // passing it down guarantees the press is seen.
    if (wakeupReason == ESP_SLEEP_WAKEUP_EXT1) {
        _ext1StatusEarly = esp_sleep_get_ext1_wakeup_status();
    }

    pinMode(VIB_MOTOR_PIN, OUTPUT);
    digitalWrite(VIB_MOTOR_PIN, LOW);
    gpio_hold_dis((gpio_num_t)VIB_MOTOR_PIN);

    Wire.begin(SDA, SCL);
    // 400 kHz fast mode: both bus devices (PCF8563 RTC, BMA423) support it.
    // Divides I2C transaction time by ~4 (sensor reads, config writes).
    Wire.setClock(400000);
    // NVS failure must be visible on the monitor: every later read silently
    // falls back to defaults, which would be impossible to diagnose.
    if (!_nvs.begin()) {
        ESP_LOGE(TAG, "NVS begin failed: persisted settings unavailable");
    }
    // Load persisted theme + FastWave flags from NVS (survive power-off).
    _screen.loadSettings();
    // 7-day step history survives chip resets via NVS (the RTC copy does not).
    // Load once per chip reset only: deep sleep reruns setup(), and reloading
    // the NVS copy on every wake would clobber the live today-slot with the
    // stale saved value, zeroing the rolled day's bar at the 8am shift.
    if (!_stepHistoryLoaded) {
        loadStepHistory();
        _stepHistoryLoaded = true;
    }
    WiFiHelper::setNvs(_nvs);
    SettingsHelper::setNvs(&_nvs);
#if YANCHY_FEATURE_WEATHER
    MeteoCache::setNvs(&_nvs);
#endif

    // ⚠️ CRITICAL: configure the timezone BEFORE any time() call
    // (after NVS so a portal-stored value is taken into account)
    SettingsHelper::applyTimezone();

    // dmesg-like ring buffer: wire the RTC source then dump the entries kept
    // from previous wakes (survives deep sleep). Dumped after applyTimezone()
    // so the stored UTC epochs render as local time. Lets auto-fetch and the
    // daily step reset be verified from the monitor.
    Dmesg::init(&_smallRTC);
    Dmesg::dump();

    _alarmHandler.reloadSystemAlarms();

    configureCronJobs(_cronScheduler, &_nvs);

    if (_displayFullInit) {
        _smallRTC.init();

        // Reconcile the drift state: NVS may claim a correction is in progress
        // while the RTC-side measurement was lost (power loss clears
        // RTC_DATA_ATTR). Reset the flag so the menu shows a consistent state.
        if (_nvs.getInt("drift_status", 0) && !_smallRTC.checkingDrift(false)) {
            ESP_LOGW(TAG, "drift_status stale (measurement lost), resetting");
            _nvs.setInt("drift_status", (int32_t)0);
        }
    }

    if (_nvs.getInt("first_boot", 0) == 0) {
        tmElements_t now;
        _smallRTC.read(now);
        ESP_LOGI(TAG,"RTC: Y=%d, M=%d, D=%d %02d:%02d:%02d",
            now.Year, now.Month, now.Day, now.Hour, now.Minute, now.Second);
        if (!_smallRTC.rtcClockValid()) {
            // PCF8563 VL bit: clock lost (RTC battery drained),
            // the read time is not reliable. Store nothing and let the
            // user re-sync via NTP.
            ESP_LOGW(TAG,"RTC time invalid (PCF8563 VL bit): first_boot not saved, NTP sync required");
        } else {
            time_t bootTime = SmallRTC::doMakeTime(now);

            // Store the first boot in NVS (int64: no 2038 overflow)
            _nvs.setInt("first_boot", static_cast<int64_t>(bootTime));
            ESP_LOGI(TAG,"firstboot (saved to NVS) : %llu", (unsigned long long)bootTime);
        }
    }

    _display.epd2.selectSPI(SPI, SPISettings(20000000, MSBFIRST, SPI_MODE0));
    _display.init(0, _displayFullInit, 10, true);
    _display.epd2.setBusyCallback(Yanchy::displayBusyCallbackHelper, this);

    updateData();

    _screenInfo.menuVisible = _ismenuVisibleRTC;

    // Check scheduled tasks on every boot/wake-up, regardless of the reason
    // (RTC, button, accelerometer, timer...). updateData() must be called
    // before runDue() so the local time and battery level are up to date.
    // runDue() is deferred only while the AutoFetch option is on screen: a task
    // may be long (Wi-Fi / weather, up to a 20 s connect timeout) and would
    // stall the menu the user is typing into. Anywhere else the job runs on this
    // wake (catch-up in runDue() still fires it once the scheduled minute passed).
    if (!_menu.isOnAutoFetchOption()) {
        if (_cronScheduler.runDue(_screenInfo.time, _screenInfo.battery)) {
            // A task may be long (Wi-Fi / weather): re-read the data
            // after it runs before continuing initialization.
            updateData();
        }
    }

    updateMenu();

    // Re-arm the FastWave watchface test across wakes (RTC flag on Screen) so
    // the refresh inside handleWakeUp runs through the fast differential when on.
    _screen.applyFastWave();

    // Initialize the accelerometer on every boot, not only on the default
    // wake path: button (EXT1) wakes reach the menu options that call
    // BMA423 methods directly, and after a chip reset the object is fresh
    // (function pointers null) until begin() runs. Idempotent: begin()
    // early-returns when already initialized, and wasAlreadyConfigured()
    // skips the re-config so the step counter survives.
    setupAccelerometer();

    handleWakeUp(wakeupReason);

    // During a game, the bubble level or the Vault: stay awake (button polling
    // + continuous frames). Exit via Back (_active = false), then deep sleep.
    // Performance plan lot 1: the awake polling loops run at 80 MHz instead
    // of the 240 MHz default (plenty for 2D e-ink rendering; datasheet:
    // 30-68 mA @ 240 MHz vs 20-31 mA @ 80 MHz, WiFi/BT off). The frequency
    // is lowered only when a loop actually runs, and restored right after.
    bool ranAwakeLoop = false;
    // Screenshot capture mode (Back+Select held 2 s): stay awake and listen on
    // the serial port. Mutually exclusive with the game loops below (the chord is
    // only detected on a normal wake, not while a game/level/vault is active).
    if (_captureMode) {
        ranAwakeLoop = true;
        runCaptureLoop();
    }
    // Alarm ringing: stay awake showing the static bell until any button is pressed.
    // An RTC (EXT0) wake never has a game/level/vault active, so this is
    // mutually exclusive with the loops below.
    if (_screenInfo.alarmRinging) {
        ranAwakeLoop = true;
        runAlarmLoop();
    }
#if YANCHY_FEATURE_GAME_PONG
    if (PongOption::isActive()) {
        setCpuFrequencyMhz(80);
        ESP_LOGI(TAG, "Awake loop: CPU at %d MHz", (int)getCpuFrequencyMhz());
        ranAwakeLoop = true;
        runPongLoop();
    } else
#endif
#if YANCHY_FEATURE_GAME_TETRIS
    if (TetrisOption::isActive()) {
        setCpuFrequencyMhz(80);
        ESP_LOGI(TAG, "Awake loop: CPU at %d MHz", (int)getCpuFrequencyMhz());
        ranAwakeLoop = true;
        runTetrisLoop();
    } else
#endif
#if YANCHY_FEATURE_GAME_SNAKE
    if (SnakeOption::isActive()) {
        setCpuFrequencyMhz(80);
        ESP_LOGI(TAG, "Awake loop: CPU at %d MHz", (int)getCpuFrequencyMhz());
        ranAwakeLoop = true;
        runSnakeLoop();
    } else
#endif
#if YANCHY_FEATURE_GAME_BREAKOUT
    if (BreakoutOption::isActive()) {
        setCpuFrequencyMhz(80);
        ESP_LOGI(TAG, "Awake loop: CPU at %d MHz", (int)getCpuFrequencyMhz());
        ranAwakeLoop = true;
        runBreakoutLoop();
    } else
#endif
#if YANCHY_FEATURE_GAME_FLAPPY
    if (FlappyOption::isActive()) {
        setCpuFrequencyMhz(80);
        ESP_LOGI(TAG, "Awake loop: CPU at %d MHz", (int)getCpuFrequencyMhz());
        ranAwakeLoop = true;
        runFlappyLoop();
    } else
#endif
#if YANCHY_FEATURE_LEVEL
    if (BubbleLevelOption::isActive()) {
        setCpuFrequencyMhz(80);
        ESP_LOGI(TAG, "Awake loop: CPU at %d MHz", (int)getCpuFrequencyMhz());
        ranAwakeLoop = true;
        runBubbleLevelLoop();
    } else
#endif
#if YANCHY_FEATURE_GAME_SOKOBAN
    if (SokobanOption::isActive()) {
        setCpuFrequencyMhz(80);
        ESP_LOGI(TAG, "Awake loop: CPU at %d MHz", (int)getCpuFrequencyMhz());
        ranAwakeLoop = true;
        runSokobanLoop();
    } else
#endif
#if YANCHY_FEATURE_FASTWAVE
    if (FastWaveOption::isActive()) {
        setCpuFrequencyMhz(80);
        ESP_LOGI(TAG, "Awake loop: CPU at %d MHz", (int)getCpuFrequencyMhz());
        ranAwakeLoop = true;
        FastWaveOption::runLoop(_display);
    } else
#endif
#if YANCHY_FEATURE_VAULT
    if (VaultViewOption::isActive() && !VaultViewOption::isUnlocked()) {
        setCpuFrequencyMhz(80);
        ESP_LOGI(TAG, "Awake loop: CPU at %d MHz", (int)getCpuFrequencyMhz());
        ranAwakeLoop = true;
        runVaultLoop();
    }
#else
    if (false) {
    }
#endif

    if (ranAwakeLoop) {
        setCpuFrequencyMhz(240);
        ESP_LOGI(TAG, "Awake loop done: CPU restored to %d MHz", (int)getCpuFrequencyMhz());
    }

    // Hold-to-scroll: if a NEXT/PREV button is still held after the wake press
    // (menu browsing, no game loop), keep scrolling with acceleration instead of
    // bouncing through deep sleep on every step.
    if (_screenInfo.menuVisible && !ranAwakeLoop && isNavHeld()) {
        runMenuScrollLoop();
    }

    deepSleep();
}


// FastWave arming/toggling lives on Screen now (Screen::applyFastWave /
// Screen::toggleFastWave): the Prev+Select chord, the >FastWave menu option and
// the wake re-arm all go through Screen. See Screen.cpp.

void Yanchy::handleWakeUp(esp_sleep_wakeup_cause_t reason) {
    switch (reason) {
        case ESP_SLEEP_WAKEUP_EXT0:
            // Step reset moved to updateData(): it must run on every wake
            // (button presses included), not only on the RTC alarm at the exact
            // end-of-sleep minute. See the daily reset check in updateData().
            _menu.tick(); // external RTC wake-up: no timer time to add
            updateData();
            updateMenu(); // Always show the menu on RTC wake-up (optional)
            _alarmHandler.handle(&_screenInfo);
            _screen.update(true);
            break;

        case ESP_SLEEP_WAKEUP_EXT1: {
            // Use the latch captured once in setup(): the EXT1 status register is
            // read-to-clear, so re-reading it here would return 0 and lose the press.
            uint64_t wakeupBit = _ext1StatusEarly;
            bool bPartial = true;
            const bool themeBefore = isDarkTheme();

            // Fallback: the RTC EXT1 latch sometimes misses (especially short presses).
            // If status is 0, read the current pin states while the press is still held.
            if (wakeupBit == 0) {
                if (digitalRead(RIGHT_BTN_PIN)  == HIGH) wakeupBit |= RIGHT_BTN_MASK;
                if (digitalRead(LEFT_BTN_PIN)   == HIGH) wakeupBit |= LEFT_BTN_MASK;
                if (digitalRead(SELECT_BTN_PIN) == HIGH) wakeupBit |= SELECT_BTN_MASK;
                if (digitalRead(BACK_BTN_PIN)   == HIGH) wakeupBit |= BACK_BTN_MASK;
                if (digitalRead(ACC_INT_1_PIN)  == HIGH) wakeupBit |= ACC_INT_MASK;
                ESP_LOGW("Yanchy", "EXT1 status=0 → fallback pins = 0x%llx",
                         (unsigned long long)wakeupBit);
            }

            bool wokeByButton = wakeupBit & (RIGHT_BTN_MASK | LEFT_BTN_MASK | SELECT_BTN_MASK | BACK_BTN_MASK);

            ESP_LOGE("Yanchy", "EXT1 wakeupBit=0x%llx button=%d", (unsigned long long)wakeupBit, wokeByButton);

            // Ghost wake-up: nothing to do, go back to sleep without refresh
            if (wakeupBit == 0) {
                return;
            }

            if (wakeupBit & ACC_INT_MASK) {
                _accelerometer.getINT(); // reads AND clears the interrupt
                // A button press takes priority: the press shock often also
                // triggers the accelerometer; don't lose the button event.
                if (!wokeByButton && (_accelerometer.isTilt() || _accelerometer.isDoubleClick())) {
                    if (_screenInfo.menuVisible) {
                        if (_menu.tick()) {
                            updateData();
                            updateMenu();
                            _screen.update(true);
                        }
                        return;
                    }
                    updateData();
                    _screen.update(true);
                    return;
                }
            }

            updateData();

            if (wokeByButton) {
                _menu.tick(); // apply steps already accumulated before the press

                bool prevNextChord = false;
                uint8_t selectChord = 0; // 1 = Prev+Select, 2 = Next+Select (Sokoban / Minesweeper)
                bool fastwaveToggle = false; // Prev(Left)+Select: FastWave watchface test
#if YANY_GAME
                // Shims expand to false/0 for disabled games (see features.h).
                const bool selectChordGame = YGAME_SOK_RUNNING || YGAME_MINE_RUNNING;
#else
                const bool selectChordGame = false;
#endif
                // Confirm a simultaneous press by reading the pins after a short
                // debounce. This runs for any LEFT/RIGHT press (not only during a
                // game) so the Prev+Next chord can also toggle the global light/dark
                // theme; SELECT joins the mask for the Sokoban / Minesweeper
                // chords. Outside those games, Left+Select toggles FastWave.
                uint64_t chordMask = LEFT_BTN_MASK | RIGHT_BTN_MASK;
#if YANY_GAME
                if (selectChordGame) chordMask |= SELECT_BTN_MASK;
#endif
                if (wakeupBit & chordMask) {
                    delay(30);
                    const bool leftDown   = (digitalRead(LEFT_BTN_PIN) == HIGH);
                    const bool rightDown  = (digitalRead(RIGHT_BTN_PIN) == HIGH);
                    const bool selectDown = (digitalRead(SELECT_BTN_PIN) == HIGH);
                    prevNextChord = leftDown && rightDown;
#if YANY_GAME
                    if (selectChordGame && !prevNextChord) {
                        if (leftDown && selectDown) {
                            selectChord = YGAME_SOK_UNDO;
                        } else if (rightDown && selectDown) {
                            selectChord = YGAME_SOK_RESTART;
                        }
                    }
#endif // YANY_GAME
                    // FastWave watchface toggle: Left(Prev)+Select held together,
                    // only outside the game chords (watchface mode).
                    if (!selectChordGame && !prevNextChord && leftDown && selectDown) {
                        fastwaveToggle = true;
                    }
                }

                // FastWave toggle, robust to the wake source: SELECT can wake the
                // device alone, in which case the Left/Right chord block above is
                // skipped. Re-check Left+Select on any wake carrying Select.
                if (!selectChordGame && !fastwaveToggle && (wakeupBit & SELECT_BTN_MASK)) {
                    delay(30);
                    if (digitalRead(LEFT_BTN_PIN) == HIGH &&
                        digitalRead(SELECT_BTN_PIN) == HIGH) {
                        fastwaveToggle = true;
                    }
                }

                // Screenshot capture chord: Back+Select held for >= 2 s. Polled
                // here (before the dispatch below) so the hold completes before any
                // button action fires; a short Back+Select tap falls through to the
                // normal BACK handling. Back+Select is unused elsewhere, so no
                // conflict with FastWave (Left+Select) or the game chords.
                bool backSelectHold = false;
                if (wakeupBit & (BACK_BTN_MASK | SELECT_BTN_MASK)) {
                    delay(30);
                    if (digitalRead(BACK_BTN_PIN) == HIGH &&
                        digitalRead(SELECT_BTN_PIN) == HIGH) {
                        const uint32_t holdStart = millis();
                        bool stillHeld = true;
                        while (millis() - holdStart < 2000) {
                            if (digitalRead(BACK_BTN_PIN) != HIGH ||
                                digitalRead(SELECT_BTN_PIN) != HIGH) {
                                stillHeld = false;
                                break;
                            }
                            delay(20);
                        }
                        backSelectHold = stillHeld;
                    }
                }

                if (prevNextChord) {
                    if (_menu.onPrevNextPressed()) {
                        // A game option consumed the chord (move / drop / undo, ...).
                        updateMenu();
                        _screenInfo.menuVisible = true;
                    } else {
                        // No option consumed it: toggle the global light/dark theme.
                        _screen.toggleDarkTheme();
                        bPartial = false; // clean full refresh on the theme change
                    }
                } else if (selectChord != 0) {
                    _menu.onSelectChord(selectChord);
                    updateMenu();
                    _screenInfo.menuVisible = true;
                } else if (fastwaveToggle) {
                    _screen.toggleFastWave();
                    bPartial = false; // clean full refresh on the mode change
                } else if (backSelectHold) {
                    // Capture chord: do not treat this press as Back/Select. Full
                    // refresh so the framebuffer that gets dumped is clean.
                    _captureMode = true;
                    bPartial = false;
                } else if (wakeupBit & BACK_BTN_MASK) {
                    if (_menu.isMainOption()) {
                        _screenInfo.menuVisible = false;
                        bPartial = false;
                    } else {
                        _menu.handleButtonPress(wakeupBit);
                        updateMenu();
                        _screenInfo.menuVisible = true;
                    }
                } else {
                    _menu.handleButtonPress(wakeupBit);
                    updateMenu();
                    _screenInfo.menuVisible = true;
                }
            }

            // An option may have flipped the theme (e.g. Notes SELECT): force a
            // clean full refresh so the inversion has no ghosting.
            if (isDarkTheme() != themeBefore) bPartial = false;
            _screen.update(bPartial);
            break;
        }

        case ESP_SLEEP_WAKEUP_TIMER:
            ESP_LOGE("Yanchy", "ESP_SLEEP_WAKEUP_TIMER");
            // Timer: TimerOption / TripOption (Tetris/Pong stay awake).
            updateData();
            // Completion must not depend on the Timer option being selected
            // (drawMenuEntry only runs for it): check on every timer wake, or
            // browsing elsewhere leaves the 10 s wake loop running forever
            // (full refresh every 10 s, battery drain, no alarm).
            if (TimerOption::isRunning()) {
                tmElements_t nowTm;
                _smallRTC.read(nowTm);
                if (TimerOption::isExpired(SmallRTC::doMakeTime(nowTm))) {
                    TimerOption::finish();
                }
            }
            updateMenu();
            _screen.update(true);
            break;

        default:
            ESP_LOGE("Yanchy", "ESP_SLEEP_WAKEUP %d", reason);
            setupAccelerometer();
            updateData();
            updateMenu();
            _screen.update(false);
            break;
    }
}
/***************************
 Apps loop
***************************/
#if YANY_GAME || YANCHY_FEATURE_LEVEL || YANCHY_FEATURE_VAULT
// Wait for buttons to be released (1.5 s max): the press that just opened the game
// must not be read again as a new press (e.g. instantly closing the help screen).
static void waitButtonsReleased() {
    const uint32_t t0 = millis();
    while ((digitalRead(RIGHT_BTN_PIN)  == HIGH || digitalRead(LEFT_BTN_PIN) == HIGH ||
            digitalRead(SELECT_BTN_PIN) == HIGH || digitalRead(BACK_BTN_PIN) == HIGH) &&
           (millis() - t0) < 1500) {
        delay(10);
    }
}

// Shared button polling helpers for the awake game loops: reading the four
// pins and latching rising edges used to be duplicated in every loop.
struct ButtonLevels {
    bool right;
    bool left;
    bool select;
    bool back;
};

static ButtonLevels readButtons() {
    return {
        digitalRead(RIGHT_BTN_PIN)  == HIGH,
        digitalRead(LEFT_BTN_PIN)   == HIGH,
        digitalRead(SELECT_BTN_PIN) == HIGH,
        digitalRead(BACK_BTN_PIN)   == HIGH,
    };
}

// Rising-edge latch: mask of low->high transitions since the previous call.
struct ButtonLatch {
    ButtonLevels prev{false, false, false, false};

    uint64_t risingEdges(const ButtonLevels& b) {
        uint64_t bits = 0;
        if (b.right  && !prev.right)  bits |= RIGHT_BTN_MASK;
        if (b.left   && !prev.left)   bits |= LEFT_BTN_MASK;
        if (b.select && !prev.select) bits |= SELECT_BTN_MASK;
        if (b.back   && !prev.back)   bits |= BACK_BTN_MASK;
        prev = b;
        return bits;
    }
};
#endif // YANY_GAME || LEVEL || VAULT

#if YANCHY_FEATURE_GAME_SNAKE
void Yanchy::runSnakeLoop() {
    // Perf: 240 MHz for the differential's CPU-bound loops, diagnostics off.
    setCpuFrequencyMhz(240);
    _display.epd2.fastDiagEnabled = false;

    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    pinMode(BACK_BTN_PIN, INPUT);

    ButtonLatch latch{readButtons()};
    uint32_t lastMs = millis();

    ESP_LOGE("Yanchy", "Snake loop start (no deep-sleep)");
    waitButtonsReleased();

    // Initial screen via a partial seed (no full refresh needed). FastWave is
    // controlled globally (applyFastWave), not per-game.
    updateMenu();
    _screenInfo.menuVisible = true;
    _screen.update(true); // partial seed (FastWave entry needs no full refresh)

    while (SnakeOption::isActive()) {
        const ButtonLevels btn = readButtons();
        const uint32_t now = millis();
        // Back+Select held >= 2 s: dump the framebuffer, the game continues.
        if (btn.back && btn.select) {
            captureChordHeld(_display);
            lastMs = millis(); // refresh dt anchor so the hold does not jump gravity
            continue;
        }
        // Rising edge + latch: each tap counts once (timing-robust against the
        // differential's ~120 ms BUSY spin). Snake queues turns (_pendingDir),
        // so no auto-repeat needed.
        const uint64_t bits = latch.risingEdges(btn);

        bool needRedraw = false;
        if (bits != 0) {
            _menu.handleButtonPress(bits);
            needRedraw = true;
        }

        const uint32_t dt = now - lastMs;
        lastMs = now;
        if (SnakeOption::isRunning() && dt > 0) {
            if (_menu.tick(dt)) {
                needRedraw = true;
            }
        }

        if (needRedraw && SnakeOption::isActive()) {
            updateMenu();
            _screenInfo.menuVisible = true;
            _screen.update(true);
        }

        delay(5);
    }

    // Full OTP refresh on exit: clears differential residue, clean watchface.
    _screen.update(false);
    ESP_LOGE("Yanchy", "Snake loop end -> full refresh -> deep sleep");
}
#endif // YANCHY_FEATURE_GAME_SNAKE

#if YANCHY_FEATURE_VAULT
void Yanchy::runVaultLoop() {
    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    pinMode(BACK_BTN_PIN, INPUT);

    ButtonLatch latch{readButtons()};

    ESP_LOGE("Yanchy", "Vault loop start (no deep-sleep)");

    while (VaultViewOption::isActive() && !VaultViewOption::isUnlocked()) {
        const ButtonLevels btn = readButtons();
        // Back+Select held >= 2 s: dump the framebuffer, the game continues.
        if (btn.back && btn.select) {
            captureChordHeld(_display);
            continue;
        }

        const uint64_t bits = latch.risingEdges(btn);

        if (bits != 0) {
            _menu.handleButtonPress(bits);
            updateMenu();
            _screenInfo.menuVisible = true;
            _screen.update(true);
        }

        delay(10);
    }

    ESP_LOGE("Yanchy", "Vault loop end -> deep sleep");
}
#endif // YANCHY_FEATURE_VAULT

#if YANCHY_FEATURE_GAME_PONG
void Yanchy::runPongLoop() {
    // Perf: 240 MHz for the differential's CPU-bound loops, diagnostics off.
    setCpuFrequencyMhz(240);
    _display.epd2.fastDiagEnabled = false;

    // Button pins as input (already the case after wake-up, forced here for the loop)
    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    pinMode(BACK_BTN_PIN, INPUT);

    bool prevSelect = false;
    bool prevBack = false;
    uint32_t lastPadMs = 0;

    ESP_LOGE("Yanchy", "Pong loop start (no deep-sleep)");
    waitButtonsReleased();

    // Initial screen via a partial seed (no full refresh needed). FastWave is
    // controlled globally (applyFastWave), not per-game.
    updateMenu();
    _screenInfo.menuVisible = true;
    _screen.update(true); // partial seed (FastWave entry needs no full refresh)

    while (PongOption::isActive()) {
        const bool right  = digitalRead(RIGHT_BTN_PIN)  == HIGH;
        const bool left   = digitalRead(LEFT_BTN_PIN)   == HIGH;
        const bool select = digitalRead(SELECT_BTN_PIN) == HIGH;
        const bool back   = digitalRead(BACK_BTN_PIN)   == HIGH;

        uint64_t bits = 0;
        const uint32_t now = millis();
        // Back+Select held >= 2 s: dump the framebuffer, the game continues.
        if (back && select) {
            captureChordHeld(_display);
            continue;
        }

        // Prev/Next: repeat while held (smooth paddle movement)
        if ((left || right) && (now - lastPadMs >= 60)) {
            if (right) bits |= RIGHT_BTN_MASK;
            else       bits |= LEFT_BTN_MASK;
            lastPadMs = now;
        }

        // Select / Back : front montant uniquement
        if (select && !prevSelect) bits |= SELECT_BTN_MASK;
        if (back   && !prevBack)   bits |= BACK_BTN_MASK;
        prevSelect = select;
        prevBack   = back;

        if (bits != 0) {
            _menu.handleButtonPress(bits);
        }

        // Ball physics + AI (1 step per frame)
        if (PongOption::isRunning()) {
            _menu.tick();
        }

        updateMenu();
        _screenInfo.menuVisible = true;
        _screen.update(true);

        // Short yield; the e-paper BUSY callback already does a light sleep
        delay(5);
    }

    // Full OTP refresh on exit: clears differential residue, clean watchface.
    _screen.update(false);
    ESP_LOGE("Yanchy", "Pong loop end -> full refresh -> deep sleep");
}
#endif // YANCHY_FEATURE_GAME_PONG

#if YANCHY_FEATURE_GAME_BREAKOUT
void Yanchy::runBreakoutLoop() {
    // Perf: 240 MHz for the differential's CPU-bound loops, diagnostics off.
    setCpuFrequencyMhz(240);
    _display.epd2.fastDiagEnabled = false;

    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    pinMode(BACK_BTN_PIN, INPUT);

    bool prevSelect = false;
    bool prevBack = false;
    uint32_t lastPadMs = 0;

    ESP_LOGE("Yanchy", "Breakout loop start (no deep-sleep)");
    waitButtonsReleased();

    // Initial screen via a partial seed (no full refresh needed). FastWave is
    // controlled globally (applyFastWave), not per-game.
    updateMenu();
    _screenInfo.menuVisible = true;
    _screen.update(true); // partial seed (FastWave entry needs no full refresh)

    while (BreakoutOption::isActive()) {
        const bool right  = digitalRead(RIGHT_BTN_PIN)  == HIGH;
        const bool left   = digitalRead(LEFT_BTN_PIN)   == HIGH;
        const bool select = digitalRead(SELECT_BTN_PIN) == HIGH;
        const bool back   = digitalRead(BACK_BTN_PIN)   == HIGH;

        uint64_t bits = 0;
        const uint32_t now = millis();
        // Back+Select held >= 2 s: dump the framebuffer, the game continues.
        if (back && select) {
            captureChordHeld(_display);
            continue;
        }

        if ((left || right) && (now - lastPadMs >= 60)) {
            if (right) bits |= RIGHT_BTN_MASK;
            else       bits |= LEFT_BTN_MASK;
            lastPadMs = now;
        }

        if (select && !prevSelect) bits |= SELECT_BTN_MASK;
        if (back   && !prevBack)   bits |= BACK_BTN_MASK;
        prevSelect = select;
        prevBack   = back;

        if (bits != 0) {
            _menu.handleButtonPress(bits);
        }

        if (BreakoutOption::isRunning()) {
            _menu.tick();
        }

        updateMenu();
        _screenInfo.menuVisible = true;
        _screen.update(true);

        delay(5);
    }

    // Full OTP refresh on exit: clears differential residue, clean watchface.
    _screen.update(false);
    ESP_LOGE("Yanchy", "Breakout loop end -> full refresh -> deep sleep");
}
#endif // YANCHY_FEATURE_GAME_BREAKOUT

#if YANCHY_FEATURE_GAME_FLAPPY
void Yanchy::runFlappyLoop() {
    // Perf: 240 MHz for the differential's CPU-bound loops, diagnostics off.
    setCpuFrequencyMhz(240);
    _display.epd2.fastDiagEnabled = false;

    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    pinMode(BACK_BTN_PIN, INPUT);
    bool prevBack=false;
    uint32_t lastFlapMs=0;
    ESP_LOGE("Yanchy", "Flappy loop start (no deep-sleep)");
    waitButtonsReleased();

    // Initial screen via a partial seed (no full refresh needed). FastWave is
    // controlled globally (applyFastWave), not per-game.
    updateMenu();
    _screenInfo.menuVisible = true;
    _screen.update(true); // partial seed (FastWave entry needs no full refresh)

    while (FlappyOption::isActive()) {
        const bool right=digitalRead(RIGHT_BTN_PIN)==HIGH;
        const bool left=digitalRead(LEFT_BTN_PIN)==HIGH;
        const bool select=digitalRead(SELECT_BTN_PIN)==HIGH;
        const bool back=digitalRead(BACK_BTN_PIN)==HIGH;
        const uint32_t now=millis();
        // Back+Select held >= 2 s: dump the framebuffer, the game continues.
        if (back && select) {
            captureChordHeld(_display);
            continue;
        }
        uint64_t bits=0;
        // Select, Prev or Next flap the wings (software debouncing).
        if ((right||left||select) && now-lastFlapMs>=110) {
            if(select) bits|=SELECT_BTN_MASK;
            else if(right) bits|=RIGHT_BTN_MASK;
            else bits|=LEFT_BTN_MASK;
            lastFlapMs=now;
        }
        if(back&&!prevBack) bits|=BACK_BTN_MASK;
        prevBack=back;
        if(bits) _menu.handleButtonPress(bits);
        _menu.tick();
        updateMenu();
        _screenInfo.menuVisible=true;
        _screen.update(true);
        delay(5);
    }
    // Full OTP refresh on exit: clears differential residue, clean watchface.
    _screen.update(false);
    ESP_LOGE("Yanchy", "Flappy loop end -> full refresh -> deep sleep");
}
#endif // YANCHY_FEATURE_GAME_FLAPPY

#if YANCHY_FEATURE_LEVEL
void Yanchy::runBubbleLevelLoop() {
    // Perf: 240 MHz for the differential's CPU-bound loops, diagnostics off.
    setCpuFrequencyMhz(240);
    _display.epd2.fastDiagEnabled = false;

    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    pinMode(BACK_BTN_PIN, INPUT);

    ButtonLatch latch{readButtons()};

    ESP_LOGE(TAG, "BubbleLevel loop start (no deep-sleep)");

    // Initial screen via a partial seed (no full refresh needed). FastWave is
    // controlled globally (applyFastWave), not per-game.
    updateMenu();
    _screenInfo.menuVisible = true;
    _screen.update(true); // partial seed (FastWave entry needs no full refresh)

    while (BubbleLevelOption::isActive()) {
        const ButtonLevels btn = readButtons();
        // Back+Select held >= 2 s: dump the framebuffer, the game continues.
        if (btn.back && btn.select) {
            captureChordHeld(_display);
            continue;
        }

        const uint64_t bits = latch.risingEdges(btn);
        if (bits & SELECT_BTN_MASK) {
            _menu.handleButtonPress(SELECT_BTN_MASK); // Start / Stop
        }
        if (bits & BACK_BTN_MASK) {
            _menu.handleButtonPress(BACK_BTN_MASK); // quit
        }

        updateMenu();
        _screenInfo.menuVisible = true;
        _screen.update(true);

        delay(5);
    }

    // Full OTP refresh on exit: clears differential residue, clean watchface.
    _screen.update(false);
    ESP_LOGE("Yanchy", "BubbleLevel loop end -> full refresh -> deep sleep");
}
#endif // YANCHY_FEATURE_LEVEL

#if YANCHY_FEATURE_GAME_TETRIS
void Yanchy::runTetrisLoop() {
    // Perf: same as Sokoban — 240 MHz for the differential's CPU-bound loops,
    // per-move serial diagnostics off (gameplay only).
    setCpuFrequencyMhz(240);
    _display.epd2.fastDiagEnabled = false;

    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    pinMode(BACK_BTN_PIN, INPUT);

    bool prevSelect = false;
    bool prevBack = false;
    bool prevLeft = false;
    bool prevRight = false;
    uint32_t lastPadMs = 0;
    uint32_t lastMs = millis();

    ESP_LOGE("Yanchy", "Tetris loop start (no deep-sleep)");
    waitButtonsReleased();

    // Initial screen via a partial seed (no full refresh needed). FastWave is
    // controlled globally (applyFastWave), not per-game.
    updateMenu();
    _screenInfo.menuVisible = true;
    _screen.update(true); // partial seed (FastWave entry needs no full refresh)

    while (TetrisOption::isActive()) {
        const bool right  = digitalRead(RIGHT_BTN_PIN)  == HIGH;
        const bool left   = digitalRead(LEFT_BTN_PIN)   == HIGH;
        const bool select = digitalRead(SELECT_BTN_PIN) == HIGH;
        const bool back   = digitalRead(BACK_BTN_PIN)   == HIGH;
        const uint32_t now = millis();
        // Back+Select held >= 2 s: dump the framebuffer, the game continues.
        if (back && select) {
            captureChordHeld(_display);
            lastMs = millis(); // refresh the gravity dt anchor
            continue;
        }

        // Simultaneous Prev+Next: instant drop (as before)
        if (left && right) {
            if (!(prevLeft && prevRight)) {
                _menu.onPrevNextPressed();
            }
        } else {
            uint64_t bits = 0;

            // Left / right: repeat while held
            if ((left || right) && (now - lastPadMs >= 70)) {
                if (right) bits |= RIGHT_BTN_MASK;
                else       bits |= LEFT_BTN_MASK;
                lastPadMs = now;
            }

            // Select (rotate / replay) and Back: rising edge
            if (select && !prevSelect) bits |= SELECT_BTN_MASK;
            if (back   && !prevBack)   bits |= BACK_BTN_MASK;

            if (bits != 0) {
                _menu.handleButtonPress(bits);
            }
        }

        prevSelect = select;
        prevBack   = back;
        prevLeft   = left;
        prevRight  = right;

        // Real-time gravity (continuous millis in awake mode)
        const uint32_t dt = now - lastMs;
        lastMs = now;
        if (TetrisOption::isRunning() && dt > 0) {
            _menu.tick(dt);
        }

        updateMenu();
        _screenInfo.menuVisible = true;
        _screen.update(true);

        delay(5);
    }

    // Full OTP refresh on exit: clears differential residue, clean watchface.
    _screen.update(false);
    ESP_LOGE("Yanchy", "Tetris loop end -> full refresh -> deep sleep");
}
#endif // YANCHY_FEATURE_GAME_TETRIS

#if YANCHY_FEATURE_GAME_SOKOBAN
// Sokoban runs an awake polling loop (like the other games) so every direction
// -- including the Prev+Next "move down" chord -- auto-repeats while held.
// Without it Sokoban bounced through deep sleep on each step, and the menu
// hold-to-scroll could steal a held navigation button.
void Yanchy::runSokobanLoop() {
    // Perf: the differential's mask/popcount loops are CPU-bound; run the game
    // loop at 240 MHz (the dispatcher restores 240 after awake loops anyway) and
    // skip the per-move serial diagnostics. Power cost is bounded — a Sokoban
    // session is seconds of active play, then deep sleep.
    setCpuFrequencyMhz(240);
    _display.epd2.fastDiagEnabled = false;

    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    pinMode(BACK_BTN_PIN, INPUT);

    bool prevSelect = false, prevBack = false;
    bool prevLS = false, prevRS = false; // Prev+Select / Next+Select chord latch
    uint32_t lastMoveMs = 0;             // throttle for held repeats

    ESP_LOGE("Yanchy", "Sokoban loop start (no deep-sleep)");
    waitButtonsReleased();

    // Initial screen via a partial seed (no full refresh needed). FastWave is
    // controlled globally (applyFastWave), not per-game.
    updateMenu();
    _screenInfo.menuVisible = true;
    _screen.update(true); // partial seed (FastWave entry needs no full refresh)

    while (SokobanOption::isActive()) {
        // Back+Select held >= 2 s: dump the framebuffer, the game continues.
        // Checked before the chord debounce so a held Select is not treated as
        // a Sokoban move / undo.
        if (digitalRead(BACK_BTN_PIN) == HIGH && digitalRead(SELECT_BTN_PIN) == HIGH) {
            captureChordHeld(_display);
            continue;
        }
        bool right  = digitalRead(RIGHT_BTN_PIN)  == HIGH;
        bool left   = digitalRead(LEFT_BTN_PIN)   == HIGH;
        bool select = digitalRead(SELECT_BTN_PIN) == HIGH;

        // Chord debounce: a left/right/select press may be the start of a chord
        // (P+N down, P+S undo, N+S restart). Wait briefly and re-read so the
        // chord is detected before any single-button move fires; an offset
        // P+S would otherwise move left first and the undo would cancel it.
        if (left || right || select) {
            delay(30);
            right  = digitalRead(RIGHT_BTN_PIN)  == HIGH;
            left   = digitalRead(LEFT_BTN_PIN)   == HIGH;
            select = digitalRead(SELECT_BTN_PIN) == HIGH;
        }

        const bool back    = digitalRead(BACK_BTN_PIN) == HIGH;
        const uint32_t now = millis();

        uint64_t bits = 0;
        bool chordDown = false;

        if (left && right) {
            // Prev+Next: move down, repeats while held (the reported gap).
            if (now - lastMoveMs >= 130) {
                chordDown = true;
                lastMoveMs = now;
            }
        } else if (left && select) {
            // Prev+Select: undo, one shot per press.
            if (!prevLS) _menu.onSelectChord(YGAME_SOK_UNDO);
        } else if (right && select) {
            // Next+Select: restart, one shot per press.
            if (!prevRS) _menu.onSelectChord(YGAME_SOK_RESTART);
        } else {
            // Left / right held: repeat the move.
            if ((left || right) && (now - lastMoveMs >= 130)) {
                if (right) bits |= RIGHT_BTN_MASK;
                else       bits |= LEFT_BTN_MASK;
                lastMoveMs = now;
            }
            // Select: the rising edge fires once (dismiss help / next level /
            // first move up); while held during play it repeats the move up,
            // like the other directions.
            if (select && !prevSelect) {
                bits |= SELECT_BTN_MASK;
                lastMoveMs = now;
            } else if (select && SokobanOption::isRunning() && (now - lastMoveMs >= 130)) {
                bits |= SELECT_BTN_MASK;
                lastMoveMs = now;
            }
            // Back (quit): rising edge only.
            if (back && !prevBack) bits |= BACK_BTN_MASK;
        }

        prevSelect = select;
        prevBack   = back;
        prevLS     = (left && select);
        prevRS     = (right && select);

        if (bits != 0 || chordDown) {
            if (chordDown) _menu.onPrevNextPressed();
            else           _menu.handleButtonPress(bits);
            updateMenu();
            _screenInfo.menuVisible = true;
            _screen.update(true);
        }

        delay(5);
    }

    // Full OTP refresh on exit: clears any differential residue and leaves the
    // glass in a clean, known state (watchface) before deep sleep.
    _screen.update(false);
    ESP_LOGE("Yanchy", "Sokoban loop end -> full refresh -> deep sleep");
}
#endif // YANCHY_FEATURE_GAME_SOKOBAN


// True when a NEXT/PREV button is physically held right now. Used to decide
// whether a wake should enter the hold-to-scroll loop (a quick tap leaves the
// pin low by the time we check, so it scrolls a single option and sleeps).
bool Yanchy::isNavHeld() {
    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    // SELECT counts as a nav hold too: full-screen lists (Shopping) map SELECT to
    // "move up", and holding it must scroll smoothly instead of bouncing through
    // deep sleep on every step (EXT1 wakes on level, so a held pin re-wakes).
    return digitalRead(RIGHT_BTN_PIN) == HIGH || digitalRead(LEFT_BTN_PIN) == HIGH ||
           digitalRead(SELECT_BTN_PIN) == HIGH;
}

// Hold-to-scroll for the menu. Keeps the device awake while NEXT/PREV/SELECT is
// held and walks the option list, refreshing the panel on every step so the option
// under the cursor stays visible (no "fog" navigation). The pace is bounded by
// the e-ink partial refresh (~500 ms/step): that is the physical floor, so the
// scroll is steady rather than accelerated. Exits on release, on BACK,
// or after a safety timeout; the caller then goes back to deep sleep as usual.
void Yanchy::runMenuScrollLoop() {
    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    pinMode(BACK_BTN_PIN, INPUT);

    ESP_LOGE("Yanchy", "Menu scroll loop start (hold NEXT/PREV, refresh per step)");

    const uint32_t kMaxHoldMs = 6000; // safety: never scroll forever
    const uint32_t holdStartMs = millis();

    while (true) {
        const bool next = digitalRead(RIGHT_BTN_PIN) == HIGH;
        const bool prev = digitalRead(LEFT_BTN_PIN)  == HIGH;
        const bool select = digitalRead(SELECT_BTN_PIN) == HIGH;
        const bool back   = digitalRead(BACK_BTN_PIN)   == HIGH;

        // BACK ends the scroll and hands control back. SELECT no longer breaks:
        // it is a scroll direction (move up) for lists like Shopping.
        if (back) break;
        // Releasing every nav button ends the scroll too.
        if (!next && !prev && !select) break;
        if (millis() - holdStartMs > kMaxHoldMs) break;

        // One scroll step in the held direction (RIGHT = next, LEFT = prev,
        // SELECT = up), refreshed immediately so it stays visible. The ~500 ms
        // partial refresh paces the loop on its own; no extra delay is needed.
        uint64_t bits;
        if (next)      bits = RIGHT_BTN_MASK;
        else if (prev) bits = LEFT_BTN_MASK;
        else           bits = SELECT_BTN_MASK;
        _menu.handleButtonPress(bits);
        updateMenu();
        _screenInfo.menuVisible = true;
        _screen.update(true);
    }

    ESP_LOGE("Yanchy", "Menu scroll loop end -> deep sleep");
}

// Alarm ringing: stay awake showing the static bell until a button is pressed or
// the auto-dismiss window expires (a watch left in a bag must not drain the battery).
// The bell image is drawn once by the wake-up render (handleWakeUp); the loop only
// polls for a button press (no animation, no repeated refresh). On any button press
// the vibration motor is stopped (mirroring the boot path) and the loop returns;
// the caller then goes back to deep sleep as usual.
void Yanchy::runAlarmLoop() {
    _display.epd2.fastDiagEnabled = false;

    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    pinMode(BACK_BTN_PIN, INPUT);

    // Ignore any button still held from before the wake: the RTC alarm wake is
    // not a button press, so a held button must not instantly dismiss the alarm.
    const uint32_t releaseStartMs = millis();
    while ((digitalRead(RIGHT_BTN_PIN) == HIGH || digitalRead(LEFT_BTN_PIN) == HIGH ||
            digitalRead(SELECT_BTN_PIN) == HIGH || digitalRead(BACK_BTN_PIN) == HIGH) &&
           (millis() - releaseStartMs) < 1500) {
        delay(10);
    }

    ESP_LOGI(TAG, "Alarm loop start (static bell, wait for a button press)");

    // Safety cap: if nobody dismisses the alarm, stop the held vibration motor
    // and go back to sleep instead of draining the battery. Alarms are
    // time-based, so a daily user/medic alarm simply re-fires next day.
    const uint32_t ALARM_AUTO_DISMISS_MS = 5UL * 60UL * 1000UL;
    const uint32_t loopStartMs = millis();

    while (_screenInfo.alarmRinging) {
        const bool anyButton = digitalRead(RIGHT_BTN_PIN) == HIGH ||
                               digitalRead(LEFT_BTN_PIN) == HIGH ||
                               digitalRead(SELECT_BTN_PIN) == HIGH ||
                               digitalRead(BACK_BTN_PIN) == HIGH;
        if (anyButton || millis() - loopStartMs > ALARM_AUTO_DISMISS_MS) {
            // Stop the vibration motor (same as the boot path) and dismiss —
            // on a button press or once the auto-dismiss window expires.
            digitalWrite(VIB_MOTOR_PIN, LOW);
            gpio_hold_dis((gpio_num_t)VIB_MOTOR_PIN);
            _screenInfo.alarmRinging = false;
            if (!anyButton) {
                ESP_LOGW(TAG, "Alarm not dismissed in %lu s, motor stopped, sleeping",
                         (unsigned long)(ALARM_AUTO_DISMISS_MS / 1000));
            }
            break;
        }
        delay(50); // idle poll; the static bell is already on screen
    }

    // Any button press dismissed the alarm (alarmRinging=false): one full refresh
    // redraws the watchface and erases the alarm window cleanly (no ghosting on
    // the large centred overlay).
    _screen.update(false);

    ESP_LOGI(TAG, "Alarm loop end -> deep sleep");
}

// Dump the 1-bit framebuffer (200x200, MSB-first, 25 bytes/row = 5000 bytes)
// as base64 between BEGIN_BMP / END_BMP markers. Bit=1 -> white, bit=0 -> black
// (GxEPD_WHITE=0xFFFF sets the bit in drawPixel). The PC script decodes and
// rebuilds the PNG; any mirror/inversion is corrected there, not here. The
// encoder lives in CaptureChord.h so the in-game loops reuse the same dump.
void Yanchy::dumpFramebuffer() {
    dumpFramebufferSerial(_display);
}

// Screenshot capture mode: stay awake, listen on the serial port, dump the
// framebuffer on demand. Entered via the Back+Select held-2s chord (see
// handleWakeUp). It exits right after a dump ('S') so the watch is responsive
// again; it also exits on 'Q'/'X', a single Back tap, or a 2-minute safety
// timeout. The caller then goes back to deep sleep as usual.
void Yanchy::runCaptureLoop() {
    ESP_LOGI(TAG, "Capture mode: send 'S' on serial to dump, 'Q' or Back to exit");
    pinMode(BACK_BTN_PIN, INPUT);

    // Wait for the entry hold (Back+Select) to be released so it does not count
    // as an immediate Back press that would exit the loop right away.
    const uint32_t releaseStart = millis();
    while ((digitalRead(BACK_BTN_PIN) == HIGH || digitalRead(SELECT_BTN_PIN) == HIGH) &&
           (millis() - releaseStart) < 1500) {
        delay(10);
    }

    const uint32_t timeoutMs = 120000; // 2-minute safety: never stay awake forever
    const uint32_t start = millis();
    bool prevBack = (digitalRead(BACK_BTN_PIN) == HIGH);
    while (millis() - start < timeoutMs) {
        if (Serial.available()) {
            const char c = Serial.read();
            if (c == 'S') {
                dumpFramebuffer();
                // One capture per wake: return to normal right after the dump so
                // the watch responds to buttons again (no stuck capture mode).
                // To capture another screen, navigate then re-enter the chord.
                break;
            } else if (c == 'Q' || c == 'X') {
                break;
            }
        }
        const bool back = (digitalRead(BACK_BTN_PIN) == HIGH);
        if (back && !prevBack) break; // single Back tap exits
        prevBack = back;
        delay(20);
    }
    ESP_LOGI(TAG, "Capture mode end -> deep sleep");
}

void Yanchy::deepSleep() {

    _ismenuVisibleRTC = _screenInfo.menuVisible;

    // Restore the default CPU frequency before sleeping (the awake loops
    // dropped it to 80 MHz). Cosmetic: the reboot would reset it anyway,
    // but this makes the transition visible in the logs.
    setCpuFrequencyMhz(240);
    ESP_LOGI(TAG, "Sleep: CPU restored to %d MHz", (int)getCpuFrequencyMhz());

    _display.hibernate();

    if (_displayFullInit) {
        esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
        _displayFullInit = false;
    }

    _cronScheduler.registerAlarms(_alarmHandler);
    _alarmHandler.setNextAlarm(_screenInfo.time);

    const uint64_t ignore = 0b11110001000000110000100111000010ULL
                          | (1ULL << RIGHT_BTN_PIN)    // 4
                          | (1ULL << LEFT_BTN_PIN)     // 26
                          | (1ULL << SELECT_BTN_PIN)   // 35
                          | (1ULL << BACK_BTN_PIN)     // 25
                          | (1ULL << ACC_INT_1_PIN)    // 14
                          | (1ULL << RTC_INT_PIN);     // 27

    for (int i = 0; i < GPIO_NUM_MAX; i++) {
        if ((ignore >> i) & 0b1)
            continue;
        pinMode(i, INPUT);
    }

    esp_sleep_enable_ext0_wakeup((gpio_num_t) RTC_INT_PIN, 0);
    esp_sleep_enable_ext1_wakeup(RIGHT_BTN_MASK | LEFT_BTN_MASK | BACK_BTN_MASK |
                                 SELECT_BTN_MASK | ACC_INT_MASK,
                                 ESP_EXT1_WAKEUP_ANY_HIGH);
    Serial.flush();

#if YANCHY_FEATURE_TRIP
    if (TimerOption::isRunning() || TripOption::isRunning()) {
#else
    if (TimerOption::isRunning()) {
#endif
        esp_sleep_enable_timer_wakeup(10ULL * 1000000ULL);
    }
    // Games / Level stay awake via their run*Loop().

    esp_deep_sleep_start();
}

void Yanchy::updateBatteryVoltage() {
    float voltage = static_cast<float>(analogReadMilliVolts(BATT_ADC_PIN)) / 1000.0f * 2.0f;
    voltage *= 100.f;
    voltage = std::floor(voltage);
    voltage /= 100.f;

    // Map the usable range 3.6 V (empty) -> 4.2 V (full) onto 0-100 %.
    voltage = std::clamp(voltage, 3.6f, 4.2f);
    voltage -= 3.6f;
    voltage = std::round(voltage * (100.0f / 0.6f));
    _screenInfo.battery = static_cast<uint8_t>(voltage);
}

void Yanchy::updateData() {
    [[maybe_unused]] const char* days[] ={"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};

    tmElements_t rtcTime;
    _smallRTC.read(rtcTime);

    DateTime time;
    time.second = rtcTime.Second;
    time.minute = rtcTime.Minute;
    time.hour = rtcTime.Hour;
    time.day = rtcTime.Day;
    time.month = rtcTime.Month;
    time.year = rtcTime.Year;
    time.dayOfTheWeek = rtcTime.Wday;

    ESP_LOGD("UpdateData","UTC: %s %02d/%02d/%04d %02d:%02d:%02d"
              ,days[time.dayOfTheWeek], time.day,time.month,2000+time.year, time.hour, time.minute, time.second);

    _screenInfo.time = getLocalTime(time);

    // Effective day boundary at sleep end, same roll as updateStepHistory():
    // before sleep end the BMA423 still holds the previous day's steps, so the
    // boundary is "yesterday" until sleep end. Julian days are consecutive, so
    // the comparison is unambiguous across month/year rollovers (the old
    // day-of-month compare could miss a day change or fire spuriously).
    int32_t todayJulian = getJulianDay(
        _screenInfo.time.year + 2000,
        _screenInfo.time.month,
        _screenInfo.time.day);
    if (SettingsHelper::isBeforeSleepEnd(_screenInfo.time.hour)) {
        todayJulian--;
    }

    // Cold boot / power loss: the RTC_NOINIT sentinel holds garbage, so seed the
    // day guard with today's boundary. This stops the first end-of-sleep wake
    // from mistaking the uninitialised value for a new day and wiping the BMA423
    // counter that survived the reset. On deep-sleep wakes the sentinel is set
    // and the stored day is kept (RTC_NOINIT is not re-initialized).
    if (_lastResetDayInit != LAST_RESET_DAY_MAGIC) {
        _lastResetDayInit = LAST_RESET_DAY_MAGIC;
        _lastResetDay = todayJulian;
    }

    // Daily step reset at end-of-sleep, independent of wake reason: the RTC
    // alarm can miss the exact end-of-sleep minute, and button wakes never hit
    // it. Reset on the first wake where the sleep-end day boundary rolled and
    // we are past sleep end, so steps before sleep end are never wiped.
    // sleepEnd=24 puts the boundary at midnight: the day change alone resets
    // (hour >= 24 could never fire).
    // Diagnostic: log the reset decision on every wake so a non-firing reset can
    // be traced from the monitor (remove once the reset is confirmed working).
    const bool resetReady = _accelerometerStatus;
    const bool dayRolled = (_lastResetDay != todayJulian);
    const bool pastSleepEnd = !SettingsHelper::isBeforeSleepEnd(_screenInfo.time.hour);
    ESP_LOGI(TAG, "StepReset chk: accel=%d lastDay=%d todayJulian=%d sleepEnd=%d hour=%d -> %s",
             (int)resetReady, _lastResetDay, (int)todayJulian,
             SettingsHelper::getSleepEnd(), _screenInfo.time.hour,
             (resetReady && dayRolled && pastSleepEnd) ? "RESET" : "skip");
    if (resetReady && dayRolled && pastSleepEnd) {
        // setup() calls updateData() before setupAccelerometer(), and the
        // BMA423 constructor reruns on every boot (nulling its bus pointers)
        // while _accelerometerStatus survives in RTC: a deep-sleep wake can
        // reach here with the sensor not begun. Bring it up (idempotent) and
        // reset only once the sensor is live; on failure the day guard is not
        // advanced, so the next wake retries.
        setupAccelerometer();
        if (_accelerometerStatus && _accelerometer.resetStepCounter()) {
            _lastResetDay = todayJulian;
            ESP_LOGI(TAG, "Step counter reset (julian day %d, after sleep end)", (int)todayJulian);
            Dmesg::push("step-reset");
        }
    }

    ESP_LOGD("UpdateData","localtime: %s %02d/%02d/%04d %02d:%02d:%02d"
        ,days[_screenInfo.time.dayOfTheWeek], _screenInfo.time.day,_screenInfo.time.month,2000+_screenInfo.time.year,
         _screenInfo.time.hour, _screenInfo.time.minute, _screenInfo.time.second);

    updateBatteryVoltage();

    // Performance plan lot 2: getBlob() allocates a vector and reads the
    // whole blob on every wake. getBlobSize() only queries the size (no
    // allocation, no data read) — enough for the hasAlarm flag.
    _screenInfo.hasAlarm = _nvs.getBlobSize("alarm") > 0;

    _screenInfo.humanInSleep = (_screenInfo.time.hour >= SettingsHelper::getSleepStart()
                                && _screenInfo.time.hour < SettingsHelper::getSleepEnd());
    // Read the step counter whenever the sensor is up, including cold boots:
    // on a chip reset (flash) the RTC statics are reloaded to their initial
    // values (_displayFullInit = true), so the old !_displayFullInit gate made
    // the first draw show 0 steps while the BMA423 counter lived on. Before
    // setupAccelerometer() runs, _accelerometerStatus is false, so getCounter()
    // is never called on a sensor that was not begun.
    if (_accelerometerStatus) {
        uint32_t steps;
        if (_accelerometer.getCounter(steps)) {
            _screenInfo.steps = steps;
        } else {
            // Failed read: keep the previous step count instead of showing 0.
            ESP_LOGW(TAG, "Step counter read failed, keeping previous value");
        }
        updateStepHistory();
    }

    if (_displayFullInit) {
        int64_t drift = _nvs.getInt("drift", 0);
        bool driftFast = _nvs.getInt("drift_fast", 0);
        // NVS may hold a stale/corrupt value (bad flash, partial write): reject
        // anything outside a sane range (|drift| <= 3600 centiseconds/hour is
        // ~15 sec/day, far beyond any real crystal drift) instead of feeding a
        // bogus value to SmallRTC::setDrift.
        if (drift < -3600 || drift > 3600) {
            ESP_LOGW(TAG, "Ignoring corrupt drift in NVS: %lld", (long long)drift);
            _nvs.setInt("drift", (int32_t) 0);
            drift = 0;
        }
        if (drift != 0) {
            _smallRTC.setDrift(drift, driftFast, false);
            // NVS stores centiseconds per HOUR (SmallRTC::getDrift): x24 -> sec/day.
            ESP_LOGI(TAG, "Drift reloaded from NVS: %+.2f sec/day (%s)",
                     drift * 24.0f / 100.0f, driftFast ? "fast" : "slow");
        } else {
            ESP_LOGI(TAG, "No drift calibration in NVS");
        }
    }

}

void Yanchy::updateMenu() {
    _screenInfo.title = _menu.getTitle();
    _screenInfo.description = _menu.getDescription();
    _screenInfo.description2 = _menu.getDescriptionLine2();
    _screenInfo.onMainOption = _menu.isMainOption();
    _screenInfo.currentOption = _menu.getCurrentItem();
}

void Yanchy::updateStepHistory() {
    if (!_accelerometerStatus) return;

    uint32_t currentSteps = 0;
    bool readOk = _accelerometer.getCounter(currentSteps);
    // Roll on the step counter's own day boundary (sleep end), not midnight:
    // before sleep end the BMA423 still holds the previous day's steps, so a
    // midnight roll stamps them into a fresh "today" slot and the graph
    // double-counts yesterday all morning. Julian days are consecutive, so
    // "today - 1" is exactly yesterday.
    int32_t today = getJulianDay(
        _screenInfo.time.year + 2000,
        _screenInfo.time.month,
        _screenInfo.time.day
    );
    if (SettingsHelper::isBeforeSleepEnd(_screenInfo.time.hour)) {
        today--;
    }

    bool dayChanged = (today != _stepHistory.lastSavedDay);
    if (dayChanged) {
        if (_stepHistory.lastSavedDay != 0) {
            for (int i = 6; i > 0; --i) {
                _stepHistory.steps[i] = _stepHistory.steps[i-1];
            }
        }
        _stepHistory.steps[0] = 0;
        _stepHistory.lastSavedDay = today;
    }

    // On a failed read keep the previous count instead of stamping 0 into the
    // current-day slot (a new day already starts at 0 via the roll above).
    if (readOk) {
        _stepHistory.steps[0] = currentSteps;
    } else {
        ESP_LOGW(TAG, "Step history read failed, keeping previous count");
    }

    // One NVS write per day roll only (wear-safe); the current-day slot
    // self-heals on the next wake because the BMA423 counter survives resets.
    if (dayChanged) saveStepHistory();
}

// NVS blob "steps_hist": 7 step counts + lastSavedDay, so the graph survives
// chip resets (flash) instead of restarting empty like the RTC copy.
void Yanchy::loadStepHistory() {
    uint32_t values[8];
    if (!_nvs.getBlob("steps_hist", reinterpret_cast<uint8_t*>(values), sizeof(values))) return;
    for (int i = 0; i < 7; ++i) _stepHistory.steps[i] = values[i];
    _stepHistory.lastSavedDay = static_cast<uint16_t>(values[7]);
}

void Yanchy::saveStepHistory() {
    uint32_t values[8];
    for (int i = 0; i < 7; ++i) values[i] = _stepHistory.steps[i];
    values[7] = _stepHistory.lastSavedDay;
    // Log failures: a silent write failure means the history is lost on the
    // next chip reset with no way to diagnose it from the monitor.
    if (!_nvs.setBlob("steps_hist", reinterpret_cast<uint8_t*>(values), sizeof(values))) {
        ESP_LOGE(TAG, "NVS setBlob 'steps_hist' failed: step history not persisted");
    }
}


void Yanchy::setupAccelerometer() {
    if (!_accelerometer.begin(&Yanchy::readRegisterHelper, &Yanchy::writeRegisterHelper, delay)) {
        // Sensor not up: gate counter reads and the step reset on it.
        _accelerometerStatus = false;
        return;
    }

    // Log the live accel ODR every boot: the register survives deep sleep, so
    // this is the sensor's real configured rate (0x07=50Hz, 0x08=100Hz, 0x09=200Hz).
    {
        Acfg cur;
        if (_accelerometer.getAccelConfig(cur)) {
            ESP_LOGI(TAG, "BMA423 accel ODR=0x%02X (0x07=50Hz, 0x08=100Hz, 0x09=200Hz)",
                     (unsigned)cur.odr);
        }
    }

    if (_accelerometer.wasAlreadyConfigured()) {
        // ESP32 reset (flash, crash) with the BMA423 powered: its registers and
        // step counter survived. Skip the whole re-config — rewriting accel
        // config / features would risk resetting the day's count. Clearing the
        // INT1 mapping is independent of the step counter, so drop a stray
        // any-motion wake mapping here (a test build enabled it and the sensor
        // kept it across resets, waking on every arm movement).
        _accelerometer.enableAnyNoMotionInterrupt(false);
        _accelerometerStatus = true;
        return;
    }

    // Full watch sensor configuration lives in BMA423::applyWatchConfiguration()
    // (single source of truth, also re-applied after a hard reset).
    _accelerometer.applyWatchConfiguration();
    _accelerometerStatus = true;
}

DateTime Yanchy::getLocalTime(DateTime utcTime) {
    struct tm tm_utc = {};
    tm_utc.tm_year = utcTime.year + 2000 - 1900;
    tm_utc.tm_mon  = utcTime.month - 1;
    tm_utc.tm_mday = utcTime.day;
    tm_utc.tm_hour = utcTime.hour;
    tm_utc.tm_min  = utcTime.minute;
    tm_utc.tm_sec  = utcTime.second;
    tm_utc.tm_isdst = 0;

    time_t utcTimeT = SettingsHelper::utcMktime(&tm_utc);

    struct tm localTM;
    localtime_r(&utcTimeT, &localTM);

    // Debug output on every wake: gated behind YANCHY_LOG_VERBOSE (lot 1).
    ESP_LOGD("getLocalTime", "UTC  : %04d-%02d-%02d %02d:%02d:%02d (time_t=%lld)",
        utcTime.year + 2000, utcTime.month, utcTime.day,
        utcTime.hour, utcTime.minute, utcTime.second, (long long)utcTimeT);
    ESP_LOGD("getLocalTime", "Local: %04d-%02d-%02d %02d:%02d:%02d (DST=%d, TZ=%s)",
        localTM.tm_year + 1900, localTM.tm_mon + 1, localTM.tm_mday,
        localTM.tm_hour, localTM.tm_min, localTM.tm_sec, localTM.tm_isdst, getenv("TZ") ?: "unset");

    DateTime localTime;
    localTime.second = localTM.tm_sec;
    localTime.minute = localTM.tm_min;
    localTime.hour = localTM.tm_hour;
    localTime.day = localTM.tm_mday;
    localTime.month = localTM.tm_mon + 1;
    localTime.year = (localTM.tm_year + 1900) - 2000;
    localTime.dayOfTheWeek = localTM.tm_wday;

    return localTime;
}


uint16_t Yanchy::readRegisterHelper(uint8_t address, uint8_t reg, uint8_t *data, uint16_t len) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    Wire.endTransmission();
    Wire.requestFrom((uint8_t) address, (uint8_t) len);
    uint8_t i = 0;
    while (Wire.available()) {
        data[i++] = Wire.read();
    }
    return 0;
}

uint16_t Yanchy::writeRegisterHelper(uint8_t address, uint8_t reg, uint8_t *data, uint16_t len) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    Wire.write(data, len);
    return (0 != Wire.endTransmission());
}
