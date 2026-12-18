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
    // Negative mode is applied at the framebuffer level (see update()), not as
    // a controller-side bit flip, so invertOutput stays off and the FastWave
    // differential works under inversion. The retained state lives in _inverted.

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
    // Negative mode is done at the framebuffer level (invert the buffer after
    // the face draws), not as a controller bit flip, so invertOutput stays off.
    _display->epd2.invertOutput = false;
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

    // FastWave watchface badge: the lightning-bolt icon (resources::FAST_IMAGE)
    // at the top-left, drawn while the fast differential is armed (RTC flag,
    // toggled by the Prev+Select chord). The watchface background is dark, so the
    // icon is drawn in GxEPD_WHITE (light disc, dark bolt showing the background),
    // matching the other watchface icons.
    if (_fastWaveWatchface) {
        _display->drawBitmap(2, 6, resources::FAST_IMAGE,
                             FAST_IMAGE_WIDTH, FAST_IMAGE_HEIGHT,
                             GxEPD_WHITE);
    }

    // Negative mode at the content level: invert the framebuffer after the face
    // drew. The controller receives the inverted image in normal encoding
    // (bit 1 = white, bit 0 = black), so no controller-side bit flip is needed
    // and the FastWave differential classifies and drives correctly under
    // inversion (the RAM LUT stays in normal polarity).
    if (_inverted) {
        uint8_t *b = _display->buffer();
        const uint32_t n = _display->bufferSize();
        for (uint32_t i = 0; i < n; i++) b[i] = uint8_t(~b[i]);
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
