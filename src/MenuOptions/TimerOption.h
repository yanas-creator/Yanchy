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
#ifndef YANCHY_TIMEROPTION_H
#define YANCHY_TIMEROPTION_H

#include "AbstractOption.h"
#include <SmallRTC.h>
#include <cstdint>
#include <string>

class TimerOption : public AbstractOption {
public:
    explicit TimerOption(SmallRTC *rtc);

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;
    void drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected) override;

    // A appeler une fois par reveil pour detecter la fin du timer (vibration).
    // Appelee aussi depuis drawMenuEntry : sans appel externe, le timer n'est
    // donc surveille que lorsque l'ecran Timer est affiche et selectionne.
    void tick();

    static bool isRunning();

    // true  : quitter le menu (Back) arrete le timer (comportement d'origine)
    // false : le timer continue en arriere-plan (il faut alors appeler tick())
    static constexpr bool STOP_ON_BACK = true;

private:
    void startTimer();
    void stopTimer();
    void finish();

    uint32_t readEpoch() const;                       // 1 seule lecture RTC
    static uint32_t remainingSeconds(uint32_t now);   // calcul pur, sans I/O
    static std::string formatTime(uint32_t remaining);

private:
    SmallRTC *_rtc;

    RTC_DATA_ATTR static bool _running;
    RTC_DATA_ATTR static uint32_t _startEpoch; // timestamp Unix du debut
    RTC_DATA_ATTR static uint16_t _minutes;
    RTC_DATA_ATTR static bool _editing;        // true apres le 1er appui sur Select
};

#endif // YANCHY_TIMEROPTION_H
