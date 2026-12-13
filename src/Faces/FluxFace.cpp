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

#include "FluxFace.h"
#include "resources.h"
#include <cstdio>

FluxFace::FluxFace(GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> *display)
        : AbstractFace(display), _styledDisplay(std::make_unique<GreyStyle>(display)) {
}

void FluxFace::draw(const ScreenInfo &screenInfo) {
    // The flux fill is drawn first so the digits sit on top of it.
    drawFluxFill(screenInfo.time.minute);
    drawTime(screenInfo.time);

    if (screenInfo.menuVisible) {
        drawMenu(screenInfo);
    }
}

void FluxFace::drawFluxFill(uint8_t minute) {
    // Grey dither band rising from the bottom: height tracks the minute of the
    // current hour (0 -> empty, 59 -> almost full), then resets on the hour.
    int16_t fillHeight = static_cast<int16_t>((static_cast<uint16_t>(minute) * WatchyDisplay::HEIGHT) / 60);
    if (fillHeight <= 0) {
        return;
    }
    _styledDisplay->fillRect(0, WatchyDisplay::HEIGHT - fillHeight, WatchyDisplay::WIDTH, fillHeight, GREY);
}

void FluxFace::drawTime(const DateTime &time) {
    _display->setFont(&resources::ROBOTO_CONDENSED_EXTRABOLD_64);

    char buf[3];
    int16_t x, y;
    uint16_t w, h;

    // Hours: top block, ink starts at y=2.
    std::snprintf(buf, sizeof(buf), "%02u", time.hour);
    _display->getTextBounds(buf, 0, 0, &x, &y, &w, &h);
    drawOutlinedText(buf, static_cast<int16_t>((WatchyDisplay::WIDTH - w) / 2) - x, 2 - y);

    // Minutes: bottom block, ink starts at y=100.
    std::snprintf(buf, sizeof(buf), "%02u", time.minute);
    _display->getTextBounds(buf, 0, 0, &x, &y, &w, &h);
    drawOutlinedText(buf, static_cast<int16_t>((WatchyDisplay::WIDTH - w) / 2) - x, 100 - y);
}

void FluxFace::drawMenu(const ScreenInfo &screenInfo) {
    // Black band so the menu stays readable over the digits and the fill.
    _display->fillRect(0, 148, WatchyDisplay::WIDTH, WatchyDisplay::HEIGHT - 148, GxEPD_BLACK);

    _display->setTextColor(GxEPD_WHITE);

    _display->setFont(&resources::ROBOTO_CONDENSED_BOLD_15);
    int16_t x, y;
    uint16_t w, h;
    _display->getTextBounds(screenInfo.title.c_str(), 0, 0, &x, &y, &w, &h);
    _display->setCursor(static_cast<int16_t>((WatchyDisplay::WIDTH - w) / 2) - x, 152);
    _display->print(screenInfo.title.c_str());

    _display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    _display->getTextBounds(screenInfo.description.c_str(), 0, 0, &x, &y, &w, &h);
    _display->setCursor(static_cast<int16_t>((WatchyDisplay::WIDTH - w) / 2) - x, 172);
    _display->print(screenInfo.description.c_str());

    if (!screenInfo.description2.empty()) {
        _display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_6);
        _display->getTextBounds(screenInfo.description2.c_str(), 0, 0, &x, &y, &w, &h);
        _display->setCursor(static_cast<int16_t>((WatchyDisplay::WIDTH - w) / 2) - x, 186);
        _display->print(screenInfo.description2.c_str());
    }
}

void FluxFace::drawOutlinedText(const char *text, int16_t x, int16_t y) {
    // Black halo (8 neighbours) first, then the white glyph on top.
    _display->setTextColor(GxEPD_BLACK);
    for (int8_t dx = -1; dx <= 1; ++dx) {
        for (int8_t dy = -1; dy <= 1; ++dy) {
            if (dx == 0 && dy == 0) {
                continue;
            }
            _display->setCursor(static_cast<int16_t>(x + dx), static_cast<int16_t>(y + dy));
            _display->print(text);
        }
    }
    _display->setTextColor(GxEPD_WHITE);
    _display->setCursor(x, y);
    _display->print(text);
}