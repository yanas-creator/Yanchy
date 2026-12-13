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
#include "Watchy/icons.h"
#include <cstdio>

namespace {
// Compact French labels (day 1 = Sunday, month 1-12 per the patched SmallRTC).
const char *const DAYS[]   = {"DIM.", "LUN.", "MAR.", "MER.", "JEU.", "VEN.", "SAM."};
const char *const MONTHS[] = {"JAN.", "FÉV.", "MAR.", "AVR.", "MAI.", "JUIN",
                              "JUIL.", "AOÛT", "SEP.", "OCT.", "NOV.", "DÉC."};
}

FluxFace::FluxFace(GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> *display)
        : AbstractFace(display), _styledDisplay(std::make_unique<GreyStyle>(display)) {
}

void FluxFace::draw(const ScreenInfo &screenInfo) {
    // The flux fill is drawn first so every other element sits on top of it.
    drawFluxFill(screenInfo.time.minute);

    drawBattery(screenInfo.battery);
    drawSteps(screenInfo.steps);
    drawTime(screenInfo.time);
    drawDate(screenInfo.time);

    if (screenInfo.menuVisible) {
        drawMenuTitle(screenInfo.title);
        drawMenuDescription(screenInfo.description);
        if (!screenInfo.description2.empty()) {
            drawMenuDescription2(screenInfo.description2);
        }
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
    char buf[6];
    std::snprintf(buf, sizeof(buf), "%02d:%02d", time.hour, time.minute);

    _display->setFont(&resources::ROBOTO_CONDENSED_EXTRABOLD_42);
    int16_t x, y;
    uint16_t w, h;
    _display->getTextBounds(buf, 0, 0, &x, &y, &w, &h);

    // Center horizontally, and place the block slightly above the vertical
    // middle so the rising fill and the menu text have room below.
    int16_t tx = static_cast<int16_t>((WatchyDisplay::WIDTH - w) / 2) - x;
    int16_t ty = static_cast<int16_t>(78 - h / 2) - y;
    drawOutlinedText(buf, tx, ty);
}

void FluxFace::drawDate(const DateTime &time) {
    if (time.dayOfTheWeek < 1 || time.dayOfTheWeek > 7 || time.month < 1 || time.month > 12) {
        return;
    }
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%s %d %s", DAYS[time.dayOfTheWeek - 1], time.day, MONTHS[time.month - 1]);

    _display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
    int16_t x, y;
    uint16_t w, h;
    _display->getTextBounds(buf, 0, 0, &x, &y, &w, &h);

    int16_t tx = static_cast<int16_t>((WatchyDisplay::WIDTH - w) / 2) - x;
    drawOutlinedText(buf, tx, 128);
}

void FluxFace::drawBattery(const uint8_t &battery) {
    drawBatteryIcon(8, 8, battery, _display);
    _display->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
    _display->setTextColor(GxEPD_WHITE);
    _display->setCursor(48, 12);
    _display->print(String(battery) + "%");
}

void FluxFace::drawSteps(const unsigned int &steps) {
    _display->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
    _display->setTextColor(GxEPD_WHITE);
    char buf[12];
    std::snprintf(buf, sizeof(buf), "%u", steps);
    int16_t x, y;
    uint16_t w, h;
    _display->getTextBounds(buf, 0, 0, &x, &y, &w, &h);
    // Right-aligned, leaving room for the steps icon on its left.
    int16_t tx = static_cast<int16_t>(WatchyDisplay::WIDTH - 8 - w);
    _display->drawBitmap(tx - 22, 8, ICON_STEPS, 19, 23, GxEPD_WHITE);
    _display->setCursor(tx, 12);
    _display->print(buf);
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

void FluxFace::drawMenuTitle(const std::string &title) {
    _display->setFont(&resources::ROBOTO_CONDENSED_BOLD_15);
    _display->setTextColor(GxEPD_WHITE);
    int16_t x, y;
    uint16_t w, h;
    _display->getTextBounds(title.c_str(), 0, 0, &x, &y, &w, &h);
    _display->setCursor(static_cast<int16_t>((WatchyDisplay::WIDTH - w) / 2) - x, 158);
    _display->print(title.c_str());
}

void FluxFace::drawMenuDescription(const std::string &description) {
    _display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    _display->setTextColor(GxEPD_WHITE);
    int16_t x, y;
    uint16_t w, h;
    _display->getTextBounds(description.c_str(), 0, 0, &x, &y, &w, &h);
    _display->setCursor(static_cast<int16_t>((WatchyDisplay::WIDTH - w) / 2) - x, 176);
    _display->print(description.c_str());
}

void FluxFace::drawMenuDescription2(const std::string &description) {
    _display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_6);
    _display->setTextColor(GxEPD_WHITE);
    int16_t x, y;
    uint16_t w, h;
    _display->getTextBounds(description.c_str(), 0, 0, &x, &y, &w, &h);
    _display->setCursor(static_cast<int16_t>((WatchyDisplay::WIDTH - w) / 2) - x, 190);
    _display->print(description.c_str());
}