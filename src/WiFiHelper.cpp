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

void WiFiHelper::setNvs(ArduinoNvs *nvs) {
    s_nvs = nvs;
}

bool WiFiHelper::hasStoredCredentials() {
    if (!s_nvs) return false;
    String ssid = s_nvs->getString(NVS_KEY_SSID);
    return ssid.length() > 0;
}

// Returns true if NVS credentials are used, false when falling back to defines_private.h
static bool loadCredentials(String &ssid, String &pass) {
    if (s_nvs) {
        ssid = s_nvs->getString(NVS_KEY_SSID);
        if (ssid.length() > 0) {
            pass = s_nvs->getString(NVS_KEY_PASS);
            return true;
        }
    }
    ssid = WIFI_SSID;
    pass = WIFI_PASS;
    return false;
}

bool WiFiHelper::hasCredentials() {
    String ssid, pass;
    loadCredentials(ssid, pass);
    return ssid.length() > 0;
}

String WiFiHelper::getSsid() {
    String ssid, pass;
    loadCredentials(ssid, pass);
    return ssid;
}

bool WiFiHelper::saveCredentials(const String &ssid, const String &pass) {
    if (!s_nvs || ssid.length() == 0) return false;
    bool ok = s_nvs->setString(NVS_KEY_SSID, ssid);
    ok = s_nvs->setString(NVS_KEY_PASS, pass) && ok;
    ESP_LOGI(TAG, "Credentials saved for '%s': %s", ssid.c_str(), ok ? "OK" : "FAIL");
    return ok;
}

void WiFiHelper::clearCredentials() {
    if (!s_nvs) return;
    s_nvs->setString(NVS_KEY_SSID, "");
    s_nvs->setString(NVS_KEY_PASS, "");
    ESP_LOGI(TAG, "Credentials cleared");
}

bool WiFiHelper::connect() {

        ESP_LOGI(TAG,"connection attempt...");

        String ssid, pass;
        bool fromNvs = loadCredentials(ssid, pass);
        if (ssid.length() == 0) {
            ESP_LOGE(TAG,"No WiFi credentials: use the WiFi Setup menu");
            return false;
        }
        if (WiFi.getMode() != WIFI_OFF) {
            ESP_LOGI(TAG,"Disabling current WiFi mode...");
            WiFi.disconnect(true);
            delay(100);
            WiFi.mode(WIFI_OFF);
            delay(100);
        }

        if (WiFi.getMode() != WIFI_STA) {
            ESP_LOGI(TAG,"Switching to STA mode...");
            WiFi.mode(WIFI_STA);
            delay(50);
        }

        WiFi.setHostname(WIFI_HOSTNAME);
        ESP_LOGI(TAG,"Hostname: %s", WIFI_HOSTNAME);

	#ifdef WIFI_BSSID
	    if (!fromNvs) {
	        uint8_t bssid[] = WIFI_BSSID;
	        WiFi.begin(ssid.c_str(), pass.c_str(), WIFI_CHANNEL, bssid);
	        ESP_LOGI(TAG,"Connecting to '%s' on channel %d with BSSID: %02X:%02X:%02X:%02X:%02X:%02X",
	            ssid.c_str(), WIFI_CHANNEL,
	            bssid[0], bssid[1], bssid[2], bssid[3], bssid[4], bssid[5]);
	    } else
	#endif
	    {
	        WiFi.begin(ssid.c_str(), pass.c_str());
	        ESP_LOGI(TAG,"Connecting to '%s' (full scan, %s)", ssid.c_str(), fromNvs ? "portal" : "defines");
	    }
        
        WiFi.setAutoReconnect(false);
        WiFi.persistent(false);
        // Power audit (docs/Power_Audit.md, lead 2): reduce transmit power and
        // enable modem sleep. WiFi is only used in short bursts (NTP, meteo,
        // AP portals) and always ends with WIFI_OFF, so the radio is off
        // ~99.9% of the time. 15 dBm is plenty for a home AP a few meters
        // away; modem sleep saves ~20-30 mA during the connection. If the
        // connection becomes unreliable, revert to 19.5 dBm / setSleep(false).
        WiFi.setTxPower(WIFI_POWER_15dBm);
        WiFi.setSleep(true);

	// Will try for about 10 seconds (20x 500ms)
   	int tryDelay = 500;
	int numberOfTries = 20;

	// Wait for the WiFi event
	while (true) {
	        
	        switch(WiFi.status()) {
	          case WL_NO_SSID_AVAIL:
	            ESP_LOGE(TAG,"SSID not found");
                    break;
	          case WL_CONNECT_FAILED:
                    ESP_LOGE(TAG,"Failed - WiFi not connected! Reason: ");
	            return false;
	            break;
	          case WL_CONNECTION_LOST:
                    ESP_LOGE(TAG,"Connection was lost");
	            break;
	          case WL_SCAN_COMPLETED:
                    ESP_LOGI(TAG,"Scan is completed");
	            break;
	          case WL_DISCONNECTED:
	            ESP_LOGE(TAG,"WiFi is disconnected");
                    break;
	          case WL_CONNECTED:
                    ESP_LOGI(TAG,"WiFi is connected!");
            	    ESP_LOGI(TAG,"IP: %s", WiFi.localIP().toString().c_str());
                    ESP_LOGI(TAG,"RSSI: %d dBm", WiFi.RSSI());
                    ESP_LOGI(TAG,"RSSI: %d %%",min(max(2*(WiFi.RSSI()+100),0),100));
                    ESP_LOGI(TAG,"BSSID: %s", WiFi.BSSIDstr().c_str());
	            return true;
	            break;
                  case WL_IDLE_STATUS:
                    ESP_LOGW(TAG,"Idle");
                    break;
	          default:
                    ESP_LOGW(TAG,"WiFi Status %d",WiFi.status());
	            break;
	        }
	        delay(tryDelay);
	        
	        if(numberOfTries <= 0){
	          ESP_LOGE(TAG,"Failed to connect to WiFi!");
                  // Use disconnect function to force stop trying to connect
	          WiFi.disconnect();
	          return false;
	        } else {
	            numberOfTries--;
	          }
        }

 
}

void WiFiHelper::disconnect() {
        if (WiFi.getMode() != WIFI_OFF) {
            ESP_LOGI(TAG,"Disconnection and disable...");
            WiFi.disconnect(true);
            delay(100);
            WiFi.mode(WIFI_OFF);
            delay(100);
            ESP_LOGI(TAG,"Disabled");
        }
}

bool WiFiHelper::isConnected() {
        return WiFi.status() == WL_CONNECTED;
}

