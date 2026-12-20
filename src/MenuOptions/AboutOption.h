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
#ifndef YANCHY_ABOUTOPTION_H
#define YANCHY_ABOUTOPTION_H

#include "AbstractOption.h"
#include <string>

class AboutOption : public AbstractOption {
public:
    std::string getTitle() override;
    std::string getDescription(const StackPage& stackPage) override;

    void drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) override;

    void onNextButtonPressed() override {}
    void onPrevButtonPressed() override {}
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;

private:
    // RTC_DATA_ATTR: survives deep sleep so the full-screen About view is still
    // active on the capture wake (same pattern as Meteo/Tide/SolarCompass).
    RTC_DATA_ATTR static bool _active;
};

#endif //YANCHY_ABOUTOPTION_H
