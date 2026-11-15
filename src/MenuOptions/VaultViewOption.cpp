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
#include "VaultViewOption.h"
#include "resources.h"
#include "log.h"

static const char *TAG = "Vault-View";
static const char *NVS_KEY = "vault";

// Séquence de déverrouillage : S = Select, P = Prev, N = Next (uniquement ces lettres).
// Plus elle est longue, mieux c'est : 4 touches parmi 3 = seulement 81 combinaisons.
// Back n'en fait jamais partie : il quitte toujours l'écran.
static const char *VAULT_CODE = "PPNPSP";

// Mise en page (écran 200x200, police sans accents : ASCII 0x20-0x7E)
static const int16_t MARGIN_X       = 4;
static const int16_t TEXT_MAX_W     = 200 - 2 * MARGIN_X;
// Police du texte. Pour changer la taille, ajuster les 3 valeurs ensemble :
//   REGULAR_8  : FIRST_BASELINE 12, LINE_STEP 14, LINES_PER_PAGE 12
//   REGULAR_10 : FIRST_BASELINE 14, LINE_STEP 17, LINES_PER_PAGE 10
//   REGULAR_12 : FIRST_BASELINE 17, LINE_STEP 21, LINES_PER_PAGE 8
//   REGULAR_16 : FIRST_BASELINE 22, LINE_STEP 27, LINES_PER_PAGE 6
#define VIEW_FONT (&resources::ROBOTO_CONDENSED_MEDIUM_8)
static const int16_t FIRST_BASELINE = 12;
static const int16_t LINE_STEP      = 14;
static const int     LINES_PER_PAGE = 12;
static const int16_t FOOTER_BASELINE = 197;

bool VaultViewOption::_active = false;
bool VaultViewOption::_unlocked = false;
bool VaultViewOption::_dark = true;
int  VaultViewOption::_seqPos = 0;
bool VaultViewOption::_seqBad = false;
bool VaultViewOption::_wrong = false;
int  VaultViewOption::_fails = 0;
int  VaultViewOption::_page = 0;
int  VaultViewOption::_pageCount = 1;

VaultViewOption::VaultViewOption(ArduinoNvs *nvs) : _nvs(nvs) {}

std::string VaultViewOption::getTitle() {
    return ">View Vault";
}

std::string VaultViewOption::getDescription(const StackPage &stackPage) {
    if (_active) return "";
    String text = _nvs->getString(NVS_KEY);
    if (text.isEmpty()) return "Vault is empty";
    return "Show stored text";
}

// Saisie d'une touche de la séquence. Le résultat n'est révélé qu'une fois la
// séquence complète saisie (sinon chaque touche dirait si le début est bon).
void VaultViewOption::pressKey(char key) {
    if (!_active || _unlocked) return;

    const int len = (int)strlen(VAULT_CODE);
    if (_seqPos < len && key != VAULT_CODE[_seqPos]) _seqBad = true;
    _seqPos++;
    _wrong = false;

    if (_seqPos >= len) {
        if (!_seqBad) {
            _unlocked = true;
            _fails = 0;
            _page = 0;
            _pageCount = 1;
        } else {
            _wrong = true;
            _fails++;
            // Délai supprimé pour un enchaînement immédiat
        }
        _seqPos = 0;
        _seqBad = false;
    }
}

void VaultViewOption::onNextButtonPressed() {
    if (!_active) return;
    if (_unlocked) {
        if (_page + 1 < _pageCount) _page++;
    } else {
        pressKey('N');
    }
}

void VaultViewOption::onPrevButtonPressed() {
    if (!_active) return;
    if (_unlocked) {
        if (_page > 0) _page--;
    } else {
        pressKey('P');
    }
}

bool VaultViewOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        // Entrée dans l'option : toujours verrouillé au départ
        _active = true;
        _unlocked = false;
        _seqPos = 0;
        _seqBad = false;
        _wrong = false;
        _page = 0;
        _pageCount = 1;
        return true;
    }
    if (_active && _unlocked) {
        _dark = !_dark;     // Select : inverse les couleurs du texte
    } else {
        pressKey('S');
    }
    return false;
}

void VaultViewOption::onBackButtonPressed() {
    _active = false;
    _unlocked = false;
    _seqPos = 0;
    _seqBad = false;
    _wrong = false;
    _page = 0;
    _pageCount = 1;
}

void VaultViewOption::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected) {
    if (!_active) return;
    if (_unlocked) {
        drawVault(display);
    } else {
        drawLock(display);
    }
}

// Écran verrouillé : cadenas fermé + une pastille par touche saisie
void VaultViewOption::drawLock(Adafruit_GFX *display) {
    display->fillScreen(GxEPD_BLACK);
    display->setTextWrap(false);

    // Pastilles de progression (en haut)
    const int len = (int)strlen(VAULT_CODE);
    const int shown = _seqPos < len ? _seqPos : len;
    const int dotStep = 16;
    const int startX = 100 - (shown > 0 ? (shown - 1) * dotStep / 2 : 0);
    for (int i = 0; i < shown; i++) {
        display->fillCircle(startX + i * dotStep, 28, 5, GxEPD_WHITE);
    }

    // Anse : anneau + deux montants
    display->fillCircle(100, 82, 30, GxEPD_WHITE);
    display->fillCircle(100, 82, 18, GxEPD_BLACK);
    display->fillRect(70, 82, 12, 22, GxEPD_WHITE);
    display->fillRect(118, 82, 12, 22, GxEPD_WHITE);
    display->fillRect(82, 82, 36, 22, GxEPD_BLACK);

    // Corps + trou de serrure
    display->fillRoundRect(58, 104, 84, 64, 8, GxEPD_WHITE);
    display->fillCircle(100, 130, 8, GxEPD_BLACK);
    display->fillRect(96, 134, 8, 20, GxEPD_BLACK);

    // Texte centré en bas
    const char *msg = _wrong ? "Wrong code" : "Locked";
    int16_t x1, y1;
    uint16_t w, h;
    display->setTextColor(GxEPD_WHITE);
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
    display->getTextBounds(msg, 0, 0, &x1, &y1, &w, &h);
    display->setCursor(100 - (int16_t)(w / 2) - x1, 192);
    display->print(msg);
}

// La police n'a que l'ASCII : on remplace les accents courants (UTF-8) par leur
// équivalent sans accent. Le texte stocké en NVS reste intact.
std::string VaultViewOption::foldToAscii(const char *s) {
    // U+00C0..U+00FF (lead byte 0xC3, 2e octet 0x80..0xBF)
    static const char *LATIN1[64] = {
        "A","A","A","A","A","A","AE","C","E","E","E","E","I","I","I","I",
        "D","N","O","O","O","O","O","x","O","U","U","U","U","Y","Th","ss",
        "a","a","a","a","a","a","ae","c","e","e","e","e","i","i","i","i",
        "d","n","o","o","o","o","o","/","o","u","u","u","u","y","th","y"
    };
    std::string out;
    out.reserve(strlen(s));
    const uint8_t *p = reinterpret_cast<const uint8_t *>(s);
    while (*p) {
        uint8_t c = *p;
        if (c < 0x80) {
            out += (char)c;
            p++;
        } else if (c == 0xC3 && p[1] >= 0x80 && p[1] <= 0xBF) {
            out += LATIN1[p[1] - 0x80];
            p += 2;
        } else if (c == 0xC5 && (p[1] == 0x93 || p[1] == 0x92)) {      // œ Œ
            out += (p[1] == 0x93) ? "oe" : "OE";
            p += 2;
        } else if (c == 0xE2 && p[1] == 0x80 && p[2]) {                // ponctuation
            switch (p[2]) {
                case 0x98: case 0x99: out += '\''; break;               // ‘ ’
                case 0x9C: case 0x9D: out += '"';  break;               // “ ”
                case 0x93: case 0x94: out += '-';  break;               // – —
                case 0xA6: out += "...";           break;               // …
                default: break;
            }
            p += 3;
        } else if (c == 0xE2 && p[1] == 0x82 && p[2] == 0xAC) {        // €
            out += "EUR";
            p += 3;
        } else {
            // Autre séquence UTF-8 : on saute l'octet de tête et ses suites
            p++;
            while ((*p & 0xC0) == 0x80) p++;
        }
    }
    return out;
}

// Retour à la ligne par mots ; \n respectés ; mots trop longs coupés.
void VaultViewOption::wrapText(Adafruit_GFX *display, const std::string &text,
                               int16_t maxW, std::vector<std::string> &lines) {
    auto widthOf = [&](const std::string &s) -> int {
        int16_t x1, y1;
        uint16_t w, h;
        display->getTextBounds(s.c_str(), 0, 0, &x1, &y1, &w, &h);
        return (int)w;
    };

    std::string line, word;
    auto flushWord = [&]() {
        if (word.empty()) return;
        std::string trial = line.empty() ? word : line + " " + word;
        if (widthOf(trial) <= maxW) {
            line = trial;
        } else {
            if (!line.empty()) {
                lines.push_back(line);
                line.clear();
            }
            // Mot seul plus large que l'écran : découpe en morceaux
            while (word.size() > 1 && widthOf(word) > maxW) {
                size_t n = word.size();
                while (n > 1 && widthOf(word.substr(0, n)) > maxW) n--;
                lines.push_back(word.substr(0, n));
                word.erase(0, n);
            }
            line = word;
        }
        word.clear();
    };

    for (char c : text) {
        if (c == '\r') continue;
        if (c == '\n') {
            flushWord();
            lines.push_back(line);
            line.clear();
        } else if (c == ' ' || c == '\t') {
            flushWord();
        } else {
            word += c;
        }
    }
    flushWord();
    if (!line.empty() || lines.empty()) lines.push_back(line);
}

void VaultViewOption::drawVault(Adafruit_GFX *display) {
    display->fillScreen(_dark ? GxEPD_BLACK : GxEPD_WHITE);
    display->setTextColor(_dark ? GxEPD_WHITE : GxEPD_BLACK);
    display->setTextWrap(false);

    String raw = _nvs->getString(NVS_KEY);
    ESP_LOGI(TAG, "stored len=%d", raw.length());

    if (raw.isEmpty()) {
        _page = 0;
        _pageCount = 1;
        const char *msg = "Vault is empty";
        int16_t ex, ey;
        uint16_t ew, eh;
        display->setFont(VIEW_FONT);
        display->getTextBounds(msg, 0, 0, &ex, &ey, &ew, &eh);
        display->setCursor(100 - (int16_t)(ew / 2) - ex, 100);
        display->print(msg);
        return;
    }

    display->setFont(VIEW_FONT);
    std::vector<std::string> lines;
    wrapText(display, foldToAscii(raw.c_str()), TEXT_MAX_W, lines);

    _pageCount = (int)((lines.size() + LINES_PER_PAGE - 1) / LINES_PER_PAGE);
    if (_pageCount < 1) _pageCount = 1;
    if (_page >= _pageCount) _page = _pageCount - 1;
    if (_page < 0) _page = 0;

    for (int i = 0; i < LINES_PER_PAGE; i++) {
        size_t idx = (size_t)_page * LINES_PER_PAGE + i;
        if (idx >= lines.size()) break;
        display->setCursor(MARGIN_X, FIRST_BASELINE + i * LINE_STEP);
        display->print(lines[idx].c_str());
    }

    // Indicateur de page "n/m" en bas à droite (seulement si plusieurs pages)
    if (_pageCount > 1) {
        char buf[24];
        snprintf(buf, sizeof(buf), "%d/%d", _page + 1, _pageCount);
        int16_t x1, y1;
        uint16_t w, h;
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        display->getTextBounds(buf, 0, 0, &x1, &y1, &w, &h);
        display->setCursor(200 - MARGIN_X - (int16_t)w, FOOTER_BASELINE);
        display->print(buf);
    }
}
