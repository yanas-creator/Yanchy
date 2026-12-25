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
#include <WebServer.h>
#include <vector>
#include "TextPortal.h"
#include "PortalLogo.h"
#include "defines.h"
#include "Yanchy.h"
#include "log.h"

static const char *AP_SSID = "Yanchy";
// nullptr = open network (like GetQRCode). Set an 8-character password
// minimum to encrypt the link with WPA2 (recommended: the text travels over HTTP).
static const char *AP_PASSWORD = nullptr;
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
 .syntax{width:90%;margin:0 auto 12px;border:1px solid #ccc;border-radius:6px;padding:5px 10px;text-align:center;font-size:12px;color:#444;white-space:nowrap;overflow-x:auto;}
 .syntax .t{display:block;text-align:center;font-size:10px;font-weight:700;text-transform:uppercase;letter-spacing:1px;color:#888;margin-bottom:3px;}
 .syntax code{font-family:monospace;color:#888;margin-right:2px;}
 .syntax span,.syntax b,.syntax i{margin-right:9px;}
 .syntax .t1{font-size:15px;font-weight:700;}
 .syntax .t2{font-size:13px;font-weight:700;}
 .syntax .sep{display:inline-block;width:22px;border-top:2px solid #aaa;vertical-align:middle;margin-right:0;}
 .syntax a{color:#007BFF;text-decoration:none;}
</style>
</head>
<body>
)rawliteral";

// Full markdown reference, opened from the "Basic Syntax" title link.
static const char HTML_SYNTAX[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang='fr'>
<head>
<meta charset='utf-8'>
<meta name='viewport' content='width=device-width, initial-scale=1'>
<title>Cheatsheet Markdown</title>
<style>
 body{font-family:system-ui,-apple-system,sans-serif;max-width:700px;margin:24px auto;padding:0 16px;color:#222;background:#f4f4f9;}
 table{width:100%;border-collapse:collapse;margin-top:16px;background:#fff;}
 th,td{border:1px solid #ccc;padding:8px 12px;text-align:left;}
 th{background:#f5f5f5;font-weight:600;}
 code{background:#f0f0f0;padding:2px 6px;border-radius:4px;font-family:monospace;}
 h1{margin-bottom:0.2em;font-size:1.4em;}
 .back{display:inline-block;margin-top:16px;color:#007BFF;text-decoration:none;}
</style>
</head>
<body>
<h1>Cheatsheet Markdown</h1>
<table>
<thead><tr><th>Élément</th><th>Syntaxe</th><th>Rendu</th></tr></thead>
<tbody>
<tr><td>Titre 1</td><td><code># Titre 1</code></td><td><span style='font-size:1.5em;font-weight:700;'>Titre 1</span></td></tr>
<tr><td>Titre 2</td><td><code>## Titre 2</code></td><td><span style='font-size:1.25em;font-weight:700;'>Titre 2</span></td></tr>
<tr><td>Gras</td><td><code>**texte**</code></td><td><strong>texte</strong></td></tr>
<tr><td>Italique</td><td><code>*texte*</code></td><td><em>texte</em></td></tr>
<tr><td>Gras + Italique</td><td><code>***texte***</code></td><td><strong><em>texte</em></strong></td></tr>
<tr><td>Ligne séparatrice</td><td><code>---</code></td><td><span style='display:inline-block;width:60px;border-top:1px solid #999;'></span></td></tr>
</tbody>
</table>
<a class='back' href='/'>← Retour à l'édition</a>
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

// Read the currently stored text (blob, with legacy string fallback) so the
// portal textarea can be pre-filled with what is already on the watch.
static String loadCurrentText(ArduinoNvs *nvs, const char *key) {
    if (nvs->getBlobSize(key) > 0) {
        std::vector<uint8_t> buf = nvs->getBlob(key);
        if (!buf.empty()) return String((const char *)buf.data(), buf.size());
    }
    return nvs->getString(key);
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

// The display name is short and user-chosen, so the small name-bearing parts
// (heading, hint, OK message) are built at runtime; the large identical
// headers stay in flash (PROGMEM).
static String buildEditPage(const TextPortalConfig &cfg) {
    String page;
    page.reserve(strlen_P(HTML_PAGE_A) + strlen_P(PORTAL_LOGO_SVG) + 320);
    page += FPSTR(HTML_PAGE_A);
    page += FPSTR(PORTAL_LOGO_SVG);
    page += F(" <h2>Yanchy's ");
    page += cfg.displayName;
    page += F("</h2>\n <p class='hint'>Text to keep on your watch (max 15000 bytes). Empty = clear the ");
    page += cfg.displayName;
    page += F(".</p>\n"
              " <form action='/set' method='POST'>\n  <textarea name='text' maxlength='15000' autocomplete='off' placeholder='Type or paste your text...'>");
    if (cfg.prefill) page += escapeHtml(loadCurrentText(cfg.nvs, cfg.nvsKey));
    page += F("</textarea>\n"
              " <div class='syntax'><b class='t'><a href='/syntax'>Basic Syntax</a></b>"
              "<div><code>#</code><span class='t1'>Title</span><code>##</code><span class='t2'>Subtitle</span><code>**</code><b>bold</b><code>*</code><i>italic</i><code>***</code><b><i>bold+italic</i></b><code>---</code><span class='sep'></span></div></div>\n"
              " <br>\n  <input type='submit' value='Save on Yanchy'>\n </form>\n</body>\n</html>\n");
    return page;
}

static String buildOkPage(const char *head, const char *name, const char *verb) {
    String page;
    page.reserve(strlen_P(head) + strlen_P(PORTAL_LOGO_SVG) + 120);
    page += FPSTR(head);
    page += FPSTR(PORTAL_LOGO_SVG);
    page += F(" <h2>OK !</h2>\n <p>");
    page += name;
    page += F(" ");
    page += verb;
    page += F(".</p>\n <p>Press <span class='btn-back'>Back</span> on your Yanchy.</p>\n</body>\n</html>\n");
    return page;
}

void runTextPortal(const TextPortalConfig &cfg) {
    extern Yanchy yanchy;

    ESP_LOGI(cfg.tag, "=== Demarrage portail %s ===", cfg.displayName);

    // 1. Show the message BEFORE touching the Wi-Fi
    *cfg.status = ">192.168.4.1";
    yanchy.updateMenu();
    yanchy.getScreen().update(true);   // partial update

    // 2. SoftAP
    WiFi.mode(WIFI_AP);
    bool apOk = WiFi.softAP(AP_SSID, AP_PASSWORD);
    delay(300);

    ESP_LOGI(cfg.tag, "softAP: %s | IP: %s",
             apOk ? "OK" : "FAIL",
             WiFi.softAPIP().toString().c_str());

    if (!apOk) {
        ESP_LOGE(cfg.tag, "Echec SoftAP");
        *cfg.status = "AP start failed";
        delay(2000);
        cfg.status->clear();
        WiFi.mode(WIFI_OFF);
        return;
    }

    WebServer server(80);

    server.on("/", HTTP_GET, [&server, &cfg]() {
        server.send(200, "text/html; charset=utf-8", buildEditPage(cfg));
    });

    server.on("/syntax", HTTP_GET, [&server]() {
        server.send(200, "text/html; charset=utf-8", FPSTR(HTML_SYNTAX));
    });

    // POST only: the text must not go through the URL
    server.on("/set", HTTP_POST, [&server, &cfg]() {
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
        ESP_LOGI(cfg.tag, "POST /set len=%d", text.length());

        if (text.length() > MAX_TEXT_BYTES) {
            server.send(413, "text/plain", "Text too long (max 15000 bytes)");
            return;
        }

        if (text.length() == 0) {
            cfg.nvs->erase(cfg.nvsKey);
            server.send(200, "text/html", buildOkPage(HTML_OK_A, cfg.displayName, "cleared"));
            *cfg.status = "Cleared ! Back to exit";
        } else {
            bool ok = cfg.nvs->setBlob(cfg.nvsKey, (uint8_t *)text.c_str(), text.length());
            ESP_LOGI(cfg.tag, "NVS setBlob: %s", ok ? "OK" : "FAIL");
            if (!ok) {
                server.send(500, "text/plain", "NVS write failed");
                return;
            }
            server.send(200, "text/html", buildOkPage(HTML_OK_A, cfg.displayName, "saved"));
            *cfg.status = "Saved ! Back to exit";
        }
    });

    server.begin();
    ESP_LOGI(cfg.tag, "WebServer pret — reseau '%s' visible", AP_SSID);

    const uint32_t startMs = millis();
    pinMode(BACK_BTN_PIN, INPUT);

    while (true) {
        server.handleClient();

        if (millis() - startMs > 2000) {
            if (digitalRead(BACK_BTN_PIN) == HIGH) {
                delay(50);
                if (digitalRead(BACK_BTN_PIN) == HIGH) {
                    ESP_LOGI(cfg.tag, "Back — arret");
                    break;
                }
            }
        }
        if (cfg.timeoutMs > 0 && millis() - startMs > cfg.timeoutMs) {
            ESP_LOGW(cfg.tag, "Timeout portal");
            break;
        }
        delay(2);
    }

    server.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    delay(100);
    cfg.status->clear();
    ESP_LOGI(cfg.tag, "=== Portail termine ===");
}