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
#include "Screen.h"
#include "NTP.h"
#include "Menu.h"
#include "AlarmHandler.h"
#include "CronScheduler.h"

struct StepHistory {
    uint32_t steps[7] = {0}; // [0] = aujourd'hui, [1] = hier, ..., [6] = il y a 6 jours
    uint16_t lastSavedDay = 0; // jour julien de la dernière sauvegarde (pour détection de changement de jour)
};

class Yanchy {
public:
    Yanchy();

    void setup();
    const ScreenInfo& getScreenInfo() const { return _screenInfo; }
    Screen& getScreen() { return _screen; }
    AlarmHandler& getAlarmHandler() { return _alarmHandler; }
    StepHistory getStepHistory() { return _stepHistory; }
    void updateMenu();
    static SmallRTC& getSmallRTC() { return _smallRTC; }
    static void displayBusyCallbackHelper(const void *ctx) {
        gpio_wakeup_enable((gpio_num_t)DISPLAY_BUSY, GPIO_INTR_LOW_LEVEL);
        esp_sleep_enable_gpio_wakeup();
        esp_light_sleep_start();
    }
private:
    void handleWakeUp(esp_sleep_wakeup_cause_t reason);
    void deepSleep();
    // Boucles actives sans deep-sleep tant que le jeu est ouvert.
    void runPongLoop();
    void runSnakeLoop();
    void runTetrisLoop();
    void runBreakoutLoop();
    void runFlappyLoop();
    void runBubbleLevelLoop();
    void runVaultLoop();

    void updateData();
    void updateStepHistory();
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
    RTC_DATA_ATTR static int _lastResetDay;
    RTC_DATA_ATTR static bool _ismenuVisibleRTC;
    RTC_DATA_ATTR static StepHistory _stepHistory;
};

#endif //YANCHY_YANCHY_H
