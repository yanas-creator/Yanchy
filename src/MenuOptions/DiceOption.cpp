/*

This file is part of Yanchy.
Copyright 2026, Yanas <sebastien.motala@gmail.com>

*/
#include "DiceOption.h"
#include "DiceSprites.h"
#include "Yanchy.h"
#include "resources.h"

extern Yanchy yanchy;

// Stored in RTC memory to survive the ESP32 deep sleep
RTC_DATA_ATTR int DiceOption::_currentRoll = 6;

// Roll animation: the die tumbles through five pre-rendered 3D poses (see
// DiceSprites.h), then lands on a flat top-down face showing the actual
// result. On e-ink each partial refresh ghosts the previous frame, which
// reinforces the sense of motion between the very different tumble poses.
static const unsigned char* const kRollSprites[5] = {
    DICE_ROLL_0, DICE_ROLL_1, DICE_ROLL_2, DICE_ROLL_3, DICE_ROLL_4,
};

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

    // E-ink-friendly roll animation: tumble through the five 3D poses (a
    // partial refresh per frame), then the caller's redraw settles the final
    // flat face and description (same refresh pattern as DriftOption).
    _rolling = true;
    for (int i = 0; i < 5; i++) {
        _rollSprite = i;
        yanchy.updateMenu();
        yanchy.getScreen().update(true); // partial refresh
        delay(120);
    }
    _rolling = false;

    return false; // Stay on the option
}

void DiceOption::drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected) {
    // Die sits in the left part of the menu box, clear of the centred
    // title (y=147) and description (y=170) drawn by the face.
    const int dieX = x + 5;
    const int dieY = y + 8;
    const int size = DICE_FRAME_WIDTH; // 56x56

    if (_rolling) {
        // Tumbling 3D pose (pre-rendered monochrome bitmap, 1 = ink).
        display->drawBitmap(dieX, dieY, kRollSprites[_rollSprite], size, size,
                            GxEPD_BLACK);
        return;
    }

    // Landing: flat top-down die showing the result. Slightly smaller than the
    // 56px sprite cell so its visual mass matches the narrower 3D tumble die.
    const int flatSize = 46;
    const int flatX = dieX + (size - flatSize) / 2;
    const int flatY = dieY + (size - flatSize) / 2;
    display->drawRoundRect(flatX, flatY, flatSize, flatSize, 6, GxEPD_BLACK);
    drawDiceFace(display, flatX, flatY, flatSize, _currentRoll);
}

void DiceOption::drawDiceFace(Adafruit_GFX* display, int x, int y, int size, int value) {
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
        display->fillCircle(px, py, dotRadius, GxEPD_BLACK);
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
