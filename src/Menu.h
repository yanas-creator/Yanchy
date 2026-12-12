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
#include <stack>
#include <memory>
#include "MenuOptions/AbstractOption.h"
#include "MenuOptions/MenuOption.h"
#include "ScreenInfo.h"
#include "features.h"
#include "Screen.h"
#include "MenuPage.h"
#include "MenuOptions/NTPOption.h"
#include "MenuOptions/SubMenuOption.h"
#include "MenuOptions/AccelerometerOption.h"
#include "MenuOptions/AboutOption.h"
#include "MenuOptions/UptimeOption.h"
#include "MenuOptions/RebootOption.h"
#include "MenuOptions/VoltageOption.h"
#include "MenuOptions/WatchfaceOption.h"
#include "MenuOptions/DriftOption.h"
#include "MenuOptions/DriftInfoOption.h"
#include "MenuOptions/UiOption.h"
#include "MenuOptions/SunsetOption.h"
#include "MenuOptions/MoonOption.h"
#include "MenuOptions/TimerOption.h"
#if YANCHY_FEATURE_STEPSGRAPH
#include "MenuOptions/StepsGraphOption.h"
#endif
#if YANCHY_FEATURE_TRIP
#include "MenuOptions/TripOption.h"
#endif
#if YANCHY_FEATURE_GAME_TETRIS
#include "MenuOptions/TetrisOption.h"
#endif
#if YANCHY_FEATURE_GAME_PONG
#include "MenuOptions/PongOption.h"
#endif
#if YANCHY_FEATURE_GAME_BREAKOUT
#include "MenuOptions/BreakoutOption.h"
#endif
#if YANCHY_FEATURE_GAME_FLAPPY
#include "MenuOptions/FlappyOption.h"
#endif
#if YANCHY_FEATURE_GAME_2048
#include "MenuOptions/Game2048Option.h"
#endif
#if YANCHY_FEATURE_GAME_SOKOBAN
#include "MenuOptions/SokobanOption.h"
#endif
#if YANCHY_FEATURE_GAME_CONNECT4
#include "MenuOptions/Connect4Option.h"
#endif
#if YANCHY_FEATURE_GAME_LIGHTSOUT
#include "MenuOptions/LightsOutOption.h"
#endif
#if YANCHY_FEATURE_GAME_MINESWEEPER
#include "MenuOptions/MinesweeperOption.h"
#endif
#if YANCHY_FEATURE_GAME_AWALE
#include "MenuOptions/AwaleOption.h"
#endif
#if YANCHY_FEATURE_GAME_BLACKJACK
#include "MenuOptions/BlackjackOption.h"
#endif
#if YANCHY_FEATURE_GAME_SNAKE
#include "MenuOptions/SnakeOption.h"
#endif
#include "AlarmHandler.h"
#include "MenuOptions/AlarmSetOption.h"
#include "MenuOptions/AlarmClearOption.h"
#if YANCHY_FEATURE_QRCODE
#include "MenuOptions/ViewQRCodeOption.h"
#include "MenuOptions/GetQRCodeOption.h"
#endif
#if YANCHY_FEATURE_VAULT
#include "MenuOptions/VaultViewOption.h"
#include "MenuOptions/VaultPutOption.h"
#endif
#include "MenuOptions/WiFiSetupOption.h"
#include "MenuOptions/SettingsSetupOption.h"
#if YANCHY_FEATURE_LEVEL
#include "MenuOptions/BubbleLevelOption.h"
#endif
#if YANCHY_FEATURE_TIDES
#include "MenuOptions/TideOption.h"
#endif
#include "MenuOptions/DiceOption.h"
#if YANCHY_FEATURE_SOLARCOMPASS
#include "MenuOptions/SolarCompassOption.h"
#endif
#if YANCHY_FEATURE_METEO
#include "MenuOptions/MeteoOption.h"
#include "MenuOptions/UpdateMeteoOption.h"
#endif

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

    // Lot 4b: eager registry. Every option is owned by Menu and built at
    // runtime by buildMenu(); _pages holds raw pointers into _options.
    std::vector<std::unique_ptr<AbstractOption>> _options;
    std::vector<MenuPage> _pages;

};

#endif //YANCHY_MENU_H
