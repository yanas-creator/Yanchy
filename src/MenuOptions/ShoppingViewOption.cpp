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
#include <algorithm>
#include <vector>
#include "ShoppingViewOption.h"
#include "TextFold.h"
#include "GreyStyle.h"
#include "resources.h"
#include "log.h"

static const char *TAG = "Shopping-View";
static const char *NVS_KEY = "shopping";
static const char *DONE_KEY = "shoppingDone";

// Read the stored text (blob, with legacy NVS-string fallback, as Notes does).
static String loadStoredText(ArduinoNvs *nvs, const char *key) {
    if (nvs->getBlobSize(key) > 0) {
        std::vector<uint8_t> buf = nvs->getBlob(key);
        if (!buf.empty()) return String((const char *)buf.data(), buf.size());
    }
    return nvs->getString(key);
}

// One item per non-empty line, trimmed. Display text is folded to Latin-1.
static std::vector<std::string> loadItems(ArduinoNvs *nvs) {
    std::vector<std::string> items;
    String raw = loadStoredText(nvs, NVS_KEY);
    String line;
    for (size_t i = 0; i <= raw.length(); ++i) {
        char c = (i < raw.length()) ? raw[i] : '\n';
        if (c == '\n') {
            size_t b = 0, e = line.length();
            while (b < e && (line[b] == ' ' || line[b] == '\t' || line[b] == '\r')) b++;
            while (e > b && (line[e - 1] == ' ' || line[e - 1] == '\t' || line[e - 1] == '\r')) e--;
            if (e > b) items.push_back(foldToLatin1(line.substring(b, e).c_str()));
            line = "";
        } else if (c != '\r') {
            line += c;
        }
    }
    return items;
}

// Strike-through flags: one byte per item (0/1), stored as an NVS blob so they
// survive deep sleep. Padded / truncated to the current item count.
// shortcut: flags are positional — editing the list via the portal can shift
// them across items; upgrade to text-keyed flags if that ever bites.
static std::vector<uint8_t> loadDoneFlags(ArduinoNvs *nvs, size_t count) {
    std::vector<uint8_t> done;
    if (nvs->getBlobSize(DONE_KEY) > 0) {
        std::vector<uint8_t> buf = nvs->getBlob(DONE_KEY);
        done.assign(buf.begin(), buf.end());
    }
    done.resize(count, 0);
    return done;
}

// A line starting with '#' is a section header: shown inverted, and skipped by
// the cursor (not selectable, not strikable). The '#' marker is stripped for display.
static bool isHeader(const std::string &s) {
    return !s.empty() && s[0] == '#';
}

// Display text of a header: drop the leading '#' and trim spaces.
static std::string headerText(const std::string &s) {
    size_t b = 1;                       // skip the '#'
    size_t e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t')) b++;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t')) e--;
    return s.substr(b, e - b);
}

// First selectable (non-header) index, or -1 if the list holds only headers.
static int firstSelectable(const std::vector<std::string> &items) {
    for (size_t i = 0; i < items.size(); ++i)
        if (!isHeader(items[i])) return (int)i;
    return -1;
}

// Next selectable index after `from` (wrapping); `from` itself is only returned
// when it is the sole selectable item. -1 if there is none.
static int nextSelectable(const std::vector<std::string> &items, int from) {
    int n = (int)items.size();
    if (n == 0) return -1;
    for (int k = 1; k <= n; ++k) {
        int idx = (from + k) % n;
        if (!isHeader(items[idx])) return idx;
    }
    return -1;
}

// Previous selectable index before `from` (wrapping); -1 if there is none.
static int prevSelectable(const std::vector<std::string> &items, int from) {
    int n = (int)items.size();
    if (n == 0) return -1;
    for (int k = 1; k <= n; ++k) {
        int idx = (from - k + n) % n;
        if (!isHeader(items[idx])) return idx;
    }
    return -1;
}

// Layout (200x200 screen): fixed 19 px rows, footer page indicator at y=197.
static const int16_t MARGIN_X = 4;
static const int16_t TEXT_MAX_W = 200 - 2 * MARGIN_X;
static const int16_t TOP_Y = 12;
static const int16_t ROW_H = 18;
static const int ROWS_PER_PAGE = 10;  // 10 rows: last baseline 12+9*18=174, footer ink from 184

static const GFXfont *FONT_NORMAL = &resources::ROBOTO_CONDENSED_REGULAR_10;

// Page start indices. A new page begins at item i (i > 0) when i is a section
// header, or when the current page is already full (ROWS_PER_PAGE rows).
// Returns the start index of every page.
static std::vector<size_t> computePageStarts(const std::vector<std::string> &items) {
    std::vector<size_t> starts;
    if (items.empty()) return starts;
    starts.push_back(0);
    size_t rowsInPage = 1;   // item 0 is the first row of page 0
    for (size_t i = 1; i < items.size(); ++i) {
        bool headerBreak = isHeader(items[i]);   // any '#' starts a new page...
        if (headerBreak || rowsInPage >= (size_t)ROWS_PER_PAGE) {
            starts.push_back(i);
            rowsInPage = 1;   // ...and item i is the first row of the new page
        } else {
            rowsInPage++;
        }
    }
    return starts;
}

// Cut a too-long line so it fits maxW, marking the cut with "..".
static std::string fitToWidth(Adafruit_GFX *display, const std::string &text, int16_t maxW) {
    int16_t x1, y1; uint16_t w, h;
    display->getTextBounds(text.c_str(), 0, 0, &x1, &y1, &w, &h);
    if (w <= maxW) return text;
    std::string out = text;
    while (out.size() > 2) {
        out.erase(out.size() - 1);
        display->getTextBounds((out + "..").c_str(), 0, 0, &x1, &y1, &w, &h);
        if (w <= maxW) return out + "..";
    }
    return "..";
}

bool ShoppingViewOption::_active = false;
int  ShoppingViewOption::_cursor = 0;

ShoppingViewOption::ShoppingViewOption(ArduinoNvs *nvs) : _nvs(nvs) {}

std::string ShoppingViewOption::getTitle() {
    return ">View List";
}

std::string ShoppingViewOption::getDescription(const StackPage &stackPage) {
    if (_active) return "";
    size_t count = loadItems(_nvs).size();
    if (count == 0) return "List is empty";
    return std::to_string(count) + " item" + (count > 1 ? "s" : "");
}

void ShoppingViewOption::onNextButtonPressed() {
    if (!_active) return;
    std::vector<std::string> items = loadItems(_nvs);
    if (items.empty()) return;
    int next = nextSelectable(items, _cursor);   // headers are skipped
    if (next >= 0) _cursor = next;
}

void ShoppingViewOption::onPrevButtonPressed() {
    if (!_active) return;
    std::vector<std::string> items = loadItems(_nvs);
    if (items.empty()) return;
    int prev = prevSelectable(items, _cursor);   // headers are skipped
    if (prev >= 0) _cursor = prev;
}

bool ShoppingViewOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        // Entering the option: cursor on the first selectable item, show the list.
        _active = true;
        std::vector<std::string> items = loadItems(_nvs);
        int first = firstSelectable(items);
        _cursor = (first >= 0) ? first : 0;
        return true;
    }
    // Already viewing: SELECT strikes / un-strikes the item under the cursor.
    strikeToggle();
    return false;
}

void ShoppingViewOption::onBackButtonPressed() {
    _active = false;
    _cursor = 0;
}

void ShoppingViewOption::strikeToggle() {
    std::vector<std::string> items = loadItems(_nvs);
    if (items.empty()) return;
    if (_cursor < 0 || _cursor >= (int)items.size()) return;
    if (isHeader(items[_cursor])) return;   // section headers are not strikable
    std::vector<uint8_t> done = loadDoneFlags(_nvs, items.size());
    done[_cursor] = done[_cursor] ? 0 : 1;
    _nvs->setBlob(DONE_KEY, done.data(), done.size());
    ESP_LOGI(TAG, "strike item %d -> %d", _cursor, (int)done[_cursor]);
}

void ShoppingViewOption::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {
    if (!_active) return;
    drawList(display);
}

void ShoppingViewOption::drawList(Adafruit_GFX *display) {
    // GREY draws (cursor band) dither through a GreyStyle wrapper, as the games do.
    GreyStyle styled(static_cast<GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> *>(display));
    display->fillScreen(themeBg());
    display->setTextColor(themeFg());
    display->setFont(FONT_NORMAL);
    display->setTextWrap(false);

    std::vector<std::string> items = loadItems(_nvs);
    std::vector<uint8_t> done = loadDoneFlags(_nvs, items.size());

    if (items.empty()) {
        _cursor = 0;
        const char *msg = "Shopping list is empty";
        display->setFont(FONT_NORMAL);
        int16_t ex, ey; uint16_t ew, eh;
        display->getTextBounds(msg, 0, 0, &ex, &ey, &ew, &eh);
        display->setCursor(100 - (int16_t)(ew / 2) - ex, 100);
        display->print(msg);
        return;
    }

    if (_cursor >= (int)items.size()) _cursor = (int)items.size() - 1;
    if (_cursor < 0) _cursor = 0;

    // Pages are not fixed 10-row chunks: a section header (not at the head) and
    // a full page both force a new page. Find the page holding the cursor.
    std::vector<size_t> starts = computePageStarts(items);
    int pageCount = (int)starts.size();
    int page = 0;
    for (int p = 0; p < pageCount; ++p) {
        if ((int)starts[p] <= _cursor) page = p;
    }
    size_t begin = starts[page];
    size_t end = (page + 1 < pageCount) ? starts[page + 1] : items.size();

    // Cursor marker: a ">" drawn in front of the selected item (no inverted
    // block — lighter on the e-ink and on the battery).
    int16_t ax1, ay1; uint16_t aw, ah;
    display->getTextBounds(">", 0, 0, &ax1, &ay1, &aw, &ah);
    const int16_t ARROW_W = (int16_t)aw + 2;

    for (size_t i = begin; i < end; ++i) {
        int16_t y = TOP_Y + (int16_t)((i - begin) * ROW_H);
        bool isCursor = ((int)i == _cursor);
        bool header = isHeader(items[i]);
        // Headers are never the cursor (skipped by navigation), so no ">" marker.
        int16_t textX = (isCursor && !header) ? MARGIN_X + ARROW_W : MARGIN_X;
        std::string text = header ? fitToWidth(display, headerText(items[i]), TEXT_MAX_W)
                                  : fitToWidth(display, items[i],
                                               isCursor ? TEXT_MAX_W - ARROW_W : TEXT_MAX_W);

        // Ink bounds: getTextBounds returns ABSOLUTE coords (ty1 already
        // includes the cursor y), so the strike mid is just ty1 + th/2.
        int16_t tx1, ty1; uint16_t tw, th;
        display->getTextBounds(text.c_str(), textX, y, &tx1, &ty1, &tw, &th);
        int16_t textMid = ty1 + (int16_t)(th / 2);

        if (header) {
            // Section header: full-width inverted bar, text knocked out in bg.
            display->fillRect(0, ty1 - 2, 200, (int16_t)th + 4, themeFg());
            display->setTextColor(themeBg());
            display->setCursor(textX, y);
            display->print(text.c_str());
            display->setTextColor(themeFg());
            continue;
        }

        if (isCursor) {
            // Cursor line sits on a grey band (dithered) so it stands out; the ">"
            // marker alone was too faint on the e-ink.
            styled.fillRect(0, ty1 - 2, 200, (int16_t)th + 4, GREY);
            display->setCursor(MARGIN_X, y);
            display->print(">");
        }
        display->setCursor(textX, y);
        display->print(text.c_str());

        if (done[i]) {
            // Strike-through: 3 px thick bar at the vertical middle of the ink.
            display->fillRect(textX, textMid - 1, tw, 3, themeFg());
        }
    }

    if (pageCount > 1) {
        char buf[24];
        snprintf(buf, sizeof(buf), "%d/%d", page + 1, pageCount);
        int16_t x1, y1; uint16_t w, h;
        display->setFont(FONT_NORMAL);
        display->getTextBounds(buf, 0, 0, &x1, &y1, &w, &h);
        display->setCursor(200 - MARGIN_X - (int16_t)w, 197);
        display->print(buf);
    }
}