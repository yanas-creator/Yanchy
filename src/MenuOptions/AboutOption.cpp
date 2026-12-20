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
#include <GxEPD2_BW.h>
#include "AboutOption.h"
#include "resources.h"

bool AboutOption::_active = false;

// Macro to stringify a macro
#define STRINGIFY(x) #x
#define TOSTRING(x) STRINGIFY(x)

// Draw text horizontally centered on the 200x200 screen, baseline at baselineY
static void drawCenteredText(Adafruit_GFX *display, const GFXfont *font, const char *text, int16_t baselineY) {
    int16_t x1, y1;
    uint16_t w, h;
    display->setFont(font);
    display->setTextColor(themeFg());
    display->setTextWrap(false);
    display->getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
    display->setCursor(static_cast<int16_t>(100 - (w / 2) - x1), baselineY);
    display->print(text);
}

std::string AboutOption::getTitle() {
    return ">About";
}

std::string AboutOption::getDescription(const StackPage &stackPage) {
    // Full screen: draw nothing else over it
    if (_active) return "";
    return std::string("Yanchy ") + TOSTRING(RELEASE);
}

bool AboutOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        _active = true;
        return true;
    }
    return false;
}

void AboutOption::onBackButtonPressed() {
    _active = false;
}

void AboutOption::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {
    if (!_active) return;

    // Full screen: erase everything (including the time and the menu frame)
    display->fillScreen(themeBg());

    // 1. 48x48 logo centered at the top
    display->drawBitmap((200 - YANCHY80_IMAGE_WIDTH) / 2 + 10, 0,
                        resources::YANCHY80_IMAGE,
                        YANCHY80_IMAGE_WIDTH, YANCHY80_IMAGE_HEIGHT,
                        themeFg());

    // 2. "Yanchy" centered under the logo
    drawCenteredText(display, &resources::BLOGGERSANS_MEDIUM_18, "Yanchy", 100);

    // 3. Centered subtitle
    drawCenteredText(display, &resources::BLOGGERSANS_MEDIUM_10, "E-ink Watch Firmware", 123);
    drawCenteredText(display, &resources::BLOGGERSANS_MEDIUM_10, "Fork of TinyWatchy", 143);
    //drawCenteredText(display, &resources::ROBOTO_CONDENSED_BOLD_8, "done by Yanas.", 190);

    // 4. Done by Yanas 48x48 logo centered at the bottom
    display->drawBitmap((200 - YANAS_IMAGE_WIDTH) / 2, 203 - YANAS_IMAGE_HEIGHT,
                        resources::YANAS_IMAGE,
                        YANAS_IMAGE_WIDTH, YANAS_IMAGE_HEIGHT,
                        themeFg());

}
