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
#include "AnalogFace.h"
#include "resources.h"
#include "MenuOptions/AbstractOption.h"
#include <cmath>
#include <cstdio>
#include <cstring>

static const float PI_F = 3.14159265f;

// Draw text horizontally centered on the 200x200 screen, baseline at baselineY
static void drawCenteredText(Adafruit_GFX *display, const GFXfont *font, const char *text, int16_t baselineY) {
    int16_t x1, y1;
    uint16_t w, h;
    display->setFont(font);
    display->setTextColor(GxEPD_WHITE);
    display->setTextWrap(false);
    display->getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
    display->setCursor(static_cast<int16_t>(100 - (w / 2) - x1), baselineY);
    display->print(text);
}


AnalogFace::AnalogFace(GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> *display)
    : AbstractFace(display), _styledDisplay(new GreyStyle(display)) {
}

// Day of week, 0 = Sunday (computed: does not depend on the dayOfTheWeek field)
int AnalogFace::weekdayOf(int year, int month, int day) {
    static const int t[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (month < 1 || month > 12) return 0;
    if (month < 3) year -= 1;
    return (year + year / 4 - year / 100 + year / 400 + t[month - 1] + day) % 7;
}

void AnalogFace::draw(const ScreenInfo &screenInfo) {
    if (screenInfo.menuVisible) {
        // Clock shrunk in the upper part (the menu occupies y >= 122)
        drawClock(screenInfo, 100, 59, 54, true);
        drawMenu(screenInfo);
    } else {
        // Clock slightly smaller and raised: the bottom (y >= 170) is taken by
        // the pedometer and battery, as on DefaultFace
        drawClock(screenInfo, 100, 85, 81, false);
        drawSteps(screenInfo.steps);
        drawBattery(screenInfo.battery);
    }
}

void AnalogFace::drawClock(const ScreenInfo &screenInfo, int16_t cx, int16_t cy, int16_t r, bool compact) {
    const DateTime &t = screenInfo.time;
    // Corrupted RTC values: fall back to 0 rather than drawing garbage
    const int hour = t.hour < 24 ? t.hour : 0;
    const int minute = t.minute < 60 ? t.minute : 0;

    drawDial(cx, cy, r, compact);

    if (!compact) {
        // Alarm bell above the center, date below
        if (screenInfo.hasAlarm) {
//            _display->drawBitmap(cx - BELL_IMAGE_WIDTH / 2, cy - (int16_t)(0.38f * r) - BELL_IMAGE_HEIGHT / 2,
//                                 resources::BELL_IMAGE, BELL_IMAGE_WIDTH, BELL_IMAGE_HEIGHT, GxEPD_WHITE);
            _display->drawBitmap(195 - BELL_IMAGE_WIDTH, BELL_IMAGE_HEIGHT / 2,
                                 resources::BELL_IMAGE, BELL_IMAGE_WIDTH, BELL_IMAGE_HEIGHT, GxEPD_WHITE);
        }
        drawCenteredText(_display, &resources::BLOGGERSANS_MEDIUM_10, "Yanchy", 65);
        drawDate(t, cx, cy + (int16_t)(0.38f * r));
    }

    // Hands: angle 0° = noon, clockwise
    const float minuteAngle = minute * 6.0f;
    const float hourAngle = ((hour % 12) + minute / 60.0f) * 30.0f;

    const float hourLen = 0.50f * r;
    const float minLen = 0.80f * r;
    const float hourW = compact ? 5.0f : 7.0f;
    const float minW = compact ? 3.0f : 4.5f;
    const float tail = 0.12f * r;
    const float outline = compact ? 2.0f : 4.0f;   // black outline separating the hand from the dial

    drawHand(cx, cy, hourAngle, tail + outline / 2, hourLen + outline / 2, hourW + outline, GxEPD_BLACK);
    drawHand(cx, cy, hourAngle, tail, hourLen, hourW, GxEPD_WHITE);
    drawHand(cx, cy, minuteAngle, tail + outline / 2, minLen + outline / 2, minW + outline, GxEPD_BLACK);
    drawHand(cx, cy, minuteAngle, tail, minLen, minW, GxEPD_WHITE);

    // Central hub
    const int16_t hub = compact ? 4 : 6;
    _display->fillCircle(cx, cy, hub, GxEPD_WHITE);
    _display->fillCircle(cx, cy, compact ? 1 : 2, GxEPD_BLACK);
}

void AnalogFace::drawDial(int16_t cx, int16_t cy, int16_t r, bool compact) {
    _display->drawCircle(cx, cy, r, GxEPD_WHITE);

    const float hourTick = 0.11f * r;
    const float minTick = 0.045f * r;

    for (int i = 0; i < 60; i++) {
        const float a = i * 6.0f * PI_F / 180.0f;
        const float s = sinf(a), c = -cosf(a);
        const bool isHour = (i % 5 == 0);
        const float len = isHour ? hourTick : minTick;
        const float r0 = (float)r - 2.0f;           // just inside the circle
        const float r1 = r0 - len;
        const int16_t x0 = cx + (int16_t)lroundf(s * r0), y0 = cy + (int16_t)lroundf(c * r0);
        const int16_t x1 = cx + (int16_t)lroundf(s * r1), y1 = cy + (int16_t)lroundf(c * r1);
        if (isHour) {
            // Thick hour tick: 2 parallel lines offset by one pixel
            _display->drawLine(x0, y0, x1, y1, GxEPD_WHITE);
            _display->drawLine(x0 + 1, y0, x1 + 1, y1, GxEPD_WHITE);
            if (!compact) _display->drawLine(x0, y0 + 1, x1, y1 + 1, GxEPD_WHITE);
        } else if (!compact) {
            _display->drawLine(x0, y0, x1, y1, GxEPD_WHITE);
        } else {
            _display->drawPixel(x0, y0, GxEPD_WHITE);
        }
    }

    // Chiffres 12, 3, 6, 9
    const float rn = 0.68f * r;
    _display->setFont(compact ? &resources::ROBOTO_CONDENSED_BOLD_10 : &resources::ROBOTO_CONDENSED_BOLD_18);
    _display->setTextColor(GxEPD_WHITE);
    drawNumeral("12", cx, cy - (int16_t)rn);
    drawNumeral("3", cx + (int16_t)rn, cy);
    drawNumeral("6", cx, cy + (int16_t)rn);
    drawNumeral("9", cx - (int16_t)rn, cy);
}

// Text centered on (x, y)
void AnalogFace::drawNumeral(const char *text, int16_t x, int16_t y) {
    int16_t x1, y1;
    uint16_t w, h;
    _display->getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
    _display->setCursor(x - (int16_t)(w / 2) - x1, y - (int16_t)(h / 2) - y1);
    _display->print(text);
}

void AnalogFace::drawDate(const DateTime &time, int16_t cx, int16_t cy) {
    static const char *days[] = {"Dim", "Lun", "Mar", "Mer", "Jeu", "Ven", "Sam"};
    const int year = 2000 + time.year;
    const int month = (time.month >= 1 && time.month <= 12) ? time.month : 1;
    const int day = (time.day >= 1 && time.day <= 31) ? time.day : 1;
    const int wday = weekdayOf(year, month, day);

    char buf[16];
    snprintf(buf, sizeof(buf), "%s %d", days[wday], day);
    _display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_12);
    _display->setTextColor(GxEPD_WHITE);
    _display->setTextWrap(false);
    drawNumeral(buf, cx, cy);
}

// Pedometer: same as DefaultFace (icon, step count, gauge toward the 10000-step goal)
void AnalogFace::drawSteps(uint32_t steps) {
    char buf[16];
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)steps);
    _display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    _display->drawBitmap(10, 172, ICON_STEPS, 19, 23, GxEPD_WHITE);
    _display->setCursor(35, 187);
    _display->setTextColor(GxEPD_WHITE);
    _display->setTextWrap(false);
    _display->print(buf);
    _display->drawRect(35, 192, 50, 5, GxEPD_WHITE);
    const uint32_t barSteps = steps > 10000 ? 10000 : steps;
    _display->fillRect(35, 192, (int16_t)(barSteps * 50 / 10000), 5, GxEPD_WHITE);
}

// Battery: same as DefaultFace (icon, greyed gauge, percentage on the left)
void AnalogFace::drawBattery(uint8_t battery) {
    char buf[8];
    int16_t x, y;
    uint16_t w, h;

    drawBatteryIcon(155, 173, battery, _display);
    _styledDisplay->fillRect(155 + 5, 173 + 5, static_cast<int16_t>(std::round(static_cast<float>(battery) / 4)), 11, GREY);
    _display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
    _display->setTextColor(GxEPD_WHITE);
    snprintf(buf, sizeof(buf), "%d%%", battery);
    _display->getTextBounds(buf, 0, 0, &x, &y, &w, &h);
    _display->setCursor(151 - w, 188);
    _display->print(buf);
}

// Arrow-shaped hand: rectangular body + tip, with a small rear "counterweight"
void AnalogFace::drawHand(int16_t cx, int16_t cy, float angleDeg, float tail, float length, float width, uint16_t color) {
    const float a = angleDeg * PI_F / 180.0f;
    const float dx = sinf(a), dy = -cosf(a);     // hand direction
    const float px = cosf(a), py = sinf(a);      // perpendicular
    const float hw = width / 2.0f;
    const float shoulder = length * 0.86f;       // start of the tip

    auto pt = [&](float along, float side, int16_t &x, int16_t &y) {
        x = cx + (int16_t)lroundf(dx * along + px * side);
        y = cy + (int16_t)lroundf(dy * along + py * side);
    };

    int16_t t1x, t1y, t2x, t2y, s1x, s1y, s2x, s2y, tipx, tipy;
    pt(-tail, hw, t1x, t1y);
    pt(-tail, -hw, t2x, t2y);
    pt(shoulder, hw, s1x, s1y);
    pt(shoulder, -hw, s2x, s2y);
    pt(length, 0, tipx, tipy);

    _display->fillTriangle(t1x, t1y, t2x, t2y, s1x, s1y, color);
    _display->fillTriangle(t2x, t2y, s2x, s2y, s1x, s1y, color);
    _display->fillTriangle(s1x, s1y, s2x, s2y, tipx, tipy, color);
}

// Same menu box as DefaultFace
void AnalogFace::drawMenu(const ScreenInfo &screenInfo) {
    int16_t x, y;
    uint16_t w, h;

    _display->fillRect(0, 122, 200, 78, GxEPD_BLACK);
    _display->fillRoundRect(3, 125, 194, 72, 5, GxEPD_WHITE);

    // Title
    _display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
    _display->setTextColor(GxEPD_BLACK);
    _display->getTextBounds(screenInfo.title.c_str(), 0, 0, &x, &y, &w, &h);
    _display->setCursor(static_cast<int16_t>(100 - (w / 2)), 147);
    _display->print(screenInfo.title.c_str());

    // Option-specific graphics (gauge, icons, full screen...)
    if (screenInfo.currentOption != nullptr && !screenInfo.title.empty()) {
        _display->setTextColor(GxEPD_BLACK);
        screenInfo.currentOption->drawMenuEntry(_display, 3, 125, true, GxEPD_BLACK, GxEPD_WHITE);
    }

    // Description
    if (!screenInfo.description.empty()) {
        _display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
        _display->getTextBounds(screenInfo.description.c_str(), 0, 0, &x, &y, &w, &h);
        _display->setCursor(static_cast<int16_t>(100 - (w / 2)), 170);
        _display->setTextColor(GxEPD_BLACK);
        _display->print(screenInfo.description.c_str());
    }

    // Second description line (smaller font)
    if (!screenInfo.description2.empty()) {
        _display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        _display->getTextBounds(screenInfo.description2.c_str(), 0, 0, &x, &y, &w, &h);
        _display->setCursor(static_cast<int16_t>(100 - (w / 2)), 190);
        _display->setTextColor(GxEPD_BLACK);
        _display->print(screenInfo.description2.c_str());
    }
}
