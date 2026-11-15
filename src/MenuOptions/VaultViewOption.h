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

// Affiche en plein écran le texte stocké en NVS (clé "vault") par VaultPutOption.
// Le contenu est protégé : un cadenas s'affiche d'abord, et il faut saisir la
// séquence de touches secrète (S = Select, P = Prev, N = Next) pour le voir.
// Une fois déverrouillé, Prev / Next font défiler les pages si le texte est long
// et Select inverse les couleurs (blanc sur noir / noir sur blanc).
// Back quitte et reverrouille toujours.
class VaultViewOption : public AbstractOption {
public:
    explicit VaultViewOption(ArduinoNvs *nvs);

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;

    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected) override;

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

    // Conservés pendant le deep sleep : la montre se rendort après chaque appui,
    // l'objet est reconstruit au réveil mais l'écran doit rester actif / à la bonne page.
    RTC_DATA_ATTR static bool _active;
    RTC_DATA_ATTR static bool _unlocked;
    RTC_DATA_ATTR static bool _dark;     // texte affiché blanc sur noir (Select inverse)
    RTC_DATA_ATTR static int  _seqPos;   // nombre de touches saisies
    RTC_DATA_ATTR static bool _seqBad;   // une touche saisie est fausse
    RTC_DATA_ATTR static bool _wrong;    // dernière tentative complète fausse
    RTC_DATA_ATTR static int  _fails;    // échecs consécutifs (ralentit les essais)
    RTC_DATA_ATTR static int  _page;
    RTC_DATA_ATTR static int  _pageCount;
};

#endif
