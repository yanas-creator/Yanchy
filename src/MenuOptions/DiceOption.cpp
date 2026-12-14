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
    return "Result: " + std::to_string(_currentRoll);
}

bool DiceOption::onSelectButtonPressed(const StackPage &stackPage) {
    // Direct use of the ESP32 hardware generator (true randomness)
    _currentRoll = (esp_random() % 6) + 1;
    // No explicit refresh here: the caller (Yanchy::handleWakeUp) already
    // redraws the screen after the button press, a second update() would
    // double-refresh the panel.

    return false; // Stay on the option
}

void DiceOption::drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected) {
    x += 10;
    y += 25;

    const int size = 38; // Die size (38x38 pixel square)

    // --- 0. Clear the die area first (the menu box may be dark on some faces) ---
    display->fillRect(x - 2, y - 2, size + 4, size + 4, GxEPD_WHITE);

    // --- 1. Draw the die outline with rounded corners ---
    display->drawRoundRect(x, y, size, size, 6, GxEPD_BLACK);

    // --- 2. Draw the dots according to the die value ---
    drawDiceFace(display, x, y, size, _currentRoll);
}

void DiceOption::drawDiceFace(Adafruit_GFX* display, int x, int y, int size, int value) {
    int cx = x + size / 2;
    int cy = y + size / 2;
    int left = x + 10;
    int right = x + size - 10;
    int top = y + 10;
    int bottom = y + size - 10;
    int dotRadius = 2;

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
