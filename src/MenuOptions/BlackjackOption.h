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
along with Yanchy. If you did not receive a copy of the GNU General Public
License, see <http://www.gnu.org/licenses/>.

*/
#ifndef YANCHY_BLACKJACKOPTION_H
#define YANCHY_BLACKJACKOPTION_H

#include <Arduino.h>
#include <cstdint>
#include <string>
#include "AbstractOption.h"

class ArduinoNvs;

// Blackjack against the dealer on a 200x200 screen.
//
//   Prev          : move the action cursor left  (Hit / Stand / Double / Split)
//   Next          : move the action cursor right
//   Select        : confirm the highlighted action (or deal / new game)
//   Prev + Next   : Surrender (fold the hand, lose half the bet)
//   Back          : quit (the game is kept in RTC)
//
// Rules implemented:
//   - Single 52-card shoe, reshuffled when exhausted.
//   - Card values: 2..10 face value, J/Q/K = 10, Ace = 1 or 11 (soft/hard).
//   - Player may Hit, Stand, Double Down (first two cards only) and Split
//     (a pair, or two ten-value cards, for one extra bet).
//   - Dealer reveals the hole card and draws to 16, stands on 17+.
//   - Blackjack (Ace + ten-value on the first two cards) pays 3:2.
//   - Standard win pays 1:1, push returns the bet, bust loses immediately.
//
// The bankroll starts at 100 chips; the bet is 10 chips per hand. Bankroll
// and record are persisted in NVS.
class BlackjackOption : public AbstractOption {
public:
    explicit BlackjackOption(ArduinoNvs *nvs);

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;
    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) override;

    // Simultaneous Prev+Next press: surrender the current hand.
    bool onPrevNextPressed() override;

    static bool isRunning();
    static bool isActive();

    enum : int {
        MAX_CARDS = 12   // enough for a split hand before bust
    };

    // Round phase machine.
    enum Phase : uint8_t {
        PH_BETTING = 0,   // waiting for the first Select to deal
        PH_PLAYER = 1,    // player's turn (choose an action)
        PH_RESULT = 2     // round finished, Select starts a new one
    };

    // Player actions selectable during PH_PLAYER.
    enum Action : uint8_t {
        ACT_HIT = 0,
        ACT_STAND,
        ACT_DOUBLE,
        ACT_SPLIT,
        ACT_COUNT
    };

    enum Outcome : uint8_t {
        OUT_NONE = 0,
        OUT_BLACKJACK,
        OUT_WIN,
        OUT_LOSE,
        OUT_PUSH,
        OUT_BUST,
        OUT_SURRENDER
    };

    // Exposed for the drawing helper in the .cpp (card rendering).
    static void cardLabel(uint8_t card, char *buf, size_t len);

private:
    void newRound();
    void dealInitial();
    void doHit();
    void doStand();
    void doDouble();
    void doSplit();
    void doSurrender();
    void dealerPlay();
    void settleHand();       // resolve the current hand against the dealer
    void finishRound();      // all hands done -> PH_RESULT
    void loadSettings();
    void saveSettings();

    int drawCard();          // returns a card index 0..51, reshuffles if empty
    static int handValue(const uint8_t *hand, uint8_t count);
    static bool isSoft(const uint8_t *hand, uint8_t count);
    static bool isTenValue(uint8_t card);
    static bool isPair(const uint8_t *hand, uint8_t count);

    // Build the list of actions available for the current hand.
    int buildActions(uint8_t *out, int maxOut) const;

    void drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg);
    void drawHelp(Adafruit_GFX *display);
    void drawGame(Adafruit_GFX *display);

private:
    ArduinoNvs *_nvs;

    // Shoe: a single 52-card deck reshuffled when exhausted.
    RTC_DATA_ATTR static uint8_t  _shoe[52];
    RTC_DATA_ATTR static uint8_t  _shoePos;

    // Current hand being played (supports one split).
    RTC_DATA_ATTR static uint8_t  _hand[MAX_CARDS];
    RTC_DATA_ATTR static uint8_t  _handCount;
    RTC_DATA_ATTR static bool     _handDoubled;   // double allowed only on 2 cards
    RTC_DATA_ATTR static bool     _handFromSplit; // no blackjack after a split

    // Dealer hand.
    RTC_DATA_ATTR static uint8_t  _dealerHand[MAX_CARDS];
    RTC_DATA_ATTR static uint8_t  _dealerCount;

    // Second hand after a split (played after the first is settled).
    RTC_DATA_ATTR static uint8_t  _hand2[MAX_CARDS];
    RTC_DATA_ATTR static uint8_t  _hand2Count;
    RTC_DATA_ATTR static bool     _hasHand2;

    RTC_DATA_ATTR static uint8_t  _phase;
    RTC_DATA_ATTR static uint8_t  _outcome;
    RTC_DATA_ATTR static uint8_t  _actionCursor;  // index into the action list

    RTC_DATA_ATTR static int16_t  _bankroll;
    RTC_DATA_ATTR static int16_t  _bet;           // current bet (doubled/split aware)
    RTC_DATA_ATTR static uint16_t _wins;
    RTC_DATA_ATTR static uint16_t _losses;
    RTC_DATA_ATTR static uint16_t _pushes;

    RTC_DATA_ATTR static bool     _started;
    RTC_DATA_ATTR static bool     _active;
    RTC_DATA_ATTR static bool     _showHelp;      // help screen shown on entry
    RTC_DATA_ATTR static bool     _loaded;
};

#endif // YANCHY_BLACKJACKOPTION_H