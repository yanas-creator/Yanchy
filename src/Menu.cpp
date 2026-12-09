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
#include <esp_sleep.h>
#include <Arduino.h>
#include "Menu.h"
#include "buttons.h"
#include "defines.h"
#include "defines_private.h"

uint8_t Menu::_currentStackPage = 0;

StackPage Menu::_pageStack[7] = {{}, {}, {}, {}, {}, {}, {}};

const std::map<uint8_t, std::map<uint8_t, int>> Menu::_buttonMap = {
        {
            0,
            {
                {RIGHT_BTN_PIN, Button::RIGHT },
                {LEFT_BTN_PIN, Button::LEFT },
                {SELECT_BTN_PIN, Button::SELECT },
                {BACK_BTN_PIN, Button::BACK },
            }
        },
        {
            1,
            {
                {RIGHT_BTN_PIN, Button::SELECT },
                {LEFT_BTN_PIN, Button::BACK },
                {SELECT_BTN_PIN, Button::RIGHT },
                {BACK_BTN_PIN, Button::LEFT },
            }
        }
};

Menu::Menu(NTP *ntp, BMA423* accelerometer, SmallRTC *smallRTC, Screen *screen, ArduinoNvs *nvs,
            AlarmHandler *alarmHandler) : _ntpOption(ntp), _accelerometer(accelerometer),
   _watchySubmenu(">Yanchy...", "Manage system", [this]{ changePage(1); return false; }),
   _alarmSubmenu(">Alarm...", "Manage alarm", [this]{ changePage(2); return false; }),
   _driftSubmenu(">Drift...", "Manage drift", [this]{ changePage(3); return false; }),
   _qrSubmenu(">QR Code...", "View / set QR", [this]{ changePage(4); return false; }),
   _vaultSubmenu(">Vault...", "View / set text", [this]{ changePage(7); return false; }),
   _gamesSubmenu(">Games...", "Have some fun", [this]{ changePage(5); return false; }),
   _meteoSubmenu(">Weather...", "OpenWeatherMap", [this]{ changePage(6); return false; }),
// Submenu objects always exist; only their menu entries are conditional.
   _aboutOption(),
   _uptimeOption(smallRTC, nvs),
   _rebootOption(smallRTC, nvs),
   _voltageOption(),
   _accelerometerOption(accelerometer),
   _watchfaceOption(screen, nvs),
   _driftOption(ntp, smallRTC, nvs),
   _driftInfoOption(nvs),
 //  _uiOption(),
   _sunsetOption(),
   _moonOption(),
#if YANCHY_FEATURE_STEPSGRAPH
   _stepsGraphOption(),
#endif
   _alarmSetOption(alarmHandler, nvs),
   _alarmClearOption(nvs),
   _timerOption(smallRTC),
#if YANCHY_FEATURE_TRIP
   _tripOption(smallRTC, accelerometer),
#endif
#if YANCHY_FEATURE_GAME_TETRIS
   _tetrisOption(nvs),
#endif
#if YANCHY_FEATURE_GAME_PONG
   _pongOption(),
#endif
#if YANCHY_FEATURE_GAME_BREAKOUT
   _breakoutOption(),
#endif
#if YANCHY_FEATURE_GAME_FLAPPY
   _flappyOption(),
#endif
#if YANCHY_FEATURE_GAME_2048
   _game2048Option(nvs),
#endif
#if YANCHY_FEATURE_GAME_SOKOBAN
   _sokobanOption(nvs),
#endif
#if YANCHY_FEATURE_GAME_CONNECT4
   _connect4Option(nvs),
#endif
#if YANCHY_FEATURE_GAME_LIGHTSOUT
   _lightsOutOption(nvs),
#endif
#if YANCHY_FEATURE_GAME_MINESWEEPER
   _minesweeperOption(nvs),
#endif
#if YANCHY_FEATURE_GAME_AWALE
   _awaleOption(nvs),
#endif
#if YANCHY_FEATURE_GAME_BLACKJACK
   _blackjackOption(nvs),
#endif
#if YANCHY_FEATURE_GAME_SNAKE
   _snakeOption(),
#endif
#if YANCHY_FEATURE_QRCODE
   _viewQRCodeOption(nvs),
   _getQRCodeOption(nvs),
#endif
#if YANCHY_FEATURE_VAULT
   _vaultViewOption(nvs),
   _vaultPutOption(nvs),
#endif
   _wifiSetupOption(),
   _settingsSetupOption(),
#if YANCHY_FEATURE_LEVEL
   _bubbleLevelOption(accelerometer),
#endif
#if YANCHY_FEATURE_TIDES
   _tideOption(),
#endif
// Comma-first pattern: the last enabled member must not have a trailing comma.
   _diceOption()
#if YANCHY_FEATURE_SOLARCOMPASS
   ,_solarCompassOption()
#endif
#if YANCHY_FEATURE_METEO
   ,_meteoOption(),_updateMeteoOption()
#endif
{
}

void Menu::handleButtonPress(uint64_t wakeupBit) {
    if (!(wakeupBit & (RIGHT_BTN_MASK | LEFT_BTN_MASK | SELECT_BTN_MASK | BACK_BTN_MASK))) {
        return;
    }

    Accel data;
    bool gotData = _accelerometer->getAccel(data);
    AccelParser::Orientation orientation = AccelParser::normalizeOrientation(data);

    if (gotData && orientation == AccelParser::RIGHT_EDGE) {
        ESP_LOGE("Menu", "Appui ignoré : montre sur la tranche (RIGHT_EDGE) x=%d y=%d z=%d", data.x, data.y, data.z);
        return;
    }

    uint8_t rawBtn = getButtonPressed(wakeupBit);

    auto mapIt = _buttonMap.find(BUTTON_MAP);
    if (mapIt == _buttonMap.end()) return;

    auto btnIt = mapIt->second.find(rawBtn);
    if (btnIt == mapIt->second.end()) return;

    int buttonPressed = btnIt->second;

    switch (buttonPressed) {
        case Button::RIGHT:
            nextOption();
            break;

        case Button::LEFT:
            prevOption();
            break;
        case Button::SELECT:
            selectOption();
            break;
        case Button::BACK:
            backOption();
            break;
        default:
            break;
    }
}


void Menu::pressSelect() { selectOption(); }
void Menu::pressBack()   { backOption(); }
void Menu::pressNext()   { nextOption(); }
void Menu::pressPrev()   { prevOption(); }

bool Menu::tick(uint32_t elapsedMs) {
#if YANY_GAME
    // Only one game active at a time.
#if YANCHY_FEATURE_GAME_TETRIS
    if (_tetrisOption.tick(elapsedMs)) return true;
#endif
#if YANCHY_FEATURE_GAME_PONG
    if (_pongOption.tick(elapsedMs)) return true;
#endif
#if YANCHY_FEATURE_GAME_SNAKE
    if (_snakeOption.tick(elapsedMs)) return true;
#endif
#if YANCHY_FEATURE_GAME_BREAKOUT
    if (_breakoutOption.tick(elapsedMs)) return true;
#endif
#if YANCHY_FEATURE_GAME_FLAPPY
    if (_flappyOption.tick(elapsedMs)) return true;
#endif
#endif

    return false;
}

bool Menu::onPrevNextPressed() {
#if YANCHY_FEATURE_GAME_TETRIS
    if (_tetrisOption.onPrevNextPressed()) return true;
#endif
#if YANCHY_FEATURE_GAME_2048
    if (_game2048Option.onPrevNextPressed()) return true;
#endif
#if YANCHY_FEATURE_GAME_SOKOBAN
    if (_sokobanOption.onPrevNextPressed()) return true;
#endif
#if YANCHY_FEATURE_GAME_CONNECT4
    if (_connect4Option.onPrevNextPressed()) return true;
#endif
#if YANCHY_FEATURE_GAME_LIGHTSOUT
    if (_lightsOutOption.onPrevNextPressed()) return true;
#endif
#if YANCHY_FEATURE_GAME_MINESWEEPER
    if (_minesweeperOption.onPrevNextPressed()) return true;
#endif
#if YANCHY_FEATURE_GAME_AWALE
    if (_awaleOption.onPrevNextPressed()) return true;
#endif
#if YANCHY_FEATURE_GAME_BLACKJACK
    if (_blackjackOption.onPrevNextPressed()) return true;
#endif
    return false;
}

#if YANCHY_FEATURE_GAME_SOKOBAN && YANCHY_FEATURE_GAME_MINESWEEPER
static_assert(static_cast<int>(SokobanOption::CHORD_UNDO) == static_cast<int>(MinesweeperOption::CHORD_FLAG) &&
              static_cast<int>(SokobanOption::CHORD_RESTART) == static_cast<int>(MinesweeperOption::CHORD_UP),
              "Les chord values of Sokoban / Minesweeper must stay identical");
#endif

bool Menu::onSelectChord(uint8_t chord) {
    (void)chord;
#if YANCHY_FEATURE_GAME_SOKOBAN
    if (_sokobanOption.onSelectChord(chord)) return true;
#endif
#if YANCHY_FEATURE_GAME_MINESWEEPER
    if (_minesweeperOption.onSelectChord(chord)) return true;
#endif
    return false;
}

std::string Menu::getTitle() {
    AbstractOption* item = getCurrentItem();
    if (item == nullptr) {
        return "";
    }

    std::string title = item->getTitle();
    if (title.empty()) {
        return "";
    }
    return title;
}

std::string Menu::getDescription() {
    AbstractOption* item = getCurrentItem();
    if (item == nullptr) {
        return "No option";
    }
    return getCurrentItem()->getDescription(getCurrentStackPage());
}

std::string Menu::getDescriptionLine2() {
    AbstractOption* item = getCurrentItem();
    if (item == nullptr) {
        return "";
    }
    return item->getDescriptionLine2(getCurrentStackPage());
}

bool Menu::isMainOption() {
    return _currentStackPage == 0 && getCurrentStackPage().itemIndex == 0;
}

uint8_t Menu::getButtonPressed(const uint64_t &wakeupBit) {
    if (wakeupBit & RIGHT_BTN_MASK) {
        return RIGHT_BTN_PIN;
    } else if (wakeupBit & LEFT_BTN_MASK) {
        return LEFT_BTN_PIN;
    } else if (wakeupBit & SELECT_BTN_MASK) {
        return SELECT_BTN_PIN;
    } else if (wakeupBit & BACK_BTN_MASK) {
        return BACK_BTN_PIN;
    }

    return 0;
}

void Menu::nextOption() {
    StackPage& page = getCurrentStackPage();
    if (page.selected) {
        getCurrentItem()->onNextButtonPressed();
        return;
    }

    const MenuPage& currentPage = getCurrentPage();
    if (currentPage.items.empty()) return;

    // Safe index increment with wrap-around
    if (page.itemIndex + 1 >= currentPage.items.size()) {
        page.itemIndex = 0;
    } else {
        page.itemIndex++;
    }
}

void Menu::prevOption() {
    StackPage& page = getCurrentStackPage();
    if (page.selected) {
        getCurrentItem()->onPrevButtonPressed();
        return;
    }

    const MenuPage& currentPage = getCurrentPage();
    if (currentPage.items.empty()) return;

    // Safe index decrement with wrap-around
    if (page.itemIndex == 0) {
        page.itemIndex = currentPage.items.size() - 1;
    } else {
        page.itemIndex--;
    }
}

void Menu::selectOption() {
    bool ret = getCurrentItem()->onSelectButtonPressed(getCurrentStackPage());
    if (ret) {
        getCurrentStackPage().selected = true;
    }
}

void Menu::backOption() {
    AbstractOption* currentItem = getCurrentItem();
    if (currentItem != nullptr) {
        currentItem->onBackButtonPressed();
    }

    if (getCurrentStackPage().selected) {
        getCurrentStackPage().selected = false;
        return;
    }

    if (_currentStackPage > 0) {
        _currentStackPage--;
        StackPage& parentPage = getCurrentStackPage();
        const MenuPage& pageDef = getCurrentPage();
        if (parentPage.itemIndex >= pageDef.items.size()) {
            parentPage.itemIndex = 0;
        }
    } else {
        getCurrentStackPage().itemIndex = 0;
    }
}

const MenuPage& Menu::getCurrentPage() {
    return _pages[getCurrentStackPage().pageIndex];
}

AbstractOption* Menu::getCurrentItem() {
    const MenuPage& page = getCurrentPage();

    if (page.items.empty()) {
        return nullptr;
    }

    if (getCurrentStackPage().itemIndex >= page.items.size()) {
        getCurrentStackPage().itemIndex = 0;
    }

    return page.items[getCurrentStackPage().itemIndex];
}

StackPage& Menu::getCurrentStackPage() {
    return _pageStack[_currentStackPage];
}

void Menu::changePage(uint8_t menuPage) {
    if (_currentStackPage >= 5) return;

    _currentStackPage++;
    getCurrentStackPage().pageIndex = menuPage;
    getCurrentStackPage().itemIndex = 0;
    getCurrentStackPage().selected = false;
}
