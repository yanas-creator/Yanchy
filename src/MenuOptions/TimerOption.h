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
#ifndef YANCHY_TIMEROPTION_H
#define YANCHY_TIMEROPTION_H

#include "AbstractOption.h"
#include <SmallRTC.h>
#include <cstdint>
#include <string>

class TimerOption : public AbstractOption {
public:
    explicit TimerOption(SmallRTC *rtc);

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;
    void drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected) override;

    // Call once per wake-up to detect the timer ending (vibration).
    // Also called from drawMenuEntry: without an external call, the timer is
    // only monitored while the Timer screen is displayed and selected.
    void tick();

    static bool isRunning();

    // true  : leaving the menu (Back) stops the timer (original behavior)
    // false : the timer continues in the background (tick() must then be called)
    static constexpr bool STOP_ON_BACK = true;

private:
    void startTimer();
    void stopTimer();
    void finish();

    uint32_t readEpoch() const;                       // single RTC read
    static uint32_t remainingSeconds(uint32_t now);   // pure computation, no I/O
    static std::string formatTime(uint32_t remaining);

private:
    SmallRTC *_rtc;

    RTC_DATA_ATTR static bool _running;
    RTC_DATA_ATTR static uint32_t _startEpoch; // Unix timestamp of the start
    RTC_DATA_ATTR static uint16_t _minutes;
    RTC_DATA_ATTR static bool _editing;        // true after the first Select press
};

#endif // YANCHY_TIMEROPTION_H
