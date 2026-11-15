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
#include "GreyStyle.h"

void GreyStyle::drawPixel(int16_t x, int16_t y, uint16_t col) {
    if (x < 0 || x >= width() || y < 0 || y >= height()) return;

    switch (col) {
        case GREY:
            if (y & 1) {
                if (x & 1) {
                    _display->drawPixel(x, y, GxEPD_BLACK);
                } else {
                    _display->drawPixel(x, y, GxEPD_WHITE);
                }
            } else {
                if (x & 1) {
                    _display->drawPixel(x, y, GxEPD_WHITE);
                } else {
                    _display->drawPixel(x, y, GxEPD_BLACK);
                }
            }
            break;
        default:
            _display->drawPixel(x, y, col);
            break;
    }
}
