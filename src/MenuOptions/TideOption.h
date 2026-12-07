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

#ifndef YANCHY_TIDEOPTION_H
#define YANCHY_TIDEOPTION_H

#include "AbstractOption.h"
#include "DateTime.h"
#include <Adafruit_GFX.h>
#include <string>

class TideOption : public AbstractOption {
public:
    TideOption();

    std::string getTitle() override;
    std::string getDescription(const StackPage& stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage& stackPage) override;
    void onBackButtonPressed() override;
    void drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected) override;

    static bool isRunning();

private:
    void ensureStation();
    void computeTideState();
    void drawFullScreenClock(Adafruit_GFX* display);

    // Converts local Yanchy DateTime → approximate UTC time_t
    static time_t toEpochUTC(const DateTime& dt);
 
    int _morningCoefficient = 0;
    int _afternoonCoefficient = 0;


    // Needle angle (0° = high tide at top, 180° = low tide at bottom)
    float _angleDeg = 0.0f;
    int   _coefficient = 0;
    float _nextHighHours = 0.0f;   // decimal hour of the next high tide
    float _nextLowHours  = 0.0f;   // decimal hour of the next low tide
    bool  _hasData = false;
    bool  _stationOk = false;
    bool  _computing = false;
    RTC_DATA_ATTR static bool _active;
};

#endif // YANCHY_TIDEOPTION_H
