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
along with Yanchy.  If not, see <https://www.gnu.org/licenses/>.

*/

#ifndef YANCHY_THEME_H
#define YANCHY_THEME_H

#include <GxEPD2_BW.h>  // GxEPD_BLACK / GxEPD_WHITE

// Global dark-theme flag. Persisted in NVS (loaded at boot by Screen::
// loadSettings, written by Screen::toggleDarkTheme), so it survives a power-off.
// Toggled by the Prev+Next chord or the >Theme menu option. Default is light.
//
// This replaces the old brute-force "negative mode" (a framebuffer XOR flip),
// which could not act as a light/dark theme: it inverted every pixel, turning
// the already-dark full-screen renders (Meteo, Tide, Vault, …) light and
// mangling GREY dither and the game headers. A real theme instead lets each
// render pick its own colours via the helpers below, so dark-by-design apps
// follow the theme uniformly (light bg in light mode, dark bg in dark mode).
extern bool g_darkTheme;

inline bool isDarkTheme() { return g_darkTheme; }

// Background colour for the current theme (light: white, dark: black).
inline uint16_t themeBg() { return g_darkTheme ? GxEPD_BLACK : GxEPD_WHITE; }

// Foreground / text colour for the current theme (light: black, dark: white).
inline uint16_t themeFg() { return g_darkTheme ? GxEPD_WHITE : GxEPD_BLACK; }

// Game banner colours: fixed black strip with white text, identical in every
// game and whatever the theme. The banners used to follow themeFg()/themeBg(),
// which inverted them in dark mode.
constexpr uint16_t GAME_BANNER_BG = GxEPD_BLACK;
constexpr uint16_t GAME_BANNER_FG = GxEPD_WHITE;

#endif // YANCHY_THEME_H