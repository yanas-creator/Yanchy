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
#ifndef YANCHY_MENU_H
#define YANCHY_MENU_H

#include <string>
#include <map>
#include <vector>
#include <deque>
#include <memory>
#include "MenuOptions/AbstractOption.h"
#include "MenuPage.h"

// Lot 4b-3: the option headers moved to Menu.cpp (and Yanchy.cpp for the
// static game/feature queries) to break the Menu.h -> MenuOptions/*.h include
// cycle. Only forward declarations remain here.
class NTP;
class BMA423;
class SmallRTC;
class Screen;
class ArduinoNvs;
class AlarmHandler;

class Menu {
public:
    Menu(NTP *ntp, BMA423* accelerometer, SmallRTC *smallRTC, Screen *screen, ArduinoNvs *nvs,
         AlarmHandler *alarmHandler);
    void handleButtonPress(uint64_t wakeupBit);

    // Direct calls without orientation filtering (game loops / tilted level).
    void pressSelect();
    void pressBack();
    void pressNext();
    void pressPrev();

    // Game gravity: call on every wake-up. true => redraw needed.
    // No-op when built without games (YANCHY_FEATURE_GAMES=0).
    bool tick(uint32_t elapsedMs = 0);

    // Simultaneous Prev+Next press during a Tetris game.
    // true => the piece was instantly dropped and redraw is needed.
    bool onPrevNextPressed();

    // Simultaneous press with Select during Sokoban / Minesweeper:
    // 1 = Prev+Select, 2 = Next+Select (see SokobanOption::Chord / MinesweeperOption::Chord).
    bool onSelectChord(uint8_t chord);

    std::string getTitle();
    std::string getDescription();
    std::string getDescriptionLine2();
    bool isMainOption();
    AbstractOption* getCurrentItem();
    // True only while the AutoFetch option is selected. Yanchy defers long cron
    // jobs on this option so the weather fetch never stalls the time editor.
    bool isOnAutoFetchOption();

private:
    static uint8_t getButtonPressed(const uint64_t &wakeupBit);
    // Lot 4b: eager registry - create every option and page at runtime.
    void buildMenu(NTP *ntp, BMA423 *accelerometer, SmallRTC *smallRTC, Screen *screen,
                   ArduinoNvs *nvs, AlarmHandler *alarmHandler);
    void nextOption();
    void prevOption();
    void selectOption();
    void backOption();
    const MenuPage& getCurrentPage();
    StackPage& getCurrentStackPage();
    void changePage(uint8_t menuPage);

private:
    RTC_DATA_ATTR static uint8_t _currentStackPage;
    RTC_DATA_ATTR static StackPage _pageStack[7];
    static const std::map<uint8_t, std::map<uint8_t, int>> _buttonMap;

    BMA423 *_accelerometer;

    // Lot 4c: lazy registry. buildMenu() registers one factory per option in
    // _entries (deque => stable element addresses); the option object itself is
    // only created on first access via MenuEntry::get(). _pages holds pointers
    // into _entries.
    std::deque<MenuEntry> _entries;
    std::vector<MenuPage> _pages;

};

#endif //YANCHY_MENU_H
