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

#ifndef YANCHY_YANCHY_H
#define YANCHY_YANCHY_H

#include <Arduino.h>
#include <SmallRTC.h>
#include "Watchy/bma.h"
#include "Watchy/Display.h"
#include <GxEPD2_BW.h>
#include <memory>
#include "defines.h"
#include "features.h"
#include "Screen.h"
#include "NTP.h"
#include "Menu.h"
#include "AlarmHandler.h"
#include "CronScheduler.h"

struct StepHistory {
    uint32_t steps[7] = {0}; // [0] = current step-counter day (yesterday until sleep end), [1] = day before, ..., [6] = 6 days ago
    uint16_t lastSavedDay = 0; // Julian day of the last save (for day-change detection)
};

class Yanchy {
public:
    Yanchy();

    void setup();
    const ScreenInfo& getScreenInfo() const { return _screenInfo; }
    ScreenInfo& getScreenInfo() { return _screenInfo; }
    Screen& getScreen() { return _screen; }
    AlarmHandler& getAlarmHandler() { return _alarmHandler; }
    const StepHistory& getStepHistory() { return _stepHistory; }
    void updateMenu();
    static SmallRTC& getSmallRTC() { return _smallRTC; }
    static void displayBusyCallbackHelper(const void *ctx) {
        // Called in a loop by GxEPD2 while the panel is BUSY (~1-2 s per
        // refresh). Light-sleep until BUSY falls: the CPU sleeps instead of
        // spinning. The GPIO wakeup config is idempotent but re-armed on
        // every call; arm it once to keep the busy loop cheap.
        static bool wakeupArmed = false;
        if (!wakeupArmed) {
            gpio_wakeup_enable((gpio_num_t)DISPLAY_BUSY, GPIO_INTR_LOW_LEVEL);
            esp_sleep_enable_gpio_wakeup();
            wakeupArmed = true;
        }
        esp_light_sleep_start();
    }
private:
    void handleWakeUp(esp_sleep_wakeup_cause_t reason);
    void deepSleep();
    // Active loops without deep sleep while a game / level / vault is open.
#if YANCHY_FEATURE_GAME_PONG
    void runPongLoop();
#endif
#if YANCHY_FEATURE_GAME_SNAKE
    void runSnakeLoop();
#endif
#if YANCHY_FEATURE_GAME_TETRIS
    void runTetrisLoop();
#endif
#if YANCHY_FEATURE_GAME_SOKOBAN
    void runSokobanLoop();
#endif
#if YANCHY_FEATURE_GAME_BREAKOUT
    void runBreakoutLoop();
#endif
#if YANCHY_FEATURE_GAME_FLAPPY
    void runFlappyLoop();
#endif
#if YANCHY_FEATURE_LEVEL
    void runBubbleLevelLoop();
#endif
#if YANCHY_FEATURE_VAULT
    void runVaultLoop();
#endif
    // Hold-to-scroll on the menu: keeps the device awake while NEXT/PREV is
    // held and scrolls the option list with progressive acceleration.
    bool isNavHeld();
    void runMenuScrollLoop();
    // Alarm ringing: stay awake animating the bell (left/right frames) until any
    // button is pressed, then stop the vibration motor and go back to sleep.
    void runAlarmLoop();
    // Screenshot capture mode (Back+Select held 2 s): stay awake, listen on the
    // serial port, dump the 1-bit framebuffer as base64 on demand ('S'). The
    // dump itself lives in CaptureChord.h so the in-game loops (and FastWave,
    // which has no Yanchy instance) can reuse the same base64 dump.
    void runCaptureLoop();
    void dumpFramebuffer();

    void updateData();
    void updateStepHistory();
    void loadStepHistory();
    void saveStepHistory();
    void updateBatteryVoltage();
    void setupAccelerometer();

    static DateTime getLocalTime(DateTime time);
    static uint16_t readRegisterHelper(uint8_t address, uint8_t reg, uint8_t *data, uint16_t len);
    static uint16_t writeRegisterHelper(uint8_t address, uint8_t reg, uint8_t *data, uint16_t len);

private:
    RTC_DATA_ATTR static SmallRTC _smallRTC;
    ArduinoNvs _nvs;
    GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> _display;
    ScreenInfo _screenInfo;
    Screen _screen;
    NTP _ntp;
    AlarmHandler _alarmHandler;
    CronScheduler _cronScheduler;
    Menu _menu;
    RTC_DATA_ATTR static BMA423 _accelerometer;
    RTC_DATA_ATTR static bool _accelerometerStatus;
    RTC_DATA_ATTR static bool _displayFullInit;
    // RTC_NOINIT_ATTR (not RTC_DATA_ATTR): the .rtc.data initializers are
    // re-applied by the startup code at every boot, which would reload
    // _lastResetDay to its initializer on every deep-sleep wake and defeat the
    // day-change detection. .rtc_noinit is never re-initialized, so the stored
    // day survives; a magic sentinel seeds it on the first boot / power loss.
    RTC_NOINIT_ATTR static int _lastResetDay;
    RTC_NOINIT_ATTR static uint32_t _lastResetDayInit;
    RTC_DATA_ATTR static bool _ismenuVisibleRTC;
    RTC_DATA_ATTR static StepHistory _stepHistory;
    // True once the NVS copy of _stepHistory has been loaded this chip-reset
    // session; RTC data survives deep sleep, so later wakes keep the live RAM
    // history instead of reloading the stale NVS copy.
    RTC_DATA_ATTR static bool _stepHistoryLoaded;
    // EXT1 latch captured once in setup() (read-to-clear register); reused by
    // handleWakeUp so the button press is not lost to a second read.
    uint64_t _ext1StatusEarly = 0;
    // Set by handleWakeUp when the Back+Select capture chord is held; the awake
    // loop dispatcher in setup() then runs runCaptureLoop() instead of sleeping.
    bool _captureMode = false;
};

#endif //YANCHY_YANCHY_H
