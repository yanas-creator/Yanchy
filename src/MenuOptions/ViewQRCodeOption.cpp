/*
This file is part of Yanchy.
Copyright 2026, Yanas [sebastien.motala@gmail.com]
Yanchy is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
Yanchy is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
You should have received a copy of the GNU General Public License
along with Yanchy. If not, see [http://www.gnu.org/licenses/].
*/
#include <Arduino.h>
#include <GxEPD2_BW.h>
#include "ViewQRCodeOption.h"
#include "resources.h"
#include <qrcode.h>
#include "log.h"

bool ViewQRCodeOption::_active = false;

// Maximum supported version: beyond it, modules would be under 2 px
// on the 200x200 screen and the QR would no longer be scannable.
// Version 19: size=93 → 200 / (93 + 2*2) = minimum scale 2.
static const uint8_t QR_MAX_VERSION = 19;

// QR buffer in BSS (not stack).
// Version 19: size=93 → buf = ((93*93)+7)/8 + 93 = 1174 bytes
static uint8_t s_qrcodeData[1280];

ViewQRCodeOption::ViewQRCodeOption(ArduinoNvs *nvs) : _nvs(nvs) {}

std::string ViewQRCodeOption::getTitle() {
    return ">View QRCode";
}

std::string ViewQRCodeOption::getDescription(const StackPage &stackPage) {
    if (_active) return "";
    String text = _nvs->getString("qrcode");
    if (text.isEmpty()) return "No QR code set";
    return "Show stored QR";
}

bool ViewQRCodeOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        _active = true;
        return true;
    }
    return false;
}

void ViewQRCodeOption::onBackButtonPressed() {
    _active = false;
}

void ViewQRCodeOption::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {
    if (_active) {
        drawQRCode(display);
    }
}

// Byte-mode capacities, error correction M (ECC_MEDIUM), versions 1 to QR_MAX_VERSION
// (ricmoo/qrcode). Returns 0 if the text is too long for the maximum version.
static uint8_t versionForLength(size_t len) {
    if (len <= 14  ) return 1;
    if (len <= 26  ) return 2;
    if (len <= 42  ) return 3;
    if (len <= 62  ) return 4;
    if (len <= 84  ) return 5;
    if (len <= 106 ) return 6;
    if (len <= 122 ) return 7;
    if (len <= 152 ) return 8;
    if (len <= 180 ) return 9;
    if (len <= 213 ) return 10;
    if (len <= 251 ) return 11;
    if (len <= 287 ) return 12;
    if (len <= 331 ) return 13;
    if (len <= 362 ) return 14;
    if (len <= 412 ) return 15;
    if (len <= 450 ) return 16;
    if (len <= 504 ) return 17;
    if (len <= 560 ) return 18;
    if (len <= 624 ) return 19;
    return 0; // trop long
}

void ViewQRCodeOption::drawQRCode(Adafruit_GFX *display) {
    display->fillScreen(themeBg());
    String text = _nvs->getString("qrcode");
    ESP_LOGI("QR-View", "text len=%d", text.length());
    
    if (text.isEmpty()) {
        display->setTextColor(themeFg());
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
        display->setCursor(30, 100);
        display->print("No QR code in NVS");
        return;
    }
    
    uint8_t version = versionForLength(text.length());
    if (version == 0) {
        display->setTextColor(themeFg());
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
        display->setCursor(15, 100);
        display->print("QR-Code too dense");
        ESP_LOGE("QR-View", "text too long for version %u: %d", QR_MAX_VERSION, text.length());
        return;
    }
    
    ESP_LOGI("QR-View", "trying version=%u", version);
    QRCode qrcode;
    
    // Single init — avoids N costly / stack-heavy calls
    int8_t err = qrcode_initText(&qrcode, s_qrcodeData, version, ECC_MEDIUM, text.c_str());
    
    // If the capacity table is slightly optimistic, try +1 / +2
    if (err != 0 && version < QR_MAX_VERSION) {
        version++;
        ESP_LOGW("QR-View", "retry version=%u", version);
        err = qrcode_initText(&qrcode, s_qrcodeData, version, ECC_MEDIUM, text.c_str());
    }
    if (err != 0 && version < QR_MAX_VERSION) {
        version++;
        ESP_LOGW("QR-View", "retry version=%u", version);
        err = qrcode_initText(&qrcode, s_qrcodeData, version, ECC_MEDIUM, text.c_str());
    }
    
    if (err != 0) {
        display->setTextColor(themeFg());
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
        display->setCursor(15, 100);
        display->print("QR-Code generation failed");
        ESP_LOGE("QR-View", "init failed err=%d len=%d ver=%u", err, text.length(), version);
        return;
    }
    
    ESP_LOGI("QR-View", "OK version=%u size=%u", version, qrcode.size);
    
    const int quiet = 2;
    const int scale = 200 / (qrcode.size + 2 * quiet);
    if (scale < 2) {   // modules < 2 px : QR non scannable
        display->setTextColor(themeFg());
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
        display->setCursor(15, 100);
        display->print("QR-Code too dense");
        return;
    }
    
    const int offset = (200 - qrcode.size * scale) / 2;
    for (uint8_t y = 0; y < qrcode.size; y++) {
        for (uint8_t x = 0; x < qrcode.size; x++) {
            if (qrcode_getModule(&qrcode, x, y)) {
                display->fillRect(offset + x * scale,
                                  offset + y * scale,
                                  scale, scale,
                                  themeFg());
            }
        }
        // Let the watchdog breathe on large versions
        if ((y & 7) == 0) {
            yield();
        }
    }
    ESP_LOGI("QR-View", "drawn scale=%d", scale);
}
