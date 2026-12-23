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
#include <vector>
#include "VaultViewOption.h"
#include "defines_private.h"
#include "resources.h"
#include "log.h"

static const char *TAG = "Vault-View";
static const char *NVS_KEY = "vault";

// Read the stored text. Current storage is a blob (unlike NVS strings capped
// at ~4000 bytes, a blob holds up to ~15 KB on the 20 KB nvs partition).
// Older firmware stored a plain NVS string: fall back to it so existing data
// keeps rendering; the next save migrates the key to a blob.
static String loadStoredText(ArduinoNvs *nvs, const char *key) {
    if (nvs->getBlobSize(key) > 0) {
        std::vector<uint8_t> buf = nvs->getBlob(key);
        if (!buf.empty()) return String((const char *)buf.data(), buf.size());
    }
    return nvs->getString(key);
}

// Unlock sequence: S = Select, P = Prev, N = Next (only these letters).
// The code itself lives in defines_private.h (VAULT_CODE), so it is per-user
// and not baked into the tracked source. With 3 buttons, an N-key code has
// 3^N combinations (6 keys = 729). Back is never part of it: it leaves the
// screen. NOTE: the code must use only S/P/N — any other letter can never be
// entered and would lock the vault forever.

// Layout (200x200 screen, font without accents: ASCII 0x20-0x7E)
static const int16_t MARGIN_X       = 4;
static const int16_t TEXT_MAX_W     = 200 - 2 * MARGIN_X;
// Text font. To change the size, adjust the 3 values together:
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
    String text = loadStoredText(_nvs, NVS_KEY);
    if (text.isEmpty()) return "Vault is empty";
    return "Show stored text";
}

// Enter one key of the sequence. The result is only revealed once the
// complete sequence is entered (otherwise each key would reveal whether the start is correct).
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
            // Delay removed for immediate chaining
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
        // Entering the option: always locked at start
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
        // Per-option dark toggle removed: the global light/dark theme is
        // toggled via the Prev+Next chord (see Yanchy), not per-option.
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

void VaultViewOption::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {
    if (!_active) return;
    if (_unlocked) {
        drawVault(display);
    } else {
        drawLock(display);
    }
}

// Locked screen: closed padlock + one dot per entered key
void VaultViewOption::drawLock(Adafruit_GFX *display) {
    display->fillScreen(GxEPD_BLACK);
    display->setTextWrap(false);

    // Progress dots (at the top)
    const int len = (int)strlen(VAULT_CODE);
    const int shown = _seqPos < len ? _seqPos : len;
    const int dotStep = 16;
    const int startX = 100 - (shown > 0 ? (shown - 1) * dotStep / 2 : 0);
    for (int i = 0; i < shown; i++) {
        display->fillCircle(startX + i * dotStep, 28, 5, GxEPD_WHITE);
    }

    // Shackle: ring + two uprights
    display->fillCircle(100, 82, 30, GxEPD_WHITE);
    display->fillCircle(100, 82, 18, GxEPD_BLACK);
    display->fillRect(70, 82, 12, 22, GxEPD_WHITE);
    display->fillRect(118, 82, 12, 22, GxEPD_WHITE);
    display->fillRect(82, 82, 36, 22, GxEPD_BLACK);

    // Body + keyhole
    display->fillRoundRect(58, 104, 84, 64, 8, GxEPD_WHITE);
    display->fillCircle(100, 130, 8, GxEPD_BLACK);
    display->fillRect(96, 134, 8, 20, GxEPD_BLACK);

    // Text centered at the bottom
    const char *msg = _wrong ? "Wrong code" : "Locked";
    int16_t x1, y1;
    uint16_t w, h;
    display->setTextColor(GxEPD_WHITE);
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
    display->getTextBounds(msg, 0, 0, &x1, &y1, &w, &h);
    display->setCursor(100 - (int16_t)(w / 2) - x1, 192);
    display->print(msg);
}

// The Vault fonts cover Latin-1 (0x20-0xFF): map UTF-8 accented characters to
// their single Latin-1 byte so they render with the real glyph. Characters
// outside Latin-1 (œ, curly quotes, €…) fall back to ASCII. The text stored in
// NVS stays intact (UTF-8).
std::string VaultViewOption::foldToLatin1(const char *s) {
    std::string out;
    out.reserve(strlen(s));
    const uint8_t *p = reinterpret_cast<const uint8_t *>(s);
    while (*p) {
        uint8_t c = *p;
        if (c < 0x80) {
            out += (char)c;
            p++;
        } else if (c == 0xC2 && p[1] >= 0x80 && p[1] <= 0xBF) {
            // U+0080..U+00BF -> Latin-1 byte == code point
            out += (char)p[1];
            p += 2;
        } else if (c == 0xC3 && p[1] >= 0x80 && p[1] <= 0xBF) {
            // U+00C0..U+00FF (French accents) -> Latin-1 byte = code point
            out += (char)(p[1] + 0x40);
            p += 2;
        } else if (c == 0xC5 && (p[1] == 0x93 || p[1] == 0x92)) {      // œ Œ (not in Latin-1)
            out += (p[1] == 0x93) ? "oe" : "OE";
            p += 2;
        } else if (c == 0xE2 && p[1] == 0x80 && p[2]) {                // punctuation (not in Latin-1)
            switch (p[2]) {
                case 0x98: case 0x99: out += '\''; break;               // ' '
                case 0x9C: case 0x9D: out += '"';  break;               // " "
                case 0x93: case 0x94: out += '-';  break;               // – —
                case 0xA6: out += "...";           break;               // …
                default: break;
            }
            p += 3;
        } else if (c == 0xE2 && p[1] == 0x82 && p[2] == 0xAC) {        // € (not in Latin-1)
            out += "EUR";
            p += 3;
        } else {
            // Other UTF-8 sequence: skip the lead byte and its continuations
            p++;
            while ((*p & 0xC0) == 0x80) p++;
        }
    }
    return out;
}

// Word wrapping; \n preserved; words too long are cut.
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
            // Single word wider than the screen: split into chunks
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


namespace {
struct MdSegment {
    std::string text;
    const GFXfont *font;
};
struct MdRow {
    std::vector<MdSegment> segments;
    bool horizontal = false;
    int16_t height = 14;
};

static const GFXfont *FONT_NORMAL = &resources::ROBOTO_CONDENSED_REGULAR_8;
static const GFXfont *FONT_BOLD  = &resources::ROBOTO_CONDENSED_EXTRABOLD_8;
static const GFXfont *FONT_H1    = &resources::ROBOTO_CONDENSED_BOLD_12;
static const GFXfont *FONT_H2    = &resources::ROBOTO_CONDENSED_BOLD_10;
static const GFXfont *FONT_ITALIC = &resources::ROBOTO_CONDENSED_ITALIC_8;
static const GFXfont *FONT_BOLD_ITALIC = &resources::ROBOTO_CONDENSED_EXTRABOLDITALIC_8;

// Width must use glyph xAdvance (including spaces), not visible glyph bounds.
static int mdWidth(Adafruit_GFX *d, const std::string &s, const GFXfont *font) {
    (void)d;
    int width = 0;
    for (unsigned char c : s) {
        if (c < font->first || c > font->last) continue;
        const GFXglyph *glyph = &font->glyph[c - font->first];
        width += glyph->xAdvance;
    }
    return width;
}

static void mdAddWrapped(MdRow &row, std::string text, const GFXfont *font,
                         Adafruit_GFX *display, int maxWidth, std::vector<MdRow> &rows) {
    if (text.empty()) return;
    std::string candidate;
    // Word wrapping, while keeping the style attached to each segment.
    std::vector<std::string> words;
    std::string word;
    for (char c : text) {
        if (c == ' ' || c == '\t') {
            if (!word.empty()) { words.push_back(word); word.clear(); }
        } else word += c;
    }
    if (!word.empty()) words.push_back(word);
    for (const auto &wrd : words) {
        candidate.clear();
        for (auto &s : row.segments) candidate += s.text;
        if (!candidate.empty()) candidate += " ";
        candidate += wrd;
        int total = 0;
        for (auto &s : row.segments) total += mdWidth(display, s.text, s.font);
        if (!row.segments.empty()) total += mdWidth(display, " ", font);
        total += mdWidth(display, wrd, font);
        if (total > maxWidth && !row.segments.empty()) {
            rows.push_back(row);
            row = MdRow();
        }
        if (!row.segments.empty()) {
            // Add a separating space as a normal segment in the current style.
            row.segments.push_back({" ", font});
        }
        row.segments.push_back({wrd, font});
        row.height = (font == FONT_H1) ? 20 : (font == FONT_H2 ? 18 : 14);
    }
}
}

void VaultViewOption::drawVault(Adafruit_GFX *display) {
    display->fillScreen(themeBg());
    display->setTextColor(themeFg());
    display->setTextWrap(false);

    String raw = loadStoredText(_nvs, NVS_KEY);
    ESP_LOGI(TAG, "stored len=%d", raw.length());

    if (raw.isEmpty()) {
        _page = 0; _pageCount = 1;
        const char *msg = "Vault is empty";
        display->setFont(FONT_NORMAL);
        int16_t ex, ey; uint16_t ew, eh;
        display->getTextBounds(msg, 0, 0, &ex, &ey, &ew, &eh);
        display->setCursor(100 - (int16_t)(ew / 2) - ex, 100);
        display->print(msg);
        return;
    }

    std::string text = foldToLatin1(raw.c_str());
    std::vector<MdRow> rows;
    std::string sourceLine;
    MdRow row;

    auto flushRow = [&]() {
        if (!row.segments.empty()) rows.push_back(row);
        row = MdRow();
    };

    auto processLine = [&](std::string ln) {
        // Trim leading/trailing whitespace.
        while (!ln.empty() && (ln.front() == ' ' || ln.front() == '\t')) ln.erase(ln.begin());
        while (!ln.empty() && (ln.back() == ' ' || ln.back() == '\t' || ln.back() == '\r')) ln.pop_back();

        if (ln.empty()) { flushRow(); rows.push_back(MdRow()); return; }
        if (ln == "---") {
            flushRow();
            MdRow hr; hr.horizontal = true; hr.height = 14; rows.push_back(hr);
            return;
        }
        const GFXfont *lineFont = FONT_NORMAL;
        // Heading recognition: accept one or two # followed by whitespace or text.
        // H2 must be tested first; reject longer marker sequences (###).
        size_t markerCount = 0;
        while (markerCount < ln.size() && markerCount < 3 && ln[markerCount] == '#') markerCount++;
        if (markerCount == 2) {
            lineFont = FONT_H2;
            ln.erase(0, 2);
        } else if (markerCount == 1) {
            lineFont = FONT_H1;
            ln.erase(0, 1);
        }
        if (lineFont != FONT_NORMAL) {
            while (!ln.empty() && (ln.front() == ' ' || ln.front() == '\t')) ln.erase(ln.begin());
            flushRow();
            // Small breathing space before headings, especially after ordinary text
            // (the ruler at the top of the Vault may itself be literal user text).
            MdRow beforeHeading; beforeHeading.height = 4; rows.push_back(beforeHeading);
            // Collect heading wraps locally so each wrapped row retains the heading font/height.
            std::vector<MdRow> headingRows;
            MdRow heading;
            mdAddWrapped(heading, ln, lineFont, display, TEXT_MAX_W, headingRows);
            if (!heading.segments.empty()) headingRows.push_back(heading);
            const int16_t headingHeight = (lineFont == FONT_H1) ? 20 : 18;
            for (auto &hr : headingRows) { hr.height = headingHeight; rows.push_back(hr); }
            MdRow spacer; spacer.height = 1; rows.push_back(spacer); // minimal spacing after heading
            return;
        }

        // Inline Markdown: ***bold+italic***, **bold**, *italic*.
        // Markers are interpreted longest-first; unmatched markers remain literal.
        int style = 0; // 0 normal, 1 bold, 2 italic, 3 bold+italic
        std::string chunk;
        auto fontForStyle = [](int st) -> const GFXfont* {
            switch (st) {
                case 1: return FONT_BOLD;
                case 2: return FONT_ITALIC;
                case 3: return FONT_BOLD_ITALIC;
                default: return FONT_NORMAL;
            }
        };
        const GFXfont *font = FONT_NORMAL;
        for (size_t i = 0; i < ln.size();) {
            int markerLen = 0, nextStyle = style;
            if (i + 2 < ln.size() && ln.compare(i, 3, "***") == 0) {
                markerLen = 3; nextStyle = (style == 3) ? 0 : 3;
            } else if (i + 1 < ln.size() && ln.compare(i, 2, "**") == 0) {
                markerLen = 2; nextStyle = (style == 1) ? 0 : 1;
            } else if (ln[i] == '*') {
                markerLen = 1; nextStyle = (style == 2) ? 0 : 2;
            }
            if (markerLen) {
                if (!chunk.empty()) { mdAddWrapped(row, chunk, font, display, TEXT_MAX_W, rows); chunk.clear(); }
                style = nextStyle; font = fontForStyle(style); i += markerLen;
            } else { chunk += ln[i++]; }
        }
        if (!chunk.empty()) mdAddWrapped(row, chunk, font, display, TEXT_MAX_W, rows);
        flushRow();
    };

    for (char c : text) {
        if (c == '\n') { processLine(sourceLine); sourceLine.clear(); }
        else if (c != '\r') sourceLine += c;
    }
    if (!sourceLine.empty()) processLine(sourceLine);
    flushRow();

    // Build page ranges using the row heights available on the display.
    std::vector<size_t> pageStarts;
    pageStarts.push_back(0);
    int used = 0;
    for (size_t i = 0; i < rows.size(); ++i) {
        int h = rows[i].height;
        if (used + h > 176 && i > pageStarts.back()) {
            pageStarts.push_back(i);
            used = 0;
        }
        used += h;
    }
    _pageCount = (int)pageStarts.size();
    if (_pageCount < 1) _pageCount = 1;
    if (_page >= _pageCount) _page = _pageCount - 1;
    if (_page < 0) _page = 0;

    size_t begin = pageStarts[_page];
    size_t end = (_page + 1 < _pageCount) ? pageStarts[_page + 1] : rows.size();
    int16_t y = 12; // begin near the top edge
    for (size_t i = begin; i < end; ++i) {
        const MdRow &r = rows[i];
        if (r.horizontal) {
            // y is the text baseline; place the separator around the line's mid-height.
            int yy = y - 4; // center around the normal text line (cursor is baseline)
            const int16_t lineWidth = TEXT_MAX_W * 3 / 4; // centered, visually lighter than full-width
            const int16_t lineX = (200 - lineWidth) / 2;
            display->drawFastHLine(lineX, yy, lineWidth, themeFg());
            y += r.height;
            continue;
        }
        int16_t x = MARGIN_X;
        for (const auto &seg : r.segments) {
            display->setFont(seg.font);
            display->setCursor(x, y);
            display->print(seg.text.c_str());
            x += mdWidth(display, seg.text, seg.font);
        }
        y += r.height;
    }

    if (_pageCount > 1) {
        char buf[24];
        snprintf(buf, sizeof(buf), "%d/%d", _page + 1, _pageCount);
        int16_t x1, y1; uint16_t w, h;
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        display->getTextBounds(buf, 0, 0, &x1, &y1, &w, &h);
        display->setCursor(200 - MARGIN_X - (int16_t)w, FOOTER_BASELINE);
        display->print(buf);
    }
}
