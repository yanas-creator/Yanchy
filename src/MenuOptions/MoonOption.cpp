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
#include "MoonOption.h"
#include "Yanchy.h" // include the full definition
#include "resources.h"
#include "MoonIcons32.h"
#include "moonPhaser.h"

extern Yanchy yanchy; // declaration here, after the include
MoonPhaser moonP;

std::string MoonOption::getDescription(const StackPage& stackPage) {
    return ""; // or "Current moon phase" if you want some text
}

void MoonOption::drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {
    int moonPhase;
    const char *moonPhaseText[] = {
        "New",
        "Wax. Cres.",
        "1st Quarter",
        "Wax. Gibbous",
        "Full",
        "Wan. Gibbous",
        "Last Quarter",
        "Wan. Cres."
    };

    int year = 2000 + yanchy.getScreenInfo().time.year;
    int32_t month = yanchy.getScreenInfo().time.month;
    int32_t day = yanchy.getScreenInfo().time.day;
    int32_t hour = yanchy.getScreenInfo().time.hour;
    int32_t minute = yanchy.getScreenInfo().time.minute + 30;
    int32_t second = yanchy.getScreenInfo().time.second;

    moonPhase = moonP.moonPhase(year, month, day, hour, minute, second);
    if (moonPhase < 0 || moonPhase > 7) moonPhase = 0; // Overflow safety

    const uint8_t* icon = (const uint8_t*)pgm_read_ptr(&MOON_ICONS_32[moonPhase]);

    // Position adjustments relative to the top-left corner of the box (x=3, y=125)
    // The icon is centered on the left of the box and the text on the right.
    int16_t iconX = x + 15;
    int16_t iconY = y + (72 - 32) / 2; // Vertically centered in the 72px height

    // Moon icon: fixed colors so the lit part looks identical in light and dark
    // mode (the old fg/bg pairing inverted it in dark mode). Disk = black, lit
    // part = white. A ring in the text colour (fg) frames the disk so the icon
    // stays legible on both the light and dark menu box.
    display->fillCircle(iconX + 16, iconY + 16, 18, GxEPD_BLACK);
    display->drawBitmap(iconX, iconY, icon, 32, 32, GxEPD_WHITE);
    display->drawCircle(iconX + 16, iconY + 16, 18, fg);

    // Moon phase text neatly positioned to the right of the icon
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    display->setTextColor(fg);
    display->setCursor(iconX + 50, iconY + 30); // Vertically aligned with the icon's middle
    display->print(moonPhaseText[moonPhase]);
}
