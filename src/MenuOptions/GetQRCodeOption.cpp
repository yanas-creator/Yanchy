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
#include <WiFi.h>
#include <WebServer.h>
#include "GetQRCodeOption.h"
#include "PortalLogo.h"
#include "defines.h"
#include "Yanchy.h"
#include "log.h"

static const char *TAG = "QR-CODE";
static const char *AP_SSID  = "Yanchy";
static const char *NVS_KEY  = "qrcode";
static const uint32_t PORTAL_TIMEOUT_MS = 5UL * 60UL * 1000UL; // avoids draining the battery if forgotten

static const char HTML_PAGE_A[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang='fr'>
<head>
<meta name='viewport' content='width=device-width, initial-scale=1'>
<style>
 body{font-family:sans-serif;text-align:center;padding:24px;background:#f4f4f9;}
 .logo{width:110px;height:auto;margin:0 auto 12px;display:block;}
 textarea{width:90%;height:220px;padding:12px;font-size:14px;margin-bottom:15px;border:1px solid #ccc;border-radius:6px;font-family:monospace;}
 input[type=submit]{background:#007BFF;color:white;border:0;padding:14px 24px;font-size:16px;border-radius:6px;cursor:pointer;}
 .hint{color:#666;font-size:13px;margin-bottom:12px;}
</style>
</head>
<body>
)rawliteral";

static const char HTML_PAGE_B[] PROGMEM = R"rawliteral(
 <h2>Yanchy's QR-Code</h2>
 <p class='hint'>Paste an URL, a text or a vCard</p>
 <form action='/set' method='POST'>
  <textarea name='text' placeholder='BEGIN:VCARD&#10;VERSION:3.0&#10;...'></textarea>
  <br>
  <input type='submit' value='Save on Yanchy'>
 </form>
</body>
</html>
)rawliteral";

static const char HTML_OK_A[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang='fr'>
<head>
<meta name='viewport' content='width=device-width, initial-scale=1'>
<style>
 body{font-family:sans-serif;text-align:center;padding:40px;background:#f4f4f9;}
 .logo{width:110px;height:auto;margin:0 auto 16px;display:block;}
 .btn-back{
   display:inline-block;
   background:#000;
   color:#fff;
   font-weight:bold;
   padding:4px 12px;
   border-radius:6px;
   font-family:monospace;
   letter-spacing:0.5px;
 }
</style>
</head>
<body>
)rawliteral";

static const char HTML_OK_B[] PROGMEM = R"rawliteral(
 <h2>OK !</h2>
 <p>QR Code saved.</p>
 <p>Press <span class='btn-back'>Back</span> on your Yanchy.</p>
</body>
</html>
)rawliteral";

// Assemble: page head + common logo (PortalLogo.h) + page tail
static String pageWithLogo(const char *head, const char *tail) {
    String page;
    page.reserve(strlen_P(head) + strlen_P(PORTAL_LOGO_SVG) + strlen_P(tail) + 1);
    page += FPSTR(head);
    page += FPSTR(PORTAL_LOGO_SVG);
    page += FPSTR(tail);
    return page;
}

GetQRCodeOption::GetQRCodeOption(ArduinoNvs *nvs) : _nvs(nvs) {}

std::string GetQRCodeOption::getTitle() {
    return ">Get QRCode";
}

std::string GetQRCodeOption::getDescription(const StackPage &stackPage) {
    if (!_status.empty()) return _status;
    return "AP: Yanchy";
}

bool GetQRCodeOption::onSelectButtonPressed(const StackPage &stackPage) {
    runConfigPortal();
    return false;
}

void GetQRCodeOption::runConfigPortal() {
    extern Yanchy yanchy;

    ESP_LOGI(TAG, "=== Demarrage portail QR ===");

    // 1. Show the message BEFORE touching the Wi-Fi
    _status = ">192.168.4.1";
    yanchy.updateMenu();
    yanchy.getScreen().update(true);   // partial update

    // 2. Simple SoftAP (like the working version)
    ESP_LOGI(TAG, "Demarrage SoftAP '%s'...", AP_SSID);
    WiFi.mode(WIFI_AP);
    bool apOk = WiFi.softAP(AP_SSID);
    delay(300);

    ESP_LOGI(TAG, "softAP: %s | IP: %s | mode: %d",
             apOk ? "OK" : "FAIL",
             WiFi.softAPIP().toString().c_str(),
             (int)WiFi.getMode());

    if (!apOk) {
        ESP_LOGE(TAG, "Echec SoftAP");
        _status = "AP start failed";
        // No e-paper update here to keep things simple
        delay(2000);
        _status.clear();
        WiFi.mode(WIFI_OFF);
        return;
    }

    WebServer server(80);

    server.on("/", HTTP_GET, [&server]() {
        ESP_LOGI(TAG, "GET /");
        server.send(200, "text/html", pageWithLogo(HTML_PAGE_A, HTML_PAGE_B));
    });

    // POST to support multi-line vCards (GET truncates / breaks \n)
    server.on("/set", HTTP_POST, [this, &server]() {
        ESP_LOGI(TAG, "POST /set");
        if (server.hasArg("text")) {
            String text = server.arg("text");
            // Keep the vCard line breaks, just strip leading/trailing whitespace
            while (text.length() && (text[0] == ' ' || text[0] == '\r' || text[0] == '\n'))
                text.remove(0, 1);
            while (text.length() && (text[text.length()-1] == ' ' || text[text.length()-1] == '\r' || text[text.length()-1] == '\n'))
                text.remove(text.length()-1);
            ESP_LOGI(TAG, "Texte len=%d", text.length());
            if (text.length() > 0) {
                bool ok = _nvs->setString(NVS_KEY, text);
                ESP_LOGI(TAG, "NVS setString: %s", ok ? "OK" : "FAIL");
            }
            server.send(200, "text/html", pageWithLogo(HTML_OK_A, HTML_OK_B));
            _status = "Saved ! Back to exit";
        } else {
            server.send(400, "text/plain", "Missing text");
        }
    });

    // Compatibility: old GET (URL / short text)
    server.on("/set", HTTP_GET, [this, &server]() {
        ESP_LOGI(TAG, "GET /set");
        if (server.hasArg("text")) {
            String text = server.arg("text");
            text.trim();
            ESP_LOGI(TAG, "Texte len=%d", text.length());
            if (text.length() > 0) {
                _nvs->setString(NVS_KEY, text);
            }
            server.send(200, "text/html", pageWithLogo(HTML_OK_A, HTML_OK_B));
            _status = "Saved ! Back to exit";
        } else {
            server.send(400, "text/plain", "Missing text");
        }
    });

    server.begin();
    ESP_LOGI(TAG, "WebServer pret — reseau '%s' visible", AP_SSID);

    const uint32_t startMs = millis();
    pinMode(BACK_BTN_PIN, INPUT);

    while (true) {
        server.handleClient();

        static uint32_t lastLog = 0;
        if (millis() - lastLog > 5000) {
            lastLog = millis();
            ESP_LOGI(TAG, "AP ok, clients=%d, uptime=%lu s",
                     WiFi.softAPgetStationNum(),
                     (millis() - startMs) / 1000);
        }

        if (millis() - startMs > 2000) {
            if (digitalRead(BACK_BTN_PIN) == HIGH) {
                delay(50);
                if (digitalRead(BACK_BTN_PIN) == HIGH) {
                    ESP_LOGI(TAG, "Back — arret");
                    break;
                }
            }
        }
        if (millis() - startMs > PORTAL_TIMEOUT_MS) {
            ESP_LOGW(TAG, "Timeout portal");
            break;
        }
        delay(2);
    }

    server.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    delay(100);
    _status.clear();
    ESP_LOGI(TAG, "=== Portail termine ===");
}
