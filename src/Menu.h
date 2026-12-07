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
#include "MenuOptions/StepsGraphOption.h"
#include "MenuOptions/TripOption.h"
#include "MenuOptions/TetrisOption.h"
#include "MenuOptions/PongOption.h"
#include "MenuOptions/BreakoutOption.h"
#include "MenuOptions/FlappyOption.h"
#include "MenuOptions/Game2048Option.h"
#include "MenuOptions/SokobanOption.h"
#include "MenuOptions/Connect4Option.h"
#include "MenuOptions/LightsOutOption.h"
#include "MenuOptions/MinesweeperOption.h"
#include "MenuOptions/SnakeOption.h"
#include "AlarmHandler.h"
#include "MenuOptions/AlarmSetOption.h"
#include "MenuOptions/AlarmClearOption.h"
#include "MenuOptions/ViewQRCodeOption.h"
#include "MenuOptions/GetQRCodeOption.h"
#include "MenuOptions/VaultViewOption.h"
#include "MenuOptions/VaultPutOption.h"
#include "MenuOptions/WiFiSetupOption.h"
#include "MenuOptions/SettingsSetupOption.h"
#include "MenuOptions/BubbleLevelOption.h"
#include "MenuOptions/TideOption.h"
#include "MenuOptions/DiceOption.h"
#include "MenuOptions/SolarCompassOption.h"
#include "MenuOptions/MeteoOption.h"
#include "MenuOptions/UpdateMeteoOption.h"

class Menu {
public:
    Menu(NTP *ntp, BMA423* accelerometer, SmallRTC *smallRTC, Screen *screen, ArduinoNvs *nvs,
         AlarmHandler *alarmHandler);
    void handleButtonPress(uint64_t wakeupBit);

    // Appels directs sans filtre d'orientation (boucles jeux / level inclinees).
    void pressSelect();
    void pressBack();
    void pressNext();
    void pressPrev();

    // Gravite Tetris : a appeler a chaque reveil. true => il faut redessiner.
    bool tick(uint32_t elapsedMs = 0);

    // Appui simultane Prev+Next pendant une partie de Tetris.
    // true => la piece a ete instantanement deposee et il faut redessiner.
    bool onPrevNextPressed();

    // Appui simultane avec Select pendant Sokoban / Demineur :
    // 1 = Prev+Select, 2 = Next+Select (voir SokobanOption::Chord / MinesweeperOption::Chord).
    bool onSelectChord(uint8_t chord);

    std::string getTitle();
    std::string getDescription();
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
    MenuOption _menuOption; // Point d'entrée du sous-menu Watchy

    // Sous-menus principaux
    SubMenuOption _watchySubmenu;
    SubMenuOption _alarmSubmenu;
    SubMenuOption _driftSubmenu;
    SubMenuOption _qrSubmenu;
    SubMenuOption _vaultSubmenu;
    SubMenuOption _gamesSubmenu;
    SubMenuOption _meteoSubmenu;

    // Options individuelles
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
    StepsGraphOption _stepsGraphOption;
    AlarmSetOption _alarmSetOption;
    AlarmClearOption _alarmClearOption;
    TimerOption _timerOption;
    TripOption _tripOption;
    TetrisOption _tetrisOption;
    PongOption _pongOption;
    BreakoutOption _breakoutOption;
    FlappyOption _flappyOption;
    Game2048Option _game2048Option;
    SokobanOption _sokobanOption;
    Connect4Option _connect4Option;
    LightsOutOption _lightsOutOption;
    MinesweeperOption _minesweeperOption;
    SnakeOption _snakeOption;
    ViewQRCodeOption _viewQRCodeOption;
    GetQRCodeOption  _getQRCodeOption;
    VaultViewOption  _vaultViewOption;
    VaultPutOption   _vaultPutOption;
    WiFiSetupOption  _wifiSetupOption;
    SettingsSetupOption _settingsSetupOption;
    BubbleLevelOption _bubbleLevelOption;
    TideOption _tideOption;
    DiceOption _diceOption;
    SolarCompassOption _solarCompassOption;
    MeteoOption _meteoOption;
    UpdateMeteoOption _updateMeteoOption;

    // Organisation des pages et sous-menus
    const MenuPage _pages[8] = {
        { // page 0 - principal
            .items = {
                &_menuOption,
                &_watchySubmenu,
                &_alarmSubmenu,
                &_driftSubmenu,
                &_qrSubmenu,
                &_vaultSubmenu,
                &_gamesSubmenu,
                &_meteoSubmenu,
                &_timerOption,
                &_solarCompassOption,
                &_tripOption,
                &_diceOption,
                &_stepsGraphOption,
                &_accelerometerOption,
                &_bubbleLevelOption,
                &_voltageOption,
                &_watchfaceOption,
  //              &_uiOption,
                &_moonOption,
                &_sunsetOption,
                &_tideOption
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
        { // page 4 - QR Code
            .items = { &_viewQRCodeOption, &_getQRCodeOption }
        },
        { // page 5 - Games
            .items = { &_tetrisOption, &_pongOption, &_snakeOption, &_breakoutOption, &_flappyOption, &_game2048Option, &_sokobanOption, &_connect4Option, &_lightsOutOption, &_minesweeperOption }
        },
        { // page 6 -  Meteo
            .items = { &_meteoOption, &_updateMeteoOption }
      	},
        { // page 7 - Vault
            .items = { &_vaultViewOption, &_vaultPutOption }
        }
    };
};

#endif //YANCHY_MENU_H
