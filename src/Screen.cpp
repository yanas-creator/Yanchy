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
#include "Faces/AnalogFace.h"
#include "Faces/FluxFace.h"
#if PRIVATE == 1
#include "Faces/Private/Include.h"
#endif

static const char *TAG = "Screen";

// FastWave flag, persisted in NVS (loaded by Screen::loadSettings, written by
// Screen::toggleFastWave). Default OFF.
bool Screen::_fastWaveEnabled = false;

Screen::Screen(GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> *display, const ScreenInfo &screenInfo, ArduinoNvs *nvs) :
        _display(display), _screenInfo(screenInfo), _nvs(nvs) {
    // The theme is applied per-render (see Theme.h), not as a controller bit
    // flip or a framebuffer XOR, so invertOutput stays off and the FastWave
    // differential works under the theme. The retained state lives in
    // g_darkTheme (Theme.cpp).

    _faces.emplace_back(std::make_unique<DefaultFace>(display));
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
    // Theme colours are chosen per-render (see Theme.h), not via a controller
    // bit flip or a framebuffer XOR, so invertOutput stays off and the FastWave
    // differential works under the theme.
    _display->epd2.invertOutput = false;
    // Log the retained state once per boot (Serial is up by now; a plain static
    // resets on each deep-sleep reboot, so this fires exactly once per wake).
    static bool loggedState = false;
    if (!loggedState) {
        loggedState = true;
        ESP_LOGI(TAG, "Theme: %s", isDarkTheme() ? "dark" : "light");
    }
    // Right after a theme or FastWave toggle the panel still shows the old state:
    // a full refresh avoids partial-update artifacts on the transition.
    if (_forceFullRefresh) {
        partial = false;
        _forceFullRefresh = false;
    }

    _display->setFullWindow();
    // Base canvas colour follows the theme (dark: black, light: white). Faces
    // draw their text/icons on top via themeFg(); GREY dither stays grey.
    _display->fillScreen(themeBg());

    int watchface = _nvs->getInt("watchface", 0);
    if (watchface >= _faces.size()) {
        _nvs->setInt("watchface",(int32_t) 0);
        watchface = 0;
    }
    _faces.at(watchface)->draw(_screenInfo);

    // FastWave badge: the lightning-bolt icon (resources::FAST_IMAGE)
    // at the top-left, drawn while the fast differential is armed (RTC flag,
    // toggled by the Prev+Select chord). The watchface background is dark, so the
    // icon is drawn in GxEPD_WHITE (light disc, dark bolt showing the background),
    // matching the other watchface icons.
    if (_fastWaveEnabled) {
        _display->drawBitmap(2, 6, resources::FAST_IMAGE,
                             FAST_IMAGE_WIDTH, FAST_IMAGE_HEIGHT,
                             GxEPD_WHITE);
    }

    // Alarm window: shown while the user alarm is ringing (AlarmHandler::handle
    // sets alarmRinging when the current minute matches a user alarm and the
    // vibration motor fires). Rounded box with a 1 px inset frame (menu style),
    // sized to the bell image + 10 px padding around it, centred on screen. The
    // bell frame is picked from alarmBellFrame, which the alarm animation loop
    // (Yanchy::runAlarmLoop) alternates left/right while any button is still up;
    // each update() pushes one partial refresh (FastWave differential).
    if (_screenInfo.alarmRinging) {
        constexpr uint16_t pad = 10;
        if (_screenInfo.alarmMedicSlot > 0) {
            // Medication reminder (RemindMedic): pill image + meal letter (M/N/E)
            // in a menu-style box, centred on screen. alarmMedicSlot 1/2/3 = M/N/E.
            constexpr uint16_t pillW = PILL_IMAGE_WIDTH;
            constexpr uint16_t pillH = PILL_IMAGE_HEIGHT;
            constexpr uint16_t letterH = 16;
            constexpr uint16_t bw = pillW + 2 * pad;
            constexpr uint16_t bh = pad + pillH + 4 + letterH + pad;
            const int16_t bx = static_cast<int16_t>((WatchyDisplay::WIDTH - bw) / 2);
            const int16_t by = static_cast<int16_t>((WatchyDisplay::HEIGHT - bh) / 2);
            _display->fillRoundRect(bx, by, bw, bh, 5, themeFg());
            _display->fillRoundRect(bx + 1, by + 1, bw - 2, bh - 2, 4, themeBg());
            _display->drawBitmap(bx + pad, by + pad, resources::PILL_IMAGE, pillW, pillH, themeFg());
            // Meal letter centred below the pill.
            const char *label = (_screenInfo.alarmMedicSlot == 1) ? "M"
                              : (_screenInfo.alarmMedicSlot == 2) ? "N" : "E";
            _display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
            _display->setTextColor(themeFg());
            int16_t lx, ly;
            uint16_t lw, lh;
            _display->getTextBounds(label, 0, 0, &lx, &ly, &lw, &lh);
            _display->setCursor(static_cast<int16_t>(100 - (lw / 2)), by + pad + pillH + 4);
            _display->print(label);
        } else {
            // Classic alarm: bell ring frame (alternated by the animation loop).
            constexpr uint16_t bellW = BELL_RING_LEFT_IMAGE_WIDTH;
            constexpr uint16_t bellH = BELL_RING_LEFT_IMAGE_HEIGHT;
            constexpr uint16_t bw = bellW + 2 * pad;
            constexpr uint16_t bh = bellH + 2 * pad;
            const int16_t bx = static_cast<int16_t>((WatchyDisplay::WIDTH - bw) / 2);
            const int16_t by = static_cast<int16_t>((WatchyDisplay::HEIGHT - bh) / 2);
            // 1 px frame: outer rounded box in themeFg, inner box inset by 1 px in themeBg.
            // The inner fill also clears the previous bell frame.
            _display->fillRoundRect(bx, by, bw, bh, 5, themeFg());
            _display->fillRoundRect(bx + 1, by + 1, bw - 2, bh - 2, 4, themeBg());
            const unsigned char *bell = (_screenInfo.alarmBellFrame % 2 == 0)
                ? resources::BELL_RING_RIGHT_IMAGE
                : resources::BELL_RING_LEFT_IMAGE;
            _display->drawBitmap(bx + pad, by + pad, bell, bellW, bellH, themeFg());
        }
    }

    // The theme is applied per-render (themeBg()/themeFg()), so no framebuffer
    // XOR is needed here. The controller receives the image in normal encoding
    // and the FastWave differential classifies and drives correctly.
    _display->display(partial);
}

void Screen::loadSettings() {
    // Theme + FastWave persist across power-off via NVS. Load once at boot,
    // after ArduinoNvs.begin(). Defaults: light theme, FastWave off.
    g_darkTheme = (_nvs->getInt("darkTheme", 0) != 0);
    _fastWaveEnabled = (_nvs->getInt("fastWave", 0) != 0);
}

void Screen::toggleDarkTheme() {
    g_darkTheme = !g_darkTheme;
    _nvs->setInt("darkTheme", (int32_t)g_darkTheme);
    _forceFullRefresh = true; // clean full refresh on the theme change
    ESP_LOGI(TAG, "Theme toggled: %s", isDarkTheme() ? "dark" : "light");
}

void Screen::applyFastWave() {
    if (_fastWaveEnabled) {
        _display->epd2.loadFastWaveform();
        _display->epd2.resetTopUp();
        _display->epd2.fastDiffEnabled = true;
        _display->epd2.topupBb = 12;
        _display->epd2.topupWw = 0;
        _display->epd2.fastTopUpEnabled = true;
    } else {
        _display->epd2.fastDiffEnabled = false;
    }
}

void Screen::toggleFastWave() {
    const bool next = !_fastWaveEnabled;
    _fastWaveEnabled = next;
    _nvs->setInt("fastWave", (int32_t)_fastWaveEnabled);
    applyFastWave();
    _forceFullRefresh = true; // clean full refresh to seed the differential
    ESP_LOGI(TAG, "FastWave %s", next ? "ON" : "OFF");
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
