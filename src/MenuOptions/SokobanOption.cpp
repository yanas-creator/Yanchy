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
#include <Arduino.h>
#include <GxEPD2_BW.h>
#include <stdio.h>
#include <string.h>
#include "ArduinoNvs.h"
#include "SokobanOption.h"
#include "HelpScreen.h"
#include "SokobanLevels.h"
#include "resources.h"

namespace {
    constexpr int SCREEN_W = 200;
    constexpr int SCREEN_H = 200;
    constexpr int HEADER_H = 21;

    constexpr const char *NVS_LEVEL_KEY = "sk_level";

    void printCentered(Adafruit_GFX *d, const char *s, int16_t cx, int16_t baseline) {
        int16_t x1, y1;
        uint16_t w, h;
        d->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
        d->setCursor(static_cast<int16_t>(cx - static_cast<int16_t>(w / 2)), baseline);
        d->print(s);
    }

    inline int dirDx(uint8_t d) { return d == 1 ? 1 : (d == 3 ? -1 : 0); }
    inline int dirDy(uint8_t d) { return d == 2 ? 1 : (d == 0 ? -1 : 0); }
}

uint8_t  SokobanOption::_grid[SokobanOption::MAX_H][SokobanOption::MAX_W] = {{0}};
uint8_t  SokobanOption::_hist[SokobanOption::HIST_MAX] = {0};
uint8_t  SokobanOption::_histLen = 0;
uint8_t  SokobanOption::_w = 0;
uint8_t  SokobanOption::_h = 0;
uint8_t  SokobanOption::_px = 0;
uint8_t  SokobanOption::_py = 0;
uint8_t  SokobanOption::_level = 0;
uint16_t SokobanOption::_moves = 0;
uint16_t SokobanOption::_pushes = 0;
bool     SokobanOption::_started = false;
bool     SokobanOption::_won = false;
bool     SokobanOption::_active = false;
bool     SokobanOption::_showHelp = false;
bool     SokobanOption::_progLoaded = false;

SokobanOption::SokobanOption(ArduinoNvs *nvs) : _nvs(nvs) {}

std::string SokobanOption::getTitle() {
    return ">Sokoban";
}

std::string SokobanOption::getDescription(const StackPage &stackPage) {
    return "";
}

// ---------------------------------------------------------------- buttons

void SokobanOption::onNextButtonPressed() {
    if (!_active) return;
    if (_showHelp) { _showHelp = false; return; }
    if (_won) { nextLevel(); return; }
    tryMove(DIR_RIGHT);
}

void SokobanOption::onPrevButtonPressed() {
    if (!_active) return;
    if (_showHelp) { _showHelp = false; return; }
    if (_won) { loadLevel(_level); return; }   // replay the solved level
    tryMove(DIR_LEFT);
}

bool SokobanOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        _active = true;
        _showHelp = true;
        loadProgress();
        if (!_started) loadLevel(_level);
        return true;
    }

    if (_showHelp) {
        _showHelp = false;
        return false;
    }

    if (_won) {
        nextLevel();
        return false;
    }

    tryMove(DIR_UP);
    return false;
}

void SokobanOption::onBackButtonPressed() {
    _active = false;
}

bool SokobanOption::onPrevNextPressed() {
    if (!isRunning()) return false;
    return tryMove(DIR_DOWN);
}

bool SokobanOption::onSelectChord(uint8_t chord) {
    if (!isRunning()) return false;

    if (chord == CHORD_UNDO) {
        return undo();
    }

    if (chord == CHORD_RESTART) {
        if (_histLen == 0 && _moves == 0) {
            // Already at start: move to the next level.
            nextLevel();
        } else {
            loadLevel(_level);
        }
        return true;
    }

    return false;
}

bool SokobanOption::isRunning() {
    return _active && _started && !_showHelp && !_won;
}

bool SokobanOption::isActive() {
    return _active;
}

// ------------------------------------------------------------- progression

void SokobanOption::loadProgress() {
    if (_progLoaded) return;
    int32_t lvl = 0;
    if (_nvs) lvl = _nvs->getInt(NVS_LEVEL_KEY, 0);
    if (lvl < 0 || lvl >= SOKOBAN_LEVEL_COUNT) lvl = 0;
    _level = static_cast<uint8_t>(lvl);
    _progLoaded = true;
}

void SokobanOption::saveProgress() {
    if (_nvs) _nvs->setInt(NVS_LEVEL_KEY, static_cast<int32_t>(_level));
}

void SokobanOption::nextLevel() {
    int next = static_cast<int>(_level) + 1;
    if (next >= SOKOBAN_LEVEL_COUNT) next = 0;
    _level = static_cast<uint8_t>(next);
    saveProgress();
    loadLevel(_level);
}

// ------------------------------------------------------------------ level

void SokobanOption::loadLevel(int level) {
    if (level < 0 || level >= SOKOBAN_LEVEL_COUNT) level = 0;
    _level = static_cast<uint8_t>(level);

    memset(_grid, 0, sizeof(_grid));
    _histLen = 0;
    _moves = 0;
    _pushes = 0;
    _won = false;
    _started = true;
    _px = 1;
    _py = 1;

    const char *s = SOKOBAN_LEVELS[level];
    int r = 0, c = 0, maxC = 0;

    for (; *s != '\0'; s++) {
        const char ch = *s;
        if (ch == '|') {
            if (c > maxC) maxC = c;
            r++;
            c = 0;
            continue;
        }
        if (r < MAX_H && c < MAX_W) {
            switch (ch) {
                case '#': _grid[r][c] = CELL_WALL; break;
                case '.': _grid[r][c] = CELL_GOAL; break;
                case '$': _grid[r][c] = CELL_BOX; break;
                case '*': _grid[r][c] = CELL_BOX | CELL_GOAL; break;
                case '@': _px = static_cast<uint8_t>(c); _py = static_cast<uint8_t>(r); break;
                case '+': _px = static_cast<uint8_t>(c); _py = static_cast<uint8_t>(r); _grid[r][c] = CELL_GOAL; break;
                default: break;
            }
        }
        c++;
    }
    if (c > maxC) maxC = c;

    _w = static_cast<uint8_t>(maxC > MAX_W ? MAX_W : maxC);
    _h = static_cast<uint8_t>((r + 1) > MAX_H ? MAX_H : (r + 1));

    // A level could theoretically start already solved (should not happen).
    _won = checkWon();
}

bool SokobanOption::checkWon() const {
    int goals = 0;
    for (int r = 0; r < _h; r++) {
        for (int c = 0; c < _w; c++) {
            if (_grid[r][c] & CELL_GOAL) {
                goals++;
                if (!(_grid[r][c] & CELL_BOX)) return false;
            }
        }
    }
    return goals > 0;
}

// ------------------------------------------------------------- mouvements

bool SokobanOption::tryMove(Dir dir) {
    if (!isRunning()) return false;

    const int dx = dirDx(dir);
    const int dy = dirDy(dir);
    const int nx = static_cast<int>(_px) + dx;
    const int ny = static_cast<int>(_py) + dy;

    if (nx < 0 || ny < 0 || nx >= _w || ny >= _h) return false;
    if (_grid[ny][nx] & CELL_WALL) return false;

    bool pushed = false;
    if (_grid[ny][nx] & CELL_BOX) {
        const int bx = nx + dx;
        const int by = ny + dy;
        if (bx < 0 || by < 0 || bx >= _w || by >= _h) return false;
        if (_grid[by][bx] & (CELL_WALL | CELL_BOX)) return false;

        _grid[ny][nx] &= static_cast<uint8_t>(~CELL_BOX);
        _grid[by][bx] |= CELL_BOX;
        pushed = true;
        _pushes++;
    }

    _px = static_cast<uint8_t>(nx);
    _py = static_cast<uint8_t>(ny);
    _moves++;

    // History (oldest entries are dropped when it is full)
    if (_histLen >= HIST_MAX) {
        memmove(_hist, _hist + 1, HIST_MAX - 1);
        _histLen = HIST_MAX - 1;
    }
    _hist[_histLen++] = static_cast<uint8_t>(dir | (pushed ? 4 : 0));

    if (checkWon()) {
        _won = true;
        // Next launch will resume at the following level.
        const int next = (static_cast<int>(_level) + 1 >= SOKOBAN_LEVEL_COUNT) ? 0 : _level + 1;
        if (_nvs) _nvs->setInt(NVS_LEVEL_KEY, static_cast<int32_t>(next));
    }
    return true;
}

bool SokobanOption::undo() {
    if (_histLen == 0) return false;

    const uint8_t entry = _hist[--_histLen];
    const uint8_t dir = entry & 3;
    const bool pushed = (entry & 4) != 0;
    const int dx = dirDx(dir);
    const int dy = dirDy(dir);

    if (pushed) {
        // The box is now in front of the player: put it back under him.
        const int bx = static_cast<int>(_px) + dx;
        const int by = static_cast<int>(_py) + dy;
        _grid[by][bx] &= static_cast<uint8_t>(~CELL_BOX);
        _grid[_py][_px] |= CELL_BOX;
        if (_pushes > 0) _pushes--;
    }

    _px = static_cast<uint8_t>(static_cast<int>(_px) - dx);
    _py = static_cast<uint8_t>(static_cast<int>(_py) - dy);
    if (_moves > 0) _moves--;
    return true;
}

// ----------------------------------------------------------------- drawing

bool SokobanOption::wallVisible(int r, int c) const {
    // A wall is only drawn if it touches (8 neighbors) a non-wall cell:
    // avoids large useless black masses outside the room.
    for (int dr = -1; dr <= 1; dr++) {
        for (int dc = -1; dc <= 1; dc++) {
            const int rr = r + dr;
            const int cc = c + dc;
            if (rr < 0 || cc < 0 || rr >= _h || cc >= _w) continue;
            if (!(_grid[rr][cc] & CELL_WALL)) return true;
        }
    }
    return false;
}

void SokobanOption::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {
    if (_active) {
        if (_showHelp) {
            drawHelp(display);
        } else {
            drawGame(display);
        }
    } else {
        drawPreview(display, x, y, fg);
    }
}

void SokobanOption::drawHelp(Adafruit_GFX *display) {
    static const HelpRow ROWS_HELP[] = {
        { "P", "Move left" },
        { "N", "Move right" },
        { "S", "Move up" },
        { "P+N", "Move down" },
        { "P+S", "Undo" },
        { "N+S", "Restart (2x: skip)" },
        { "B", "Quit" }
    };
    HelpScreen::draw(display, "SOKOBAN", "Push, don't pull.", ROWS_HELP,
                     static_cast<int>(sizeof(ROWS_HELP) / sizeof(ROWS_HELP[0])));
}

void SokobanOption::drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg) {
    loadProgress();
    char buf[32];
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    display->setTextColor(fg);
    display->setTextWrap(false);

    snprintf(buf, sizeof(buf), "Level %d / %d", static_cast<int>(_level) + 1, SOKOBAN_LEVEL_COUNT);
    printCentered(display, buf, 100, y + 40);
    printCentered(display, (_started && !_won) ? "Select: continue" : "Select: play", 100, y + 60);

}

// 16x16 worker sprites, one per facing direction and pose. Indexed by
// [Dir][pushed]: pushed 0 = idle, 1 = pushing. Dir order matches the Dir enum:
// 0 = UP (seen from behind), 1 = RIGHT, 2 = DOWN (facing the viewer), 3 = LEFT.
// Bit 15 of each 16-bit row is the leftmost pixel; 0 bits stay white.
static const uint16_t kWorkerSprites[4][2][16] = {
    // DIR_UP (back)
    {
        // back-idle
        {
            0x07F0, 0x0FF8, 0x0FF8, 0x0FF8, 0x17E4, 0x13E4, 0x0808, 0x07F0,
            0x180C, 0x2002, 0x2002, 0x27F2, 0x380E, 0x07F0, 0x0F78, 0x0F78,
        },
        // back-push
        {
            0x07F0, 0x0FF8, 0x0FF8, 0x0FF8, 0x17E4, 0x13E4, 0x0808, 0x07F0,
            0x180C, 0x2002, 0x2002, 0x1FFC, 0x0410, 0x07F0, 0x0F78, 0x0F78,
        },
    },
    // DIR_RIGHT
    {
        // right-idle
        {
            0x07F0, 0x0FFC, 0x1FFC, 0x1E08, 0x1A48, 0x1848, 0x0810, 0x07E0,
            0x0820, 0x0A20, 0x0A20, 0x0BE0, 0x0E20, 0x07E0, 0x0380, 0x03C0,
        },
        // right-push
        {
            0x07F0, 0x0FFC, 0x1FFC, 0x1E08, 0x1A48, 0x1848, 0x0810, 0x07E0,
            0x0820, 0x09FC, 0x0914, 0x0FFC, 0x0820, 0x07E0, 0x0380, 0x03C0,
        },
    },
    // DIR_DOWN (face)
    {
        // face-idle
        {
            0x07F0, 0x0FF8, 0x0FF8, 0x0C18, 0x1224, 0x1224, 0x0808, 0x07F0,
            0x180C, 0x2002, 0x2002, 0x27F2, 0x380E, 0x07F0, 0x0F78, 0x0F78,
        },
        // face-push
        {
            0x07F0, 0x0FF8, 0x0FF8, 0x0C18, 0x1224, 0x1224, 0x0808, 0x07F0,
            0x180C, 0x3C1E, 0x2412, 0x27F2, 0x3C1E, 0x07F0, 0x0F78, 0x0F78,
        },
    },
    // DIR_LEFT
    {
        // left-idle
        {
            0x0FE0, 0x3FF0, 0x3FF8, 0x1078, 0x1258, 0x1218, 0x0810, 0x07E0,
            0x0410, 0x0450, 0x0450, 0x07D0, 0x0470, 0x07E0, 0x01C0, 0x03C0,
        },
        // left-push
        {
            0x0FE0, 0x3FF0, 0x3FF8, 0x1078, 0x1258, 0x1218, 0x0810, 0x07E0,
            0x0410, 0x3F90, 0x2890, 0x3FF0, 0x0410, 0x07E0, 0x01C0, 0x03C0,
        },
    },
};

// Worker figure drawn from the directional sprite above, scaled to the cell
// size (1:1 at the usual 16-18px cells). The facing direction and whether the
// last move pushed a box come from the move history. A white halo keeps the
// figure readable when standing on a goal cell.
void SokobanOption::drawPlayer(Adafruit_GFX *display, int16_t mx, int16_t my, int cs) {
    const int s = (cs / 16 < 1) ? 1 : (cs / 16);  // pixel scale
    const int size = 16 * s;
    const int x0 = mx - size / 2;
    const int y0 = my - size / 2;

    // White halo so the figure stays readable on goal cells
    display->fillRect(x0, y0, size, size, themeBg());

    // Facing direction + pushing pose from the most recent move (dir | pushed<<2).
    uint8_t dir = DIR_DOWN; // default: facing the viewer
    uint8_t pushed = 0;
    if (_histLen > 0) {
        dir = _hist[_histLen - 1] & 3;
        pushed = (_hist[_histLen - 1] >> 2) & 1;
    }

    for (int r = 0; r < 16; r++) {
        const uint16_t row = kWorkerSprites[dir][pushed][r];
        for (int c = 0; c < 16; c++) {
            if (row & (0x8000 >> c)) {
                display->fillRect(x0 + c * s, y0 + r * s, s, s, themeFg());
            }
        }
    }
}

void SokobanOption::drawGame(Adafruit_GFX *display) {
    char buf[32];

    display->fillScreen(themeBg());
    display->setTextWrap(false);

    // --- Top banner (fixed black background, white text) ---
    display->fillRect(0, 0, SCREEN_W, HEADER_H, GAME_BANNER_BG);
    display->setTextColor(GAME_BANNER_FG);
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
    display->setCursor(22, 15); // x=22: leave the FastWave badge zone (2..19) clear
    snprintf(buf, sizeof(buf), "SOKOBAN %d/%d", static_cast<int>(_level) + 1, SOKOBAN_LEVEL_COUNT);
    display->print(buf);

    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
    snprintf(buf, sizeof(buf), "M:%u P:%u", static_cast<unsigned>(_moves), static_cast<unsigned>(_pushes));
    int16_t x1, y1;
    uint16_t tw, th;
    display->getTextBounds(buf, 0, 0, &x1, &y1, &tw, &th);
    display->setCursor(SCREEN_W - static_cast<int16_t>(tw) - 6, 14);
    display->print(buf);

    if (_w == 0 || _h == 0) return;

    // --- Cell size adapted to the level ---
    int cs = (SCREEN_W - 4) / _w;
    const int csH = (SCREEN_H - HEADER_H - 4) / _h;
    if (csH < cs) cs = csH;
    if (cs > 18) cs = 18;
    if (cs < 8) cs = 8;

    const int boardW = cs * _w;
    const int boardH = cs * _h;
    const int ox = (SCREEN_W - boardW) / 2;
    const int oy = HEADER_H + (SCREEN_H - HEADER_H - boardH) / 2;

    for (int r = 0; r < _h; r++) {
        for (int c = 0; c < _w; c++) {
            const uint8_t cell = _grid[r][c];
            const int16_t cx = static_cast<int16_t>(ox + c * cs);
            const int16_t cy = static_cast<int16_t>(oy + r * cs);
            const int16_t mx = static_cast<int16_t>(cx + cs / 2);
            const int16_t my = static_cast<int16_t>(cy + cs / 2);

            if (cell & CELL_WALL) {
                if (wallVisible(r, c)) {
                    display->fillRect(cx, cy, cs, cs, themeFg());
                    // small white mortar line for a "brick" effect
                    display->drawFastHLine(cx + 1, my, cs - 2, themeBg());
                    display->drawPixel(mx, cy + 1, themeBg());
                    display->drawPixel(cx + cs / 4, my + cs / 4, themeBg());
                }
                continue;
            }

            const bool goal = (cell & CELL_GOAL) != 0;
            const bool box  = (cell & CELL_BOX) != 0;

            if (box) {
                if (goal) {
                    // Box on a goal: filled, white cross
                    display->fillRect(cx + 1, cy + 1, cs - 2, cs - 2, themeFg());
                    display->drawLine(cx + 3, cy + 3, cx + cs - 4, cy + cs - 4, themeBg());
                    display->drawLine(cx + cs - 4, cy + 3, cx + 3, cy + cs - 4, themeBg());
                } else {
                    // Box: double frame and black cross
                    display->drawRect(cx + 1, cy + 1, cs - 2, cs - 2, themeFg());
                    display->drawRect(cx + 2, cy + 2, cs - 4, cs - 4, themeFg());
                    display->drawLine(cx + 3, cy + 3, cx + cs - 4, cy + cs - 4, themeFg());
                    display->drawLine(cx + cs - 4, cy + 3, cx + 3, cy + cs - 4, themeFg());
                }
            } else if (goal) {
                // Goal: small diamond / dot
                const int rad = cs / 5 < 2 ? 2 : cs / 5;
                display->fillCircle(mx, my, rad, themeFg());
                display->fillCircle(mx, my, rad - 1 > 0 ? rad - 1 : 0, themeBg());
                display->drawPixel(mx, my, themeFg());
            }
        }
    }

    // --- Player ---
    {
        const int16_t mx = static_cast<int16_t>(ox + _px * cs + cs / 2);
        const int16_t my = static_cast<int16_t>(oy + _py * cs + cs / 2);
        drawPlayer(display, mx, my, cs);
    }

    // --- Level solved ---
    if (_won) {
        constexpr int bw = 150;
        constexpr int bh = 66;
        const int bx = (SCREEN_W - bw) / 2;
        const int by = (SCREEN_H - bh) / 2;
        const int cx = SCREEN_W / 2;
        const bool last = (static_cast<int>(_level) + 1 >= SOKOBAN_LEVEL_COUNT);

        display->fillRect(bx, by, bw, bh, themeBg());
        display->drawRect(bx, by, bw, bh, themeFg());
        display->drawRect(bx + 1, by + 1, bw - 2, bh - 2, themeFg());
        display->setTextColor(themeFg());
        display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
        printCentered(display, last ? "ALL SOLVED !" : "SOLVED !", cx, by + 22);
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        printCentered(display, last ? "Select: restart at 1" : "Select: next level", cx, by + 40);
        printCentered(display, "Prev: replay", cx, by + 51 +5);
    }
}
