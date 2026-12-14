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

#ifndef YANCHY_FLUXFACE_H
#define YANCHY_FLUXFACE_H

#include "AbstractFace.h"
#include "GreyStyle.h"
#include <Arduino.h>
#include <memory>
#include <string>

// Flux-inspired face (Apple Watch Series 10): giant stacked typography —
// hours on top, minutes below — in dark ink on a light background, with the
// digits bleeding off the screen edges. A grey steps progress bar (like the
// default face's) sits at the bottom, and a black band at the top reflects
// the battery level with the date in grey dither.
class FluxFace : public AbstractFace {
public:
    explicit FluxFace(GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> *display);

    void draw(const ScreenInfo &screenInfo) override;
    std::string getName() override { return "Flux"; };

private:
    std::unique_ptr<GreyStyle> _styledDisplay;   // for the grey dither flux fill

    // Toggled on every draw so the digit sizes swap on each refresh: the
    // small digits become large and the large ones small. RTC memory survives
    // deep sleep, so the swap alternates across wakes.
    RTC_DATA_ATTR static uint8_t _swapSizes;
    // Left/right column style swap, flipped only on odd refreshes so the
    // column state is preserved while the top/bottom swap runs.
    RTC_DATA_ATTR static uint8_t _swapColumns;

    void drawStepsFill(const ScreenInfo &screenInfo);
    void drawDate(const ScreenInfo &screenInfo, bool hasAlarm);
    void drawTime(const DateTime &time, bool swapSizes, bool swapColumns);
    void drawDigit(uint8_t digit, const GFXfont *font, int16_t centerX, int16_t anchor, bool fromBottom);
    void drawMenu(const ScreenInfo &screenInfo);
};

#endif //YANCHY_FLUXFACE_H
