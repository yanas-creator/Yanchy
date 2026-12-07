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
#ifndef YANCHY_MINESWEEPEROPTION_H
#define YANCHY_MINESWEEPEROPTION_H

#include <Arduino.h>
#include <cstdint>
#include <string>
#include "AbstractOption.h"

class ArduinoNvs;

// Demineur 9x9 / 10 mines pour Watchy (ecran 200x200).
//
//   Prev          : curseur a gauche (case precedente, ligne precedente au bord)
//   Next          : curseur a droite (case suivante, ligne suivante au bord)
//   Prev + Next   : curseur une ligne plus bas
//   Next + Select : curseur une ligne plus haut
//   Select        : decouvrir la case (sur un chiffre deja decouvert dont les
//                   drapeaux sont corrects : decouvre les voisines)
//   Prev + Select : poser / retirer un drapeau
//   Back          : quitter (la partie est conservee en RTC)
//
// Le premier coup est toujours sur : les mines sont placees apres, en evitant
// la case choisie et ses voisines.
class MinesweeperOption : public AbstractOption {
public:
    explicit MinesweeperOption(ArduinoNvs *nvs);

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;
    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected) override;

    // Appui simultane Prev+Next : curseur une ligne plus bas.
    bool onPrevNextPressed();

    // Appuis simultanes avec Select. Memes valeurs que SokobanOption::Chord
    // (Prev+Select = 1, Next+Select = 2) : le dispatch se fait dans Menu.
    enum Chord : uint8_t {
        CHORD_FLAG = 1,   // Prev + Select
        CHORD_UP   = 2    // Next + Select
    };
    bool onSelectChord(uint8_t chord);

    static bool isRunning();
    static bool isActive();

    enum : int {
        W     = 9,
        H     = 9,
        CELLS = W * H,
        MINES = 10
    };

    enum State : uint8_t { ST_PLAYING = 0, ST_WON = 1, ST_LOST = 2 };

private:
    // Bits d'une case ; le nombre de mines voisines est stocke dans les bits 4..7.
    enum : uint8_t {
        F_MINE = 1,
        F_OPEN = 2,
        F_FLAG = 4
    };

    void newGame();
    void placeMines(int safeIdx);
    int  neighbors(int idx, int out[8]) const;
    void openCell(int idx, int *stack, int &sp);
    void floodFrom(int idx);
    void reveal(int idx);
    void chordOpen(int idx);
    void toggleFlag(int idx);
    void finish(bool won);
    void loadStats();
    void saveStats();

    void drawPreview(Adafruit_GFX *display, int16_t x, int16_t y);
    void drawHelp(Adafruit_GFX *display);
    void drawGame(Adafruit_GFX *display);

private:
    ArduinoNvs *_nvs;

    RTC_DATA_ATTR static uint8_t  _cells[CELLS];
    RTC_DATA_ATTR static uint8_t  _cursor;
    RTC_DATA_ATTR static uint8_t  _state;
    RTC_DATA_ATTR static uint8_t  _flags;
    RTC_DATA_ATTR static uint8_t  _opened;
    RTC_DATA_ATTR static uint16_t _wins;
    RTC_DATA_ATTR static uint16_t _losses;
    RTC_DATA_ATTR static bool     _minesPlaced;
    RTC_DATA_ATTR static bool     _started;
    RTC_DATA_ATTR static bool     _active;
    RTC_DATA_ATTR static bool     _showHelp;   // ecran d'aide affiche a l'entree
    RTC_DATA_ATTR static bool     _loaded;
};

#endif // YANCHY_MINESWEEPEROPTION_H
