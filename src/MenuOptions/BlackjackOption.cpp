/*

This file is part of Yanchy.
Copyright 2026, Yanas <sebastien.motala@gmail.com>

Yanchy is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
at your option) any later version.

Yanchy is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Yanchy. If you did not receive a copy of the GNU General Public
License, see <http://www.gnu.org/licenses/>.

*/
#include <Arduino.h>
#include <esp_system.h>
#include <GxEPD2_BW.h>
#include <stdio.h>
#include <string.h>
#include "ArduinoNvs.h"
#include "BlackjackOption.h"
#include "HelpScreen.h"
#include "resources.h"

namespace {
    constexpr int SCREEN_W = 200;
    constexpr int SCREEN_H = 200;
    constexpr int HEADER_H = 26;

    constexpr int BET = 10;               // chips wagered per hand
    constexpr int START_BANKROLL = 100;

    // Card encoding: 0..51. rank = card / 4 (0..12 -> 2..10,J,Q,K,A),
    // suit = card % 4 (0=clubs,1=diamonds,2=hearts,3=spades).
    constexpr const char *RANK_CHARS = "23456789TJQKA";
    constexpr const char SUIT_CHARS[] = "CDHS";

    constexpr const char *NVS_BANK = "bj_bank";
    constexpr const char *NVS_WINS = "bj_wins";
    constexpr const char *NVS_LOSS = "bj_loss";
    constexpr const char *NVS_PUSH = "bj_push";

    void printCentered(Adafruit_GFX *d, const char *s, int16_t cx, int16_t baseline) {
        int16_t x1, y1;
        uint16_t w, h;
        d->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
        d->setCursor(static_cast<int16_t>(cx - static_cast<int16_t>(w / 2)), baseline);
        d->print(s);
    }
}

uint8_t  BlackjackOption::_shoe[52] = {0};
uint8_t  BlackjackOption::_shoePos = 52;
uint8_t  BlackjackOption::_hand[BlackjackOption::MAX_CARDS] = {0};
uint8_t  BlackjackOption::_handCount = 0;
bool     BlackjackOption::_handDoubled = false;
bool     BlackjackOption::_handFromSplit = false;
uint8_t  BlackjackOption::_dealerHand[BlackjackOption::MAX_CARDS] = {0};
uint8_t  BlackjackOption::_dealerCount = 0;
uint8_t  BlackjackOption::_hand2[BlackjackOption::MAX_CARDS] = {0};
uint8_t  BlackjackOption::_hand2Count = 0;
bool     BlackjackOption::_hasHand2 = false;
uint8_t  BlackjackOption::_phase = BlackjackOption::PH_BETTING;
uint8_t  BlackjackOption::_outcome = BlackjackOption::OUT_NONE;
uint8_t  BlackjackOption::_actionCursor = 0;
int16_t  BlackjackOption::_bankroll = START_BANKROLL;
int16_t  BlackjackOption::_bet = BET;
uint16_t BlackjackOption::_wins = 0;
uint16_t BlackjackOption::_losses = 0;
uint16_t BlackjackOption::_pushes = 0;
bool     BlackjackOption::_started = false;
bool     BlackjackOption::_active = false;
bool     BlackjackOption::_showHelp = false;
bool     BlackjackOption::_loaded = false;

BlackjackOption::BlackjackOption(ArduinoNvs *nvs) : _nvs(nvs) {}

std::string BlackjackOption::getTitle() {
    return ">Blackjack";
}

std::string BlackjackOption::getDescription(const StackPage &stackPage) {
    return "";
}

// ---------------------------------------------------------------- buttons

void BlackjackOption::onNextButtonPressed() {
    if (!_active) return;
    if (_showHelp) { _showHelp = false; return; }
    if (_phase != PH_PLAYER) return;

    uint8_t actions[ACT_COUNT];
    const int n = buildActions(actions, ACT_COUNT);
    if (n <= 0) return;
    _actionCursor = static_cast<uint8_t>((_actionCursor + 1) % n);
}

void BlackjackOption::onPrevButtonPressed() {
    if (!_active) return;
    if (_showHelp) { _showHelp = false; return; }
    if (_phase != PH_PLAYER) return;

    uint8_t actions[ACT_COUNT];
    const int n = buildActions(actions, ACT_COUNT);
    if (n <= 0) return;
    _actionCursor = static_cast<uint8_t>((_actionCursor + n - 1) % n);
}

bool BlackjackOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        _active = true;
        _showHelp = true;
        loadSettings();
        if (!_started) newRound();
        return true;
    }

    if (_showHelp) {
        _showHelp = false;
        return false;
    }

    if (_phase == PH_BETTING || _phase == PH_RESULT) {
        newRound();
        return false;
    }

    if (_phase == PH_PLAYER) {
        uint8_t actions[ACT_COUNT];
        const int n = buildActions(actions, ACT_COUNT);
        if (n <= 0) return false;
        if (_actionCursor >= n) _actionCursor = 0;

        switch (actions[_actionCursor]) {
            case ACT_HIT:    doHit();    break;
            case ACT_STAND:  doStand();  break;
            case ACT_DOUBLE: doDouble(); break;
            case ACT_SPLIT:  doSplit();  break;
            default: break;
        }
    }
    return false;
}

void BlackjackOption::onBackButtonPressed() {
    _active = false;
}

bool BlackjackOption::onPrevNextPressed() {
    if (!isRunning()) return false;
    if (_phase != PH_PLAYER) return false;
    doSurrender();
    return true;
}

bool BlackjackOption::isRunning() {
    return _active && _started && !_showHelp;
}

bool BlackjackOption::isActive() {
    return _active;
}

// ------------------------------------------------------------------ game

void BlackjackOption::loadSettings() {
    if (_loaded) return;
    if (_nvs) {
        int32_t bank = _nvs->getInt(NVS_BANK, START_BANKROLL);
        _bankroll = static_cast<int16_t>(bank);
        _wins   = static_cast<uint16_t>(_nvs->getInt(NVS_WINS, 0));
        _losses = static_cast<uint16_t>(_nvs->getInt(NVS_LOSS, 0));
        _pushes = static_cast<uint16_t>(_nvs->getInt(NVS_PUSH, 0));
    }
    _loaded = true;
}

void BlackjackOption::saveSettings() {
    if (!_nvs) return;
    _nvs->setInt(NVS_BANK, static_cast<int32_t>(_bankroll));
    _nvs->setInt(NVS_WINS, static_cast<int32_t>(_wins));
    _nvs->setInt(NVS_LOSS, static_cast<int32_t>(_losses));
    _nvs->setInt(NVS_PUSH, static_cast<int32_t>(_pushes));
}

int BlackjackOption::drawCard() {
    if (_shoePos >= 52) {
        // Fresh shoe: fill 0..51 then Fisher-Yates shuffle.
        for (int i = 0; i < 52; i++) _shoe[i] = static_cast<uint8_t>(i);
        for (int i = 51; i > 0; i--) {
            const int j = esp_random() % static_cast<uint32_t>(i + 1);
            const uint8_t tmp = _shoe[i];
            _shoe[i] = _shoe[j];
            _shoe[j] = tmp;
        }
        _shoePos = 0;
    }
    return _shoe[_shoePos++];
}

bool BlackjackOption::isTenValue(uint8_t card) {
    const int rank = card / 4;   // 9=J 10=Q 11=K, and rank 8 = 10
    return rank >= 8;
}

int BlackjackOption::handValue(const uint8_t *hand, uint8_t count) {
    int total = 0;
    int aces = 0;
    for (uint8_t i = 0; i < count; i++) {
        const int rank = hand[i] / 4;
        if (rank == 12) {
            aces++;
            total += 11;
        } else {
            total += isTenValue(hand[i]) ? 10 : (rank + 2);
        }
    }
    // Reduce aces from 11 to 1 while bust.
    while (total > 21 && aces > 0) {
        total -= 10;
        aces--;
    }
    return total;
}

bool BlackjackOption::isSoft(const uint8_t *hand, uint8_t count) {
    int total = 0;
    int aces = 0;
    for (uint8_t i = 0; i < count; i++) {
        const int rank = hand[i] / 4;
        if (rank == 12) { aces++; total += 11; }
        else            { total += isTenValue(hand[i]) ? 10 : (rank + 2); }
    }
    while (total > 21 && aces > 0) { total -= 10; aces--; }
    return aces > 0;   // an ace still counted as 11 -> soft
}

bool BlackjackOption::isPair(const uint8_t *hand, uint8_t count) {
    if (count != 2) return false;
    // A pair, or two ten-value cards (splittable per common rules).
    if ((hand[0] / 4) == (hand[1] / 4)) return true;
    return isTenValue(hand[0]) && isTenValue(hand[1]);
}

void BlackjackOption::cardLabel(uint8_t card, char *buf, size_t len) {
    const int rank = card / 4;
    const int suit = card % 4;
    snprintf(buf, len, "%c%c", RANK_CHARS[rank], SUIT_CHARS[suit]);
}

int BlackjackOption::buildActions(uint8_t *out, int maxOut) const {
    int n = 0;
    if (n < maxOut) out[n++] = ACT_HIT;
    if (n < maxOut) out[n++] = ACT_STAND;

    // Double: only on the first two cards, and only if affordable.
    if (_handCount == 2 && !_handDoubled && _bankroll >= _bet) {
        if (n < maxOut) out[n++] = ACT_DOUBLE;
    }
    // Split: a pair, on the first two cards, affordable, and room for a
    // second hand (no re-split of the split hand for simplicity).
    if (_handCount == 2 && !_handFromSplit && isPair(_hand, _handCount) &&
        _bankroll >= _bet && !_hasHand2) {
        if (n < maxOut) out[n++] = ACT_SPLIT;
    }
    return n;
}

void BlackjackOption::newRound() {
    loadSettings();

    // Out of chips: reset the bankroll so the game stays playable.
    if (_bankroll < BET) _bankroll = START_BANKROLL;

    _bet = BET;
    _bankroll -= _bet;

    _handCount = 0;
    _hand2Count = 0;
    _hasHand2 = false;
    _dealerCount = 0;
    _handDoubled = false;
    _handFromSplit = false;
    _outcome = OUT_NONE;
    _actionCursor = 0;

    dealInitial();
    _started = true;
    _phase = PH_PLAYER;
}

void BlackjackOption::dealInitial() {
    _hand[_handCount++] = static_cast<uint8_t>(drawCard());
    _dealerHand[_dealerCount++] = static_cast<uint8_t>(drawCard());
    _hand[_handCount++] = static_cast<uint8_t>(drawCard());
    _dealerHand[_dealerCount++] = static_cast<uint8_t>(drawCard());
}

void BlackjackOption::doHit() {
    if (_phase != PH_PLAYER) return;
    if (_handCount >= MAX_CARDS) { doStand(); return; }

    _hand[_handCount++] = static_cast<uint8_t>(drawCard());

    if (handValue(_hand, _handCount) > 21) {
        // Bust: settle immediately (the bet is already deducted).
        _outcome = OUT_BUST;
        _losses++;
        saveSettings();
        finishRound();
    }
    // Otherwise stay in PH_PLAYER (hit again / stand / ...).
}

void BlackjackOption::doStand() {
    if (_phase != PH_PLAYER) return;
    settleHand();
    finishRound();
}

void BlackjackOption::doDouble() {
    if (_phase != PH_PLAYER) return;
    if (_handCount != 2 || _handDoubled || _bankroll < _bet) return;

    _bankroll -= _bet;      // match the bet
    _bet *= 2;
    _handDoubled = true;

    _hand[_handCount++] = static_cast<uint8_t>(drawCard());
    if (handValue(_hand, _handCount) > 21) {
        _outcome = OUT_BUST;
        _losses++;
        saveSettings();
        finishRound();
        return;
    }
    settleHand();
    finishRound();
}

void BlackjackOption::doSplit() {
    if (_phase != PH_PLAYER) return;
    if (_handCount != 2 || _handFromSplit || _hasHand2) return;
    if (!isPair(_hand, _handCount) || _bankroll < _bet) return;

    _bankroll -= _bet;      // fund the second hand

    // Move the second card into the new hand, deal one card to each.
    _hand2[0] = _hand[1];
    _hand2Count = 1;
    _hand[1] = static_cast<uint8_t>(drawCard());
    _hand2[_hand2Count++] = static_cast<uint8_t>(drawCard());
    _hasHand2 = true;
    _handFromSplit = true;
    _handDoubled = false;
    _actionCursor = 0;
    // Stay in PH_PLAYER: play the first hand, then the second.
}

void BlackjackOption::doSurrender() {
    if (_phase != PH_PLAYER) return;
    // Surrender is only offered on the opening hand (before any hit).
    if (_handCount != 2 || _handDoubled || _hasHand2) return;

    // Forfeit half the bet; the other half is already deducted, refund it.
    _bankroll += _bet / 2;
    _outcome = OUT_SURRENDER;
    _losses++;
    saveSettings();
    finishRound();
}

void BlackjackOption::dealerPlay() {
    // Dealer draws to 16, stands on 17 or more (aces counted as 1 when needed).
    int dv = handValue(_dealerHand, _dealerCount);
    while (dv < 17 && _dealerCount < MAX_CARDS) {
        _dealerHand[_dealerCount++] = static_cast<uint8_t>(drawCard());
        dv = handValue(_dealerHand, _dealerCount);
    }
}

void BlackjackOption::settleHand() {
    // Resolve the current hand (_hand) against the dealer. The dealer plays
    // only once (shared across split hands).
    if (_dealerCount < 2) dealerPlay();

    const int pv = handValue(_hand, _handCount);
    const int dv = handValue(_dealerHand, _dealerCount);
    const bool playerBlackjack = (!_handFromSplit && _handCount == 2 && pv == 21 && !_handDoubled);
    const bool dealerBlackjack = (_dealerCount == 2 && dv == 21);

    if (playerBlackjack && !dealerBlackjack) {
        _bankroll += _bet + static_cast<int16_t>(_bet * 3 / 2);   // 3:2 payout
        _outcome = OUT_BLACKJACK;
        _wins++;
    } else if (dealerBlackjack && !playerBlackjack) {
        _outcome = OUT_LOSE;
        _losses++;
    } else if (playerBlackjack && dealerBlackjack) {
        _bankroll += _bet;          // push
        _outcome = OUT_PUSH;
        _pushes++;
    } else if (dv > 21 || pv > dv) {
        _bankroll += _bet * 2;
        _outcome = OUT_WIN;
        _wins++;
    } else if (pv == dv) {
        _bankroll += _bet;
        _outcome = OUT_PUSH;
        _pushes++;
    } else {
        _outcome = OUT_LOSE;
        _losses++;
    }
    saveSettings();
}

void BlackjackOption::finishRound() {
    // If a split second hand is still pending, play it now instead of
    // ending the round.
    if (_hasHand2 && _hand2Count > 0 && _phase == PH_PLAYER) {
        // Swap: the second hand becomes the active one.
        memcpy(_hand, _hand2, sizeof(_hand));
        _handCount = _hand2Count;
        _hand2Count = 0;
        _hasHand2 = false;
        _handFromSplit = true;
        _handDoubled = false;
        _actionCursor = 0;
        return;
    }
    _hasHand2 = false;
    _phase = PH_RESULT;
}

// ----------------------------------------------------------------- drawing

void BlackjackOption::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {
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

void BlackjackOption::drawHelp(Adafruit_GFX *display) {
    static const HelpRow ROWS_HELP[] = {
        { "P/N", "Move action" },
        { "S", "Confirm / deal" },
        { "P+N", "Surrender" },
        { "B", "Quit" }
    };
    HelpScreen::draw(display, "BLACKJACK", "Beat the dealer to 21", ROWS_HELP,
                     static_cast<int>(sizeof(ROWS_HELP) / sizeof(ROWS_HELP[0])));
}

void BlackjackOption::drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg) {
    loadSettings();
    char buf[40];
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    display->setTextColor(fg);
    display->setTextWrap(false);

    snprintf(buf, sizeof(buf), "Bank: %d", static_cast<int>(_bankroll));
    printCentered(display, buf, 100, y + 40);
    printCentered(display, (_started) ? "Select: continue" : "Select: play", 100, y + 60);
}

// Draw a suit symbol (clubs / diamonds / hearts / spades) as pixels.
// suit: 0=clubs, 1=diamonds, 2=hearts, 3=spades. Centered at (cx, cy).
static void drawSuitSymbol(Adafruit_GFX *d, int16_t cx, int16_t cy, int suit) {
    switch (suit) {
        case 0: // Clubs: three circles + stem
            d->fillCircle(cx,     cy - 3, 2, themeFg());
            d->fillCircle(cx - 3, cy + 1, 2, themeFg());
            d->fillCircle(cx + 3, cy + 1, 2, themeFg());
            d->fillRect(cx - 1, cy + 1, 2, 4, themeFg());
            break;
        case 1: // Diamonds: rhombus
            d->fillTriangle(cx, cy - 5, cx - 4, cy, cx + 4, cy, themeFg());
            d->fillTriangle(cx, cy + 5, cx - 4, cy, cx + 4, cy, themeFg());
            break;
        case 2: // Hearts: two circles + triangle
            d->fillCircle(cx - 2, cy - 2, 2, themeFg());
            d->fillCircle(cx + 2, cy - 2, 2, themeFg());
            d->fillTriangle(cx - 4, cy - 1, cx + 4, cy - 1, cx, cy + 5, themeFg());
            break;
        case 3: // Spades: triangle + stem + two base dots
            d->fillTriangle(cx, cy - 5, cx - 4, cy + 2, cx + 4, cy + 2, themeFg());
            d->fillRect(cx - 1, cy + 2, 2, 3, themeFg());
            d->fillCircle(cx - 2, cy + 4, 1, themeFg());
            d->fillCircle(cx + 2, cy + 4, 1, themeFg());
            break;
        default:
            break;
    }
}

// Draw a single card as a box with rank text + suit symbol.
static void drawCardBox(Adafruit_GFX *d, int16_t x, int16_t y, uint8_t card) {
    constexpr int CW = 30;
    constexpr int CH = 44;
    d->fillRect(x, y, CW, CH, themeBg());
    d->drawRect(x, y, CW, CH, themeFg());

    char label[3];
    BlackjackOption::cardLabel(card, label, sizeof(label));
    d->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
    d->setTextColor(themeFg());
    d->setCursor(static_cast<int16_t>(x + 5), static_cast<int16_t>(y + 22));
    d->print(label[0]);

    // Suit symbol below the rank, centered in the card.
    drawSuitSymbol(d, static_cast<int16_t>(x + CW / 2), static_cast<int16_t>(y + 32), card % 4);
}

void BlackjackOption::drawGame(Adafruit_GFX *display) {
    char buf[40];

    display->fillScreen(themeBg());
    display->setTextWrap(false);

    // --- Top banner (fixed black strip, white text) ---
    display->fillRect(0, 0, SCREEN_W, HEADER_H, GAME_BANNER_BG);
    display->setTextColor(GAME_BANNER_FG);
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_8);
    display->setCursor(22, 15); // x=22: leave the FastWave badge zone (2..19) clear
    display->print("BLACKJACK");

    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
    snprintf(buf, sizeof(buf), "%u-%u-%u", static_cast<unsigned>(_wins),
             static_cast<unsigned>(_losses), static_cast<unsigned>(_pushes));
    int16_t x1, y1;
    uint16_t tw, th;
    display->getTextBounds(buf, 0, 0, &x1, &y1, &tw, &th);
    display->setCursor(SCREEN_W - static_cast<int16_t>(tw) - 6, 14);
    display->print(buf);

    display->setTextColor(themeFg());

    // --- Dealer hand (top) ---
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_8);
    display->setCursor(8, 36);
    display->print("DEALER");
    int dv = handValue(_dealerHand, _dealerCount);
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
    snprintf(buf, sizeof(buf), "%d", dv);
    display->setCursor(68, 36);
    display->print(buf);

    int16_t dx = 8;
    const int16_t dy = 40;
    for (uint8_t i = 0; i < _dealerCount; i++) {
        drawCardBox(display, dx, dy, _dealerHand[i]);
        dx += 24;
        if (dx + 30 > SCREEN_W) break;   // safety clamp
    }

    // --- Player hand (bottom) ---
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_8);
    display->setCursor(8, 106);
    display->print(_hasHand2 ? "HAND 1/2" : "YOU");
    int pv = handValue(_hand, _handCount);
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
    snprintf(buf, sizeof(buf), "%d%s", pv, isSoft(_hand, _handCount) ? "S" : "");
    display->setCursor(68, 106);
    display->print(buf);

    int16_t px = 8;
    const int16_t py = 110;
    for (uint8_t i = 0; i < _handCount; i++) {
        drawCardBox(display, px, py, _hand[i]);
        px += 24;
        if (px + 30 > SCREEN_W) break;   // safety clamp
    }

    // --- Action bar / result ---
    if (_phase == PH_PLAYER) {
        static const char *ACTION_NAMES[ACT_COUNT] = { "Hit", "Stand", "Double", "Split" };
        uint8_t actions[ACT_COUNT];
        const int n = buildActions(actions, ACT_COUNT);

        display->setFont(&resources::ROBOTO_CONDENSED_BOLD_8);
        int16_t ax = 8;
        const int16_t ay = 170;
        for (int i = 0; i < n; i++) {
            const bool sel = (static_cast<int>(_actionCursor) == i);
            const char *name = ACTION_NAMES[actions[i]];
            int16_t tx1, ty1;
            uint16_t w, h;
            display->getTextBounds(name, 0, 0, &tx1, &ty1, &w, &h);
            if (sel) {
                display->fillRect(ax - 2, ay - 14, w + 6, h + 6, themeFg());
                display->setTextColor(themeBg());
            } else {
                display->setTextColor(themeFg());
            }
            display->setCursor(ax, ay);
            display->print(name);
            ax += static_cast<int16_t>(w) + 8;
        }
        display->setTextColor(themeFg());

        // Bet (left) and bank (right) on the same line.
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        display->setCursor(8, 190);
        display->print("Bet:");
        display->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
        snprintf(buf, sizeof(buf), "%d", static_cast<int>(_bet));
        display->setCursor(34, 190);
        display->print(buf);

        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        display->setCursor(110, 190);
        display->print("Bank:");
        display->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
        snprintf(buf, sizeof(buf), "%d", static_cast<int>(_bankroll));
        display->setCursor(152, 190);
        display->print(buf);
    } else if (_phase == PH_RESULT) {
        const char *msg = "-";
        switch (_outcome) {
            case OUT_BLACKJACK: msg = "BLACKJACK!"; break;
            case OUT_WIN:       msg = "YOU WIN";    break;
            case OUT_PUSH:      msg = "PUSH";       break;
            case OUT_LOSE:      msg = "YOU LOSE";   break;
            case OUT_BUST:      msg = "BUST!";      break;
            case OUT_SURRENDER: msg = "SURRENDER";  break;
            default: break;
        }
        display->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
        printCentered(display, msg, SCREEN_W / 2, 173);
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        printCentered(display, "Select: new game", SCREEN_W / 2, 191);
    }
}
