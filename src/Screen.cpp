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

#include "Screen.h"
#include "log.h"
#include "resources.h"
#include "Faces/DefaultFace.h"
#include "Faces/UwUFace.h"
#include "Faces/AnalogFace.h"
#include "Faces/FluxFace.h"
#if PRIVATE == 1
#include "Faces/Private/Include.h"
#endif

static const char *TAG = "Screen";

// Negative-mode state, kept in RTC memory across deep sleep. The attribute
// lives on the declaration in Screen.h only (repeating it here would trigger
// a -Wattributes section conflict).
bool Screen::_inverted = false;
bool Screen::_fastWaveWatchface = false;

Screen::Screen(GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> *display, const ScreenInfo &screenInfo, ArduinoNvs *nvs) :
        _display(display), _screenInfo(screenInfo), _nvs(nvs) {
    // Apply the retained inversion state (RTC memory survives deep sleep).
    _display->epd2.invertOutput = _inverted;

    _faces.emplace_back(std::make_unique<DefaultFace>(display));
    _faces.emplace_back(std::make_unique<UwUFace>(display));
#if PRIVATE == 1
    Private::includeFaces(&_faces, display);
#endif
    // Added last: do not shift the indices already stored in NVS ("watchface")
    _faces.emplace_back(std::make_unique<AnalogFace>(display));
    // Flux is appended after AnalogFace for the same reason: existing NVS
    // watchface indices must not shift.
    _faces.emplace_back(std::make_unique<FluxFace>(display));
}


void Screen::update(bool partial) {
    // Apply the negative-mode flag before anything reaches the controller.
    _display->epd2.invertOutput = _inverted;
    // Log the retained state once per boot (Serial is up by now; a plain static
    // resets on each deep-sleep reboot, so this fires exactly once per wake).
    static bool loggedState = false;
    if (!loggedState) {
        loggedState = true;
        ESP_LOGI(TAG, "Display inversion: %s", _inverted ? "ON" : "OFF");
    }
    // Right after a toggle the panel still shows the previous polarity: a full
    // refresh avoids partial-update artifacts on the transition.
    if (_invertFullRefresh) {
        partial = false;
        _invertFullRefresh = false;
    }

    _display->setFullWindow();
    _display->fillScreen(GxEPD_BLACK);

    int watchface = _nvs->getInt("watchface", 0);
    if (watchface >= _faces.size()) {
        _nvs->setInt("watchface",(int32_t) 0);
        watchface = 0;
    }
    _faces.at(watchface)->draw(_screenInfo);

    // FastWave watchface test badge: a filled white box with a black "F" at the
    // top-left, drawn while the fast differential is armed (RTC flag, toggled by
    // the Prev+Select chord). Custom-font glyphs are drawn at cursor + (xOffset,
    // yOffset) with a negative yOffset (the "F" of ROBOTO_CONDENSED_BOLD_22 is
    // 31 px tall with yOffset = -30), so the cursor Y must be ~fontHeight below
    // the intended top or the glyph is clipped above the screen.
    if (_fastWaveWatchface) {
        _display->fillRect(2, 4, 15, 23, GxEPD_BLACK);
        _display->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
        _display->setTextColor(GxEPD_WHITE);
        _display->setCursor(5, 22); // glyph lands inside the box
        _display->print("F");
    }

    _display->display(partial);
}

void Screen::toggleInverted() {
    _inverted = !_inverted;
    _invertFullRefresh = true; // clean full refresh on the polarity change
    _display->epd2.invertOutput = _inverted;
    ESP_LOGI(TAG, "Display inversion toggled: %s", _inverted ? "ON" : "OFF");
}


/*
void Screen::update(bool partial) {
    // Hardware safety: brief SPI stabilization pause to avoid display glitches
    // (GxEPD2 manages its own internal states; a short delay avoids saturating the buffer during fast navigation)
    delay(15);

    _display->setFullWindow();
    _display->fillScreen(GxEPD_BLACK);

    int watchface = _nvs->getInt("watchface", 0);
    if (watchface >= _faces.size()) {
        _nvs->setInt("watchface", 0);
        watchface = 0;
    }
    _faces.at(watchface)->draw(_screenInfo);

    _display->display(partial);
}
*/

// ./Screen.cpp
void Screen::updateWithMessage(const std::string& title, const std::string& description, bool partial) {
    // Save current values (optional, in case you want to restore them later)
    std::string oldTitle = _screenInfo.title;
    std::string oldDesc = _screenInfo.description;

    // Temporarily modify the fields used by the faces
    const_cast<ScreenInfo&>(_screenInfo).title = title;
    const_cast<ScreenInfo&>(_screenInfo).description = description;
    const_cast<ScreenInfo&>(_screenInfo).menuVisible = true;
    // Refresh the screen
    update(partial);

    // Optional: restore the old values after a delay?
    // → Not needed here, because onSelectButtonPressed() returns quickly,
    //   and the next updateMenu() will overwrite these values anyway.
}

const std::vector<std::unique_ptr<AbstractFace>> &Screen::getFaces() const {
    return _faces;
}
