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
#include "StepsGraphOption.h"
#include "Yanchy.h"
#include "Theme.h"
#include "resources.h"

extern Yanchy yanchy;

// Returns the French initial of the weekday (0 = Sun, 1 = Mon, ..., 6 = Sat)
const char* getDayInitialFR(uint8_t wday) {
    // wday = 0 → Sun, 1 → Mon, ..., 6 → Sat
    static const char* initials[7] = {"D", "L", "M", "M", "J", "V", "S"};
    return initials[wday];
}

void StepsGraphOption::drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {
    const int WIDTH = 100;
    const int HEIGHT = 20;
    const int BAR_WIDTH = WIDTH / 7 - 2; // space between bars
    x+=50;
    y+=32;
    const int LABEL_Y = y + HEIGHT + 10; // label band just under the bars

    // Use the fg/bg the face passed: each face draws its menu box with its own
    // ink/paper polarity (Flux passes themeFg/themeBg, Default & Analog pass the
    // reverse), so honoring the arguments keeps the graph consistent everywhere.
    // Falling back to the global theme inverts the graph on half the faces.
    const uint16_t ink = fg;
    const uint16_t paper = bg;
    // Wipe our band first: stale pixels from a previous render would survive
    // and the day labels end up misaligned against each other.
    display->fillRect(x - 6, y - 2, WIDTH + 12, HEIGHT + 18, paper);
    
    // --- 1. Find the max of the last 7 days ---
    uint32_t maxSteps = 1;
    for (int i = 0; i < 7; ++i) {
        if (yanchy.getStepHistory().steps[i] > maxSteps)
            maxSteps = yanchy.getStepHistory().steps[i];
    }

    // --- 2. Scale on the real data (floor 1,000). The 10k reference line is
    // only drawn when the week actually reaches 10,000 steps: with a 10,000
    // floor, ordinary days render as invisible stubs.
    if (maxSteps < 1000) {
        maxSteps = 1000;
    }

    // --- 3. Position of the 10,000-step reference line ---
    // Only meaningful when the week actually reaches 10k: below that the line
    // would be clamped to the top and the tallest bar would touch it, making a
    // sub-10k day look like it hit 10,000 steps.
    int targetY = y + HEIGHT - (10000 * HEIGHT) / maxSteps;
    const bool show10k = (maxSteps >= 10000);
    if (targetY < y) targetY = y;

    // --- 4. Draw the line (and its label) only when it is meaningful ---
    if (show10k) {
        display->drawFastHLine(x-5, targetY, WIDTH+5, ink);
    }
    
    // --- Today's weekday (0 = Sun, 1 = Mon, ...) ---
    int todayWday = yanchy.getScreenInfo().time.dayOfTheWeek;

    // --- 5. Draw the bars (normalized with the same maxSteps) ---
    for (int i = 0; i < 7; ++i) {
        int daysAgo = 6 - i; // from oldest to most recent
        uint32_t steps = yanchy.getStepHistory().steps[daysAgo];
        int barHeight = (steps * HEIGHT) / maxSteps;
        if (steps > 0 && barHeight < 1) barHeight = 1; // never invisible when steps exist
        if (barHeight > HEIGHT) barHeight = HEIGHT;

        int barX = x + i * (BAR_WIDTH + 2);
        int barY = y + HEIGHT - barHeight;
       // display->drawRect(barX, barY, BAR_WIDTH, barHeight, ink);
        display->fillRect(barX, barY, BAR_WIDTH, barHeight, ink);
    }

    // --- 6. Draw the day labels in one dedicated pass so they all share the
    // same baseline (a single font/color setup, no per-bar state left over
    // from the bar loop). Today gets an inverted box behind its letter.
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_6);
    display->setTextColor(ink);
    for (int i = 0; i < 7; ++i) {
        int daysAgo = 6 - i;
        int wday = (todayWday - daysAgo + 700) % 7; // +700 to avoid negatives
        const char* initial = getDayInitialFR(wday);
        int barX = x + i * (BAR_WIDTH + 2);
        int textX = barX + BAR_WIDTH / 2 - 3; // center the character on the bar
        if (i == 6) {
            display->fillRect(barX, y + HEIGHT + 2, BAR_WIDTH, 10, ink);
            display->setTextColor(paper);
        }
        display->setCursor(textX, LABEL_Y);
        display->print(initial);
        if (i == 6) {
            display->setTextColor(ink);
        }
    }

    

    if (show10k) {
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_6);
        display->setTextColor(ink);
        display->setCursor(x - 25, targetY);
        display->print("10k");
    }
    // Optional: display the title below
    // display->setCursor(x, y + HEIGHT + 5);
    // display->print(getTitle().c_str());
}
