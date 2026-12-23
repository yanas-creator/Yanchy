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
#include <vector>
#include "NotesPutOption.h"
#include "PortalLogo.h"
#include "defines.h"
#include "Yanchy.h"
#include "log.h"

static const char *TAG = "NOTES-PUT";
static const char *AP_SSID = "Yanchy";
// nullptr = open network (like GetQRCode). Set an 8-character password
// minimum to encrypt the link with WPA2 (recommended: the text travels over HTTP).
static const char *AP_PASSWORD = nullptr;
static const char *NVS_KEY = "notes";
// NVS blobs: up to ~15 KB on the 20 KB nvs partition (ESP-IDF formula: 97.6%
// of the partition minus 4000 bytes of overhead). Keep a safe margin below.
static const size_t MAX_TEXT_BYTES = 15000;

static const char HTML_PAGE_A[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang='fr'>
<head>
<meta charset='utf-8'>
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

// Page body split around the textarea so the current note can be pre-filled.
static const char HTML_PAGE_B1[] PROGMEM = R"rawliteral(
 <h2>Yanchy's Notes</h2>
 <p class='hint'>Text to keep on your watch (max 15000 bytes). Empty = clear the notes.</p>
 <form action='/set' method='POST'>
  <textarea name='text' maxlength='15000' autocomplete='off' placeholder='Type or paste your text...'>)rawliteral";

static const char HTML_PAGE_B2[] PROGMEM = R"rawliteral(</textarea>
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

static const char HTML_OK_SAVED_B[] PROGMEM = R"rawliteral(
 <h2>OK !</h2>
 <p>Notes saved.</p>
 <p>Press <span class='btn-back'>Back</span> on your Yanchy.</p>
</body>
</html>
)rawliteral";

static const char HTML_OK_CLEARED_B[] PROGMEM = R"rawliteral(
 <h2>OK !</h2>
 <p>Notes cleared.</p>
 <p>Press <span class='btn-back'>Back</span> on your Yanchy.</p>
</body>
</html>
)rawliteral";

// Assemble: page header + common logo (PortalLogo.h) + page footer
static String pageWithLogo(const char *head, const char *tail) {
    String page;
    page.reserve(strlen_P(head) + strlen_P(PORTAL_LOGO_SVG) + strlen_P(tail) + 1);
    page += FPSTR(head);
    page += FPSTR(PORTAL_LOGO_SVG);
    page += FPSTR(tail);
    return page;
}

// Read the currently stored note (blob, with legacy string fallback) so the
// portal textarea can be pre-filled with the note already on the watch.
static String loadCurrentText(ArduinoNvs *nvs) {
    if (nvs->getBlobSize(NVS_KEY) > 0) {
        std::vector<uint8_t> buf = nvs->getBlob(NVS_KEY);
        if (!buf.empty()) return String((const char *)buf.data(), buf.size());
    }
    return nvs->getString(NVS_KEY);
}

// Escape the characters that must not appear raw inside a <textarea>.
static String escapeHtml(const String &s) {
    String out;
    out.reserve(s.length() + 16);
    for (size_t i = 0; i < s.length(); ++i) {
        char c = s[i];
        if (c == '&')      out += "&amp;";
        else if (c == '<') out += "&lt;";
        else if (c == '>') out += "&gt;";
        else               out += c;
    }
    return out;
}

NotesPutOption::NotesPutOption(ArduinoNvs *nvs) : _nvs(nvs) {}

std::string NotesPutOption::getTitle() {
    return ">Put in Notes";
}

std::string NotesPutOption::getDescription(const StackPage &stackPage) {
    if (!_status.empty()) return _status;
    return "AP: Yanchy";
}

bool NotesPutOption::onSelectButtonPressed(const StackPage &stackPage) {
    runConfigPortal();
    return false;
}

void NotesPutOption::runConfigPortal() {
    extern Yanchy yanchy;

    ESP_LOGI(TAG, "=== Demarrage portail Notes ===");

    // 1. Show the message BEFORE touching the Wi-Fi
    _status = ">192.168.4.1";
    yanchy.updateMenu();
    yanchy.getScreen().update(true);   // partial update

    // 2. SoftAP
    WiFi.mode(WIFI_AP);
    bool apOk = WiFi.softAP(AP_SSID, AP_PASSWORD);
    delay(300);

    ESP_LOGI(TAG, "softAP: %s | IP: %s",
             apOk ? "OK" : "FAIL",
             WiFi.softAPIP().toString().c_str());

    if (!apOk) {
        ESP_LOGE(TAG, "Echec SoftAP");
        _status = "AP start failed";
        delay(2000);
        _status.clear();
        WiFi.mode(WIFI_OFF);
        return;
    }

    WebServer server(80);

    server.on("/", HTTP_GET, [this, &server]() {
        String text = escapeHtml(loadCurrentText(_nvs));
        String page;
        page.reserve(strlen_P(HTML_PAGE_A) + strlen_P(PORTAL_LOGO_SVG) +
                     strlen_P(HTML_PAGE_B1) + strlen_P(HTML_PAGE_B2) + text.length() + 1);
        page += FPSTR(HTML_PAGE_A);
        page += FPSTR(PORTAL_LOGO_SVG);
        page += FPSTR(HTML_PAGE_B1);
        page += text;
        page += FPSTR(HTML_PAGE_B2);
        server.send(200, "text/html; charset=utf-8", page);
    });

    // POST only: the text must not go through the URL
    server.on("/set", HTTP_POST, [this, &server]() {
        if (!server.hasArg("text")) {
            server.send(400, "text/plain", "Missing text");
            return;
        }
        String text = server.arg("text");
        // Strip start/end, keep internal line breaks
        while (text.length() && (text[0] == ' ' || text[0] == '\r' || text[0] == '\n'))
            text.remove(0, 1);
        while (text.length() && (text[text.length() - 1] == ' ' || text[text.length() - 1] == '\r' ||
                                 text[text.length() - 1] == '\n'))
            text.remove(text.length() - 1);

        // Never log the content, only its length
        ESP_LOGI(TAG, "POST /set len=%d", text.length());

        if (text.length() > MAX_TEXT_BYTES) {
            server.send(413, "text/plain", "Text too long (max 15000 bytes)");
            return;
        }

        if (text.length() == 0) {
            _nvs->erase(NVS_KEY);
            server.send(200, "text/html", pageWithLogo(HTML_OK_A, HTML_OK_CLEARED_B));
            _status = "Cleared ! Back to exit";
        } else {
            bool ok = _nvs->setBlob(NVS_KEY, (uint8_t *)text.c_str(), text.length());
            ESP_LOGI(TAG, "NVS setBlob: %s", ok ? "OK" : "FAIL");
            if (!ok) {
                server.send(500, "text/plain", "NVS write failed");
                return;
            }
            server.send(200, "text/html", pageWithLogo(HTML_OK_A, HTML_OK_SAVED_B));
            _status = "Saved ! Back to exit";
        }
    });

    server.begin();
    ESP_LOGI(TAG, "WebServer pret — reseau '%s' visible", AP_SSID);

    const uint32_t startMs = millis();
    pinMode(BACK_BTN_PIN, INPUT);

    // No portal timeout here on purpose: this portal is the browser-based
    // notes editor (join the "Yanchy" AP, open 192.168.4.1) and a timeout
    // would cut an editing session. VaultPut/GetQRCode do expire after 5 min.
    while (true) {
        server.handleClient();

        if (millis() - startMs > 2000) {
            if (digitalRead(BACK_BTN_PIN) == HIGH) {
                delay(50);
                if (digitalRead(BACK_BTN_PIN) == HIGH) {
                    ESP_LOGI(TAG, "Back — arret");
                    break;
                }
            }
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