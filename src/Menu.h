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

    NTPOption _ntpOption;
    BMA423 *_accelerometer;
    MenuOption _menuOption; // Entry point of the Watchy submenu

    // Main submenus
    SubMenuOption _watchySubmenu;
    SubMenuOption _alarmSubmenu;
    SubMenuOption _driftSubmenu;
    SubMenuOption _qrSubmenu;
    SubMenuOption _vaultSubmenu;
    SubMenuOption _gamesSubmenu;
    SubMenuOption _meteoSubmenu;

    // Individual options
    AboutOption _aboutOption;
    UptimeOption _uptimeOption;
    RebootOption _rebootOption;
    VoltageOption _voltageOption;
    AccelerometerOption _accelerometerOption;
    WatchfaceOption _watchfaceOption;
    DriftOption _driftOption;
    DriftInfoOption _driftInfoOption;
//    UiOption _uiOption;
    SunsetOption _sunsetOption;
    MoonOption _moonOption;
#if YANCHY_FEATURE_STEPSGRAPH
    StepsGraphOption _stepsGraphOption;
#endif
    AlarmSetOption _alarmSetOption;
    AlarmClearOption _alarmClearOption;
    TimerOption _timerOption;
#if YANCHY_FEATURE_TRIP
    TripOption _tripOption;
#endif
#if YANCHY_FEATURE_GAME_TETRIS
    TetrisOption _tetrisOption;
#endif
#if YANCHY_FEATURE_GAME_PONG
    PongOption _pongOption;
#endif
#if YANCHY_FEATURE_GAME_BREAKOUT
    BreakoutOption _breakoutOption;
#endif
#if YANCHY_FEATURE_GAME_FLAPPY
    FlappyOption _flappyOption;
#endif
#if YANCHY_FEATURE_GAME_2048
    Game2048Option _game2048Option;
#endif
#if YANCHY_FEATURE_GAME_SOKOBAN
    SokobanOption _sokobanOption;
#endif
#if YANCHY_FEATURE_GAME_CONNECT4
    Connect4Option _connect4Option;
#endif
#if YANCHY_FEATURE_GAME_LIGHTSOUT
    LightsOutOption _lightsOutOption;
#endif
#if YANCHY_FEATURE_GAME_MINESWEEPER
    MinesweeperOption _minesweeperOption;
#endif
#if YANCHY_FEATURE_GAME_AWALE
    AwaleOption _awaleOption;
#endif
#if YANCHY_FEATURE_GAME_BLACKJACK
    BlackjackOption _blackjackOption;
#endif
#if YANCHY_FEATURE_GAME_SNAKE
    SnakeOption _snakeOption;
#endif
#if YANCHY_FEATURE_QRCODE
    ViewQRCodeOption _viewQRCodeOption;
    GetQRCodeOption  _getQRCodeOption;
#endif
#if YANCHY_FEATURE_VAULT
    VaultViewOption  _vaultViewOption;
    VaultPutOption   _vaultPutOption;
#endif
    WiFiSetupOption  _wifiSetupOption;
    SettingsSetupOption _settingsSetupOption;
#if YANCHY_FEATURE_LEVEL
    BubbleLevelOption _bubbleLevelOption;
#endif
#if YANCHY_FEATURE_TIDES
    TideOption _tideOption;
#endif
    DiceOption _diceOption;
#if YANCHY_FEATURE_SOLARCOMPASS
    SolarCompassOption _solarCompassOption;
#endif
#if YANCHY_FEATURE_METEO
    MeteoOption _meteoOption;
    UpdateMeteoOption _updateMeteoOption;
#endif

    // Pages and submenus organization
    const MenuPage _pages[8] = {
        { // page 0 - principal
            .items = {
                &_menuOption,
                &_watchySubmenu,
                &_alarmSubmenu,
                &_driftSubmenu,
#if YANCHY_FEATURE_QRCODE
                &_qrSubmenu,
#endif
#if YANCHY_FEATURE_VAULT
                &_vaultSubmenu,
#endif
#if YANY_GAME
                &_gamesSubmenu,
#endif
#if YANCHY_FEATURE_METEO
                &_meteoSubmenu,
#endif
                &_timerOption,
#if YANCHY_FEATURE_SOLARCOMPASS
                &_solarCompassOption,
#endif
#if YANCHY_FEATURE_TRIP
                &_tripOption,
#endif
                &_diceOption,
#if YANCHY_FEATURE_STEPSGRAPH
                &_stepsGraphOption,
#endif
                &_accelerometerOption,
#if YANCHY_FEATURE_LEVEL
                &_bubbleLevelOption,
#endif
                &_voltageOption,
                &_watchfaceOption,
  //              &_uiOption,
                &_moonOption,
                &_sunsetOption,
#if YANCHY_FEATURE_TIDES
                &_tideOption,
#endif
            }
        },
        { // page 1 - Watchy
            .items = { &_aboutOption, &_uptimeOption, &_ntpOption, &_wifiSetupOption, &_settingsSetupOption, &_rebootOption }
        },
        { // page 2 - Alarm
            .items = { &_alarmSetOption, &_alarmClearOption }
        },
        { // page 3 - Drift
            .items = { &_driftOption, &_driftInfoOption }
        },
#if YANCHY_FEATURE_QRCODE
        { // page 4 - QR Code
            .items = { &_viewQRCodeOption, &_getQRCodeOption }
        },
#endif
#if YANY_GAME
        { // page 5 - Games
            .items = {
#if YANCHY_FEATURE_GAME_TETRIS
                &_tetrisOption,
#endif
#if YANCHY_FEATURE_GAME_PONG
                &_pongOption,
#endif
#if YANCHY_FEATURE_GAME_SNAKE
                &_snakeOption,
#endif
#if YANCHY_FEATURE_GAME_BREAKOUT
                &_breakoutOption,
#endif
#if YANCHY_FEATURE_GAME_FLAPPY
                &_flappyOption,
#endif
#if YANCHY_FEATURE_GAME_2048
                &_game2048Option,
#endif
#if YANCHY_FEATURE_GAME_SOKOBAN
                &_sokobanOption,
#endif
#if YANCHY_FEATURE_GAME_CONNECT4
                &_connect4Option,
#endif
#if YANCHY_FEATURE_GAME_LIGHTSOUT
                &_lightsOutOption,
#endif
#if YANCHY_FEATURE_GAME_MINESWEEPER
                &_minesweeperOption,
#endif
#if YANCHY_FEATURE_GAME_AWALE
                &_awaleOption,
#endif
#if YANCHY_FEATURE_GAME_BLACKJACK
                &_blackjackOption,
#endif
            }
        },
#endif
#if YANCHY_FEATURE_METEO
        { // page 6 -  Meteo
            .items = { &_meteoOption, &_updateMeteoOption }
      	},
#endif
#if YANCHY_FEATURE_VAULT
        { // page 7 - Vault
            .items = { &_vaultViewOption, &_vaultPutOption }
        }
#endif
    };
};

#endif //YANCHY_MENU_H
