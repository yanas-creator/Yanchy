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
#ifndef TYPO_STYLE_H
#define TYPO_STYLE_H

#include <Adafruit_GFX.h>
#include "Watchy/Display.h" 
#include <GxEPD2_BW.h>

class GreyStyle : public Adafruit_GFX {
public:
    // Constructor: takes a pointer to the real display
    GreyStyle(GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> *display)
        : Adafruit_GFX(WatchyDisplay::WIDTH, WatchyDisplay::HEIGHT), _display(display) {}

    // Mandatory override of drawPixel
    void drawPixel(int16_t x, int16_t y, uint16_t color) override;

    // You can also override other methods if needed (drawLine, fillRect, etc.)

    // Utility methods to use the real display (refresh, etc.)
    void refresh(bool partial = true) {
        _display->display(partial);
    }

    void fillScreen(uint16_t color) {
        // Simple implementation built on top of drawPixel
        for (int16_t y = 0; y < height(); y++) {
            for (int16_t x = 0; x < width(); x++) {
                drawPixel(x, y, color);
            }
        }
    }

    // Access to the underlying display if needed
    GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT>* getDisplay() { return _display; }

private:
    GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> *_display;
};

// Define your "grey" color
#define GREY 0xFEED  // arbitrary value not used by GxEPD_BLACK/WHITE

#endif
