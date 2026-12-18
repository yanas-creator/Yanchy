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
#ifndef YANCHY_VAULTVIEWOPTION_H
#define YANCHY_VAULTVIEWOPTION_H

#include "AbstractOption.h"
#include "ArduinoNvs.h"
#include <string>
#include <vector>

// Displays full-screen the text stored in NVS (key "vault") by VaultPutOption.
// The content is protected: a padlock is shown first, and the secret key
// sequence (S = Select, P = Prev, N = Next) must be entered to see it.
// Once unlocked, Prev / Next scroll the pages if the text is long
// and Select inverts the colors (white on black / black on white).
// Back always quits and re-locks.
class VaultViewOption : public AbstractOption {
public:
    explicit VaultViewOption(ArduinoNvs *nvs);

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;

    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) override;

    static bool isActive() { return _active; }
    static bool isUnlocked() { return _unlocked; }
private:
    void drawVault(Adafruit_GFX *display);
    void drawLock(Adafruit_GFX *display);
    void pressKey(char key);
    static void wrapText(Adafruit_GFX *display, const std::string &text,
                         int16_t maxW, std::vector<std::string> &lines);
    static std::string foldToAscii(const char *utf8);

    ArduinoNvs *_nvs;

    // Kept across deep sleep: the watch goes back to sleep after each press,
    // the object is rebuilt on wake-up but the screen must stay active / on the right page.
    RTC_DATA_ATTR static bool _active;
    RTC_DATA_ATTR static bool _unlocked;
    RTC_DATA_ATTR static bool _dark;     // text shown white on black (Select inverts)
    RTC_DATA_ATTR static int  _seqPos;   // number of keys entered
    RTC_DATA_ATTR static bool _seqBad;   // one entered key is wrong
    RTC_DATA_ATTR static bool _wrong;    // last complete attempt was wrong
    RTC_DATA_ATTR static int  _fails;    // consecutive failures (slows down attempts)
    RTC_DATA_ATTR static int  _page;
    RTC_DATA_ATTR static int  _pageCount;
};

#endif
