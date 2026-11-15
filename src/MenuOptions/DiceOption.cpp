/*

This file is part of Yanchy.
Copyright 2026, Yanas <sebastien.motala@gmail.com>

*/
#include "DiceOption.h"
#include "Yanchy.h"
#include "resources.h"

extern Yanchy yanchy;

// Stocké dans la mémoire RTC pour survivre au deep-sleep de l'ESP32
RTC_DATA_ATTR int DiceOption::_currentRoll = 6;

DiceOption::DiceOption() {
    // Évite de réinitialiser randomSeed à chaque instanciation si ce n'est pas nécessaire,
    // ou laisse-le si c'est déjà géré globalement.
}

std::string DiceOption::getTitle() {
    return ">Dice Roll";
}

std::string DiceOption::getDescription(const StackPage& stackPage) {
    return "Result: " + std::to_string(_currentRoll);
}

bool DiceOption::onSelectButtonPressed(const StackPage &stackPage) {
   // Utilisation directe du générateur matériel de l'ESP32 (vrai aléas)
    _currentRoll = (esp_random() % 6) + 1;
    // 2. Rafraîchit l'affichage de la montre pour redessiner le dé
    yanchy.updateMenu();
    yanchy.getScreen().update(true);

    return false; // Reste sur l'option
}

void DiceOption::drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected) {
    x += 10;
    y += 25;

    const int size = 38; // Taille du dé (carré 38x38 pixels)

    // --- 1. Dessiner le contour du dé avec des coins arrondis ---
    display->drawRoundRect(x, y, size, size, 6, GxEPD_BLACK);

    // --- 2. Dessiner les points (dots) selon la valeur du dé ---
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
