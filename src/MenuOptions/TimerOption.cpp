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
    constexpr int EDIT_MARK_GAP = 3;   // space between ">" and the duration

    // Timer
    constexpr uint16_t MAX_MINUTES   = 255;
    constexpr uint32_t ROUND_SECONDS = 10;   // the measurement advances in 10 s steps
}

// === Persistent variables ===
bool TimerOption::_running = false;
uint32_t TimerOption::_startEpoch = 0;
uint16_t TimerOption::_minutes = 0;
bool TimerOption::_editing = false;

// === Constructor ===
TimerOption::TimerOption(SmallRTC *rtc) : _rtc(rtc) {}

// === User interface ===
std::string TimerOption::getTitle() {
    return ">Timer";
}

std::string TimerOption::getDescription(const StackPage &stackPage) {
    return "";
}

void TimerOption::onNextButtonPressed() {
    if (_running) return;
    _minutes = (_minutes >= MAX_MINUTES) ? 0 : _minutes + 1;
    ESP_LOGI("Timer", "Minutes: %d", _minutes);
}

void TimerOption::onPrevButtonPressed() {
    if (_running) return;
    _minutes = (_minutes == 0) ? MAX_MINUTES : _minutes - 1;
    ESP_LOGI("Timer", "Minutes: %d", _minutes);
}

bool TimerOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        // First Select press: enter edit mode
        _editing = true;
        return true;
    }

    if (!_running) {
        ESP_LOGI("Timer", "Start timer: %d min", _minutes);
        startTimer();
    } else {
        ESP_LOGI("Timer", "Stop timer");
        stopTimer();
    }
    return false;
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
    if (_minutes == 0) _minutes = 1; // never start a 0-minute timer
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
    const uint32_t totalSeconds = static_cast<uint32_t>(_minutes) * 60;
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
        const uint32_t totalSeconds = static_cast<uint32_t>(_minutes) * 60;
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
        const int16_t textX = x + BAR_WIDTH / 2 - 12;
        const int16_t textY = y - 10;
        display->setCursor(textX, textY);
        display->print(formatTime(remaining).c_str());

        // ">" marker in front of the duration in edit mode (Select pressed,
        // countdown not started yet). Note: the 'selected' parameter is always
        // true (DefaultFace), hence the _editing flag. The marker is drawn to
        // the left of the text so as not to shift the digits, and disappears
        // once the countdown starts.
        if (_editing && !_running) {
            int16_t bx, by;
            uint16_t bw, bh;
            display->getTextBounds(">", 0, 0, &bx, &by, &bw, &bh);
            display->setCursor(textX - bw - EDIT_MARK_GAP, textY);
            display->print(">");
        }

        if (_running) {
            display->drawBitmap(x-35, y-50, resources::TIMER_START_IMAGE, 32, 32, fg);
        } else {
            display->drawBitmap(x-35, y-50, resources::TIMER_STOP_IMAGE, 32, 32, fg);
        }
    } else {
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
        display->setTextColor(fg);
        display->setCursor(x + BAR_WIDTH / 2 - 33, y - 5);
        display->print("Set timer");
    }
}
