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
#ifndef YANCHY_NOTESVIEWOPTION_H
#define YANCHY_NOTESVIEWOPTION_H

#include "AbstractOption.h"
#include "ArduinoNvs.h"
#include <string>
#include <vector>

// Displays full-screen the text stored in NVS (key "notes") by NotesPutOption.
// Clone of VaultViewOption WITHOUT the padlock / secret code: the text is shown
// directly on entry. Prev / Next scroll the pages if the text is long.
// Back always quits.
class NotesViewOption : public AbstractOption {
public:
    explicit NotesViewOption(ArduinoNvs *nvs);

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;

    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) override;

    static bool isActive() { return _active; }
private:
    void drawNotes(Adafruit_GFX *display);
    static void wrapText(Adafruit_GFX *display, const std::string &text,
                         int16_t maxW, std::vector<std::string> &lines);
    static std::string foldToLatin1(const char *utf8);

    ArduinoNvs *_nvs;

    // Kept across deep sleep: the watch goes back to sleep after each press,
    // the object is rebuilt on wake-up but the screen must stay active / on the
    // right page.
    RTC_DATA_ATTR static bool _active;
    RTC_DATA_ATTR static int  _page;
    RTC_DATA_ATTR static int  _pageCount;
};

#endif