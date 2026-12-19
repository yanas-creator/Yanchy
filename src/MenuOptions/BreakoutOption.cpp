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
#include <esp_system.h>
#include <GxEPD2_BW.h>
#include <stdio.h>
#include "BreakoutOption.h"
#include "HelpScreen.h"
#include "GreyStyle.h"
#include "resources.h"

namespace {
    constexpr int HEADER_H     = 26;  // top banner height (black strip, white text)
    constexpr int COURT_LEFT   = BreakoutOption::COURT_MARGIN;
    constexpr int COURT_RIGHT  = BreakoutOption::SCREEN_W - BreakoutOption::COURT_MARGIN;
    constexpr int COURT_TOP    = HEADER_H + 2;  // court starts below the banner
    constexpr int COURT_BOTTOM = BreakoutOption::SCREEN_H - 3;

    constexpr int PADDLE_Y = COURT_BOTTOM - BreakoutOption::PADDLE_H - 1;
    constexpr int BALL_HALF = BreakoutOption::BALL_SIZE / 2;

    // Brick area
    constexpr int BRICK_AREA_TOP = COURT_TOP + 4;
    constexpr int BRICK_W =
        (COURT_RIGHT - COURT_LEFT - BreakoutOption::BRICK_GAP * (BreakoutOption::BRICK_COLS - 1))
        / BreakoutOption::BRICK_COLS;
    constexpr int BRICK_H = 8;
    constexpr int BRICK_AREA_LEFT = COURT_LEFT +
        ((COURT_RIGHT - COURT_LEFT) -
         (BreakoutOption::BRICK_COLS * BRICK_W +
          (BreakoutOption::BRICK_COLS - 1) * BreakoutOption::BRICK_GAP)) / 2;

    inline int clamp(int v, int lo, int hi) {
        if (v < lo) return lo;
        if (v > hi) return hi;
        return v;
    }

    inline void printCentered(Adafruit_GFX *d, const char *s, int16_t cx, int16_t baseline) {
        int16_t x1, y1;
        uint16_t w, h;
        d->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
        d->setCursor(static_cast<int16_t>(cx - static_cast<int16_t>(w / 2)), baseline);
        d->print(s);
    }

    // Geometry shared by the ball and bullet brick tests: which grid cell is
    // (bx,by) in, and is the point really inside a brick (not in the gap).
    inline bool brickCell(int bx, int by, int &col, int &row) {
        if (by < BRICK_AREA_TOP || by > BRICK_AREA_TOP + BreakoutOption::BRICK_ROWS * (BRICK_H + BreakoutOption::BRICK_GAP)) return false;
        if (bx < BRICK_AREA_LEFT || bx >= BRICK_AREA_LEFT + BreakoutOption::BRICK_COLS * (BRICK_W + BreakoutOption::BRICK_GAP)) return false;
        col = (bx - BRICK_AREA_LEFT) / (BRICK_W + BreakoutOption::BRICK_GAP);
        row = (by - BRICK_AREA_TOP) / (BRICK_H + BreakoutOption::BRICK_GAP);
        if (col < 0 || col >= BreakoutOption::BRICK_COLS || row < 0 || row >= BreakoutOption::BRICK_ROWS) return false;
        const int localX = (bx - BRICK_AREA_LEFT) % (BRICK_W + BreakoutOption::BRICK_GAP);
        const int localY = (by - BRICK_AREA_TOP) % (BRICK_H + BreakoutOption::BRICK_GAP);
        if (localX >= BRICK_W || localY >= BRICK_H) return false;
        return true;
    }
}

uint8_t  BreakoutOption::_bricks[BRICK_ROWS] = {0};
uint8_t  BreakoutOption::_brickTough[BRICK_ROWS] = {0};
uint8_t  BreakoutOption::_brickDamaged[BRICK_ROWS] = {0};
uint8_t  BreakoutOption::_brickBonus[BRICK_ROWS][BRICK_COLS] = {{0}};
int16_t  BreakoutOption::_paddleX = 100;
int16_t  BreakoutOption::_ballX[MAX_BALLS] = {100, 0, 0, 0};
int16_t  BreakoutOption::_ballY[MAX_BALLS] = {100, 0, 0, 0};
int8_t   BreakoutOption::_ballVX[MAX_BALLS] = {0, 0, 0, 0};
int8_t   BreakoutOption::_ballVY[MAX_BALLS] = {0, 0, 0, 0};
uint8_t  BreakoutOption::_ballCount = 0;
int16_t  BreakoutOption::_bulletX[MAX_BULLETS] = {0};
int16_t  BreakoutOption::_bulletY[MAX_BULLETS] = {0};
bool     BreakoutOption::_bulletAlive[MAX_BULLETS] = {false};
uint8_t  BreakoutOption::_fireCooldown = 0;
int16_t  BreakoutOption::_pickupX[MAX_PICKUPS] = {0};
int16_t  BreakoutOption::_pickupY[MAX_PICKUPS] = {0};
uint8_t  BreakoutOption::_pickupType[MAX_PICKUPS] = {0};
uint8_t  BreakoutOption::_pickupCount = 0;
uint16_t BreakoutOption::_score = 0;
uint8_t  BreakoutOption::_lives = START_LIVES;
uint8_t  BreakoutOption::_bricksLeft = 0;
bool     BreakoutOption::_started = false;
bool     BreakoutOption::_over = false;
bool     BreakoutOption::_won = false;
bool     BreakoutOption::_active = false;
bool BreakoutOption::_showHelp = false;
bool     BreakoutOption::_waiting = false;
uint16_t BreakoutOption::_wideUntil = 0;
uint16_t BreakoutOption::_fireUntil = 0;

BreakoutOption::BreakoutOption() {}

std::string BreakoutOption::getTitle() {
    return ">Breakout";
}

std::string BreakoutOption::getDescription(const StackPage &stackPage) {
    return "";
}

void BreakoutOption::onNextButtonPressed() {
    if (_active && _showHelp) { _showHelp = false; return; }
    if (!_active || _over || _waiting) return;
    movePaddle(+PADDLE_STEP);
}

void BreakoutOption::onPrevButtonPressed() {
    if (_active && _showHelp) { _showHelp = false; return; }
    if (!_active || _over || _waiting) return;
    movePaddle(-PADDLE_STEP);
}

bool BreakoutOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        _active = true;
        _showHelp = true;
        if (!_started) newGame();
        return true;
    }

    if (_showHelp) {
        _showHelp = false;
        return false;
    }

    if (_over) {
        newGame();
        return false;
    }

    if (_waiting) {
        serve();
        _waiting = false;
        return false;
    }

    return false;
}

void BreakoutOption::onBackButtonPressed() {
    _active = false;
}

void BreakoutOption::newGame() {
    const uint8_t full = static_cast<uint8_t>((1u << BRICK_COLS) - 1u);
    for (int r = 0; r < BRICK_ROWS; r++) {
        _bricks[r] = full;
        _brickDamaged[r] = 0;
        uint8_t toughRow = 0;
        for (int c = 0; c < BRICK_COLS; c++) {
            // ~25% of bricks hide a power-up; type uniform among the three.
            uint8_t t = PU_NONE;
            if ((esp_random() & 0xFF) < 64) { // ~25%
                t = static_cast<uint8_t>(PU_WIDE + (esp_random() % 3));
            }
            _brickBonus[r][c] = t;
            // ~25% of bricks are tough (grey, need 2 hits); drawn dithered.
            if ((esp_random() & 0xFF) < 64) { // ~25%
                toughRow |= static_cast<uint8_t>(1u << c);
            }
        }
        _brickTough[r] = toughRow;
    }
    _bricksLeft = static_cast<uint8_t>(BRICK_COLS * BRICK_ROWS);
    _score = 0;
    _lives = START_LIVES;
    _paddleX = SCREEN_W / 2;
    _over = false;
    _won = false;
    _started = true;
    _waiting = true;
    _ballCount = 1;
    _ballX[0] = _paddleX;
    _ballY[0] = PADDLE_Y - BALL_HALF - 2;
    _ballVX[0] = 0;
    _ballVY[0] = 0;
    _pickupCount = 0;
    _fireCooldown = 0;
    _wideUntil = 0;
    _fireUntil = 0;
    for (int i = 0; i < MAX_BULLETS; i++) _bulletAlive[i] = false;
}

void BreakoutOption::serve() {
    _ballCount = 1;
    _ballX[0] = _paddleX;
    _ballY[0] = PADDLE_Y - BALL_HALF - 2;
    int vx = 2 + static_cast<int>(esp_random() % 3); // 2..4
    if (esp_random() & 1) vx = -vx;
    _ballVX[0] = static_cast<int8_t>(vx);
    _ballVY[0] = static_cast<int8_t>(-BALL_SPEED);
}

int BreakoutOption::paddleHalf() const {
    const int w = (_wideUntil > 0) ? PADDLE_W * WIDE_MULT : PADDLE_W;
    return w / 2;
}

void BreakoutOption::movePaddle(int dx) {
    const int half = paddleHalf();
    _paddleX = static_cast<int16_t>(
        clamp(_paddleX + dx, COURT_LEFT + half, COURT_RIGHT - half));
}

// Destroy the brick at (bx,by) if present: remove it, score, drop any hidden
// power-up as a falling pickup, win check. No ball bounce — bullets use this
// directly. Returns true if a brick was destroyed.
bool BreakoutOption::destroyBrick(int bx, int by) {
    int col, row;
    if (!brickCell(bx, by, col, row)) return false;
    if ((_bricks[row] & (1u << col)) == 0) return false;

    const bool tough   = (_brickTough[row]   & (1u << col)) != 0;
    const bool damaged = (_brickDamaged[row] & (1u << col)) != 0;

    // A tough (grey) brick that has not been hit yet is only *damaged* by this
    // hit: it turns cracked but survives, and needs a second hit to break.
    if (tough && !damaged) {
        _brickDamaged[row] = static_cast<uint8_t>(_brickDamaged[row] | (1u << col));
        return true; // collision registered (ball bounces / bullet dies), not destroyed
    }

    _bricks[row] = static_cast<uint8_t>(_bricks[row] & ~(1u << col));
    _brickDamaged[row] = static_cast<uint8_t>(_brickDamaged[row] & ~(1u << col));
    if (_bricksLeft > 0) _bricksLeft--;
    _score += static_cast<uint16_t>(10 * (BRICK_ROWS - row)); // higher rows = more points

    // A brick hiding a power-up drops a falling pickup of the matching shape.
    const uint8_t bonus = _brickBonus[row][col];
    if (bonus != PU_NONE) {
        const int brickLeft = BRICK_AREA_LEFT + col * (BRICK_W + BRICK_GAP);
        const int brickTop  = BRICK_AREA_TOP  + row * (BRICK_H + BRICK_GAP);
        spawnPickup(static_cast<int16_t>(brickLeft + BRICK_W / 2),
                    static_cast<int16_t>(brickTop + BRICK_H / 2),
                    static_cast<PowerUp>(bonus));
    }

    if (_bricksLeft == 0) {
        _won = true;
        _over = true;
        _ballVX[0] = 0;
        _ballVY[0] = 0;
    }
    return true;
}

// Ball hits a brick: destroy it, then bounce ball b off it (favor the
// penetration axis). Returns true if a brick was destroyed.
bool BreakoutOption::hitBrickAt(int bx, int by, int b) {
    int col, row;
    if (!brickCell(bx, by, col, row)) return false;
    if (!destroyBrick(bx, by)) return false;

    const int brickLeft   = BRICK_AREA_LEFT + col * (BRICK_W + BRICK_GAP);
    const int brickTop    = BRICK_AREA_TOP  + row * (BRICK_H + BRICK_GAP);
    const int brickRight  = brickLeft + BRICK_W;
    const int brickBottom = brickTop + BRICK_H;

    const int distL = abs(bx - brickLeft);
    const int distR = abs(bx - brickRight);
    const int distT = abs(by - brickTop);
    const int distB = abs(by - brickBottom);
    const int minH = distL < distR ? distL : distR;
    const int minV = distT < distB ? distT : distB;

    if (minH < minV) {
        _ballVX[b] = static_cast<int8_t>(-_ballVX[b]);
        _ballX[b] = static_cast<int16_t>(distL < distR ? brickLeft - BALL_HALF : brickRight + BALL_HALF);
    } else {
        _ballVY[b] = static_cast<int8_t>(-_ballVY[b]);
        _ballY[b] = static_cast<int16_t>(distT < distB ? brickTop - BALL_HALF : brickBottom + BALL_HALF);
    }
    return true;
}

void BreakoutOption::updateBall() {
    const int halfPad = paddleHalf();
    for (int b = 0; b < _ballCount; ) {
        int leftX = abs(static_cast<int>(_ballVX[b]));
        int leftY = abs(static_cast<int>(_ballVY[b]));
        bool lost = false;

        while (leftX > 0 || leftY > 0) {
            const int sx = (_ballVX[b] > 0) - (_ballVX[b] < 0);
            const int sy = (_ballVY[b] > 0) - (_ballVY[b] < 0);

            if (leftX > 0) { _ballX[b] = static_cast<int16_t>(_ballX[b] + sx); leftX--; }
            if (leftY > 0) { _ballY[b] = static_cast<int16_t>(_ballY[b] + sy); leftY--; }

            // Walls
            if (_ballX[b] - BALL_HALF <= COURT_LEFT) {
                _ballX[b] = static_cast<int16_t>(COURT_LEFT + BALL_HALF);
                _ballVX[b] = static_cast<int8_t>(abs(static_cast<int>(_ballVX[b])));
            } else if (_ballX[b] + BALL_HALF >= COURT_RIGHT) {
                _ballX[b] = static_cast<int16_t>(COURT_RIGHT - BALL_HALF);
                _ballVX[b] = static_cast<int8_t>(-abs(static_cast<int>(_ballVX[b])));
            }
            if (_ballY[b] - BALL_HALF <= COURT_TOP) {
                _ballY[b] = static_cast<int16_t>(COURT_TOP + BALL_HALF);
                _ballVY[b] = static_cast<int8_t>(abs(static_cast<int>(_ballVY[b])));
            }

            // Bricks (center test)
            if (hitBrickAt(_ballX[b], _ballY[b], b)) {
                if (_over) return;
            }

            // Paddle
            if (_ballVY[b] > 0 &&
                _ballY[b] + BALL_HALF >= PADDLE_Y &&
                _ballY[b] - BALL_HALF <= PADDLE_Y + PADDLE_H &&
                _ballX[b] >= _paddleX - halfPad && _ballX[b] <= _paddleX + halfPad) {
                _ballY[b] = static_cast<int16_t>(PADDLE_Y - BALL_HALF);
                _ballVY[b] = static_cast<int8_t>(-abs(static_cast<int>(_ballVY[b])));
                const int offset = _ballX[b] - _paddleX;
                _ballVX[b] = static_cast<int8_t>(clamp(_ballVX[b] + offset / 6, -8, 8));
                if (_ballVX[b] == 0) _ballVX[b] = (esp_random() & 1) ? 2 : -2;
            }

            // Ball lost
            if (_ballY[b] > COURT_BOTTOM) { lost = true; break; }
        }

        if (lost) {
            // Remove this ball (swap with the last active one).
            _ballCount--;
            if (b < _ballCount) {
                _ballX[b] = _ballX[_ballCount]; _ballY[b] = _ballY[_ballCount];
                _ballVX[b] = _ballVX[_ballCount]; _ballVY[b] = _ballVY[_ballCount];
            }
            if (_ballCount == 0) {
                // All balls gone -> lose a life, clear timed power-ups, wait to serve.
                if (_lives > 0) _lives--;
                _wideUntil = 0;
                _fireUntil = 0;
                _fireCooldown = 0;
                _pickupCount = 0;
                for (int i = 0; i < MAX_BULLETS; i++) _bulletAlive[i] = false;
                if (_lives == 0) {
                    _over = true;
                    _won = false;
                    _ballCount = 1;
                    _ballX[0] = _paddleX; _ballY[0] = PADDLE_Y - BALL_HALF - 2;
                    _ballVX[0] = 0; _ballVY[0] = 0;
                } else {
                    _waiting = true;
                    _ballCount = 1;
                    _ballX[0] = _paddleX; _ballY[0] = PADDLE_Y - BALL_HALF - 2;
                    _ballVX[0] = 0; _ballVY[0] = 0;
                }
                return;
            }
            // else: re-process the ball swapped into slot b (do not advance b)
        } else {
            b++;
        }
    }
}

// Continuous fire: fire a bullet straight up from the paddle centre on cooldown.
void BreakoutOption::fireBullet() {
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (!_bulletAlive[i]) {
            _bulletAlive[i] = true;
            _bulletX[i] = _paddleX; // fire from the paddle centre
            _bulletY[i] = static_cast<int16_t>(PADDLE_Y - BALL_HALF - 1);
            return;
        }
    }
}

// Bullets travel straight up; destroy the first brick they reach, die at the top.
void BreakoutOption::updateBullets() {
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (!_bulletAlive[i]) continue;
        _bulletY[i] = static_cast<int16_t>(_bulletY[i] - 4); // bullet speed
        if (_bulletY[i] + 2 <= COURT_TOP) { _bulletAlive[i] = false; continue; }
        if (destroyBrick(_bulletX[i], _bulletY[i])) _bulletAlive[i] = false;
    }
}

// Falling power-ups: drop each tick, catch on the paddle -> apply, miss -> lost.
void BreakoutOption::updatePickups() {
    const int halfPad = paddleHalf();
    for (int p = 0; p < _pickupCount; ) {
        _pickupY[p] = static_cast<int16_t>(_pickupY[p] + 3); // fall speed
        const bool caught = (_pickupY[p] + 4 >= PADDLE_Y &&
                            _pickupY[p] - 4 <= PADDLE_Y + PADDLE_H &&
                            _pickupX[p] >= _paddleX - halfPad &&
                            _pickupX[p] <= _paddleX + halfPad);
        const bool missed = (_pickupY[p] > COURT_BOTTOM);
        if (caught) applyPowerUp(static_cast<PowerUp>(_pickupType[p]));
        if (caught || missed) {
            _pickupCount--;
            if (p < _pickupCount) {
                _pickupX[p] = _pickupX[_pickupCount];
                _pickupY[p] = _pickupY[_pickupCount];
                _pickupType[p] = _pickupType[_pickupCount];
            }
        } else {
            p++;
        }
    }
}

void BreakoutOption::spawnPickup(int16_t x, int16_t y, PowerUp type) {
    if (_pickupCount >= MAX_PICKUPS) return; // screen full, drop it
    _pickupX[_pickupCount] = x;
    _pickupY[_pickupCount] = y;
    _pickupType[_pickupCount] = static_cast<uint8_t>(type);
    _pickupCount++;
}

void BreakoutOption::applyPowerUp(PowerUp type) {
    switch (type) {
        case PU_WIDE:
            _wideUntil = POWER_TICKS;
            movePaddle(0); // re-clamp the wider paddle into the court
            break;
        case PU_FIRE:
            _fireUntil = POWER_TICKS;
            _fireCooldown = 0;
            break;
        case PU_MULTI:
            splitBalls();
            break;
        default:
            break;
    }
}

// Multi-ball: clone the first active ball into up to MAX_BALLS-1 extra balls
// with a spread of directions, all heading up into the bricks.
void BreakoutOption::splitBalls() {
    if (_ballCount == 0) return;
    const int16_t sx = _ballX[0], sy = _ballY[0];
    const int8_t svx = _ballVX[0];
    const int8_t spreadsX[] = {0, 3, -3};
    for (int k = 0; k < 3 && _ballCount < MAX_BALLS; k++) {
        _ballX[_ballCount] = sx;
        _ballY[_ballCount] = sy;
        int8_t vx = static_cast<int8_t>(clamp(svx + spreadsX[k], -8, 8));
        if (vx == 0) vx = 2;
        _ballVX[_ballCount] = vx;
        _ballVY[_ballCount] = static_cast<int8_t>(-abs(static_cast<int>(_ballVY[0])));
        _ballCount++;
    }
}

bool BreakoutOption::isRunning() {
    return _active && _started && !_showHelp && !_over && !_waiting;
}

bool BreakoutOption::isActive() {
    return _active;
}

bool BreakoutOption::tick(uint32_t /*elapsedMs*/) {
    if (!isRunning()) return false;
    // Timed power-up countdowns.
    if (_wideUntil > 0) _wideUntil--;
    if (_fireUntil > 0) {
        _fireUntil--;
        if (_fireCooldown > 0) {
            _fireCooldown--;
        } else {
            fireBullet();
            _fireCooldown = FIRE_INTERVAL;
        }
    }
    updateBall();
    updateBullets();
    updatePickups();
    return true;
}

void BreakoutOption::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {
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

void BreakoutOption::drawHelp(Adafruit_GFX *display) {
    static const HelpRow ROWS_HELP[] = {
        { "P/N", "Paddle L/R" },
        { "S", "Serve / new game" },
        { "B", "Quit" },
        { "Rect", "Wide paddle" },
        { "Tri", "Rapid fire" },
        { "Circ", "Multi-ball" },
        { "Grey", "2 hits!" }
    };
    HelpScreen::draw(display, "BREAKOUT", "Break bricks, catch shapes", ROWS_HELP,
                     static_cast<int>(sizeof(ROWS_HELP) / sizeof(ROWS_HELP[0])));
}

void BreakoutOption::drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg) {
    char buf[32];
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    display->setTextColor(fg);
    display->setTextWrap(false);

    if (_started && !_over) {
        snprintf(buf, sizeof(buf), "Score %u  Lives %u", _score, _lives);
        printCentered(display, buf, 100, y + 40);
        printCentered(display, "Select: continue", 100, y + 60);
    } else {
        printCentered(display, "Select: play", 100, y + 60);
    }
}

void BreakoutOption::drawGame(Adafruit_GFX *display) {
    char buf[24];
    // GREY bricks dither through a GreyStyle wrapper (checkerboard -> grey).
    GreyStyle styled(static_cast<GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT>*>(display));
    display->fillScreen(themeBg());

    // --- Top banner (fixed black strip, white text) ---
    display->fillRect(0, 0, SCREEN_W, HEADER_H, GAME_BANNER_BG);
    display->setTextColor(GAME_BANNER_FG);
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
    display->setCursor(22, 15); // x=22: leave the FastWave badge zone (2..19) clear
    display->print("BREAKOUT");

    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
    snprintf(buf, sizeof(buf), "S:%u L:%u", static_cast<unsigned>(_score),
             static_cast<unsigned>(_lives));
    int16_t x1, y1;
    uint16_t tw, th;
    display->getTextBounds(buf, 0, 0, &x1, &y1, &tw, &th);
    display->setCursor(static_cast<int16_t>(SCREEN_W - static_cast<int16_t>(tw) - 6), 14);
    display->print(buf);

    display->setTextColor(themeFg());

    // Border
    display->drawRect(COURT_LEFT - 1, COURT_TOP - 1,
                      COURT_RIGHT - COURT_LEFT + 2,
                      COURT_BOTTOM - COURT_TOP + 2, themeFg());

    // Bricks
    for (int r = 0; r < BRICK_ROWS; r++) {
        if (_bricks[r] == 0) continue;
        for (int c = 0; c < BRICK_COLS; c++) {
            if ((_bricks[r] & (1u << c)) == 0) continue;
            const int x = BRICK_AREA_LEFT + c * (BRICK_W + BRICK_GAP);
            const int y = BRICK_AREA_TOP + r * (BRICK_H + BRICK_GAP);
            const bool tough   = (_brickTough[r]   & (1u << c)) != 0;
            const bool damaged = (_brickDamaged[r] & (1u << c)) != 0;
            if (!tough) {
                display->fillRect(x, y, BRICK_W, BRICK_H, themeFg()); // normal: solid
            } else {
                drawToughBrick(&styled, x, y, damaged); // grey: dithered, 2 hits
            }
        }
    }

    // Paddle (width grows when elongated)
    const int phalf = paddleHalf();
    display->fillRect(_paddleX - phalf, PADDLE_Y, phalf * 2, PADDLE_H, themeFg());

    // Balls (multi-ball)
    for (int b = 0; b < _ballCount; b++) {
        display->fillRect(_ballX[b] - BALL_HALF, _ballY[b] - BALL_HALF,
                          BALL_SIZE, BALL_SIZE, themeFg());
    }

    // Bullets (continuous fire)
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (_bulletAlive[i]) {
            display->fillRect(_bulletX[i] - 1, _bulletY[i] - 3, 3, 6, themeFg());
        }
    }

    // Falling power-up pickups (shape encodes the type)
    for (int p = 0; p < _pickupCount; p++) {
        drawPickup(display, _pickupX[p], _pickupY[p],
                   static_cast<PowerUp>(_pickupType[p]));
    }

    // Active power-up indicator (banner centre): W = wide, F = fire
    if (_wideUntil > 0 || _fireUntil > 0) {
        display->setTextColor(GAME_BANNER_FG);
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        char pu[8];
        int n = 0;
        if (_wideUntil > 0) pu[n++] = 'W';
        if (_fireUntil > 0) { if (n) pu[n++] = '+'; pu[n++] = 'F'; }
        pu[n] = '\0';
        int16_t px1, py1;
        uint16_t pw, ph;
        display->getTextBounds(pu, 0, 0, &px1, &py1, &pw, &ph);
        display->setCursor(static_cast<int16_t>(SCREEN_W / 2 - static_cast<int16_t>(pw / 2)), 15);
        display->print(pu);
        display->setTextColor(themeFg());
    }

    if (_waiting && !_over) {
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
        printCentered(display, "Select : serve", SCREEN_W / 2, SCREEN_H / 2 + 20);
    }

    if (_over) {
        constexpr int bw = 160;
        constexpr int bh = 56;
        const int bx = (SCREEN_W - bw) / 2;
        const int by = (SCREEN_H - bh) / 2;
        display->fillRect(bx, by, bw, bh, themeBg());
        display->drawRect(bx, by, bw, bh, themeFg());
        display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
        printCentered(display, _won ? "YOU WIN!" : "GAME OVER", SCREEN_W / 2, by + 22);
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        printCentered(display, "Select : replay", SCREEN_W / 2, by + 42);
    }
}

// Falling power-up pickup: the shape encodes the type.
//   rectangle -> wide paddle, triangle -> continuous fire, circle -> multi-ball.
void BreakoutOption::drawPickup(Adafruit_GFX *display, int16_t x, int16_t y, PowerUp type) {
    switch (type) {
        case PU_WIDE:
            display->fillRect(x - 6, y - 3, 12, 6, themeFg()); // rectangle
            break;
        case PU_FIRE:
            display->fillTriangle(x, y - 5, x - 5, y + 4, x + 5, y + 4, themeFg()); // triangle
            break;
        case PU_MULTI:
            display->fillCircle(x, y, 5, themeFg()); // circle
            break;
        default:
            display->fillCircle(x, y, 4, themeFg());
            break;
    }
}

// Tough (grey) brick: dithered grey via GreyStyle, needs 2 hits to break.
// A damaged one (hit once) gets a solid black X over the dither so the crack
// reads clearly (a thin line would be lost in the checkerboard).
void BreakoutOption::drawToughBrick(Adafruit_GFX *display, int x, int y, bool damaged) {
    display->fillRect(x, y, BRICK_W, BRICK_H, GREY); // dithered grey
    if (damaged) {
        // Solid black X (both diagonals, 2px thick), clipped to the brick so no
        // stray pixels land in the gaps. The solid black breaks the dither clearly.
        const int w = BRICK_W, h = BRICK_H;
        for (int i = 0; i < w; i++) {
            const int d = (i * (h - 1)) / (w - 1); // 0..h-1 across the width
            int y1 = y + d;         // diag TL->BR
            int y2 = y + d + 1;
            int y3 = y + h - 1 - d; // diag BL->TR
            int y4 = y + h - 2 - d;
            if (y1 >= y && y1 < y + h) display->drawPixel(x + i, y1, themeFg());
            if (y2 >= y && y2 < y + h) display->drawPixel(x + i, y2, themeFg());
            if (y3 >= y && y3 < y + h) display->drawPixel(x + i, y3, themeFg());
            if (y4 >= y && y4 < y + h) display->drawPixel(x + i, y4, themeFg());
        }
    }
}
