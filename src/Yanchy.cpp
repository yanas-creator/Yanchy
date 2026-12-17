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
#include "Watchy/wave1681.h"
#if YANCHY_FEATURE_WEATHER
#include "MenuOptions/MeteoCache.h"
#endif
#include "CronJobs.h"
#include "log.h"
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
int Yanchy::_lastResetDay = -1;
bool Yanchy::_ismenuVisibleRTC = false;
StepHistory Yanchy::_stepHistory;

SmallRTC Yanchy::_smallRTC;
static const char* TAG = "Yanchy";

// Conversion to Julian day (number of days since a fixed epoch)
int32_t getJulianDay(int year, int month, int day) {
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

// UTC conversion (struct tm) → time_t WITHOUT relying on the system timezone
// Howard Hinnant days_from_civil algorithm (FIXED)
static time_t utc_mktime(const struct tm *tm_utc) {
    int year = tm_utc->tm_year + 1900;      // e.g. 126 for 2026
    int month = tm_utc->tm_mon + 1;         // 0-based → 1..12
    int day = tm_utc->tm_mday;
    int hour = tm_utc->tm_hour;
    int min = tm_utc->tm_min;
    int sec = tm_utc->tm_sec;

    // Critical fix: month adjustment per Howard Hinnant's spec
    year -= (month <= 2);
    int32_t era = (year >= 0 ? year : year - 399) / 400;
    unsigned yoe = static_cast<unsigned>(year - era * 400);  // [0, 399]
    unsigned m_adj = static_cast<unsigned>(month + (month > 2 ? -3 : 9));  // [0, 11]
    unsigned doy = (153U * m_adj + 2U) / 5U + static_cast<unsigned>(day - 1);  // [0, 365]
    unsigned doe = yoe * 365U + yoe / 4U - yoe / 100U + doy;  // [0, 146096]
    int64_t days = era * 146097LL + static_cast<int64_t>(doe) - 719468LL;

    return days * 86400LL + hour * 3600LL + min * 60LL + sec;
}

Yanchy::Yanchy() : _display(WatchyDisplay(DISPLAY_CS, DISPLAY_DC, DISPLAY_RES, DISPLAY_BUSY)),
        _screenInfo(), _screen(&_display, _screenInfo, &_nvs), _ntp(&_smallRTC),
        _alarmHandler(&_smallRTC, &_accelerometer, &_accelerometerStatus, &_nvs),
        _menu(&_ntp, &_accelerometer, &_smallRTC, &_screen, &_nvs, &_alarmHandler) { }


void Yanchy::setup() {
    esp_sleep_wakeup_cause_t wakeupReason = esp_sleep_get_wakeup_cause();

    Serial.begin(115200);

    pinMode(VIB_MOTOR_PIN, OUTPUT);
    digitalWrite(VIB_MOTOR_PIN, LOW);
    gpio_hold_dis((gpio_num_t)VIB_MOTOR_PIN);

    Wire.begin(SDA, SCL);
    _nvs.begin();
    WiFiHelper::setNvs(&_nvs);
    SettingsHelper::setNvs(&_nvs);
#if YANCHY_FEATURE_WEATHER
    MeteoCache::setNvs(&_nvs);
#endif

    // ⚠️ CRITICAL: configure the timezone BEFORE any time() call
    // (after NVS so a portal-stored value is taken into account)
    SettingsHelper::applyTimezone();
    _alarmHandler.reloadSystemAlarms();

    configureCronJobs(_cronScheduler);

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

    // Check scheduled tasks on every boot/wake-up,
    // regardless of the reason (RTC, button, accelerometer, timer...).
    // updateData() must be called before runDue() so the local time and
    // battery level are up to date.
    if (_cronScheduler.runDue(_screenInfo.time, _screenInfo.battery)) {
        // A task may be long (Wi-Fi / weather): re-read the data
        // after it runs before continuing initialization.
        updateData();
    }

    _screenInfo.menuVisible = _ismenuVisibleRTC;

    updateMenu();

    handleWakeUp(wakeupReason);

    // During a game, the bubble level or the Vault: stay awake (button polling
    // + continuous frames). Exit via Back (_active = false), then deep sleep.
    // Performance plan lot 1: the awake polling loops run at 80 MHz instead
    // of the 240 MHz default (plenty for 2D e-ink rendering; datasheet:
    // 30-68 mA @ 240 MHz vs 20-31 mA @ 80 MHz, WiFi/BT off). The frequency
    // is lowered only when a loop actually runs, and restored right after.
    bool ranAwakeLoop = false;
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
        runFastWaveLoop();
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


void Yanchy::handleWakeUp(esp_sleep_wakeup_cause_t reason) {
    switch (reason) {
        case ESP_SLEEP_WAKEUP_EXT0:
            // === END-OF-SLEEP DETECTION ===
            if (_screenInfo.time.hour == SettingsHelper::getSleepEnd() && _screenInfo.time.minute == 0) {
                if (_lastResetDay != _screenInfo.time.day) {
                    _accelerometer.resetStepCounter();
                    _lastResetDay = _screenInfo.time.day;
                }
            }
            _menu.tick(); // external RTC wake-up: no timer time to add
            updateData();
            updateMenu(); // Always show the menu on RTC wake-up (optional)
            _alarmHandler.handle(&_screenInfo);
            _screen.update(true);
            break;

        case ESP_SLEEP_WAKEUP_EXT1: {
            uint64_t wakeupBit = esp_sleep_get_ext1_wakeup_status();
            bool bPartial = true;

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
#if YANY_GAME
                // Shims expand to false/0 for disabled games (see features.h).
                const bool selectChordGame = YGAME_SOK_RUNNING || YGAME_MINE_RUNNING;
#endif
                // Confirm a simultaneous press by reading the pins after a short
                // debounce. This runs for any LEFT/RIGHT press (not only during a
                // game) so the Prev+Next chord can also toggle the global color
                // inversion; SELECT joins the mask for the Sokoban / Minesweeper
                // chords.
                uint64_t chordMask = LEFT_BTN_MASK | RIGHT_BTN_MASK;
#if YANY_GAME
                if (selectChordGame) chordMask |= SELECT_BTN_MASK;
#endif
                if (wakeupBit & chordMask) {
                    delay(30);
                    const bool leftDown   = (digitalRead(LEFT_BTN_PIN) == HIGH);
                    const bool rightDown  = (digitalRead(RIGHT_BTN_PIN) == HIGH);
                    prevNextChord = leftDown && rightDown;
#if YANY_GAME
                    const bool selectDown = selectChordGame && (digitalRead(SELECT_BTN_PIN) == HIGH);
                    if (selectChordGame && !prevNextChord) {
                        if (leftDown && selectDown) {
                            selectChord = YGAME_SOK_UNDO;
                        } else if (rightDown && selectDown) {
                            selectChord = YGAME_SOK_RESTART;
                        }
                    }
#endif // YANY_GAME
                }

                if (prevNextChord) {
                    if (_menu.onPrevNextPressed()) {
                        // A game option consumed the chord (move / drop / undo, ...).
                        updateMenu();
                        _screenInfo.menuVisible = true;
                    } else {
                        // No option consumed it: toggle the global color inversion.
                        _screen.toggleInverted();
                        bPartial = false; // clean full refresh on the polarity change
                    }
                } else if (selectChord != 0) {
                    _menu.onSelectChord(selectChord);
                    updateMenu();
                    _screenInfo.menuVisible = true;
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

            _screen.update(bPartial);
            break;
        }

        case ESP_SLEEP_WAKEUP_TIMER:
            ESP_LOGE("Yanchy", "ESP_SLEEP_WAKEUP_TIMER");
            // Timer: TimerOption / TripOption (Tetris/Pong stay awake).
            updateData();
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

    bool prevSelect = false;
    bool prevBack = false;
    bool prevLeft = false;
    bool prevRight = false;
    uint32_t lastMs = millis();

    ESP_LOGE("Yanchy", "Snake loop start (no deep-sleep)");
    waitButtonsReleased();

    // Arm the custom fast waveform (same config as the other games, validated
    // v1.22.21). Initial screen via a partial seed (fastDiff off), no full refresh needed:
    // no grey residue. Snake only redraws on change (needRedraw), so the
    // differential runs only when the board actually changes.
    const bool fastReady = _display.epd2.loadFastWaveform();
    updateMenu();
    _screenInfo.menuVisible = true;
    _screen.update(true); // partial seed (FastWave entry needs no full refresh)
    if (fastReady) {
        _display.epd2.resetTopUp();
        _display.epd2.fastDiffEnabled = true;
        _display.epd2.topupBb = 12;
        _display.epd2.topupWw = 0;
        _display.epd2.fastTopUpEnabled = true;
        ESP_LOGE("Yanchy", "Snake on FastWave (drive 10, BB top-up=12)");
    } else {
        ESP_LOGE("Yanchy", "Snake FastWave arm failed -> OTP partial fallback");
    }

    while (SnakeOption::isActive()) {
        const bool right  = digitalRead(RIGHT_BTN_PIN)  == HIGH;
        const bool left   = digitalRead(LEFT_BTN_PIN)   == HIGH;
        const bool select = digitalRead(SELECT_BTN_PIN) == HIGH;
        const bool back   = digitalRead(BACK_BTN_PIN)   == HIGH;
        const uint32_t now = millis();
        uint64_t bits = 0;

        // Left/right: rising edge + latch (each tap counts). The old repeat-
        // while-held missed short taps whenever the differential's ~120 ms BUSY
        // spin overlapped the press; rising-edge latch is timing-robust like
        // Select/Back. Snake queues turns (_pendingDir), so no auto-repeat needed.
        if (left && !prevLeft)  bits |= LEFT_BTN_MASK;
        if (right && !prevRight) bits |= RIGHT_BTN_MASK;

        if (select && !prevSelect) bits |= SELECT_BTN_MASK;
        if (back   && !prevBack)   bits |= BACK_BTN_MASK;
        prevSelect = select;
        prevBack   = back;
        prevLeft   = left;
        prevRight  = right;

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

    _display.epd2.fastDiffEnabled = false; // back to OTP outside Snake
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

    bool prevSelect = digitalRead(SELECT_BTN_PIN) == HIGH;
    bool prevLeft   = digitalRead(LEFT_BTN_PIN)   == HIGH;
    bool prevRight  = digitalRead(RIGHT_BTN_PIN)  == HIGH;
    bool prevBack   = digitalRead(BACK_BTN_PIN)   == HIGH;

    ESP_LOGE("Yanchy", "Vault loop start (no deep-sleep)");

    while (VaultViewOption::isActive() && !VaultViewOption::isUnlocked()) {
        const bool right  = digitalRead(RIGHT_BTN_PIN)  == HIGH;
        const bool left   = digitalRead(LEFT_BTN_PIN)   == HIGH;
        const bool select = digitalRead(SELECT_BTN_PIN) == HIGH;
        const bool back   = digitalRead(BACK_BTN_PIN)   == HIGH;

        uint64_t bits = 0;

        if (right  && !prevRight)  bits |= RIGHT_BTN_MASK;
        if (left   && !prevLeft)   bits |= LEFT_BTN_MASK;
        if (select && !prevSelect) bits |= SELECT_BTN_MASK;
        if (back   && !prevBack)   bits |= BACK_BTN_MASK;

        prevRight  = right;
        prevLeft   = left;
        prevSelect = select;
        prevBack   = back;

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

    // Arm the custom fast waveform (same config as Sokoban/Tetris, validated
    // v1.22.21). Initial screen via a partial seed (fastDiff off), no full refresh needed:
    // no grey residue. Ball physics ticks per frame; only the display path
    // changes (differential vs OTP).
    const bool fastReady = _display.epd2.loadFastWaveform();
    updateMenu();
    _screenInfo.menuVisible = true;
    _screen.update(true); // partial seed (FastWave entry needs no full refresh)
    if (fastReady) {
        _display.epd2.resetTopUp();
        _display.epd2.fastDiffEnabled = true;
        _display.epd2.topupBb = 12;
        _display.epd2.topupWw = 0;
        _display.epd2.fastTopUpEnabled = true;
        ESP_LOGE("Yanchy", "Pong on FastWave (drive 10, BB top-up=12)");
    } else {
        ESP_LOGE("Yanchy", "Pong FastWave arm failed -> OTP partial fallback");
    }

    while (PongOption::isActive()) {
        const bool right  = digitalRead(RIGHT_BTN_PIN)  == HIGH;
        const bool left   = digitalRead(LEFT_BTN_PIN)   == HIGH;
        const bool select = digitalRead(SELECT_BTN_PIN) == HIGH;
        const bool back   = digitalRead(BACK_BTN_PIN)   == HIGH;

        uint64_t bits = 0;
        const uint32_t now = millis();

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

    _display.epd2.fastDiffEnabled = false; // back to OTP outside Pong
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

    // Arm the custom fast waveform (same config as Sokoban/Tetris, validated
    // v1.22.21). Initial screen via a partial seed (fastDiff off), no full refresh needed:
    // no grey residue. Ball physics ticks per frame; only the display path
    // changes (differential vs OTP).
    const bool fastReady = _display.epd2.loadFastWaveform();
    updateMenu();
    _screenInfo.menuVisible = true;
    _screen.update(true); // partial seed (FastWave entry needs no full refresh)
    if (fastReady) {
        _display.epd2.resetTopUp();
        _display.epd2.fastDiffEnabled = true;
        _display.epd2.topupBb = 12;
        _display.epd2.topupWw = 0;
        _display.epd2.fastTopUpEnabled = true;
        ESP_LOGE("Yanchy", "Breakout on FastWave (drive 10, BB top-up=12)");
    } else {
        ESP_LOGE("Yanchy", "Breakout FastWave arm failed -> OTP partial fallback");
    }

    while (BreakoutOption::isActive()) {
        const bool right  = digitalRead(RIGHT_BTN_PIN)  == HIGH;
        const bool left   = digitalRead(LEFT_BTN_PIN)   == HIGH;
        const bool select = digitalRead(SELECT_BTN_PIN) == HIGH;
        const bool back   = digitalRead(BACK_BTN_PIN)   == HIGH;

        uint64_t bits = 0;
        const uint32_t now = millis();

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

    _display.epd2.fastDiffEnabled = false; // back to OTP outside Breakout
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
    bool prevSelect=false, prevBack=false;
    uint32_t lastFlapMs=0;
    ESP_LOGE("Yanchy", "Flappy loop start (no deep-sleep)");
    waitButtonsReleased();

    // Arm the custom fast waveform (same config as the other games, validated
    // v1.22.21). Initial screen via a partial seed (fastDiff off), no full refresh needed:
    // no grey residue. Bird physics ticks per frame; only the display path
    // changes (differential vs OTP).
    const bool fastReady = _display.epd2.loadFastWaveform();
    updateMenu();
    _screenInfo.menuVisible = true;
    _screen.update(true); // partial seed (FastWave entry needs no full refresh)
    if (fastReady) {
        _display.epd2.resetTopUp();
        _display.epd2.fastDiffEnabled = true;
        _display.epd2.topupBb = 12;
        _display.epd2.topupWw = 0;
        _display.epd2.fastTopUpEnabled = true;
        ESP_LOGE("Yanchy", "Flappy on FastWave (drive 10, BB top-up=12)");
    } else {
        ESP_LOGE("Yanchy", "Flappy FastWave arm failed -> OTP partial fallback");
    }

    while (FlappyOption::isActive()) {
        const bool right=digitalRead(RIGHT_BTN_PIN)==HIGH;
        const bool left=digitalRead(LEFT_BTN_PIN)==HIGH;
        const bool select=digitalRead(SELECT_BTN_PIN)==HIGH;
        const bool back=digitalRead(BACK_BTN_PIN)==HIGH;
        const uint32_t now=millis();
        uint64_t bits=0;
        // Select, Prev or Next flap the wings (software debouncing).
        if ((right||left||select) && now-lastFlapMs>=110) {
            if(select) bits|=SELECT_BTN_MASK;
            else if(right) bits|=RIGHT_BTN_MASK;
            else bits|=LEFT_BTN_MASK;
            lastFlapMs=now;
        }
        if(back&&!prevBack) bits|=BACK_BTN_MASK;
        prevBack=back; prevSelect=select;
        if(bits) _menu.handleButtonPress(bits);
        _menu.tick();
        updateMenu();
        _screenInfo.menuVisible=true;
        _screen.update(true);
        delay(5);
    }
    _display.epd2.fastDiffEnabled = false; // back to OTP outside Flappy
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

    bool prevBack = false;
    bool prevSelect = false;

    ESP_LOGE("Yanchy", "BubbleLevel loop start (no deep-sleep)");

    // Arm the custom fast waveform (same config as the games, validated v1.22.21).
    // The level redraws continuously (bubble follows the accelerometer); the
    // differential makes each update ~120 ms instead of ~458 ms OTP. Partial seed
    // before the loop (fastDiff off) seeds the shadow; then fastDiff on.
    const bool fastReady = _display.epd2.loadFastWaveform();
    updateMenu();
    _screenInfo.menuVisible = true;
    _screen.update(true); // partial seed (FastWave entry needs no full refresh)
    if (fastReady) {
        _display.epd2.resetTopUp();
        _display.epd2.fastDiffEnabled = true;
        _display.epd2.topupBb = 12;
        _display.epd2.topupWw = 0;
        _display.epd2.fastTopUpEnabled = true;
        ESP_LOGE("Yanchy", "BubbleLevel on FastWave (drive 10, BB top-up=12)");
    } else {
        ESP_LOGE("Yanchy", "BubbleLevel FastWave arm failed -> OTP partial fallback");
    }

    while (BubbleLevelOption::isActive()) {
        const bool back   = digitalRead(BACK_BTN_PIN) == HIGH;
        const bool select = digitalRead(SELECT_BTN_PIN) == HIGH;

        // Select : Start / Stop
        if (select && !prevSelect) {
            _menu.handleButtonPress(SELECT_BTN_MASK);
        }
        // Back : quitter
        if (back && !prevBack) {
            _menu.handleButtonPress(BACK_BTN_MASK);
        }
        prevSelect = select;
        prevBack = back;

        updateMenu();
        _screenInfo.menuVisible = true;
        _screen.update(true);

        delay(5);
    }

    _display.epd2.fastDiffEnabled = false; // back to OTP outside BubbleLevel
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

    // Arm the custom fast waveform (same config as Sokoban, validated v1.22.21).
    // Initial screen via a partial seed (fastDiff off) — FastWave entry needs no
    // full refresh. Gravity keeps running on real millis, so the game speed is
    // unaffected by the refresh rate.
    const bool fastReady = _display.epd2.loadFastWaveform();
    updateMenu();
    _screenInfo.menuVisible = true;
    _screen.update(true); // partial seed (FastWave entry needs no full refresh)
    if (fastReady) {
        _display.epd2.resetTopUp();
        _display.epd2.fastDiffEnabled = true;
        _display.epd2.topupBb = 12;
        _display.epd2.topupWw = 0;
        _display.epd2.fastTopUpEnabled = true;
        ESP_LOGE("Yanchy", "Tetris on FastWave (drive 10, BB top-up=12)");
    } else {
        ESP_LOGE("Yanchy", "Tetris FastWave arm failed -> OTP partial fallback");
    }

    while (TetrisOption::isActive()) {
        const bool right  = digitalRead(RIGHT_BTN_PIN)  == HIGH;
        const bool left   = digitalRead(LEFT_BTN_PIN)   == HIGH;
        const bool select = digitalRead(SELECT_BTN_PIN) == HIGH;
        const bool back   = digitalRead(BACK_BTN_PIN)   == HIGH;
        const uint32_t now = millis();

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

    _display.epd2.fastDiffEnabled = false; // back to OTP outside Tetris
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

    // Arm the custom fast waveform (validated v1.22.21 on the FastWave test
    // loop: disk black, trail clear, ~152 ms/move vs 458 ms OTP). The initial
    // screen goes through a partial seed (fastDiff still off) — FastWave entry
    // needs no full refresh; the partial seeds the differential shadow to what
    // the glass shows. The moves then run the differential.
    // Falls back to OTP if the LUT fails to load.
    const bool fastReady = _display.epd2.loadFastWaveform();
    updateMenu();
    _screenInfo.menuVisible = true;
    _screen.update(true); // partial seed (FastWave entry needs no full refresh)
    if (fastReady) {
        _display.epd2.resetTopUp();          // no stale history from a prior session
        _display.epd2.fastDiffEnabled = true;
        _display.epd2.topupBb = 12;          // black top-up: stalled-transition fix
        _display.epd2.topupWw = 0;           // white drive weak, WW re-drive = grey
        _display.epd2.fastTopUpEnabled = true;
        ESP_LOGE("Yanchy", "Sokoban on FastWave (drive 10, BB top-up=12, ~152 ms/move)");
    } else {
        ESP_LOGE("Yanchy", "Sokoban FastWave arm failed -> OTP partial fallback (~458 ms/move)");
    }

    while (SokobanOption::isActive()) {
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

    _display.epd2.fastDiffEnabled = false; // back to OTP outside Sokoban
    // Full OTP refresh on exit: clears any differential residue and leaves the
    // glass in a clean, known state (watchface) before deep sleep.
    _screen.update(false);
    ESP_LOGE("Yanchy", "Sokoban loop end -> full refresh -> deep sleep");
}
#endif // YANCHY_FEATURE_GAME_SOKOBAN

#if YANCHY_FEATURE_FASTWAVE
// FastWave test loop: move a sprite on the glass with the custom fast
// differential waveform. Ghosting (a trail behind the sprite) and the frame
// rate (busy microseconds per move) are the two things being measured. Not a
// game; a development tool for the e-ink fast port (see TODO.md).
//
//   Left / Right : move horizontally   Select : move up
//   Left + Right : move down (chord)   Back   : quit
//   Left + Select: white-drive isolation diagnostic (once per press)
void Yanchy::runFastWaveLoop() {
    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    pinMode(BACK_BTN_PIN, INPUT);

    ESP_LOGE("Yanchy", "FastWave test loop start (sprite + frame rate)");
    waitButtonsReleased();

    // Arm the custom fast waveform. The initial draw below goes through the
    // OTP partial (fastDiff still off), which seeds the differential shadow to
    // what the glass will show; the moves then use the differential.
    const bool fastReady = _display.epd2.loadFastWaveform();

    const int SZ   = 24;          // sprite edge, px
    const int STEP = 4;           // px per move — reduced from 8: less self-overlap, white drive easier to clear old position
    const int MAXC = 200 - SZ;
    int sx = (200 - SZ) / 2;
    int sy = (200 - SZ) / 2;

    // Initial frame: white glass + black sprite. Seeds the shadow.
    _display.setFullWindow();
    _display.fillScreen(GxEPD_WHITE);
    _display.fillCircle(sx + SZ / 2, sy + SZ / 2, SZ / 2, GxEPD_BLACK);
    _display.display(true);

    if (fastReady) {
        _display.epd2.fastDiffEnabled = true;
        // BB top-up ON (reference shipped config, ring depth 12): the grey disk
        // is a stalled W->B transition the driver classes "unchanged" and never
        // re-drives (PITFALLS: NEW==OLD = no drive). The mask re-drives every
        // pixel that changed within the last topupBb frames and is black now,
        // through the black block, for free. WW stays 0: measured on this glass,
        // WW=4 re-drove the trail through the weak to-white drive and the trainée
        // came back grey (wave1681.h: "the to-white drive lands short ... sits
        // grey") — the reference keeps ww 0 for the same reason. reset_tp must
        // stay 0 with trail chasing.
        _display.epd2.topupBb = 12;
        _display.epd2.topupWw = 0;
        _display.epd2.fastTopUpEnabled = true;
        ESP_LOGE("Yanchy", "FastWave moves, BB top-up=12, WW=0 (white drive weak)");
    }

    // White-drive isolation diagnostic (Left+Select chord). The trail is now
    // a binary question: BW pixels (black->white) get VSH1 for 14 frames and
    // never whiten, while WB pixels (white->black) darken with VSL — same
    // voltage, same frames, opposite result. Most likely read: the VSH1 rail
    // is dead on this board (the block-order swap never proved white: BW
    // pixels stayed black under VSL, indistinguishable from a dead VSH1).
    // Isolate the white drive: force a frame where ONLY the black->white
    // transition is driven and watch the glass.
    //
    //   1. Seed: solid BLACK frame through the OTP partial (fastDiff off) —
    //      glass and shadow are both all-black.
    //   2. Solid WHITE frame through the differential (fastDiff on): every
    //      pixel classifies BW, so ONLY the white block (blk_white, VSH1
    //      rail) drives. No black drive anywhere in the frame.
    //
    // Glass whitens    -> VSH1 rail alive; the trail fault is elsewhere
    //                     (one-shot drive strength, classification timing).
    // Glass stays black -> white drive never reaches the ink on this board.
    //                     Next lever: scope VSH1, or verify the 0x04 POR
    //                     write landed (voltage bytes logged at arm).
    auto whiteDriveIsolation = [&]() {
        ESP_LOGE("Yanchy", "White isolation: invertOutput off, seed solid black via OTP");
        _display.epd2.invertOutput = false;      // deterministic polarity for the test
        _display.epd2.fastTopUpEnabled = false;  // no re-classification through the mask
        _display.epd2.topupBb = 0;
        _display.epd2.topupWw = 0;
        _display.epd2.fastDiffEnabled = false;   // seed goes through the OTP partial
        _display.fillScreen(GxEPD_BLACK);
        _display.display(true);                  // glass + shadow all-black

        ESP_LOGE("Yanchy", "White isolation: solid white via differential (every pixel BW -> VSH1 only)");
        _display.epd2.fastDiffEnabled = true;
        _display.fillScreen(GxEPD_WHITE);
        const uint32_t t0 = micros();
        _display.display(true);                  // 15 frames x 10.08 ms ~= 151 ms expected
        const uint32_t us = micros() - t0;
        ESP_LOGE("Yanchy", "White isolation done: %u us. Glass white -> VSH1 alive, trail fault elsewhere; "
                           "glass black -> white drive dead (scope VSH1 / check 0x04 POR)",
                 (unsigned)us);
    };

    uint32_t moveCount  = 0;
    bool     prevBack   = false;
    bool     prevTriple = false;
    bool     prevWhiteTest = false;
    uint32_t lastMoveMs = 0;
    // Chord debounce: a single movement button only commits a move after it has
    // been held ALONE for DEBOUNCE_MS, so a chord (e.g. Left+Select) can form
    // first. Without this, pressing Left then Select within the sample gap fires
    // a stray left move before the chord, leaving a ghost at the old position.
    constexpr uint32_t DEBOUNCE_MS = 80;
    uint8_t  soloBtn     = 0;   // bitmask of the solo movement button (0 = none)
    uint32_t soloSinceMs = 0;   // when the current solo state began

    // (Auto-isolation removed: it desyncs the shadow — after the isolation the
    // shadow says white but the glass is black, so subsequent moves misclassify.
    // Use the Left+Select chord to run it on demand if needed.)

    while (FastWaveOption::isActive()) {
        const bool right  = digitalRead(RIGHT_BTN_PIN)  == HIGH;
        const bool left   = digitalRead(LEFT_BTN_PIN)   == HIGH;
        const bool select = digitalRead(SELECT_BTN_PIN) == HIGH;
        const bool back   = digitalRead(BACK_BTN_PIN)   == HIGH;
        const uint32_t now = millis();

        // Solo-button tracking: a chord (>=2 movement buttons held) clears the
        // solo state so no move can commit while the chord is forming.
        const int moveBtns = (right ? 1 : 0) + (left ? 1 : 0) + (select ? 1 : 0);
        uint8_t curSolo = 0;
        if (moveBtns == 1) {
            if (right)     curSolo = 1;
            else if (left) curSolo = 2;
            else           curSolo = 4;   // select
        }
        if (curSolo != soloBtn) { soloBtn = curSolo; soloSinceMs = now; }
        const bool soloSettled = curSolo && (now - soloSinceMs) >= DEBOUNCE_MS;

        bool moved = false;
        if (left && right && select) {              // triple chord: toggle LUT block order
            if (!prevTriple) {
                _display.epd2.setFastBlockOrder(!_display.epd2.fastBlockSwapped());
                ESP_LOGE("Yanchy", "FastWave LUT blocks -> %s",
                         _display.epd2.fastBlockSwapped() ? "SWAPPED" : "normal");
            }
            prevTriple = true;
        } else if (left && select) {                // chord: white-drive isolation diagnostic
            if (!prevWhiteTest) {
                prevWhiteTest = true;
                whiteDriveIsolation();
            }
        } else if (left && right) {                 // chord Prev+Next: move down
            if (now - lastMoveMs >= 130) { sy += STEP; moved = true; lastMoveMs = now; }
        } else if (soloSettled) {                   // single button, debounce passed
            if (now - lastMoveMs >= 130) {
                if (right)     sx += STEP;
                else if (left) sx -= STEP;
                else           sy -= STEP;          // select: move up
                moved = true;
                lastMoveMs = now;
            }
        }
        if (back && !prevBack) FastWaveOption::setActive(false);   // quit
        prevBack = back;
        if (!(left && right && select)) prevTriple = false;
        if (!(left && select)) prevWhiteTest = false;

        if (sx < 0)    sx = 0;
        if (sx > MAXC) sx = MAXC;
        if (sy < 0)    sy = 0;
        if (sy > MAXC) sy = MAXC;

        if (moved) {
            _display.fillScreen(GxEPD_WHITE);
            _display.fillCircle(sx + SZ / 2, sy + SZ / 2, SZ / 2, GxEPD_BLACK);
            const uint32_t t0 = micros();
            _display.display(true);                 // differential when armed
            const uint32_t us = micros() - t0;
            ++moveCount;
            ESP_LOGE("Yanchy", "FastWave move %u at (%d,%d): %u us",
                     (unsigned)moveCount, sx, sy, (unsigned)us);
        }

        delay(5);
    }

    _display.epd2.fastDiffEnabled = false;          // back to OTP outside FastWave
    _display.epd2.fastTopUpEnabled = false;
    ESP_LOGE("Yanchy", "FastWave test loop end -> deep sleep");
}
#endif // YANCHY_FEATURE_FASTWAVE

// True when a NEXT/PREV button is physically held right now. Used to decide
// whether a wake should enter the hold-to-scroll loop (a quick tap leaves the
// pin low by the time we check, so it scrolls a single option and sleeps).
bool Yanchy::isNavHeld() {
    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    return digitalRead(RIGHT_BTN_PIN) == HIGH || digitalRead(LEFT_BTN_PIN) == HIGH;
}

// Hold-to-scroll for the menu. Keeps the device awake while NEXT/PREV is held
// and walks the option list, refreshing the panel on every step so the option
// under the cursor stays visible (no "fog" navigation). The pace is bounded by
// the e-ink partial refresh (~500 ms/step): that is the physical floor, so the
// scroll is steady rather than accelerated. Exits on release, on BACK/SELECT,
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

        // Any explicit action button ends the scroll and hands control back.
        if (back || select) break;
        // Releasing the nav button ends the scroll too.
        if (!next && !prev) break;
        if (millis() - holdStartMs > kMaxHoldMs) break;

        // One scroll step in the held direction (RIGHT = next, LEFT = prev),
        // refreshed immediately so it stays visible. The ~500 ms partial refresh
        // paces the loop on its own; no extra delay is needed.
        uint64_t bits = next ? RIGHT_BTN_MASK : LEFT_BTN_MASK;
        _menu.handleButtonPress(bits);
        updateMenu();
        _screenInfo.menuVisible = true;
        _screen.update(true);
    }

    ESP_LOGE("Yanchy", "Menu scroll loop end -> deep sleep");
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

    voltage = std::clamp(voltage, 3.6f, 4.1f);
    voltage -= 3.6f;
    voltage = std::round(voltage * 200.0f);
    _screenInfo.battery = static_cast<uint8_t>(voltage);
}

void Yanchy::updateData() {
    const char* days[] ={"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};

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
    if (!_displayFullInit && _accelerometerStatus) {
        _screenInfo.steps = _accelerometer.getCounter();
        updateStepHistory();
    }

    if (_displayFullInit) {
        int64_t drift = _nvs.getInt("drift", 0);
        bool driftFast = _nvs.getInt("drift_fast", 0);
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

    uint32_t currentSteps = _accelerometer.getCounter();
    int32_t today = getJulianDay(
        _screenInfo.time.year + 2000,
        _screenInfo.time.month,
        _screenInfo.time.day
    );

    if (today != _stepHistory.lastSavedDay) {
        if (_stepHistory.lastSavedDay != 0) {
            for (int i = 6; i > 0; --i) {
                _stepHistory.steps[i] = _stepHistory.steps[i-1];
            }
        }
        _stepHistory.steps[0] = 0;
        _stepHistory.lastSavedDay = today;
    }

    _stepHistory.steps[0] = currentSteps;
}


void Yanchy::setupAccelerometer() {
    if (!_accelerometer.begin(&Yanchy::readRegisterHelper, &Yanchy::writeRegisterHelper, delay)) {
        return;
    }

    // Power audit (docs/Power_Audit.md, lead 1): LOW_POWER_MODE @ 50 Hz
    // instead of CONTINUOUS_MODE @ 200 Hz. The BMA423 step counter requires
    // ODR >= 25 Hz; 50 Hz keeps step/tilt/wakeup reliable while cutting the
    // accelerometer current from ~130-200 uA to ~30-50 uA. If step counting
    // proves inaccurate on hardware, retry at 100 Hz before giving up.
    Acfg cfg = {
        .odr = BMA4_OUTPUT_DATA_RATE_50HZ,
        .bandwidth = BMA4_ACCEL_OSR4_AVG1,
        .perf_mode = BMA4_LOW_POWER_MODE,
        .range = BMA4_ACCEL_RANGE_2G,
    };

    _accelerometer.setAccelConfig(cfg);
    _accelerometer.wakeUp();
    _accelerometer.enableAccel();
    _accelerometerStatus = true;

    struct bma4_int_pin_config config = {
        .edge_ctrl = BMA4_EDGE_TRIGGER,
        .lvl       = BMA4_ACTIVE_HIGH,
        .od        = BMA4_PUSH_PULL,
        .output_en = BMA4_OUTPUT_ENABLE,
        .input_en  = BMA4_INPUT_DISABLE,
    };

    _accelerometer.setINTPinConfig(config, BMA4_INTR1_MAP);

    struct bma423_axes_remap remap_data = {
            .x_axis      = 1,
            .x_axis_sign = 0,
            .y_axis      = 0,
            .y_axis_sign = 0,
            .z_axis      = 2,
            .z_axis_sign = 1,
    };

    _accelerometer.setRemapAxes(&remap_data);
    _accelerometer.enableFeature(BMA423_STEP_CNTR, true);

    _accelerometer.enableFeature(BMA423_WAKEUP, true);
    _accelerometer.enableWakeupInterrupt();

    _accelerometer.enableFeature(BMA423_TILT, true);
    _accelerometer.enableTiltInterrupt();

    _accelerometer.resetStepCounter();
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

    time_t utcTimeT = utc_mktime(&tm_utc);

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
