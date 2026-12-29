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
#include "MenuOptions/ResetStepsOption.h"
#include "MenuOptions/AboutOption.h"
#include "MenuOptions/UptimeOption.h"
#include "MenuOptions/RebootOption.h"
#include "MenuOptions/VoltageOption.h"
#include "MenuOptions/WatchfaceOption.h"
#include "MenuOptions/ThemeOption.h"
#include "MenuOptions/FastWaveToggleOption.h"
#include "MenuOptions/DriftOption.h"
#include "MenuOptions/DriftMinOption.h"
#include "MenuOptions/DriftInfoOption.h"
#include "MenuOptions/SunsetOption.h"
#include "MenuOptions/MoonOption.h"
#include "MenuOptions/TimerOption.h"
#include "MenuOptions/AlarmSetOption.h"
#include "MenuOptions/AlarmClearOption.h"
#include "MenuOptions/RemindMedicOption.h"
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
#if YANCHY_FEATURE_FASTWAVE
#include "MenuOptions/FastWaveOption.h"
#endif
#if YANCHY_FEATURE_QRCODE
#include "MenuOptions/ViewQRCodeOption.h"
#include "MenuOptions/GetQRCodeOption.h"
#endif
#if YANCHY_FEATURE_VAULT
#include "MenuOptions/VaultViewOption.h"
#include "MenuOptions/VaultPutOption.h"
#endif
#if YANCHY_FEATURE_NOTES
#include "MenuOptions/NotesViewOption.h"
#include "MenuOptions/NotesPutOption.h"
#endif
#if YANCHY_FEATURE_SHOPPING
#include "MenuOptions/ShoppingViewOption.h"
#include "MenuOptions/ShoppingPutOption.h"
#include "MenuOptions/ShoppingResetOption.h"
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
#if YANCHY_FEATURE_WEATHER
#include "MenuOptions/MeteoOption.h"
#include "MenuOptions/UpdateMeteoOption.h"
#if YANCHY_FEATURE_CRONJOBS
#include "MenuOptions/MeteoAutoOption.h"
#endif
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

// Lot 4c: lazy registry. buildMenu() registers one factory per option in
// _entries; the option object is only created on first access (MenuEntry::get()).
// _pages holds pointers into _entries. Adding an option = one add() line + one
// page entry. Page indices are positional (same layout as the former _pages[8]
// array), so a disabled feature shifts the pages that follow it.
void Menu::buildMenu(NTP *ntp, BMA423 *accelerometer, SmallRTC *smallRTC, Screen *screen,
                     ArduinoNvs *nvs, AlarmHandler *alarmHandler) {
    // Register a lazy entry: the factory is stored, the option object is only
    // created on first access. Returns the entry pointer used by the pages.
    auto add = [this](std::function<std::unique_ptr<AbstractOption>()> factory) -> MenuEntry* {
        _entries.push_back(MenuEntry{std::move(factory), nullptr});
        return &_entries.back();
    };

    // Submenus. Submenu objects always exist; only their menu entries are
    // conditional. (The former "Menu / Select option" header item was removed:
    // it was a no-op placeholder; isMainOption() now refers to the first real
    // item, so BACK on it hides the menu.)
    MenuEntry* watchySubmenu = add([this]{ return std::make_unique<SubMenuOption>(">Yanchy...", "Manage system",
            [this]{ changePage(1); return false; }); });
    MenuEntry* alarmSubmenu = add([this]{ return std::make_unique<SubMenuOption>(">Alarm...", "Manage alarm",
            [this]{ changePage(2); return false; }); });
    MenuEntry* driftSubmenu = add([this]{ return std::make_unique<SubMenuOption>(">Drift...", "Manage drift",
            [this]{ changePage(3); return false; }); });
#if YANCHY_FEATURE_QRCODE
    MenuEntry* qrSubmenu = add([this]{ return std::make_unique<SubMenuOption>(">QR Code...", "View / set QR",
            [this]{ changePage(4); return false; }); });
#endif
#if YANCHY_FEATURE_VAULT
    MenuEntry* vaultSubmenu = add([this]{ return std::make_unique<SubMenuOption>(">Vault...", "View / set text",
            [this]{ changePage(7); return false; }); });
#endif
#if YANCHY_FEATURE_NOTES
    MenuEntry* notesSubmenu = add([this]{ return std::make_unique<SubMenuOption>(">Notes...", "View / set notes",
            [this]{ changePage(8); return false; }); });
#endif
#if YANCHY_FEATURE_SHOPPING
    MenuEntry* shoppingSubmenu = add([this]{ return std::make_unique<SubMenuOption>(">Shopping...", "View / set list",
            [this]{ changePage(9); return false; }); });
#endif
#if YANY_GAME
    MenuEntry* gamesSubmenu = add([this]{ return std::make_unique<SubMenuOption>(">Games...", "Have some fun",
            [this]{ changePage(5); return false; }); });
#endif
#if YANCHY_FEATURE_WEATHER
    MenuEntry* meteoSubmenu = add([this]{ return std::make_unique<SubMenuOption>(">Weather...", "OpenWeatherMap",
            [this]{ changePage(6); return false; }); });
#endif

    // Individual options
    MenuEntry* aboutOption = add([]{ return std::make_unique<AboutOption>(); });
    MenuEntry* uptimeOption = add([smallRTC, nvs]{ return std::make_unique<UptimeOption>(smallRTC, nvs); });
    MenuEntry* rebootOption = add([smallRTC, nvs]{ return std::make_unique<RebootOption>(smallRTC, nvs); });
    MenuEntry* voltageOption = add([]{ return std::make_unique<VoltageOption>(); });
    MenuEntry* accelerometerOption = add([accelerometer]{ return std::make_unique<AccelerometerOption>(accelerometer); });
    MenuEntry* resetStepsOption = add([accelerometer, screen]{ return std::make_unique<ResetStepsOption>(accelerometer, screen); });
    MenuEntry* watchfaceOption = add([screen, nvs]{ return std::make_unique<WatchfaceOption>(screen, nvs); });
    MenuEntry* themeOption = add([screen]{ return std::make_unique<ThemeOption>(screen); });
    MenuEntry* fastWaveToggleOption = add([screen]{ return std::make_unique<FastWaveToggleOption>(screen); });
    MenuEntry* ntpOption = add([ntp]{ return std::make_unique<NTPOption>(ntp); });
    MenuEntry* driftOption = add([ntp, smallRTC, nvs]{ return std::make_unique<DriftOption>(ntp, smallRTC, nvs); });
    MenuEntry* driftMinOption = add([nvs]{ return std::make_unique<DriftMinOption>(nvs); });
    MenuEntry* driftInfoOption = add([nvs]{ return std::make_unique<DriftInfoOption>(nvs); });
    // UiOption: disabled.
    MenuEntry* sunsetOption = add([]{ return std::make_unique<SunsetOption>(); });
    MenuEntry* moonOption = add([]{ return std::make_unique<MoonOption>(); });
#if YANCHY_FEATURE_STEPSGRAPH
    MenuEntry* stepsGraphOption = add([]{ return std::make_unique<StepsGraphOption>(); });
#endif
    MenuEntry* alarmSetOption = add([alarmHandler, nvs]{ return std::make_unique<AlarmSetOption>(alarmHandler, nvs); });
    MenuEntry* alarmClearOption = add([nvs]{ return std::make_unique<AlarmClearOption>(nvs); });
    MenuEntry* remindMedicOption = add([nvs]{ return std::make_unique<RemindMedicOption>(nvs); });
    MenuEntry* timerOption = add([smallRTC]{ return std::make_unique<TimerOption>(smallRTC); });
#if YANCHY_FEATURE_TRIP
    MenuEntry* tripOption = add([smallRTC, accelerometer]{ return std::make_unique<TripOption>(smallRTC, accelerometer); });
#endif
#if YANCHY_FEATURE_GAME_TETRIS
    MenuEntry* tetrisOption = add([nvs]{ return std::make_unique<TetrisOption>(nvs); });
#endif
#if YANCHY_FEATURE_GAME_PONG
    MenuEntry* pongOption = add([]{ return std::make_unique<PongOption>(); });
#endif
#if YANCHY_FEATURE_GAME_SNAKE
    MenuEntry* snakeOption = add([]{ return std::make_unique<SnakeOption>(); });
#endif
#if YANCHY_FEATURE_GAME_BREAKOUT
    MenuEntry* breakoutOption = add([]{ return std::make_unique<BreakoutOption>(); });
#endif
#if YANCHY_FEATURE_GAME_FLAPPY
    MenuEntry* flappyOption = add([]{ return std::make_unique<FlappyOption>(); });
#endif
#if YANCHY_FEATURE_GAME_2048
    MenuEntry* game2048Option = add([nvs]{ return std::make_unique<Game2048Option>(nvs); });
#endif
#if YANCHY_FEATURE_GAME_SOKOBAN
    MenuEntry* sokobanOption = add([nvs]{ return std::make_unique<SokobanOption>(nvs); });
#endif
#if YANCHY_FEATURE_GAME_CONNECT4
    MenuEntry* connect4Option = add([nvs]{ return std::make_unique<Connect4Option>(nvs); });
#endif
#if YANCHY_FEATURE_GAME_LIGHTSOUT
    MenuEntry* lightsOutOption = add([nvs]{ return std::make_unique<LightsOutOption>(nvs); });
#endif
#if YANCHY_FEATURE_GAME_MINESWEEPER
    MenuEntry* minesweeperOption = add([nvs]{ return std::make_unique<MinesweeperOption>(nvs); });
#endif
#if YANCHY_FEATURE_GAME_AWALE
    MenuEntry* awaleOption = add([nvs]{ return std::make_unique<AwaleOption>(nvs); });
#endif
#if YANCHY_FEATURE_GAME_BLACKJACK
    MenuEntry* blackjackOption = add([nvs]{ return std::make_unique<BlackjackOption>(nvs); });
#endif
#if YANCHY_FEATURE_FASTWAVE
    MenuEntry* fastWaveOption = add([]{ return std::make_unique<FastWaveOption>(); });
#endif
#if YANCHY_FEATURE_QRCODE
    MenuEntry* viewQRCodeOption = add([nvs]{ return std::make_unique<ViewQRCodeOption>(nvs); });
    MenuEntry* getQRCodeOption = add([nvs]{ return std::make_unique<GetQRCodeOption>(nvs); });
#endif
#if YANCHY_FEATURE_VAULT
    MenuEntry* vaultViewOption = add([nvs]{ return std::make_unique<VaultViewOption>(nvs); });
    MenuEntry* vaultPutOption = add([nvs]{ return std::make_unique<VaultPutOption>(nvs); });
#endif
#if YANCHY_FEATURE_NOTES
    MenuEntry* notesViewOption = add([nvs]{ return std::make_unique<NotesViewOption>(nvs); });
    MenuEntry* notesPutOption = add([nvs]{ return std::make_unique<NotesPutOption>(nvs); });
#endif
#if YANCHY_FEATURE_SHOPPING
    MenuEntry* shoppingViewOption = add([nvs]{ return std::make_unique<ShoppingViewOption>(nvs); });
    MenuEntry* shoppingPutOption = add([nvs]{ return std::make_unique<ShoppingPutOption>(nvs); });
    MenuEntry* shoppingResetOption = add([nvs]{ return std::make_unique<ShoppingResetOption>(nvs); });
#endif
    MenuEntry* wifiSetupOption = add([]{ return std::make_unique<WiFiSetupOption>(); });
    MenuEntry* settingsSetupOption = add([]{ return std::make_unique<SettingsSetupOption>(); });
#if YANCHY_FEATURE_LEVEL
    MenuEntry* bubbleLevelOption = add([accelerometer]{ return std::make_unique<BubbleLevelOption>(accelerometer); });
#endif
#if YANCHY_FEATURE_TIDES
    MenuEntry* tideOption = add([]{ return std::make_unique<TideOption>(); });
#endif
    MenuEntry* diceOption = add([]{ return std::make_unique<DiceOption>(); });
#if YANCHY_FEATURE_SOLARCOMPASS
    MenuEntry* solarCompassOption = add([]{ return std::make_unique<SolarCompassOption>(); });
#endif
#if YANCHY_FEATURE_WEATHER
    MenuEntry* meteoOption = add([]{ return std::make_unique<MeteoOption>(); });
    MenuEntry* updateMeteoOption = add([]{ return std::make_unique<UpdateMeteoOption>(); });
#if YANCHY_FEATURE_CRONJOBS
    // Runtime on/off + fetch time for the daily auto-fetch job (NVS "meteoAuto").
    MenuEntry* meteoAutoOption = add([nvs]{ return std::make_unique<MeteoAutoOption>(nvs); });
#endif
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
#if YANCHY_FEATURE_NOTES
          notesSubmenu,
#endif
#if YANCHY_FEATURE_SHOPPING
          shoppingSubmenu,
#endif
#if YANY_GAME
          gamesSubmenu,
#endif
#if YANCHY_FEATURE_WEATHER
          meteoSubmenu,
#endif
          timerOption,
#if YANCHY_FEATURE_SOLARCOMPASS
          solarCompassOption,
#endif
          diceOption,
#if YANCHY_FEATURE_TRIP
          tripOption,
#endif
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
        { aboutOption, uptimeOption, ntpOption, wifiSetupOption, settingsSetupOption,
          themeOption, fastWaveToggleOption, resetStepsOption, rebootOption }
    });
    _pages.push_back({ // page 2 - Alarm
        { alarmSetOption, alarmClearOption, remindMedicOption }
    });
    _pages.push_back({ // page 3 - Drift
        { driftOption, driftMinOption, driftInfoOption }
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
#if YANCHY_FEATURE_FASTWAVE
            fastWaveOption,
#endif
        }
    });
#endif
#if YANCHY_FEATURE_WEATHER
    _pages.push_back({ // page 6 - Meteo
        { meteoOption, updateMeteoOption,
#if YANCHY_FEATURE_CRONJOBS
          meteoAutoOption
#endif
        }
    });
#endif
#if YANCHY_FEATURE_VAULT
    _pages.push_back({ // page 7 - Vault
        { vaultViewOption, vaultPutOption }
    });
#endif
#if YANCHY_FEATURE_NOTES
    _pages.push_back({ // page 8 - Notes
        { notesViewOption, notesPutOption }
    });
#endif
#if YANCHY_FEATURE_SHOPPING
    _pages.push_back({ // page 9 - Shopping
        { shoppingViewOption, shoppingPutOption, shoppingResetOption }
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
        ESP_LOGE("Menu", "Press ignored: watch on its edge (RIGHT_EDGE) x=%d y=%d z=%d", data.x, data.y, data.z);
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
    // Lot 4c: lazy registry. Ensure the current item exists (an active game is
    // always the current selected item), then dispatch to every instantiated
    // option. Only the real-time games override tick(); the rest return false.
    getCurrentItem();
    for (auto& page : _pages) {
        for (MenuEntry* entry : page.items) {
            if (entry->option && entry->option->tick(elapsedMs)) return true;
        }
    }
    return false;
}

bool Menu::onPrevNextPressed() {
    // Lot 4c: lazy registry; instantiate the current item (active game) first.
    // Virtual dispatch; only the drop/chord games override it.
    getCurrentItem();
    for (auto& page : _pages) {
        for (MenuEntry* entry : page.items) {
            if (entry->option && entry->option->onPrevNextPressed()) return true;
        }
    }
    return false;
}

#if YANCHY_FEATURE_GAME_SOKOBAN && YANCHY_FEATURE_GAME_MINESWEEPER
static_assert(static_cast<int>(SokobanOption::CHORD_UNDO) == static_cast<int>(MinesweeperOption::CHORD_FLAG) &&
              static_cast<int>(SokobanOption::CHORD_RESTART) == static_cast<int>(MinesweeperOption::CHORD_UP),
              "Sokoban / Minesweeper chord values must stay identical");
#endif

bool Menu::onSelectChord(uint8_t chord) {
    // Lot 4c: lazy registry; instantiate the current item (active game) first.
    // Virtual dispatch; only Sokoban / Minesweeper override it.
    getCurrentItem();
    for (auto& page : _pages) {
        for (MenuEntry* entry : page.items) {
            if (entry->option && entry->option->onSelectChord(chord)) return true;
        }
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
    // pageIndex is RTC_DATA_ATTR-backed state: it may be stale after a firmware
    // update that changed the page count, or corrupted by a brownout. Clamp it
    // into the page vector bounds instead of reading out of range.
    uint8_t pageIndex = getCurrentStackPage().pageIndex;
    if (pageIndex >= _pages.size()) {
        pageIndex = 0;
    }
    return _pages[pageIndex];
}

AbstractOption* Menu::getCurrentItem() {
    const MenuPage& page = getCurrentPage();

    if (page.items.empty()) {
        return nullptr;
    }

    if (getCurrentStackPage().itemIndex >= page.items.size()) {
        getCurrentStackPage().itemIndex = 0;
    }

    // Lot 4c: lazy instantiation — create the option on first access.
    return page.items[getCurrentStackPage().itemIndex]->get();
}

StackPage& Menu::getCurrentStackPage() {
    // _currentStackPage is RTC_DATA_ATTR: it survives deep sleep and can hold a
    // stale or corrupted value (brownout during retention). Clamp it into the
    // stack bounds so a corrupt value cannot cause an out-of-bounds access.
    if (_currentStackPage >= sizeof(_pageStack) / sizeof(_pageStack[0])) {
        _currentStackPage = 0;
    }
    return _pageStack[_currentStackPage];
}

bool Menu::isOnAutoFetchOption() {
    // Identify by title (">AutoFetch" is unique) rather than page/item index:
    // page indices shift when optional pages (QR, Games) are compiled out.
    // getCurrentItem() lazily instantiates the current option; MeteoAutoOption's
    // constructor is trivial (stores the NVS pointer), so this is side-effect free.
    AbstractOption *item = getCurrentItem();
    return item != nullptr && item->getTitle() == ">AutoFetch";
}

void Menu::changePage(uint8_t menuPage) {
    if (_currentStackPage >= 5) return;

    _currentStackPage++;
    getCurrentStackPage().pageIndex = menuPage;
    getCurrentStackPage().itemIndex = 0;
    getCurrentStackPage().selected = false;
}
