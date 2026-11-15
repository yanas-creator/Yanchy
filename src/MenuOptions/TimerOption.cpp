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
#include <Arduino.h>
#include <Wire.h>
#include <SmallRTC.h>
#include <inttypes.h>
#include "TimerOption.h"
#include "Yanchy.h"
#include "resources.h"
#include "defines.h"
#include "log.h"

extern Yanchy yanchy;

namespace {
    // Dessin
    constexpr int BAR_WIDTH   = 120;
    constexpr int BAR_HEIGHT  = 12;
    constexpr int BAR_OFFSET_X = 40;
    constexpr int BAR_OFFSET_Y = 55;
    constexpr int EDIT_MARK_GAP = 3;   // espace entre ">" et la duree

    // Timer
    constexpr uint16_t MAX_MINUTES   = 255;
    constexpr uint32_t ROUND_SECONDS = 10;   // la mesure avance par pas de 10 s
}

// === Variables persistantes ===
bool TimerOption::_running = false;
uint32_t TimerOption::_startEpoch = 0;
uint16_t TimerOption::_minutes = 0;
bool TimerOption::_editing = false;

// === Constructeur ===
TimerOption::TimerOption(SmallRTC *rtc) : _rtc(rtc) {}

// === Interface utilisateur ===
std::string TimerOption::getTitle() {
    return ">Timer";
}

std::string TimerOption::getDescription(const StackPage &stackPage) {
    return "";
}

void TimerOption::onNextButtonPressed() {
    if (_running) return;
    _minutes = (_minutes >= MAX_MINUTES) ? 0 : _minutes + 1;
    ESP_LOGI("Timer", "Minutes: %d", _minutes);
}

void TimerOption::onPrevButtonPressed() {
    if (_running) return;
    _minutes = (_minutes == 0) ? MAX_MINUTES : _minutes - 1;
    ESP_LOGI("Timer", "Minutes: %d", _minutes);
}

bool TimerOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        // 1er appui sur Select : on entre en mode edition
        _editing = true;
        return true;
    }

    if (!_running) {
        ESP_LOGI("Timer", "Start timer: %d min", _minutes);
        startTimer();
    } else {
        ESP_LOGI("Timer", "Stop timer");
        stopTimer();
    }
    return false;
}

void TimerOption::onBackButtonPressed() {
    _editing = false;
    if (STOP_ON_BACK && _running) stopTimer();
}

// === Gestion du timer ===
uint32_t TimerOption::readEpoch() const {
    tmElements_t now;
    _rtc->read(now);
    return static_cast<uint32_t>(SmallRTC::doMakeTime(now));
}

void TimerOption::startTimer() {
    _startEpoch = readEpoch();
    _running = true;
}

void TimerOption::stopTimer() {
    _running = false;
}

void TimerOption::finish() {
    ESP_LOGI("Timer", "Timer finished!");
    stopTimer();
    _minutes = 0;

    // Vibration de notification
    pinMode(VIB_MOTOR_PIN, OUTPUT);
    for (int i = 0; i < 5; i++) {
        digitalWrite(VIB_MOTOR_PIN, HIGH);
        delay(200);
        digitalWrite(VIB_MOTOR_PIN, LOW);
        delay(150);
    }
}

void TimerOption::tick() {
    if (!_running) return;

    const uint32_t remaining = remainingSeconds(readEpoch());
    ESP_LOGI("Timer", "remaining : %" PRIu32, remaining);
    if (remaining == 0) finish();
}

// === Calculs et formatage ===
uint32_t TimerOption::remainingSeconds(uint32_t now) {
    const uint32_t totalSeconds = static_cast<uint32_t>(_minutes) * 60;
    if (!_running) return totalSeconds;

    // Difference signee : si l'heure recule (synchro NTP, correction de derive),
    // on borne a 0 au lieu de deborder en unsigned (ce qui terminerait le timer).
    int32_t elapsed = static_cast<int32_t>(now - _startEpoch);
    if (elapsed < 0) elapsed = 0;

    const uint32_t elapsedRounded = (static_cast<uint32_t>(elapsed) / ROUND_SECONDS) * ROUND_SECONDS;
    return (elapsedRounded >= totalSeconds) ? 0 : (totalSeconds - elapsedRounded);
}

std::string TimerOption::formatTime(uint32_t remaining) {
    const uint16_t mins = remaining / 60;
    const uint8_t secs = remaining % 60;

    char buf[16];
    snprintf(buf, sizeof(buf), "%d:%02d", mins, secs);
    return std::string(buf);
}

bool TimerOption::isRunning() {
    return _running;
}

// === Partie graphique ===
void TimerOption::drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected) {
    // Centrage de la barre
    x += BAR_OFFSET_X;
    y += BAR_OFFSET_Y;

    if (selected) {
        // --- Une seule lecture du RTC par image ---
        uint32_t now = 0;
        if (_running) {
            now = readEpoch();
            if (remainingSeconds(now) == 0) finish();
        }

        // --- Etat coherent pour tout le dessin ---
        const uint32_t totalSeconds = static_cast<uint32_t>(_minutes) * 60;
        const uint32_t remaining = _running ? remainingSeconds(now) : totalSeconds;
        const uint32_t elapsed = totalSeconds > 0 ? totalSeconds - remaining : 0;
        float ratio = (totalSeconds == 0) ? 0.0f : (float)elapsed / (float)totalSeconds;
        if (ratio > 1.0f) ratio = 1.0f;

        const int filledWidth = (int)(BAR_WIDTH * ratio);

        // --- Dessin du cadre et de la barre ---
        display->drawRect(x-1, y-1, BAR_WIDTH+2, BAR_HEIGHT+2, GxEPD_BLACK);
        display->fillRect(x, y, BAR_WIDTH, BAR_HEIGHT, GxEPD_BLACK);
        
        // --- Effaçage progressif ---
        if (filledWidth > 0) {
            display->fillRect(x, y, filledWidth, BAR_HEIGHT, GxEPD_WHITE);
        }

        // --- Afficher le texte au-dessus ---
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
        display->setTextColor(GxEPD_BLACK);
        const int16_t textX = x + BAR_WIDTH / 2 - 12;
        const int16_t textY = y - 10;
        display->setCursor(textX, textY);
        display->print(formatTime(remaining).c_str());

        // Marqueur ">" devant la duree en mode edition (Select presse, decompte
        // pas encore lance). Note : le parametre 'selected' vaut toujours true
        // (DefaultFace), d'ou le drapeau _editing. Le marqueur est dessine a
        // gauche du texte pour ne pas deplacer les chiffres, et disparait des
        // que le decompte demarre.
        if (_editing && !_running) {
            int16_t bx, by;
            uint16_t bw, bh;
            display->getTextBounds(">", 0, 0, &bx, &by, &bw, &bh);
            display->setCursor(textX - bw - EDIT_MARK_GAP, textY);
            display->print(">");
        }

        if (_running) {
            display->drawBitmap(x-35, y-50, resources::TIMER_START_IMAGE, 32, 32, GxEPD_BLACK);
        } else {
            display->drawBitmap(x-35, y-50, resources::TIMER_STOP_IMAGE, 32, 32, GxEPD_BLACK);
        }
    } else {
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
        display->setTextColor(GxEPD_BLACK);
        display->setCursor(x + BAR_WIDTH / 2 - 33, y - 5);
        display->print("Set timer");
    }
}
