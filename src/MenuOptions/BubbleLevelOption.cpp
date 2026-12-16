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
#include "BubbleLevelOption.h"
#include <GxEPD2_BW.h>
#include "resources.h"

bool BubbleLevelOption::_active = false;
bool BubbleLevelOption::_running = false;
int16_t BubbleLevelOption::_bubbleX = 100;
int16_t BubbleLevelOption::_bubbleY = 100;

BubbleLevelOption::BubbleLevelOption(BMA423* accelerometer) : _accelerometer(accelerometer) {}

std::string BubbleLevelOption::getTitle() {
    return ">Level";
}

std::string BubbleLevelOption::getDescription(const StackPage &stackPage) {
    return "";
}

void BubbleLevelOption::onNextButtonPressed() {}
void BubbleLevelOption::onPrevButtonPressed() {}

bool BubbleLevelOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        // Full-screen entry, measurement stopped (play icon)
        _active = true;
        _running = false;
        _bubbleX = 100;
        _bubbleY = 100;
        return true;
    }
    // Toggle Start / Stop
    _running = !_running;
    return false;
}

void BubbleLevelOption::onBackButtonPressed() {
    _active = false;
    _running = false;
}

bool BubbleLevelOption::isRunning() {
    return _running;
}

bool BubbleLevelOption::isActive() {
    return _active;
}

void BubbleLevelOption::drawPlayIcon(Adafruit_GFX *display, int16_t cx, int16_t cy) {
    // Play triangle points right
    const int16_t s = 8;
    display->fillTriangle(
        cx - s / 2, cy - s,
        cx - s / 2, cy + s,
        cx + s,     cy,
        GxEPD_WHITE);
}

void BubbleLevelOption::drawStopIcon(Adafruit_GFX *display, int16_t cx, int16_t cy) {
    // Stop square
    const int16_t s = 12;
    display->fillRect(cx - s / 2, cy - s / 2, s, s, GxEPD_WHITE);
}

void BubbleLevelOption::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected) {
    if (_active) {
        drawLevel(display);
    } else {
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
        display->setTextColor(GxEPD_BLACK);
        display->setTextWrap(false);
        display->setCursor(x + 45, y + 50);
        display->print("Press [Select]");
    }
}

void BubbleLevelOption::drawLevel(Adafruit_GFX *display) {
    display->fillScreen(GxEPD_BLACK);
    display->setTextColor(GxEPD_WHITE);
    display->setTextWrap(false);

    const int centerX = 100;
    const int centerY = 100;
    const int targetRadius = 30;
    const int maxRadius = 85;

    // Start/Stop icon at the top right (near the Select button)
    constexpr int16_t iconX = 185;
    constexpr int16_t iconY = 18;
    if (_running) {
        drawStopIcon(display, iconX, iconY);
    } else {
        drawPlayIcon(display, iconX, iconY);
    }

    Accel accel;
    if (_accelerometer && _accelerometer->getAccel(accel)) {
        if (_running) {
            // Axes were swapped: tilting the watch up/down moved the bubble left/
            // right. Swap accel.x/accel.y so pitch drives the vertical and roll
            // the horizontal.
            int bx = centerX + (accel.y / 15);
            int by = centerY - (accel.x / 15);
            bx = constrain(bx, centerX - maxRadius, centerX + maxRadius);
            by = constrain(by, centerY - maxRadius, centerY + maxRadius);
            _bubbleX = static_cast<int16_t>(bx);
            _bubbleY = static_cast<int16_t>(by);
        }

        display->drawCircle(centerX, centerY, targetRadius, GxEPD_WHITE);
        display->drawCircle(centerX, centerY, 5, GxEPD_WHITE);
        display->drawCircle(centerX, centerY, maxRadius, GxEPD_WHITE);

        display->drawLine(centerX - 15, centerY, centerX + 15, centerY, GxEPD_WHITE);
        display->drawLine(centerX, centerY - 15, centerX, centerY + 15, GxEPD_WHITE);

        display->fillCircle(_bubbleX, _bubbleY, 7, GxEPD_WHITE);

        if (_running &&
            abs(_bubbleX - centerX) < 3 && abs(_bubbleY - centerY) < 3) {
            display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
            display->setCursor(60, 185);
            display->print("LEVELED !");
        }
    } else {
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
        display->setCursor(30, 100);
        display->print("BMA423 Sensor Error");
    }
}
