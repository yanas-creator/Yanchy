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
#include <string>
#include <WiFi.h>
#include "defines.h"
#include "defines_private.h"
#include "WiFiHelper.h"
#include "log.h"

// Compile-time fallback (optional): these defines can be removed from defines_private.h
#ifndef WIFI_SSID
#define WIFI_SSID ""
#endif
#ifndef WIFI_PASS
#define WIFI_PASS ""
#endif

static const char* TAG = "WiFi";
static const char* NVS_KEY_SSID = "wifi_ssid";
static const char* NVS_KEY_PASS = "wifi_pass";

static ArduinoNvs *s_nvs = nullptr;

void WiFiHelper::setNvs(ArduinoNvs &nvs) {
    s_nvs = &nvs;
}

bool WiFiHelper::hasStoredCredentials() {
    if (!s_nvs) return false;
    std::string ssid = s_nvs->getString(NVS_KEY_SSID).c_str();
    return !ssid.empty();
}

// Returns true if NVS credentials are used, false when falling back to defines_private.h
static bool loadCredentials(std::string &ssid, std::string &pass) {
    if (s_nvs) {
        ssid = s_nvs->getString(NVS_KEY_SSID).c_str();
        if (!ssid.empty()) {
            pass = s_nvs->getString(NVS_KEY_PASS).c_str();
            return true;
        }
    }
    ssid = WIFI_SSID;
    pass = WIFI_PASS;
    return false;
}

bool WiFiHelper::hasCredentials() {
    std::string ssid, pass;
    loadCredentials(ssid, pass);
    return !ssid.empty();
}

std::string WiFiHelper::getSsid() {
    // SSID only: do not load the password from NVS (avoids an extra NVS read
    // and keeps secret material out of RAM when only the SSID is needed).
    std::string ssid;
    if (s_nvs) ssid = s_nvs->getString(NVS_KEY_SSID).c_str();
    if (ssid.empty()) ssid = WIFI_SSID;
    return ssid;
}

bool WiFiHelper::saveCredentials(const std::string &ssid, const std::string &pass) {
    if (!s_nvs || ssid.empty()) return false;
    // Rollback on partial failure: never leave a half-written credential pair
    // in NVS (e.g. new SSID + old password), which would make every connect fail.
    bool okSsid = s_nvs->setString(NVS_KEY_SSID, ssid.c_str());
    bool okPass = s_nvs->setString(NVS_KEY_PASS, pass.c_str());
    bool ok = okSsid && okPass;
    if (!ok) {
        ESP_LOGE(TAG, "Credential save failed (ssid=%s pass=%s), clearing NVS",
                 okSsid ? "OK" : "FAIL", okPass ? "OK" : "FAIL");
        clearCredentials();
        return false;
    }
    ESP_LOGI(TAG, "Credentials saved for '%s': OK", ssid.c_str());
    return ok;
}

void WiFiHelper::clearCredentials() {
    if (!s_nvs) return;
    s_nvs->setString(NVS_KEY_SSID, "");
    s_nvs->setString(NVS_KEY_PASS, "");
    ESP_LOGI(TAG, "Credentials cleared");
}

bool WiFiHelper::connect() {
    ESP_LOGI(TAG, "connection attempt...");

    std::string ssid, pass;
    bool fromNvs = loadCredentials(ssid, pass);
    if (ssid.empty()) {
        ESP_LOGE(TAG, "No WiFi credentials: use the WiFi Setup menu");
        return false;
    }
    if (WiFi.getMode() != WIFI_OFF) {
        ESP_LOGI(TAG, "Disabling current WiFi mode...");
        WiFi.disconnect(true);
        delay(100);
        WiFi.mode(WIFI_OFF);
        delay(100);
    }

    if (WiFi.getMode() != WIFI_STA) {
        ESP_LOGI(TAG, "Switching to STA mode...");
        WiFi.mode(WIFI_STA);
        delay(50);
    }

    WiFi.setHostname(WIFI_HOSTNAME);
    ESP_LOGI(TAG, "Hostname: %s", WIFI_HOSTNAME);

#ifdef WIFI_BSSID
    if (!fromNvs) {
        uint8_t bssid[] = WIFI_BSSID;
        WiFi.begin(ssid.c_str(), pass.c_str(), WIFI_CHANNEL, bssid);
        ESP_LOGI(TAG, "Connecting to '%s' on channel %d with BSSID: %02X:%02X:%02X:%02X:%02X:%02X",
                 ssid.c_str(), WIFI_CHANNEL,
                 bssid[0], bssid[1], bssid[2], bssid[3], bssid[4], bssid[5]);
    } else
#endif
    {
        WiFi.begin(ssid.c_str(), pass.c_str());
        ESP_LOGI(TAG, "Connecting to '%s' (full scan, %s)", ssid.c_str(), fromNvs ? "portal" : "defines");
    }

    WiFi.setAutoReconnect(false);
    WiFi.persistent(false);
    // Power audit (docs/Power_Audit.md, lead 2): modem sleep enabled
    // (~20-30 mA saved during the connection). Tx power stays at 19.5 dBm:
    // 15 dBm was tried (commit 071c285) but the connection failed on
    // hardware — reverted in v1.7.1. WiFi is only used in short bursts
    // (NTP, meteo, AP portals) and always ends with WIFI_OFF, so the radio
    // is off ~99.9% of the time.
    WiFi.setTxPower(WIFI_POWER_19_5dBm);
    WiFi.setSleep(true);

    // Will try for about 20 seconds (40x 500ms). Weak-RSSI environments need
    // more time to associate: on a marginal link the connection often takes
    // 15-16s, so 10s gave up before the AP was reached.
    const int tryDelay = 500;
    int numberOfTries = 40;

    // Wait for the WiFi event. On failure, always force the radio off
    // (contract of disconnect(): mode WIFI_OFF) so the modem does not stay
    // powered during deep sleep.
    while (true) {
        switch (WiFi.status()) {
            case WL_NO_SSID_AVAIL:
                ESP_LOGE(TAG, "SSID not found");
                break;
            case WL_CONNECT_FAILED:
                ESP_LOGE(TAG, "Failed - WiFi not connected!");
                WiFi.disconnect();
                WiFi.mode(WIFI_OFF);
                return false;
            case WL_CONNECTION_LOST:
                ESP_LOGE(TAG, "Connection was lost");
                break;
            case WL_SCAN_COMPLETED:
                ESP_LOGI(TAG, "Scan is completed");
                break;
            case WL_DISCONNECTED:
                ESP_LOGE(TAG, "WiFi is disconnected");
                break;
            case WL_CONNECTED:
                ESP_LOGI(TAG, "WiFi is connected!");
                ESP_LOGI(TAG, "IP: %s", WiFi.localIP().toString().c_str());
                ESP_LOGI(TAG, "RSSI: %d dBm", WiFi.RSSI());
                ESP_LOGI(TAG, "RSSI: %d %%", min(max(2 * (WiFi.RSSI() + 100), 0), 100));
                ESP_LOGI(TAG, "BSSID: %s", WiFi.BSSIDstr().c_str());
                return true;
            case WL_IDLE_STATUS:
                ESP_LOGW(TAG, "Idle");
                break;
            default:
                ESP_LOGW(TAG, "WiFi Status %d", WiFi.status());
                break;
        }
        if (--numberOfTries <= 0) {
            ESP_LOGE(TAG, "Failed to connect to WiFi!");
            // Force stop trying to connect and power the radio down.
            WiFi.disconnect();
            WiFi.mode(WIFI_OFF);
            return false;
        }
        delay(tryDelay);
    }
}

void WiFiHelper::disconnect() {
    if (WiFi.getMode() != WIFI_OFF) {
        ESP_LOGI(TAG, "Disconnection and disable...");
        WiFi.disconnect(true);
        delay(100);
        WiFi.mode(WIFI_OFF);
        delay(100);
        ESP_LOGI(TAG, "Disabled");
    }
}

bool WiFiHelper::isConnected() {
    return WiFi.status() == WL_CONNECTED;
}

