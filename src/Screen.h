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

#ifndef YANCHY_SCREEN_H
#define YANCHY_SCREEN_H

#include "Watchy/Display.h"
#include "Faces/AbstractFace.h"
#include "ArduinoNvs.h"
#include <GxEPD2_BW.h>
#include <memory>
#include "Theme.h"

class Screen {
public:
    explicit Screen(GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> *display, const ScreenInfo &screenInfo, ArduinoNvs *nvs);
    void update(bool partial = false);
    const std::vector<std::unique_ptr<AbstractFace>>& getFaces() const;
    void updateWithMessage(const std::string& title, const std::string& description, bool partial); 

    // Global light/dark theme, toggled by the Prev+Next chord or the >Theme menu
    // option. Persisted in NVS (g_darkTheme, see Theme.h): survives a power-off.
    // Replaces the old brute-force negative mode (a framebuffer XOR flip that
    // could not act as a theme — it inverted the already-dark full-screen
    // renders and mangled GREY/game headers). The theme is applied per-render
    // via themeBg()/themeFg().
    void toggleDarkTheme();
    // Load theme + FastWave from NVS (call once after ArduinoNvs.begin()).
    void loadSettings();

    // FastWave global: run every partial update (watchface, menu, games) through
    // the fast differential waveform instead of the OTP partial. Persisted in NVS
    // (survives a power-off); toggled by the Prev+Select chord or the >FastWave
    // menu option. Default OFF (opt-in).
    bool isFastWaveEnabled() const { return _fastWaveEnabled; }
    void setFastWaveEnabled(bool on) { _fastWaveEnabled = on; }
    // Toggle + (re-)arm the fast differential. Screen is the source of truth for
    // the flag and the waveform; the Prev+Select chord, the >FastWave menu option
    // and the wake re-arm all go through here.
    void toggleFastWave();
    void applyFastWave();

private:
    GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> *_display;
    std::vector<std::unique_ptr<AbstractFace>> _faces;
    const ScreenInfo &_screenInfo;
    ArduinoNvs *_nvs;
    static bool _fastWaveEnabled; // FastWave global flag, persisted in NVS (default OFF)
    bool _forceFullRefresh = false; // force one full refresh (theme or FastWave toggle)
};


#endif //YANCHY_SCREEN_H
