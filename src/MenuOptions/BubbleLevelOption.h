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

#ifndef YANCHY_BUBBLE_LEVEL_OPTION_H
#define YANCHY_BUBBLE_LEVEL_OPTION_H

#include <Arduino.h>
#include <string>
#include "AbstractOption.h"
#include "Watchy/bma.h"

class BubbleLevelOption : public AbstractOption {
public:
    explicit BubbleLevelOption(BMA423* accelerometer);

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;
    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected) override;

    // true si la mesure est en cours (Select = start).
    static bool isRunning();
    // true tant que l'ecran niveau est ouvert (boucle eveillee).
    static bool isActive();

private:
    void drawLevel(Adafruit_GFX *display);
    void drawPlayIcon(Adafruit_GFX *display, int16_t cx, int16_t cy);
    void drawStopIcon(Adafruit_GFX *display, int16_t cx, int16_t cy);

private:
    BMA423* _accelerometer;
    RTC_DATA_ATTR static bool _active;   // ecran plein ouvert
    RTC_DATA_ATTR static bool _running;  // mesure en cours
    RTC_DATA_ATTR static int16_t _bubbleX;
    RTC_DATA_ATTR static int16_t _bubbleY;
};

#endif // YANCHY_BUBBLE_LEVEL_OPTION_H
