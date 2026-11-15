/*
This file is part of Yanchy.
Copyright 2026, Yanas
*/

#include "SolarCompassOption.h"
#include "Yanchy.h"
#include "SettingsHelper.h"
#include "Dusk2Dawn.h"
#include "resources.h"
#include <cmath>
#include "log.h"

extern Yanchy yanchy;

namespace {

inline void printCentered(Adafruit_GFX *d, const char *s, int16_t cx, int16_t baseline) {
    int16_t x1, y1;
    uint16_t w, h;

    d->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
    d->setCursor(static_cast<int16_t>(cx - static_cast<int16_t>(w / 2)), baseline);
    d->print(s);
}


struct SunPosition {
    float azimuthDeg;
    float altitudeDeg;
};

// Retourne l'azimut (0 = Nord, 90 = Est, 180 = Sud, 270 = Ouest)
// et l'altitude du Soleil en degrés.
SunPosition computeSunPosition() {
    tmElements_t rtcTime;
    yanchy.getSmallRTC().read(rtcTime);

    const int year = 2000 + rtcTime.Year;
    const int month = rtcTime.Month;
    const int day = rtcTime.Day;

    // Heure UTC issue de la RTC
    const float hourUtc = rtcTime.Hour
                        + rtcTime.Minute / 60.0f
                        + rtcTime.Second / 3600.0f;

    ESP_LOGI(
        "SOLAR_COMPASS",
        "DATETIME RTC : %02d/%02d/%04d %02d:%02d",
        rtcTime.Day,
        rtcTime.Month,
        year,
        rtcTime.Hour,
        rtcTime.Minute
    );

    const float lat = SettingsHelper::getLatitude();
    const float lon = SettingsHelper::getLongitude();

    // Jour julien
    int y = year;
    int m = month;

    if (m <= 2) {
        y -= 1;
        m += 12;
    }

    const int a = y / 100;
    const int b = 2 - a + a / 4;

    const float jd =
        floor(365.25f * (y + 4716))
      + floor(30.6001f * (m + 1))
      + day
      + b
      - 1524.5f
      + hourUtc / 24.0f;

    const float tCentury = (jd - 2451545.0f) / 36525.0f;

    // Longitude moyenne du Soleil
    float L0 = fmod(
        280.46646f
      + tCentury * (36000.76983f + 0.0003032f * tCentury),
        360.0f
    );

    if (L0 < 0.0f) {
        L0 += 360.0f;
    }

    // Anomalie moyenne
    const float M =
        357.52911f
      + tCentury * (35999.05029f - 0.0001537f * tCentury);

    // Équation du centre
    const float C =
        sin(M * DEG_TO_RAD) * (1.914602f - tCentury * (0.004817f + 0.000014f * tCentury))
      + sin(2.0f * M * DEG_TO_RAD) * (0.019993f - 0.000101f * tCentury)
      + sin(3.0f * M * DEG_TO_RAD) * 0.000289f;

    const float sunLong = L0 + C;

    // Longitude écliptique apparente
    const float omega = 125.04f - 1934.136f * tCentury;
    const float lambda =
        sunLong
      - 0.00569f
      - 0.00478f * sin(omega * DEG_TO_RAD);

    // Obliquité de l'écliptique
    const float epsilon0 =
        23.0f
      + (26.0f + (21.448f - tCentury * (46.815f + tCentury * (0.00059f - tCentury * 0.001813f))) / 60.0f) / 60.0f;

    const float epsilon =
        epsilon0 + 0.00256f * cos(omega * DEG_TO_RAD);

    // Déclinaison solaire
    const float decl =
        asin(sin(epsilon * DEG_TO_RAD) * sin(lambda * DEG_TO_RAD))
      * RAD_TO_DEG;

    // Ascension droite
    float rightAscension = atan2(
        cos(epsilon * DEG_TO_RAD) * sin(lambda * DEG_TO_RAD),
        cos(lambda * DEG_TO_RAD)
    ) * RAD_TO_DEG;

    if (rightAscension < 0.0f) {
        rightAscension += 360.0f;
    }

    // Équation du temps, en minutes
    const float eqTime =
        4.0f * (L0 - 0.0057183f - rightAscension);

    // Temps solaire vrai, en minutes
    const float timeOffset = eqTime + 4.0f * lon;
    const float tst = hourUtc * 60.0f + timeOffset;

    // Angle horaire, en degrés
    const float ha = (tst / 4.0f) - 180.0f;

    const float latRad = lat * DEG_TO_RAD;
    const float declRad = decl * DEG_TO_RAD;
    const float haRad = ha * DEG_TO_RAD;

    // Azimut : formule donnant l'angle depuis le Sud
    float az = atan2(
        sin(haRad),
        cos(haRad) * sin(latRad) - tan(declRad) * cos(latRad)
    ) * RAD_TO_DEG;

    // Conversion en azimut depuis le Nord, sens horaire
    az = fmod(az + 180.0f, 360.0f);

    if (az < 0.0f) {
        az += 360.0f;
    }

    // Altitude solaire
    const float sinAlt =
        sin(latRad) * sin(declRad)
      + cos(latRad) * cos(declRad) * cos(haRad);

    float alt = asin(constrain(sinAlt, -1.0f, 1.0f)) * RAD_TO_DEG;

    return {
        az,
        alt
    };
}

} // namespace


bool SolarCompassOption::_active = false;

std::string SolarCompassOption::getTitle() {
    return ">Solar Compass";
}

std::string SolarCompassOption::getDescription(const StackPage&) {
    return _active ? "" : "Point top to Sun";
}

bool SolarCompassOption::onSelectButtonPressed(const StackPage& stackPage) {
    if (!stackPage.selected) {
        _active = true;
        return true; // reste en mode sélectionné -> plein écran
    }

    return false;
}

void SolarCompassOption::onBackButtonPressed() {
    _active = false;
}

bool SolarCompassOption::isRunning() {
    return _active;
}

float SolarCompassOption::computeSunAzimuthDeg() {
    return computeSunPosition().azimuthDeg;
}

float SolarCompassOption::computeSunAltitudeDeg() {
    return computeSunPosition().altitudeDeg;
}

void SolarCompassOption::drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected) {
    if (_active) {
        drawFullScreen(display);
    }
}

void SolarCompassOption::drawFullScreen(Adafruit_GFX* display) {
    display->fillScreen(GxEPD_BLACK);
    display->setTextWrap(false);

    const SunPosition sun = computeSunPosition();
    const float sunAz = sun.azimuthDeg;
    const float alt = sun.altitudeDeg;

    // === Instructions ===
    display->fillTriangle(73, 20, 100, 0, 127, 20, GxEPD_WHITE);
    display->fillRoundRect(70, 20, 60, 20, 5, GxEPD_WHITE);

    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
    display->setTextColor(GxEPD_BLACK);
    printCentered(display, "Sun", 100, 34);

    // === Rose des vents ===
    const int cx = 100;
    const int cy = 115;

    const float tipDist = 42.0f;
    const float baseDist = 8.0f;
    const float labelDist = 58.0f;

    // Oriente le Nord de la rose vers le Nord géographique
    const float northAngle = fmod(360.0f - sunAz, 360.0f);

    auto getPoint = [&](float angleOffsetDeg, float dist, int &x, int &y) {
        const float alpha = northAngle + angleOffsetDeg;
        const float rad = alpha * DEG_TO_RAD;

        x = cx + static_cast<int>(dist * sin(rad));
        y = cy - static_cast<int>(dist * cos(rad));
    };

    const float directions[4] = {
        0.0f,   // Nord
        90.0f,  // Est
        180.0f, // Sud
        270.0f  // Ouest
    };

    for (int i = 0; i < 4; i++) {
        const float dir = directions[i];

        int ax, ay, lx, ly, rx, ry;

        const float currentTipDist = (i == 0)
            ? tipDist * 1.25f
            : tipDist;

        getPoint(dir, currentTipDist, ax, ay);
        getPoint(dir - 75.0f, baseDist, lx, ly);
        getPoint(dir + 75.0f, baseDist, rx, ry);

        if (i == 0) {
            display->fillTriangle(ax, ay, lx, ly, rx, ry, GxEPD_WHITE);
        } else {
            display->fillTriangle(ax, ay, lx, ly, rx, ry, GxEPD_BLACK);

            display->drawLine(ax, ay, lx, ly, GxEPD_WHITE);
            display->drawLine(ax, ay, rx, ry, GxEPD_WHITE);
            display->drawLine(lx, ly, rx, ry, GxEPD_WHITE);
        }
    }

    // --- Cercle central ---
    display->fillCircle(cx, cy, 6, GxEPD_BLACK);
    display->drawCircle(cx, cy, 6, GxEPD_WHITE);

    // --- Labels ---
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
    display->setTextColor(GxEPD_WHITE);

    auto drawLabel = [&](float angleDeg, const char* text) {
        int lx, ly;

        const float currentLabelDist = (angleDeg == 0.0f)
            ? labelDist * 1.25f
            : labelDist;

        getPoint(angleDeg, currentLabelDist, lx, ly);

        int16_t x1, y1;
        uint16_t w, h;

        display->getTextBounds(text, 0, 0, &x1, &y1, &w, &h);

        display->setCursor(
            static_cast<int16_t>(lx - static_cast<int16_t>(w / 2)),
            static_cast<int16_t>(ly + static_cast<int16_t>(h / 2) - 2)
        );

        display->print(text);
    };

    drawLabel(0.0f, "N");
    drawLabel(90.0f, "E");
    drawLabel(180.0f, "S");
    drawLabel(270.0f, "O");

    // === Informations ===
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_6);
    display->setTextColor(GxEPD_WHITE);

    display->setCursor(8, 195);
    display->printf("Sun Az: %.0f deg", sunAz);

    if (alt < 10.0f) {
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
        display->setCursor(160, 20);
        display->print("Sun");
        display->setCursor(160, 40);
        display->print("low!");
    }
}
