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

#include "TideOption.h"
#include "Yanchy.h"
#include "resources.h"
#include <Tides.h>
#include <cmath>
#include <cstdio>

extern Yanchy yanchy;

bool TideOption::_active = false;

TideOption::TideOption() = default;

std::string TideOption::getTitle() {
    return ">Tides";
}

std::string TideOption::getDescription(const StackPage& stackPage) {
    if (_active) return "";
    if (_computing) return "Calculating...";
    return "Concarneau";
}

void TideOption::onNextButtonPressed() {}
void TideOption::onPrevButtonPressed() {}

bool TideOption::onSelectButtonPressed(const StackPage& stackPage) {

    _computing = true;

    extern Yanchy yanchy;
    yanchy.updateMenu();
    yanchy.getScreen().update(true);

    if (!stackPage.selected) {
        computeTideState();   // calcul uniquement à l'entrée plein écran
        _active = true;
        return true;
    }
    return false;
}

void TideOption::onBackButtonPressed() {
    _active = false;
}

bool TideOption::isRunning() {
    return _active;
}

// ---------------------------------------------------------------------------
// Conversion DateTime Yanchy → time_t (UTC direct)
// ---------------------------------------------------------------------------
time_t TideOption::toEpochUTC(const DateTime& dt) {
    tmElements_t tm;
    tm.Year   = (2000 + dt.year) - 1970;
    tm.Month  = dt.month;
    tm.Day    = dt.day;
    tm.Hour   = dt.hour;
    tm.Minute = dt.minute;
    tm.Second = dt.second;
    tm.Wday   = 0;

    return makeTime(tm);
}

// ---------------------------------------------------------------------------
void TideOption::ensureStation() {
    if (_stationOk) return;
    _stationOk = setStation("Concarneau");
    if (!_stationOk) {
        _stationOk = setStation("CONCARNEAU");
    }
}

void TideOption::computeTideState() {
    ensureStation();
    if (!_stationOk) {
        _hasData = false;
        return;
    }

    const auto& local = yanchy.getScreenInfo().time;
    int year  = 2000 + local.year;
    int month = local.month;
    int day   = local.day;
    float nowH = local.hour + local.minute / 60.0f + local.second / 3600.0f;
    // nowH -= 0.25f; // Substracts 15 min. to be egal at  https://mareespeche.com/fr/bretagne-atlantique/concarneau#_coefficient_marees
    // It's not a good idea 
    TideInfo ti = tides(year, month, day);
    if (ti.numEvents == 0) {
        _hasData = false;
        return;
    }

    _morningCoefficient = ti.morningCoefficient;
    _afternoonCoefficient =  ti.afternoonCoefficient;

    // Événements hier / aujourd'hui / demain (heures relatives à minuit du jour courant)
    struct Ev { float t; bool peak; };
    Ev evs[24];
    int nEv = 0;

    static const int dim[] = {0,31,28,31,30,31,30,31,31,30,31,30,31};
    auto daysInMonth = [](int y, int m) {
        int d = dim[m];
        if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || (y % 400 == 0))) d = 29;
        return d;
    };

    // Hier
    int y0 = year, m0 = month, d0 = day - 1;
    if (d0 < 1) {
        m0--;
        if (m0 < 1) { m0 = 12; y0--; }
        d0 = daysInMonth(y0, m0);
    }
    TideInfo ti0 = tides(y0, m0, d0);
    for (int i = 0; i < ti0.numEvents && nEv < 24; i++)
        evs[nEv++] = { ti0.events[i].time - 24.0f, ti0.events[i].isPeak };

    // Aujourd'hui
    for (int i = 0; i < ti.numEvents && nEv < 24; i++)
        evs[nEv++] = { ti.events[i].time, ti.events[i].isPeak };

    // Demain
    int y2 = year, m2 = month, d2 = day + 1;
    if (d2 > daysInMonth(y2, m2)) { d2 = 1; m2++; if (m2 > 12) { m2 = 1; y2++; } }
    TideInfo ti2 = tides(y2, m2, d2);
    for (int i = 0; i < ti2.numEvents && nEv < 24; i++)
        evs[nEv++] = { ti2.events[i].time + 24.0f, ti2.events[i].isPeak };

    // Trier par temps croissant (insertion, n petit)
    for (int i = 1; i < nEv; i++) {
        Ev key = evs[i];
        int j = i - 1;
        while (j >= 0 && evs[j].t > key.t) {
            evs[j + 1] = evs[j];
            j--;
        }
        evs[j + 1] = key;
    }

    // Dernière et prochaine extrémité (tous types)
    float lastT = -1e9f, nextT = 1e9f;
    bool lastPeak = false, nextPeak = false;
    float lastHigh = -1e9f, nextHigh = 1e9f;
    float lastLow  = -1e9f, nextLow  = 1e9f;

    for (int i = 0; i < nEv; i++) {
        float t = evs[i].t;
        bool peak = evs[i].peak;
        if (t <= nowH) {
            lastT = t; lastPeak = peak;
            if (peak) { if (t > lastHigh) lastHigh = t; }
            else      { if (t > lastLow)  lastLow  = t; }
        } else {
            if (t < nextT) { nextT = t; nextPeak = peak; }
            if (peak) { if (t < nextHigh) nextHigh = t; }
            else      { if (t < nextLow)  nextLow  = t; }
        }
    }

    if (lastHigh < -1e8f) lastHigh = nextHigh - 12.42f;
    if (nextHigh >  1e8f) nextHigh = lastHigh + 12.42f;
    if (lastLow  < -1e8f) lastLow  = nextLow  - 12.42f;
    if (nextLow  >  1e8f) nextLow  = lastLow  + 12.42f;

    // Cycle en cours (demi-période de l'aiguille) :
    float period = nextHigh - lastHigh;
    if (period < 6.0f || period > 15.0f) period = 12.42f;
    float elapsed = nowH - lastHigh;
    if (elapsed < 0) elapsed += 24.0f;
    float phase = elapsed / period; // 0..1
    if (phase < 0) phase = 0;
    if (phase > 1) phase = 1;

    auto mod24 = [](float t) {
        while (t < 0) t += 24.0f;
        while (t >= 24.0f) t -= 24.0f;
        return t;
    };

    // CORRECTION APPORTÉE ICI :
    // On conserve votre logique (Alternance selon la phase du cycle) 
    // mais sécurisée pour éviter les valeurs par défaut aberrantes (comme 00:30)
    // en vérifiant que lastHigh / lastLow ont bien trouvé une valeur valide.
    if (phase < 0.5f) {
        _nextHighHours = mod24(lastHigh > -1e8f ? lastHigh : (nextHigh - 12.42f));
        _nextLowHours  = mod24(nextLow  <  1e8f ? nextLow  : (lastLow  + 12.42f));
    } else {
        _nextHighHours = mod24(nextHigh <  1e8f ? nextHigh : (lastHigh + 12.42f));
        _nextLowHours  = mod24(lastLow  > -1e8f ? lastLow  : (nextLow  - 12.42f));
    }

    _angleDeg = fmodf(phase * 360.0f, 360.0f);
    if (_angleDeg < 0) _angleDeg += 360.0f;

    _hasData = true;
}

// ---------------------------------------------------------------------------
// Dessin de l'horloge classique (plein écran 200×200 - Style fond noir)
// ---------------------------------------------------------------------------
void TideOption::drawFullScreenClock(Adafruit_GFX* display) {
    display->fillScreen(GxEPD_BLACK);
    display->setTextColor(GxEPD_WHITE);
    display->setTextWrap(false);

    const int cx = 100;
    const int cy = 88;
    const int radius = 40;

    int16_t x1, y1;
    uint16_t w, h;

    // --- MH : HH:mm centré au-dessus du cadran ---
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
    char highLabel[24];
    {
        int hh = (int)_nextHighHours;
        int mm = (int)((_nextHighHours - hh) * 60.0f + 0.5f);
        if (mm >= 60) { mm = 0; hh = (hh + 1) % 24; }
        snprintf(highLabel, sizeof(highLabel), "Hi %02d:%02d", hh, mm);
    }
    display->getTextBounds(highLabel, 0, 0, &x1, &y1, &w, &h);
    display->setCursor((200 - w) / 2, 30);
    display->print(highLabel);

    // --- MB : HH:mm centré en-dessous du cadran ---
    char lowLabel[24];
    {
        int hh = (int)_nextLowHours;
        int mm = (int)((_nextLowHours - hh) * 60.0f + 0.5f);
        if (mm >= 60) { mm = 0; hh = (hh + 1) % 24; }
        snprintf(lowLabel, sizeof(lowLabel), "Lo %02d:%02d", hh, mm);
    }
    display->getTextBounds(lowLabel, 0, 0, &x1, &y1, &w, &h);
    display->setCursor((200 - w) / 2, 164);
    display->print(lowLabel);

    // --- Station tout en bas (plus discret) ---
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    const char* station = "Concarneau";
    display->getTextBounds(station, 0, 0, &x1, &y1, &w, &h);
    display->setCursor((200 - w) / 2, 186);
    display->print(station);


   // --- Coefficients : Matin à gauche, Après-midi calé à droite ---
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
    char buf[16];

    // Coefficient Matin à gauche (avec une petite marge de 10 pixels)
    snprintf(buf, sizeof(buf), "%d", _morningCoefficient);
    display->setCursor(10, 194);
    display->print(buf);

    // Coefficient Après-midi calé à droite (marge de 10 pixels par rapport au bord)
    snprintf(buf, sizeof(buf), "%d", _afternoonCoefficient);
    display->getTextBounds(buf, 0, 0, &x1, &y1, &w, &h);
    display->setCursor(200 - w - 10, 194);
    display->print(buf);
    // --- Flèches circulaires tournantes avec pointes plus grandes ---
    int arrowRadius = radius + 7;

    // Arc droit (descendant, s'arrête avant 06:00)
    for (float ang = -85.0f; ang <= 85.0f; ang += 1.0f) {
        float rad = ang * DEG_TO_RAD;
        int px = cx + (int)(arrowRadius * cosf(rad));
        int py = cy + (int)(arrowRadius * sinf(rad));
        display->drawPixel(px, py, GxEPD_WHITE);
        display->drawPixel(px + 1, py, GxEPD_WHITE);
        display->drawPixel(px, py + 1, GxEPD_WHITE);
        display->drawPixel(px + 2, py, GxEPD_WHITE);
        display->drawPixel(px, py + 2, GxEPD_WHITE);
    }
    // Grande pointe de flèche en bas (pointe sur 06:00)
    display->fillTriangle(cx, cy + arrowRadius, cx + 7, cy + arrowRadius - 7, cx + 9, cy + arrowRadius + 4, GxEPD_WHITE);

    // Arc gauche (montant, s'arrête avant 12:00)
    for (float ang = 100.0f; ang <= 265.0f; ang += 1.0f) {
        float rad = ang * DEG_TO_RAD;
        int px = cx + (int)(arrowRadius * cosf(rad));
        int py = cy + (int)(arrowRadius * sinf(rad));
        display->drawPixel(px, py, GxEPD_WHITE);
        display->drawPixel(px + 1, py, GxEPD_WHITE);
        display->drawPixel(px, py + 1, GxEPD_WHITE);
        display->drawPixel(px + 2, py, GxEPD_WHITE);
        display->drawPixel(px, py + 2, GxEPD_WHITE);
    }
    // Grande pointe de flèche en haut (pointe sur 12:00)
    display->fillTriangle(cx, cy - arrowRadius, cx - 7, cy - arrowRadius + 7, cx - 9, cy - arrowRadius - 4, GxEPD_WHITE);

    // Repères (12 positions)
    for (int i = 0; i < 12; i++) {
        float a = (i * 30.0f - 90.0f) * DEG_TO_RAD;
        float dx = cosf(a);
        float dy = sinf(a);

        int px1 = cx + (int)(dx * (radius - 3));
        int py1 = cy + (int)(dy * (radius - 3));
        int px2 = cx + (int)(dx * (radius + 1));
        int py2 = cy + (int)(dy * (radius + 1));
        display->drawLine(px1, py1, px2, py2, GxEPD_WHITE);
    }

    // --- Aiguille ---
    float a = (_angleDeg - 90.0f) * DEG_TO_RAD;
    float length = 32.0f;
    float width  = 12.0f;

    float tip_x  = cx + length * cosf(a);
    float tip_y  = cy + length * sinf(a);
    float rear_x = cx - 7.0f * cosf(a);
    float rear_y = cy - 7.0f * sinf(a);

    float bl_x = cx + (width / 2.0f) * cosf(a + PI / 2);
    float bl_y = cy + (width / 2.0f) * sinf(a + PI / 2);
    float br_x = cx + (width / 2.0f) * cosf(a - PI / 2);
    float br_y = cy + (width / 2.0f) * sinf(a - PI / 2);

    display->fillTriangle(tip_x, tip_y, bl_x, bl_y, br_x, br_y, GxEPD_WHITE);
    display->fillTriangle(rear_x, rear_y, bl_x, bl_y, br_x, br_y, GxEPD_WHITE);
    display->fillCircle(cx, cy, 3, GxEPD_WHITE);
}

// ---------------------------------------------------------------------------
// Aperçu dans la boîte du menu (72 px de haut)
// ---------------------------------------------------------------------------
void TideOption::drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected) {
    if (_active) {
        // Données déjà calculées dans onSelectButtonPressed
        if (!_hasData) {
            computeTideState();
        }
        drawFullScreenClock(display);
    }
    // Pas d'aperçu / pas de calcul dans la boîte du menu
}
