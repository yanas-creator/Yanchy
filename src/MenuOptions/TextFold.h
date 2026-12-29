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
#ifndef YANCHY_TEXTFOLD_H
#define YANCHY_TEXTFOLD_H

#include <string>
#include <cstring>

// The Notes / Vault / Shopping fonts cover Latin-1 (0x20-0xFF): map UTF-8
// accented characters to their single Latin-1 byte so they render with the
// real glyph. Characters outside Latin-1 (œ, curly quotes, €…) fall back to
// ASCII. The text stored in NVS stays intact (UTF-8).
inline std::string foldToLatin1(const char *s) {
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

#endif // YANCHY_TEXTFOLD_H