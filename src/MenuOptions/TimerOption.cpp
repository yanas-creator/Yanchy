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
#include <Arduino.h>
#include <Wire.h>
#include <SmallRTC.h>
#include <inttypes.h>
#include "TimerOption.h"
#include "Yanchy.h"
#include "resources.h"
#include "defines.h"
#include "log.h"

extern Yanchy yanchy;

namespace {
    // Drawing
    constexpr int BAR_WIDTH   = 120;
    constexpr int BAR_HEIGHT  = 12;
    constexpr int BAR_OFFSET_X = 40;
    constexpr int BAR_OFFSET_Y = 55;

    // Timer
    constexpr uint16_t MAX_MINUTES   = 99;
    constexpr uint32_t ROUND_SECONDS = 10;   // the measurement advances in 10 s steps
}

// === Persistent variables ===
bool TimerOption::_running = false;
uint32_t TimerOption::_startEpoch = 0;
uint16_t TimerOption::_minutes = 0;
uint8_t TimerOption::_seconds = 0;
bool TimerOption::_editing = false;
uint8_t TimerOption::_pos = FIELD_GO; // cold-boot default: the START field

// === Constructor ===
TimerOption::TimerOption(SmallRTC *rtc) : _rtc(rtc) {}

// === User interface ===
std::string TimerOption::getTitle() {
    return ">Timer";
}

std::string TimerOption::getDescription(const StackPage &stackPage) {
    return "";
}

// Digit-by-digit editing (same pattern as MeteoAutoOption). Fields 0..3 are the
// duration digits — minute tens, minute ones, second tens, second ones — and
// field 4 is START. NEXT/PREV cycle the active digit within its range; the
// minute value is clamped to 0..99 and the seconds to 0..59 so an out-of-range
// combination falls back to a valid duration. `dir` is +1 (NEXT) or -1 (PREV).
static void adjustField(uint16_t &minutes, uint8_t &seconds, uint8_t field, int dir) {
    uint8_t mTens = static_cast<uint8_t>((minutes / 10) % 10);
    uint8_t mOnes = static_cast<uint8_t>(minutes % 10);
    uint8_t sTens = static_cast<uint8_t>(seconds / 10);
    uint8_t sOnes = static_cast<uint8_t>(seconds % 10);

    uint8_t &digit = (field == 0) ? mTens : (field == 1) ? mOnes
                     : (field == 2) ? sTens
                                    : sOnes;

    // Per-digit range. Minute digits 0-9 (99-minute cap); second tens 0-5;
    // second ones 0-9.
    uint8_t range;
    if (field <= 1) {
        range = 10; // minute digits 0-9
    } else if (field == 2) {
        range = 6; // second tens 0-5
    } else {
        range = 10; // second ones 0-9
    }

    if (dir > 0) {
        digit = static_cast<uint8_t>((digit + 1) % range);
    } else {
        digit = static_cast<uint8_t>((digit + range - 1) % range);
    }

    minutes = static_cast<uint16_t>(mTens * 10 + mOnes);
    seconds = static_cast<uint8_t>(sTens * 10 + sOnes);
    // Safety net: keep the duration valid even after a digit jump.
    if (minutes > MAX_MINUTES) minutes = MAX_MINUTES;
    if (seconds > 59) seconds = 59;
}

void TimerOption::onNextButtonPressed() {
    if (_running) {
        // Running: NEXT stops the countdown (the label reads STOP), whatever
        // field the cursor is on.
        ESP_LOGI("Timer", "Stop timer");
        stopTimer();
        return;
    }
    if (_pos == FIELD_GO) {
        // GO field: NEXT launches the countdown.
        ESP_LOGI("Timer", "Start timer: %u min %u s", _minutes, _seconds);
        startTimer();
        return;
    }
    adjustField(_minutes, _seconds, _pos, +1);
    ESP_LOGI("Timer", "Duration: %u:%02u", _minutes, _seconds);
}

void TimerOption::onPrevButtonPressed() {
    if (_pos == FIELD_GO) {
        // GO field: PREV launches the countdown, or stops a running one.
        if (_running) {
            ESP_LOGI("Timer", "Stop timer");
            stopTimer();
        } else {
            ESP_LOGI("Timer", "Start timer: %u min %u s", _minutes, _seconds);
            startTimer();
        }
        return;
    }
    if (_running) return;
    adjustField(_minutes, _seconds, _pos, -1);
    ESP_LOGI("Timer", "Duration: %u:%02u", _minutes, _seconds);
}

uint8_t TimerOption::nextEditablePos(uint8_t pos) {
    return static_cast<uint8_t>((pos + 1) % FIELD_COUNT);
}

bool TimerOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        // First SELECT enters edit mode on the first digit (not GO), so the
        // user can edit the duration before reaching the GO field by cycling.
        _editing = true;
        _pos = 0;
        return true;
    }

    // SELECT only cycles the cursor to the next field (…digit3 -> START -> digit0).
    // Launching is done with NEXT/PREV while the cursor sits on START.
    _pos = nextEditablePos(_pos);
    return true;
}

void TimerOption::onBackButtonPressed() {
    _editing = false;
    if (STOP_ON_BACK && _running) stopTimer();
}

// === Timer management ===
uint32_t TimerOption::readEpoch() const {
    tmElements_t now;
    _rtc->read(now);
    return static_cast<uint32_t>(SmallRTC::doMakeTime(now));
}

void TimerOption::startTimer() {
    if (_minutes == 0 && _seconds == 0) { _minutes = 1; } // never start a 0 duration
    _startEpoch = readEpoch();
    _running = true;
}

void TimerOption::stopTimer() {
    _running = false;
}

void TimerOption::finish() {
    ESP_LOGI("Timer", "Timer finished!");
    stopTimer();
    _minutes = 0;
    _seconds = 0;
    _pos = FIELD_GO; // back to the START field with a reset duration

    // Alarm-style notification: Timer_done window (drawn by Screen::update)
    // plus continuous vibration for 5 s, then wait for a button press.
    yanchy.getScreenInfo().timerDone = true;
    yanchy.getScreen().update(true); // full refresh: window on screen

    pinMode(VIB_MOTOR_PIN, OUTPUT);
    digitalWrite(VIB_MOTOR_PIN, HIGH);
    delay(5000);
    digitalWrite(VIB_MOTOR_PIN, LOW);

    // Dismiss on any button press (alarm-style), 60 s safety cap so an
    // unattended watch does not stay awake draining the battery.
    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    pinMode(BACK_BTN_PIN, INPUT);
    const uint32_t startMs = millis();
    while (millis() - startMs < 60000) {
        if (digitalRead(RIGHT_BTN_PIN) == HIGH || digitalRead(LEFT_BTN_PIN) == HIGH ||
            digitalRead(SELECT_BTN_PIN) == HIGH || digitalRead(BACK_BTN_PIN) == HIGH) break;
        delay(50);
    }

    yanchy.getScreenInfo().timerDone = false;
    yanchy.getScreen().update(false); // full refresh: window erased, menu back
}

// === Computations and formatting ===
uint32_t TimerOption::remainingSeconds(uint32_t now) {
    const uint32_t totalSeconds = static_cast<uint32_t>(_minutes) * 60 + _seconds;
    if (!_running) return totalSeconds;

    // Signed difference: if the clock goes back (NTP sync, drift correction),
    // clamp to 0 instead of underflowing in unsigned (which would end the timer).
    int32_t elapsed = static_cast<int32_t>(now - _startEpoch);
    if (elapsed < 0) elapsed = 0;

    const uint32_t elapsedRounded = (static_cast<uint32_t>(elapsed) / ROUND_SECONDS) * ROUND_SECONDS;
    return (elapsedRounded >= totalSeconds) ? 0 : (totalSeconds - elapsedRounded);
}

std::string TimerOption::formatTime(uint32_t remaining) {
    const uint16_t mins = remaining / 60;
    const uint8_t secs = remaining % 60;

    char buf[16];
    snprintf(buf, sizeof(buf), "%d:%02d", mins, secs);
    return std::string(buf);
}

bool TimerOption::isRunning() {
    return _running;
}

bool TimerOption::isExpired(uint32_t now) {
    return _running && remainingSeconds(now) == 0;
}

// === Drawing ===
void TimerOption::drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {
    // Bar centering
    x += BAR_OFFSET_X;
    y += BAR_OFFSET_Y;

    if (selected) {
        // --- Single RTC read per frame ---
        uint32_t now = 0;
        if (_running) now = readEpoch();

        // --- Coherent state for the whole drawing ---
        const uint32_t totalSeconds = static_cast<uint32_t>(_minutes) * 60 + _seconds;
        const uint32_t remaining = _running ? remainingSeconds(now) : totalSeconds;
        const uint32_t elapsed = totalSeconds > 0 ? totalSeconds - remaining : 0;
        float ratio = (totalSeconds == 0) ? 0.0f : (float)elapsed / (float)totalSeconds;
        if (ratio > 1.0f) ratio = 1.0f;

        const int filledWidth = (int)(BAR_WIDTH * ratio);

        // --- Draw the frame and the bar ---
        display->drawRect(x-1, y-1, BAR_WIDTH+2, BAR_HEIGHT+2, fg);
        display->fillRect(x, y, BAR_WIDTH, BAR_HEIGHT, fg);
        
        // --- Progressive erasing ---
        if (filledWidth > 0) {
            display->fillRect(x, y, filledWidth, BAR_HEIGHT, bg);
        }

        // --- Display the text above ---
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
        display->setTextColor(fg);

        if (_running) {
            // Running: show the remaining time and a "STOP" label so it is clear
            // that NEXT stops the timer. The icon below is the stop hourglass.
            std::string line = formatTime(remaining) + " STOP";
            int16_t bx, by;
            uint16_t bw, bh;
            display->getTextBounds(line.c_str(), 0, 0, &bx, &by, &bw, &bh);
            display->setCursor(x + BAR_WIDTH / 2 - bw / 2, y - 10);
            display->print(line.c_str());
        } else if (_editing) {
            // Stopped and editing: show "START" plus the duration with a ">"
            // cursor in front of the active field (digit-by-digit, like
            // MeteoAutoOption). Columns are stable: tens=0, ones=1, ':'=2,
            // second tens=3, second ones=4. NEXT on the START field starts the
            // timer; the duration is drawn first, START label trailing.
            char durBuf[16];
            snprintf(durBuf, sizeof(durBuf), "%02u:%02u",
                     static_cast<unsigned>(remaining / 60),
                     static_cast<unsigned>(remaining % 60));
            std::string dur(durBuf);

            std::string line;
            if (_pos == FIELD_GO) {
                // Cursor sits on the START label so it is clearly the active field.
                line = dur + " >START";
            } else {
                // Fields 0..3 map to digit columns 0..1 (minutes) and 3..4 (seconds).
                const size_t cursorPos = (_pos <= 1) ? static_cast<size_t>(_pos)
                                                     : static_cast<size_t>(_pos + 1);
                dur.insert(cursorPos, ">");
                line = dur + " START";
            }

            int16_t bx, by;
            uint16_t bw, bh;
            display->getTextBounds(line.c_str(), 0, 0, &bx, &by, &bw, &bh);
            display->setCursor(x + BAR_WIDTH / 2 - bw / 2, y - 10);
            display->print(line.c_str());
        } else {
            const int16_t textX = x + BAR_WIDTH / 2 - 12;
            const int16_t textY = y - 10;
            display->setCursor(textX, textY);
            display->print(formatTime(remaining).c_str());
        }

        // Icon follows the label: stop hourglass while running, start hourglass
        // while stopped, so icon and label always tell the same story.
        if (_running) {
            display->drawBitmap(x-35, y-50, resources::TIMER_STOP_IMAGE, 32, 32, fg);
        } else {
            display->drawBitmap(x-35, y-50, resources::TIMER_START_IMAGE, 32, 32, fg);
        }
    } else {
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
        display->setTextColor(fg);
        display->setCursor(x + BAR_WIDTH / 2 - 33, y - 5);
        display->print("Set timer");
    }
}
