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
#include <cstdio>

#include "FlappyOption.h"
#include "HelpScreen.h"
#include "resources.h"

namespace {

// -----------------------------------------------------------------------------
// Game constants
// -----------------------------------------------------------------------------

constexpr uint32_t PHYSICS_INTERVAL_MS = 34;
constexpr int BIRD_GRAVITY = 1;
constexpr int BIRD_FLAP_SPEED = -5;
constexpr int PIPE_SPEED = 2;
constexpr uint32_t FLAP_BEAT_MS = 300;  // one wing cycle per flap: up→mid→down
constexpr int HEADER_H = 21; // top banner height (black strip, white text)

// -----------------------------------------------------------------------------
// Small drawing / utility helpers
// -----------------------------------------------------------------------------

int clampInt(int value, int minimum, int maximum) {
    if (value < minimum) {
        return minimum;
    }

    if (value > maximum) {
        return maximum;
    }

    return value;
}

void drawCenteredText(Adafruit_GFX *display,
                      const char *text,
                      int centerX,
                      int y) {
    int16_t x1, y1;
    uint16_t width, height;

    display->getTextBounds(text, 0, 0, &x1, &y1, &width, &height);
    display->setCursor(centerX - static_cast<int>(width) / 2, y);
    display->print(text);
}

} // namespace

// -----------------------------------------------------------------------------
// Persistent game state
// -----------------------------------------------------------------------------

int16_t FlappyOption::_birdY = 96;
int16_t FlappyOption::_birdVY = 0;

int16_t FlappyOption::_pipeX[2] = {150, 250};
int16_t FlappyOption::_gapY[2] = {88, 112};

uint16_t FlappyOption::_score = 0;
uint16_t FlappyOption::_bestScore = 0;

bool FlappyOption::_started = false;
bool FlappyOption::_over = false;
bool FlappyOption::_active = false;
bool FlappyOption::_showHelp = false;

uint32_t FlappyOption::_lastStep = 0;
uint32_t FlappyOption::_flapAnimUntil = 0;

// -----------------------------------------------------------------------------
// Menu interface
// -----------------------------------------------------------------------------

FlappyOption::FlappyOption() {}

std::string FlappyOption::getTitle() {
    return ">Flappy";
}

std::string FlappyOption::getDescription(const StackPage &) {
    return "";
}

void FlappyOption::drawMenuEntry(Adafruit_GFX *display,
                                 int16_t x,
                                 int16_t y,
                                 bool selected) {
    (void)selected;

    if (_active) {
        if (_showHelp) {
            drawHelp(display);
        } else {
            drawGame(display);
        }
    } else {
        drawPreview(display, x, y);
    }
}

void FlappyOption::drawHelp(Adafruit_GFX *display) {
    static const HelpRow ROWS_HELP[] = {
        { "S", "Flap" },
        { "P", "Flap too" },
        { "N", "Flap too" },
        { "B", "Quit" }
    };
    HelpScreen::draw(display, "FLAPPY", "Fly through the gaps", ROWS_HELP,
                     static_cast<int>(sizeof(ROWS_HELP) / sizeof(ROWS_HELP[0])));
}

void FlappyOption::drawPreview(Adafruit_GFX *display,
                               int16_t,
                               int16_t y) {
    display->setTextColor(GxEPD_BLACK);
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);

    if (_started) {
        char scoreText[24];
        snprintf(scoreText, sizeof(scoreText), "Best run: %u", _bestScore);
        drawCenteredText(display, scoreText, 100, y + 40);
    }

    drawCenteredText(display, "Select: play", 100, y + 60);
}

// -----------------------------------------------------------------------------
// Button handling
// -----------------------------------------------------------------------------

void FlappyOption::onNextButtonPressed() {
    if (_active && _showHelp) { _showHelp = false; return; }
    flap();
}

void FlappyOption::onPrevButtonPressed() {
    if (_active && _showHelp) { _showHelp = false; return; }
    flap();
}

bool FlappyOption::onSelectButtonPressed(const StackPage &page) {
    if (!page.selected) {
        _active = true;
        _showHelp = true;

        if (!_started || _over) {
            newGame();
        } else {
            _lastStep = millis();
        }

        return true;
    }

    if (_showHelp) {
        _showHelp = false;
        _lastStep = millis();   // physics restarts from now
        return false;
    }

    if (_over) {
        newGame();
        return false;
    }

    flap();
    return false;
}

void FlappyOption::onBackButtonPressed() {
    _active = false;
}

void FlappyOption::flap() {
    if (!_active) {
        return;
    }

    if (_over || !_started) {
        newGame();
        return;
    }

    _birdVY = BIRD_FLAP_SPEED;
    _flapAnimUntil = millis() + FLAP_BEAT_MS; // beat the wings on flap
}

// -----------------------------------------------------------------------------
// Game lifecycle and physics
// -----------------------------------------------------------------------------

void FlappyOption::newGame() {
    _birdY = 96;
    _birdVY = 0;

    _pipeX[0] = 150;
    _pipeX[1] = static_cast<int16_t>(150 + PIPE_SPACING);

    _gapY[0] = 75 + (esp_random() % 55);
    _gapY[1] = 75 + (esp_random() % 55);

    _score = 0;
    _over = false;
    _started = true;
    _lastStep = millis();
    _flapAnimUntil = 0;
}

bool FlappyOption::isActive() {
    return _active;
}

bool FlappyOption::isRunning() {
    return _active && _started && !_showHelp && !_over;
}

bool FlappyOption::tick(uint32_t) {
    if (!isRunning()) {
        return false;
    }

    const uint32_t now = millis();
    const uint32_t elapsed = now - _lastStep;

    if (elapsed < PHYSICS_INTERVAL_MS) {
        return false;
    }

    uint32_t steps = elapsed / PHYSICS_INTERVAL_MS;

    if (steps > 4) {
        steps = 4;
    }

    _lastStep += steps * PHYSICS_INTERVAL_MS;

    for (uint32_t i = 0; i < steps && !_over; ++i) {
        updateGame();
    }

    return true;
}

void FlappyOption::updateGame() {
    // Bird movement. The fall is capped lower so the bird does not plummet
    // (with the per-frame catch-up steps it used to reach the ground in ~1 s).
    _birdVY = clampInt(_birdVY + BIRD_GRAVITY, -7, 3);
    _birdY += _birdVY;

    // Collision with the ceiling or the ground. The ceiling sits below the top
    // banner so the bird never punches through it.
    if (_birdY < HEADER_H || _birdY + BIRD_H > GROUND_Y) {
        _over = true;
        return;
    }

    // Move pipes, update score and test collisions.
    for (int i = 0; i < 2; ++i) {
        const int previousX = _pipeX[i];
        _pipeX[i] -= PIPE_SPEED;

        // Count one point when the bird has completely passed a pipe.
        if (previousX > BIRD_X + BIRD_W &&
            _pipeX[i] <= BIRD_X + BIRD_W) {
            ++_score;

            if (_score > _bestScore) {
                _bestScore = _score;
            }
        }

        // Recycle pipes after they leave the screen. Placement RELATIVE to
        // the other pipe: the two pipes leave the screen at different times,
        // so an absolute placement would make the spacing drift
        // (up to two nearly overlapping pipes = inevitable death).
        if (_pipeX[i] + PIPE_W < 0) {
            _pipeX[i] = static_cast<int16_t>(_pipeX[1 - i] + PIPE_SPACING);
            _gapY[i] = 68 + (esp_random() % 65);
        }

        // Check whether the bird overlaps this pipe horizontally.
        const bool overlapsPipe =
            (BIRD_X + BIRD_W > _pipeX[i]) &&
            (BIRD_X < _pipeX[i] + PIPE_W);

        if (overlapsPipe) {
            const int gapTop = _gapY[i] - PIPE_GAP / 2;
            const int gapBottom = _gapY[i] + PIPE_GAP / 2;

            if (_birdY < gapTop || _birdY + BIRD_H > gapBottom) {
                _over = true;
                return;
            }
        }
    }
}

// -----------------------------------------------------------------------------
// Game drawing
// -----------------------------------------------------------------------------

void FlappyOption::drawGame(Adafruit_GFX *display) {
    display->fillScreen(GxEPD_WHITE);

    drawGround(display);
    drawPipes(display);
    drawScore(display);
    drawBird(display);
    drawGameOver(display);
}

void FlappyOption::drawGround(Adafruit_GFX *display) {
    display->drawFastHLine(0, GROUND_Y, SCREEN_W, GxEPD_BLACK);
}

void FlappyOption::drawPipes(Adafruit_GFX *display) {
    for (int i = 0; i < 2; ++i) {
        const int gapTop = _gapY[i] - PIPE_GAP / 2;
        const int gapBottom = _gapY[i] + PIPE_GAP / 2;

        // Main pipe sections.
        display->fillRect(_pipeX[i], 0, PIPE_W, gapTop, GxEPD_BLACK);
        display->fillRect(_pipeX[i], gapBottom,
                          PIPE_W, GROUND_Y - gapBottom, GxEPD_BLACK);

        // Small borders at the opening.
        display->drawRect(_pipeX[i] - 2, gapTop - 5,
                          PIPE_W + 4, 5, GxEPD_BLACK);

        display->drawRect(_pipeX[i] - 2, gapBottom,
                          PIPE_W + 4, 5, GxEPD_BLACK);
    }
}

void FlappyOption::drawScore(Adafruit_GFX *display) {
    // Top banner: full-width black strip with white text, matching the other
    // games (Sokoban / Minesweeper / …). Game name on the left, score on the right.
    char buf[24];

    display->fillRect(0, 0, SCREEN_W, HEADER_H, GxEPD_BLACK);
    display->setTextColor(GxEPD_WHITE);

    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
    display->setCursor(6, 15);
    display->print("FLAPPY");

    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
    snprintf(buf, sizeof(buf), "Score %u", static_cast<unsigned>(_score));
    int16_t x1, y1;
    uint16_t tw, th;
    display->getTextBounds(buf, 0, 0, &x1, &y1, &tw, &th);
    display->setCursor(static_cast<int16_t>(SCREEN_W - tw - 6), 14);
    display->print(buf);

    display->setTextColor(GxEPD_BLACK);
}

void FlappyOption::drawBird(Adafruit_GFX *display) {
    const int x = BIRD_X;
    const int y = _birdY;

    // Clear the bird area.
    display->fillRect(x, y, BIRD_SIZE, BIRD_SIZE, GxEPD_WHITE);

    // Body — larger rounded rectangle with a thick black outline and white fill.
    display->fillRoundRect(x + 4, y + 1, 30, 30, 6, GxEPD_BLACK);
    display->fillRoundRect(x + 7, y + 4, 24, 24, 4, GxEPD_WHITE);

    // Eye — black vertical pill, upper-right of the body.
    display->fillRoundRect(x + 22, y + 7, 6, 11, 3, GxEPD_BLACK);

    // Beak — rounded protrusion on the right side.
    display->fillRoundRect(x + 33, y + 13, 7, 6, 2, GxEPD_BLACK);

    // Wing — one cycle per flap: up → mid → down, then back to mid at rest.
    // A held flap button re-triggers flap() every ~110 ms; the cycle is only
    // re-armed once the previous one finished, so the wings keep beating instead
    // of sticking at "up". Rests mid otherwise.
    {
        int16_t wy;
        static uint32_t cycleStart = 0;
        if (millis() < _flapAnimUntil) {
            if ((int32_t)(millis() - cycleStart) >= (int32_t)FLAP_BEAT_MS) {
                cycleStart = millis(); // re-arm after the previous cycle ended
            }
            static const int16_t cycleWy[3] = {3, 13, 23}; // up, mid, down
            int step = (int)((millis() - cycleStart) / 100);
            if (step > 2) {
                step = 2;
            }
            wy = y + cycleWy[step];
        } else {
            wy = y + 13; // mid at rest
        }
        display->fillRoundRect(x, wy, 22, 14, 5, GxEPD_BLACK);
        display->fillRoundRect(x + 3, wy + 3, 16, 8, 3, GxEPD_WHITE);
    }
}

void FlappyOption::drawGameOver(Adafruit_GFX *display) {
    if (!_over) {
        return;
    }

    display->fillRect(22, 76, 156, 54, GxEPD_WHITE);
    display->drawRect(22, 76, 156, 54, GxEPD_BLACK);

    display->setTextColor(GxEPD_BLACK);
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
    drawCenteredText(display, "GAME OVER", 100, 94);

    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
    drawCenteredText(display, "Select: replay", 100, 114);
}
