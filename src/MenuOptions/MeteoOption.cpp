/*
This file is part of Yanchy.
Copyright 2026, Yanas <sebastien.motala@gmail.com>
*/
#include "MeteoOption.h"
#include "Yanchy.h"
#include "resources.h"
#include "meteo_resources.h"
#include <cstdio>
#include <cstring>
#include <cmath>
#include <pgmspace.h>

extern Yanchy yanchy;

bool MeteoOption::_active = false;

// ---------------------------------------------------------------------------
// Mapping OpenWeatherMap weather id → icônes 32x32 (meteo_resources.h)
// Bit 0 = trait (noir sur blanc) → on dessine les bits à 0 en blanc sur fond noir
// ---------------------------------------------------------------------------
static const unsigned char* iconForWeatherId(int id, bool night) {
    if (id >= 200 && id < 300) return WEATHER_LIGHTNING_IMAGE;
    if (id >= 300 && id < 400) return WEATHER_RAINY_IMAGE;      // bruine
    if (id >= 500 && id < 502) return WEATHER_RAINY_IMAGE;
    if (id >= 502 && id < 600) return WEATHER_POURING_IMAGE;    // pluie forte
    if (id >= 600 && id < 700) return WEATHER_SNOWY_IMAGE;
    if (id >= 700 && id < 800) return WEATHER_FOG_IMAGE;
    if (id == 800) return night ? WEATHER_NIGHT_IMAGE : WEATHER_SUNNY_IMAGE;
    if (id == 801 || id == 802)
        return night ? WEATHER_NIGHT_PARTLY_CLOUDY_IMAGE : WEATHER_PARTLY_CLOUDY_IMAGE;
    if (id == 803 || id == 804) return WEATHER_CLOUDY_IMAGE;
    return WEATHER_CLOUDS_IMAGE;
}

// Dessine icône 32x32 (bits 0 = trait) en blanc sur fond noir.
// Réduction par moyenne pondérée des surfaces (box filter) puis seuillage :
// un pixel destination est allumé si les pixels "trait" couvrent au moins
// ICON_INK_THRESHOLD % de sa surface. Bien meilleur que le plus proche voisin
// (traits réguliers, pas de pixels fins perdus). Calcul 100 % entier.
static constexpr int ICON_INK_THRESHOLD = 40; // % ; plus bas = traits plus épais

static void drawMeteoIcon(Adafruit_GFX* d, int16_t x, int16_t y,
                          const unsigned char* bmp,
                          int dstW, int dstH, uint16_t color) {
    constexpr int SRC_W = 32;
    constexpr int SRC_H = 32;
    const int rowBytes = SRC_W / 8; // 4

    auto isInk = [&](int sx, int sy) -> bool {
        uint8_t b = pgm_read_byte(&bmp[sy * rowBytes + (sx >> 3)]);
        return (b & (0x80 >> (sx & 7))) == 0; // bit 0 = trait
    };

    // Taille native : copie directe
    if (dstW == SRC_W && dstH == SRC_H) {
        for (int dy = 0; dy < SRC_H; dy++)
            for (int dx = 0; dx < SRC_W; dx++)
                if (isInk(dx, dy)) d->drawPixel(x + dx, y + dy, color);
        return;
    }

    // Unités : en x, un pixel source = dstW, un pixel destination = SRC_W
    // (idem en y avec dstH / SRC_H). La surface d'un pixel destination vaut
    // donc SRC_W * SRC_H dans ces unités.
    const long full = (long)SRC_W * SRC_H;
    for (int dy = 0; dy < dstH; dy++) {
        const int y0 = dy * SRC_H;          // bord haut du pixel dest.
        const int y1 = y0 + SRC_H;          // bord bas
        const int syFirst = y0 / dstH;
        const int syLast  = (y1 - 1) / dstH;
        for (int dx = 0; dx < dstW; dx++) {
            const int x0 = dx * SRC_W;
            const int x1 = x0 + SRC_W;
            const int sxFirst = x0 / dstW;
            const int sxLast  = (x1 - 1) / dstW;

            long ink = 0;
            for (int sy = syFirst; sy <= syLast && sy < SRC_H; sy++) {
                const int oy = min((sy + 1) * dstH, y1) - max(sy * dstH, y0);
                if (oy <= 0) continue;
                for (int sx = sxFirst; sx <= sxLast && sx < SRC_W; sx++) {
                    if (!isInk(sx, sy)) continue;
                    const int ox = min((sx + 1) * dstW, x1) - max(sx * dstW, x0);
                    if (ox > 0) ink += (long)ox * oy;
                }
            }
            if (ink * 100 >= (long)ICON_INK_THRESHOLD * full) {
                d->drawPixel(x + dx, y + dy, color);
            }
        }
    }
}

static bool isNightHour(int hour) {
    return (hour < 7 || hour >= 20);
}

static void printCentered(Adafruit_GFX* d, const char* s, int16_t cx, int16_t baseline) {
    int16_t x1, y1;
    uint16_t w, h;
    d->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
    d->setCursor(static_cast<int16_t>(cx - static_cast<int16_t>(w / 2)), baseline);
    d->print(s);
}

std::string MeteoOption::getTitle() {
    return ">Weather";
}

std::string MeteoOption::getDescription(const StackPage& stackPage) {
    if (_active) return "";

    MeteoCacheData d;
    if (!MeteoCache::load(d)) {
        return "No data";
    }
    char ts[24];
    MeteoCache::formatTimestamp(d.fetchedAt, ts, sizeof(ts));
    if (d.currentTemp > -900.0f) {
        char buf[48];
        snprintf(buf, sizeof(buf), "%.0fC %s", d.currentTemp, ts);
        return std::string(buf);
    }
    return std::string(ts);
}

bool MeteoOption::onSelectButtonPressed(const StackPage& stackPage) {
    if (stackPage.selected) return false;

    _hasData = MeteoCache::load(_data);
    if (!_hasData) {
        yanchy.updateMenu();
        yanchy.getScreen().update(true);
        return false;
    }
    _active = true;
    return true;
}

void MeteoOption::onBackButtonPressed() {
    _active = false;
}

const char* MeteoOption::weatherLabel(int id) {
    if (id >= 200 && id < 300) return "Orage";
    if (id >= 300 && id < 400) return "Bruine";
    if (id >= 500 && id < 510) return "Pluie";
    if (id >= 511 && id < 520) return "Pluie g.";
    if (id >= 520 && id < 600) return "Averses";
    if (id >= 600 && id < 700) return "Neige";
    if (id >= 700 && id < 800) return "Brouillard";
    if (id == 800) return "Clair";
    if (id == 801) return "Peu nuag.";
    if (id == 802) return "Nuageux";
    if (id == 803 || id == 804) return "Couvert";
    return "Meteo";
}

// Bandeau de section : pastille blanche (texte noir) + filet jusqu'au bord droit
static void drawSectionHeader(Adafruit_GFX* d, const char* label, int16_t baseline) {
    int16_t x1, y1;
    uint16_t w, h;
    d->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
    d->getTextBounds(label, 0, baseline, &x1, &y1, &w, &h);
    const int16_t padX = 4, padY = 2;
    const int16_t rx = 2;
    const int16_t ry = y1 - padY;
    const int16_t rw = (int16_t)w + 2 * padX;
    const int16_t rh = (int16_t)h + 2 * padY;
    d->fillRect(rx, ry, rw, rh, GxEPD_WHITE);
    d->setTextColor(GxEPD_BLACK);
    d->setCursor(rx + padX - x1, baseline);
    d->print(label);
    d->setTextColor(GxEPD_WHITE);
    const int16_t lx = rx + rw + 3;
    d->drawFastHLine(lx, ry + rh / 2, 198 - lx, GxEPD_WHITE);
}

// Affiche s avec la plus grande police qui tient dans maxW, sinon tronque.
static void printFitted(Adafruit_GFX* d, const char* src, int16_t x, int16_t baseline, int16_t maxW) {
    char buf[24];
    strncpy(buf, src, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    const GFXfont* fonts[] = {
        &resources::ROBOTO_CONDENSED_BOLD_12,
        &resources::ROBOTO_CONDENSED_BOLD_10,
        &resources::ROBOTO_CONDENSED_BOLD_8,
    };
    int16_t x1, y1;
    uint16_t w, h;
    for (const GFXfont* f : fonts) {
        d->setFont(f);
        d->getTextBounds(buf, 0, 0, &x1, &y1, &w, &h);
        if ((int16_t)w <= maxW) {
            d->setCursor(x, baseline);
            d->print(buf);
            return;
        }
    }
    // Trop long même avec la plus petite police : on tronque
    size_t len = strlen(buf);
    while (len > 1 && (int16_t)w > maxW) {
        buf[--len] = '\0';
        d->getTextBounds(buf, 0, 0, &x1, &y1, &w, &h);
    }
    d->setCursor(x, baseline);
    d->print(buf);
}

void MeteoOption::drawFullScreen(Adafruit_GFX* display) {
    display->fillScreen(GxEPD_BLACK);
    display->setTextColor(GxEPD_WHITE);
    display->setTextWrap(false);

    char buf[34];

    // =====================================================================
    // En-tête : température | icône | ville + heure de mise à jour
    // =====================================================================
    int currentId = 800;
    int currentHour = yanchy.getScreenInfo().time.hour;
    if (_data.numHourly > 0) {
        currentId = _data.hourly[0].weatherId;
        int hh = 0, mm = 0;
        if (sscanf(_data.hourly[0].timeStr, "%d:%d", &hh, &mm) == 2) currentHour = hh;
    }

    // Température courante, grande, à gauche
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_15);
    if (_data.currentTemp > -900.0f) {
        snprintf(buf, sizeof(buf), "%d C", (int)lroundf(_data.currentTemp));
    } else {
        snprintf(buf, sizeof(buf), "--");
    }
    display->setCursor(4, 27);
    display->print(buf);

    // Icône courante
    drawMeteoIcon(display, 60, 2, iconForWeatherId(currentId, isNightHour(currentHour)),
                  32, 32, GxEPD_WHITE);

    // Ville (haut) + heure de mise à jour (bas), à droite de l'icône
    const int16_t rightX = 98;
    if (_data.city[0]) {
        printFitted(display, _data.city, rightX, 21, 198 - rightX);
    }
    char ts[24];
    MeteoCache::formatTimestamp(_data.fetchedAt, ts, sizeof(ts));
    snprintf(buf, sizeof(buf), "UPD %s", ts);
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_6);
    display->setCursor(rightX, 36);
    display->print(buf);

    // =====================================================================
    // 12h : 4 colonnes — icône 32x32 / heure / température (en gras)
    // =====================================================================
    const int colW = 50;
    const int baseX = 0;
    const int iconW = 24;
    const int iconH = 24;

    drawSectionHeader(display, "12h", 49);

    const int yIcon = 55;
    const int yTime = yIcon + iconH + 13;  // 98
    const int yTemp = yTime + 13;          // 111

    for (int i = 0; i < _data.numHourly && i < 4; i++) {
        const MeteoHourlySlot& s = _data.hourly[i];
        int cx = baseX + i * colW + colW / 2;
        int ix = cx - iconW / 2;

        int hour = 12, hm = 0;
        sscanf(s.timeStr, "%d:%d", &hour, &hm);
        drawMeteoIcon(display, ix, yIcon, iconForWeatherId(s.weatherId, isNightHour(hour)),
                      iconW, iconH, GxEPD_WHITE);

        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        printCentered(display, s.timeStr, cx, yTime);
        snprintf(buf, sizeof(buf), "%dC", (int)lroundf(s.temp));
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_6);
        printCentered(display, buf, cx, yTemp);
    }

    // =====================================================================
    // 4 jours : 4 colonnes — icône 32x32 / jour / min-max (en gras)
    // =====================================================================
    drawSectionHeader(display, "4d", 132);

    const int iconW2 = 24;
    const int iconH2 = 24;
    const int yDayIcon = 140;
    const int yDayDate = yDayIcon + iconH2 + 11;  // 177
    const int yDayTemp = yDayDate + 13;          // 190

    for (int i = 0; i < _data.numDaily && i < 4; i++) {
        const MeteoDailySlot& d = _data.daily[i];
        int cx = baseX + i * colW + colW / 2;
        int ix = cx - iconW2 / 2;

        drawMeteoIcon(display, ix, yDayIcon, iconForWeatherId(d.weatherId, false),
                      iconW2, iconH2, GxEPD_WHITE);

        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_6);
        printCentered(display, d.dayName, cx, yDayDate);
        snprintf(buf, sizeof(buf), "%d/%d", (int)lroundf(d.tempMin), (int)lroundf(d.tempMax));
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_6);
        printCentered(display, buf, cx, yDayTemp);
    }

    if (_data.numHourly == 0 && _data.numDaily == 0) {
        display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
        display->setCursor(30, 100);
        display->print("No Data");
    }
}

void MeteoOption::drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected) {
    if (_active) {
        // _active survit au deep sleep (RTC_DATA_ATTR) mais pas _data (RAM) :
        // après un réveil par bouton, on recharge le cache depuis la NVS.
        if (!_hasData) {
            _hasData = MeteoCache::load(_data);
        }
        drawFullScreen(display);
    }
}
