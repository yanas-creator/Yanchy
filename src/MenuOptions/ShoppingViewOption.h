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
#ifndef YANCHY_SHOPPINGVIEWOPTION_H
#define YANCHY_SHOPPINGVIEWOPTION_H

#include "AbstractOption.h"
#include "ArduinoNvs.h"
#include <string>
#include <vector>

// Displays the Shopping List stored in NVS (key "shopping", one item per
// line) full-screen. The item under the cursor can be struck through /
// un-struck through; the flags live in NVS (key "shoppingDone", one byte per
// line) so they survive deep sleep and list edits.
// Buttons: NEXT = cursor down, PREV = cursor up, SELECT = strike toggle,
// BACK = quit. Next / Prev also scroll the pages when the list is long.
class ShoppingViewOption : public AbstractOption {
public:
    explicit ShoppingViewOption(ArduinoNvs *nvs);

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;

    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) override;

    static bool isActive() { return _active; }

private:
    void drawList(Adafruit_GFX *display);
    void strikeToggle();

    ArduinoNvs *_nvs;

    // Kept across deep sleep: the watch goes back to sleep after each press,
    // the object is rebuilt on wake-up but the view must stay active / on the
    // right cursor row. The page is derived from the cursor at draw time.
    RTC_DATA_ATTR static bool _active;
    RTC_DATA_ATTR static int  _cursor;
};

#endif