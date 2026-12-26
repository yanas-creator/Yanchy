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
    void drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) override;

    static bool isRunning();

    // True when the countdown reached zero. Checked on every timer wake so the
    // alarm fires even when the Timer option is not the selected/drawn one
    // (drawMenuEntry only runs for the selected option).
    static bool isExpired(uint32_t now);

    // Alarm-style notification. Public so the wake path can call it directly;
    // it must not depend on the Timer option being selected. Static: it only
    // touches statics and the yanchy global, no instance state.
    static void finish();

    // true  : leaving the menu (Back) stops the timer (original behavior)
    // false : the timer continues in the background
    static constexpr bool STOP_ON_BACK = true;

    // Field layout for the digit-by-digit cursor (same pattern as
    // MeteoAutoOption). 0..4 are the five duration digits (minute hundreds,
    // minute tens, minute ones, second tens, second ones), 5 is the GO field
    // that starts the countdown. The cursor lives in RTC memory so it survives
    // deep sleep between button presses.
    static constexpr uint8_t FIELD_GO = 5;
    static constexpr uint8_t FIELD_COUNT = 6;

private:
    void startTimer();
    static void stopTimer();

    uint32_t readEpoch() const;                       // single RTC read
    static uint32_t remainingSeconds(uint32_t now);   // pure computation, no I/O
    static std::string formatTime(uint32_t remaining);

    // Next editable field position after `pos`, wrapping around 0..5.
    static uint8_t nextEditablePos(uint8_t pos);

    SmallRTC *_rtc;

    RTC_DATA_ATTR static bool _running;
    RTC_DATA_ATTR static uint32_t _startEpoch; // Unix timestamp of the start
    RTC_DATA_ATTR static uint16_t _minutes;
    RTC_DATA_ATTR static uint8_t _seconds;
    RTC_DATA_ATTR static bool _editing;        // true after the first Select press
    RTC_DATA_ATTR static uint8_t _pos;         // field cursor (0..5)
};

#endif // YANCHY_TIMEROPTION_H
