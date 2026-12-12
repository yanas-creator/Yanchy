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

// Lot 4b-3: Menu.h no longer includes the option headers (include cycle
// broken); they are included here where the registry is built.
#include "features.h"
#include "Watchy/bma.h"   // Accel (typedef bma4_accel)
#include "AccelParser.h"
#include "MenuOptions/SubMenuOption.h"
#include "MenuOptions/NTPOption.h"
#include "MenuOptions/AccelerometerOption.h"
#include "MenuOptions/AboutOption.h"
#include "MenuOptions/UptimeOption.h"
#include "MenuOptions/RebootOption.h"
#include "MenuOptions/VoltageOption.h"
#include "MenuOptions/WatchfaceOption.h"
#include "MenuOptions/DriftOption.h"
#include "MenuOptions/DriftInfoOption.h"
#include "MenuOptions/SunsetOption.h"
#include "MenuOptions/MoonOption.h"
#include "MenuOptions/TimerOption.h"
#include "MenuOptions/AlarmSetOption.h"
#include "MenuOptions/AlarmClearOption.h"
#include "MenuOptions/WiFiSetupOption.h"
#include "MenuOptions/SettingsSetupOption.h"
#include "MenuOptions/DiceOption.h"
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
#if YANCHY_FEATURE_GAME_SNAKE
#include "MenuOptions/SnakeOption.h"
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
#if YANCHY_FEATURE_QRCODE
#include "MenuOptions/ViewQRCodeOption.h"
#include "MenuOptions/GetQRCodeOption.h"
#endif
#if YANCHY_FEATURE_VAULT
#include "MenuOptions/VaultViewOption.h"
#include "MenuOptions/VaultPutOption.h"
#endif
#if YANCHY_FEATURE_LEVEL
#include "MenuOptions/BubbleLevelOption.h"
#endif
#if YANCHY_FEATURE_TIDES
#include "MenuOptions/TideOption.h"
#endif
#if YANCHY_FEATURE_SOLARCOMPASS
#include "MenuOptions/SolarCompassOption.h"
#endif
#if YANCHY_FEATURE_METEO
#include "MenuOptions/MeteoOption.h"
#include "MenuOptions/UpdateMeteoOption.h"
#endif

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
            AlarmHandler *alarmHandler) : _accelerometer(accelerometer) {
    buildMenu(ntp, accelerometer, smallRTC, screen, nvs, alarmHandler);
}

// Lot 4b: eager registry. Every option is created here and owned by _options;
// _pages then holds raw pointers into them. Adding an option = one make_unique
// line + one page entry. Page indices are positional (same layout as the former
// _pages[8] array), so a disabled feature shifts the pages that follow it.
void Menu::buildMenu(NTP *ntp, BMA423 *accelerometer, SmallRTC *smallRTC, Screen *screen,
                     ArduinoNvs *nvs, AlarmHandler *alarmHandler) {
    // Own the option and return the raw pointer used by the pages.
    auto add = [this](std::unique_ptr<AbstractOption> option) -> AbstractOption* {
        AbstractOption* raw = option.get();
        _options.push_back(std::move(option));
        return raw;
    };

    // Submenus. Submenu objects always exist; only their menu entries are
    // conditional. (The former "Menu / Select option" header item was removed:
    // it was a no-op placeholder; isMainOption() now refers to the first real
    // item, so BACK on it hides the menu.)
    AbstractOption* watchySubmenu = add(std::make_unique<SubMenuOption>(">Yanchy...", "Manage system",
            [this]{ changePage(1); return false; }));
    AbstractOption* alarmSubmenu = add(std::make_unique<SubMenuOption>(">Alarm...", "Manage alarm",
            [this]{ changePage(2); return false; }));
    AbstractOption* driftSubmenu = add(std::make_unique<SubMenuOption>(">Drift...", "Manage drift",
            [this]{ changePage(3); return false; }));
#if YANCHY_FEATURE_QRCODE
    AbstractOption* qrSubmenu = add(std::make_unique<SubMenuOption>(">QR Code...", "View / set QR",
            [this]{ changePage(4); return false; }));
#endif
#if YANCHY_FEATURE_VAULT
    AbstractOption* vaultSubmenu = add(std::make_unique<SubMenuOption>(">Vault...", "View / set text",
            [this]{ changePage(7); return false; }));
#endif
#if YANY_GAME
    AbstractOption* gamesSubmenu = add(std::make_unique<SubMenuOption>(">Games...", "Have some fun",
            [this]{ changePage(5); return false; }));
#endif
#if YANCHY_FEATURE_METEO
    AbstractOption* meteoSubmenu = add(std::make_unique<SubMenuOption>(">Weather...", "OpenWeatherMap",
            [this]{ changePage(6); return false; }));
#endif

    // Individual options
    AbstractOption* aboutOption = add(std::make_unique<AboutOption>());
    AbstractOption* uptimeOption = add(std::make_unique<UptimeOption>(smallRTC, nvs));
    AbstractOption* rebootOption = add(std::make_unique<RebootOption>(smallRTC, nvs));
    AbstractOption* voltageOption = add(std::make_unique<VoltageOption>());
    AbstractOption* accelerometerOption = add(std::make_unique<AccelerometerOption>(accelerometer));
    AbstractOption* watchfaceOption = add(std::make_unique<WatchfaceOption>(screen, nvs));
    AbstractOption* ntpOption = add(std::make_unique<NTPOption>(ntp));
    AbstractOption* driftOption = add(std::make_unique<DriftOption>(ntp, smallRTC, nvs));
    AbstractOption* driftInfoOption = add(std::make_unique<DriftInfoOption>(nvs));
    // UiOption: disabled.
    AbstractOption* sunsetOption = add(std::make_unique<SunsetOption>());
    AbstractOption* moonOption = add(std::make_unique<MoonOption>());
#if YANCHY_FEATURE_STEPSGRAPH
    AbstractOption* stepsGraphOption = add(std::make_unique<StepsGraphOption>());
#endif
    AbstractOption* alarmSetOption = add(std::make_unique<AlarmSetOption>(alarmHandler, nvs));
    AbstractOption* alarmClearOption = add(std::make_unique<AlarmClearOption>(nvs));
    AbstractOption* timerOption = add(std::make_unique<TimerOption>(smallRTC));
#if YANCHY_FEATURE_TRIP
    AbstractOption* tripOption = add(std::make_unique<TripOption>(smallRTC, accelerometer));
#endif
#if YANCHY_FEATURE_GAME_TETRIS
    AbstractOption* tetrisOption = add(std::make_unique<TetrisOption>(nvs));
#endif
#if YANCHY_FEATURE_GAME_PONG
    AbstractOption* pongOption = add(std::make_unique<PongOption>());
#endif
#if YANCHY_FEATURE_GAME_SNAKE
    AbstractOption* snakeOption = add(std::make_unique<SnakeOption>());
#endif
#if YANCHY_FEATURE_GAME_BREAKOUT
    AbstractOption* breakoutOption = add(std::make_unique<BreakoutOption>());
#endif
#if YANCHY_FEATURE_GAME_FLAPPY
    AbstractOption* flappyOption = add(std::make_unique<FlappyOption>());
#endif
#if YANCHY_FEATURE_GAME_2048
    AbstractOption* game2048Option = add(std::make_unique<Game2048Option>(nvs));
#endif
#if YANCHY_FEATURE_GAME_SOKOBAN
    AbstractOption* sokobanOption = add(std::make_unique<SokobanOption>(nvs));
#endif
#if YANCHY_FEATURE_GAME_CONNECT4
    AbstractOption* connect4Option = add(std::make_unique<Connect4Option>(nvs));
#endif
#if YANCHY_FEATURE_GAME_LIGHTSOUT
    AbstractOption* lightsOutOption = add(std::make_unique<LightsOutOption>(nvs));
#endif
#if YANCHY_FEATURE_GAME_MINESWEEPER
    AbstractOption* minesweeperOption = add(std::make_unique<MinesweeperOption>(nvs));
#endif
#if YANCHY_FEATURE_GAME_AWALE
    AbstractOption* awaleOption = add(std::make_unique<AwaleOption>(nvs));
#endif
#if YANCHY_FEATURE_GAME_BLACKJACK
    AbstractOption* blackjackOption = add(std::make_unique<BlackjackOption>(nvs));
#endif
#if YANCHY_FEATURE_QRCODE
    AbstractOption* viewQRCodeOption = add(std::make_unique<ViewQRCodeOption>(nvs));
    AbstractOption* getQRCodeOption = add(std::make_unique<GetQRCodeOption>(nvs));
#endif
#if YANCHY_FEATURE_VAULT
    AbstractOption* vaultViewOption = add(std::make_unique<VaultViewOption>(nvs));
    AbstractOption* vaultPutOption = add(std::make_unique<VaultPutOption>(nvs));
#endif
    AbstractOption* wifiSetupOption = add(std::make_unique<WiFiSetupOption>());
    AbstractOption* settingsSetupOption = add(std::make_unique<SettingsSetupOption>());
#if YANCHY_FEATURE_LEVEL
    AbstractOption* bubbleLevelOption = add(std::make_unique<BubbleLevelOption>(accelerometer));
#endif
#if YANCHY_FEATURE_TIDES
    AbstractOption* tideOption = add(std::make_unique<TideOption>());
#endif
    AbstractOption* diceOption = add(std::make_unique<DiceOption>());
#if YANCHY_FEATURE_SOLARCOMPASS
    AbstractOption* solarCompassOption = add(std::make_unique<SolarCompassOption>());
#endif
#if YANCHY_FEATURE_METEO
    AbstractOption* meteoOption = add(std::make_unique<MeteoOption>());
    AbstractOption* updateMeteoOption = add(std::make_unique<UpdateMeteoOption>());
#endif

    // Pages and submenus organization (positional indices, as before).
    _pages.push_back({ // page 0 - principal
        { watchySubmenu, alarmSubmenu, driftSubmenu,
#if YANCHY_FEATURE_QRCODE
          qrSubmenu,
#endif
#if YANCHY_FEATURE_VAULT
          vaultSubmenu,
#endif
#if YANY_GAME
          gamesSubmenu,
#endif
#if YANCHY_FEATURE_METEO
          meteoSubmenu,
#endif
          timerOption,
#if YANCHY_FEATURE_SOLARCOMPASS
          solarCompassOption,
#endif
#if YANCHY_FEATURE_TRIP
          tripOption,
#endif
          diceOption,
#if YANCHY_FEATURE_STEPSGRAPH
          stepsGraphOption,
#endif
          accelerometerOption,
#if YANCHY_FEATURE_LEVEL
          bubbleLevelOption,
#endif
          voltageOption,
          watchfaceOption,
          moonOption,
          sunsetOption,
#if YANCHY_FEATURE_TIDES
          tideOption,
#endif
        }
    });
    _pages.push_back({ // page 1 - Watchy
        { aboutOption, uptimeOption, ntpOption, wifiSetupOption, settingsSetupOption, rebootOption }
    });
    _pages.push_back({ // page 2 - Alarm
        { alarmSetOption, alarmClearOption }
    });
    _pages.push_back({ // page 3 - Drift
        { driftOption, driftInfoOption }
    });
#if YANCHY_FEATURE_QRCODE
    _pages.push_back({ // page 4 - QR Code
        { viewQRCodeOption, getQRCodeOption }
    });
#endif
#if YANY_GAME
    _pages.push_back({ // page 5 - Games
        {
#if YANCHY_FEATURE_GAME_TETRIS
            tetrisOption,
#endif
#if YANCHY_FEATURE_GAME_PONG
            pongOption,
#endif
#if YANCHY_FEATURE_GAME_SNAKE
            snakeOption,
#endif
#if YANCHY_FEATURE_GAME_BREAKOUT
            breakoutOption,
#endif
#if YANCHY_FEATURE_GAME_FLAPPY
            flappyOption,
#endif
#if YANCHY_FEATURE_GAME_2048
            game2048Option,
#endif
#if YANCHY_FEATURE_GAME_SOKOBAN
            sokobanOption,
#endif
#if YANCHY_FEATURE_GAME_CONNECT4
            connect4Option,
#endif
#if YANCHY_FEATURE_GAME_LIGHTSOUT
            lightsOutOption,
#endif
#if YANCHY_FEATURE_GAME_MINESWEEPER
            minesweeperOption,
#endif
#if YANCHY_FEATURE_GAME_AWALE
            awaleOption,
#endif
#if YANCHY_FEATURE_GAME_BLACKJACK
            blackjackOption,
#endif
        }
    });
#endif
#if YANCHY_FEATURE_METEO
    _pages.push_back({ // page 6 - Meteo
        { meteoOption, updateMeteoOption }
    });
#endif
#if YANCHY_FEATURE_VAULT
    _pages.push_back({ // page 7 - Vault
        { vaultViewOption, vaultPutOption }
    });
#endif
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
    // Lot 4b: drive games through the AbstractOption virtuals (lot 4a hooks).
    // Only the real-time games override tick(); every other option returns
    // false, so this is a no-op when built without games.
    for (auto& option : _options) {
        if (option->tick(elapsedMs)) return true;
    }
    return false;
}

bool Menu::onPrevNextPressed() {
    // Lot 4b: virtual dispatch; only the drop/chord games override it.
    for (auto& option : _options) {
        if (option->onPrevNextPressed()) return true;
    }
    return false;
}

#if YANCHY_FEATURE_GAME_SOKOBAN && YANCHY_FEATURE_GAME_MINESWEEPER
static_assert(static_cast<int>(SokobanOption::CHORD_UNDO) == static_cast<int>(MinesweeperOption::CHORD_FLAG) &&
              static_cast<int>(SokobanOption::CHORD_RESTART) == static_cast<int>(MinesweeperOption::CHORD_UP),
              "Les chord values of Sokoban / Minesweeper must stay identical");
#endif

bool Menu::onSelectChord(uint8_t chord) {
    // Lot 4b: virtual dispatch; only Sokoban / Minesweeper override it.
    for (auto& option : _options) {
        if (option->onSelectChord(chord)) return true;
    }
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
