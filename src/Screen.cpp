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

#include "Screen.h"
#include "Faces/DefaultFace.h"
#include "Faces/UwUFace.h"
#include "Faces/AnalogFace.h"
#if PRIVATE == 1
#include "Faces/Private/Include.h"
#endif

Screen::Screen(GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> *display, const ScreenInfo &screenInfo, ArduinoNvs *nvs) :
        _display(display), _screenInfo(screenInfo), _nvs(nvs) {
    _faces.emplace_back(std::make_unique<DefaultFace>(display));
    _faces.emplace_back(std::make_unique<UwUFace>(display));
#if PRIVATE == 1
    Private::includeFaces(&_faces, display);
#endif
    // En dernier : n'ajoute pas de décalage aux indices déjà enregistrés en NVS ("watchface")
    _faces.emplace_back(std::make_unique<AnalogFace>(display));
}


void Screen::update(bool partial) {
    _display->setFullWindow();
    _display->fillScreen(GxEPD_BLACK);

    int watchface = _nvs->getInt("watchface", 0);
    if (watchface >= _faces.size()) {
        _nvs->setInt("watchface",(int32_t) 0);
        watchface = 0;
    }
    _faces.at(watchface)->draw(_screenInfo);

    _display->display(partial);
}


/*
void Screen::update(bool partial) {
    // 🛡️ SÉCURITÉ MATÉRIELLE : Brève pause de stabilisation SPI pour éviter les conflits d'affichage
    // (GxEPD2 gère ses propres états internes, un court délai évite de saturer le buffer en navigation rapide)
    delay(15);

    _display->setFullWindow();
    _display->fillScreen(GxEPD_BLACK);

    int watchface = _nvs->getInt("watchface", 0);
    if (watchface >= _faces.size()) {
        _nvs->setInt("watchface", 0);
        watchface = 0;
    }
    _faces.at(watchface)->draw(_screenInfo);

    _display->display(partial);
}
*/

// ./Screen.cpp
void Screen::updateWithMessage(const std::string& title, const std::string& description, bool partial) {
    // Sauvegarde les valeurs actuelles (optionnel, si tu veux restaurer après)
    std::string oldTitle = _screenInfo.title;
    std::string oldDesc = _screenInfo.description;

    // Modifie temporairement les champs utilisés par les faces
    const_cast<ScreenInfo&>(_screenInfo).title = title;
    const_cast<ScreenInfo&>(_screenInfo).description = description;
    const_cast<ScreenInfo&>(_screenInfo).menuVisible = true;
    // Rafraîchit l'écran
    update(partial);

    // Optionnel : restaurer les anciennes valeurs après un délai ?
    // → Pas nécessaire ici, car onSelectButtonPressed() se termine vite,
    //   et le prochain updateMenu() écrasera ces valeurs de toute façon.
}

const std::vector<std::unique_ptr<AbstractFace>> &Screen::getFaces() const {
    return _faces;
}
