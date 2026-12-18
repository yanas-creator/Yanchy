/*

This file is part of Yanchy.
Copyright 2026, Yanas <sebastien.motala@gmail.com>

*/
#include "DiceOption.h"
#include "Yanchy.h"
#include "resources.h"

extern Yanchy yanchy;

// Stored in RTC memory to survive the ESP32 deep sleep
RTC_DATA_ATTR int DiceOption::_currentRoll = 6;

DiceOption::DiceOption() {
    // Avoids re-seeding randomSeed on every instantiation when unnecessary,
    // or leaves it alone if already handled globally.
}

std::string DiceOption::getTitle() {
    return ">Dice Roll";
}

std::string DiceOption::getDescription(const StackPage& stackPage) {
    // While the roll animation runs, hide the result (no spoiler): the
    // description is redrawn on every animation frame by the caller.
    if (_rolling) {
        return "Rolling...";
    }
    return "Result: " + std::to_string(_currentRoll);
}

bool DiceOption::onSelectButtonPressed(const StackPage &stackPage) {
    // Direct use of the ESP32 hardware generator (true randomness)
    _currentRoll = (esp_random() % 6) + 1;

    // Flat-die roll animation: five partially refreshed frames, each showing a
    // different random face (never the result, never the previous face, so the
    // tumble keeps spinning without spoiling), then the caller's redraw settles
    // the final face and description (same refresh pattern as DriftOption).
    int prevFace = 0;
    _rolling = true;
    for (int i = 0; i < 5; i++) {
        int face;
        do {
            face = (esp_random() % 6) + 1;
        } while (face == prevFace || face == _currentRoll);
        _rollFrame = face;
        prevFace = face;
        yanchy.updateMenu();
        yanchy.getScreen().update(true); // partial refresh
        delay(120);
    }
    _rolling = false;

    return false; // Stay on the option
}

void DiceOption::drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {
    // Flat die in the left part of the menu box, clear of the centred title
    // (y=147) and description (y=170) drawn by the face. Vertically centred
    // in the box (y 125..197, centre 161).
    const int size = 40;
    const int dieX = x + 8;
    const int dieY = y + 24;

    const int value = _rolling ? _rollFrame : _currentRoll;
    display->drawRoundRect(dieX, dieY, size, size, 6, fg);
    drawDiceFace(display, dieX, dieY, size, value, fg);
}

void DiceOption::drawDiceFace(Adafruit_GFX* display, int x, int y, int size, int value, uint16_t fg) {
    int cx = x + size / 2;
    int cy = y + size / 2;
    int margin = size / 4;             // dot inset, scales with the die size
    int left = x + margin;
    int right = x + size - margin;
    int top = y + margin;
    int bottom = y + size - margin;
    int dotRadius = size / 16;         // ~2px at 38, ~3px at 56
    if (dotRadius < 2) {
        dotRadius = 2;
    }

    auto drawDot = [&](int px, int py) {
        display->fillCircle(px, py, dotRadius, fg);
    };

    if (value == 1 || value == 3 || value == 5) {
        drawDot(cx, cy);
    }
    if (value >= 2 && value <= 6) {
        drawDot(left, top);
        drawDot(right, bottom);
    }
    if (value >= 4 && value <= 6) {
        drawDot(right, top);
        drawDot(left, bottom);
    }
    if (value == 6) {
        drawDot(left, cy);
        drawDot(right, cy);
    }
}
