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
#include <DNSServer.h>
#include "SettingsSetupOption.h"
#include "PortalLogo.h"
#include "SettingsHelper.h"
#include "defines.h"
#include "Yanchy.h"
#include "log.h"

static const char *TAG = "SETTINGS-SETUP";
static const char *AP_SSID = "Yanchy";
static const uint32_t PORTAL_TIMEOUT_MS = 5UL * 60UL * 1000UL;

static const char HTML_HEAD[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang='fr'>
<head>
<meta charset='utf-8'>
<meta name='viewport' content='width=device-width, initial-scale=1'>
<title>Yanchy Settings</title>
<style>
 body{font-family:sans-serif;text-align:center;padding:24px;background:#f4f4f9;}
 .logo{width:110px;height:auto;margin:0 auto 12px;display:block;}
 h2{margin-bottom:4px;}
 .hint{color:#666;font-size:13px;margin-bottom:12px;}
 label{display:block;width:92%;max-width:420px;margin:10px auto 2px;text-align:left;font-size:13px;color:#444;}
 input[type=text],input[type=number]{width:92%;max-width:420px;padding:12px;font-size:16px;margin:0 auto 4px;border:1px solid #ccc;border-radius:6px;box-sizing:border-box;display:block;}
 input[type=submit],button.link{background:#007BFF;color:#fff;border:0;padding:14px 24px;font-size:16px;border-radius:6px;cursor:pointer;margin-top:14px;}
 button.forget{background:#c0392b;color:#fff;border:0;padding:8px 14px;font-size:13px;border-radius:6px;margin-top:18px;}
 .btn-back{display:inline-block;background:#000;color:#fff;font-weight:bold;padding:4px 12px;border-radius:6px;font-family:monospace;}
 .row{display:flex;gap:8px;justify-content:center;flex-wrap:wrap;width:92%;max-width:420px;margin:0 auto;}
 .row input{width:48%;}
 .note{color:#888;font-size:12px;margin-top:8px;}
</style>
</head>
<body>
)rawliteral";

static const char HTML_TAIL[] PROGMEM = "</body></html>";

static String htmlEscape(const String &in) {
    String out;
    out.reserve(in.length() + 8);
    for (size_t i = 0; i < in.length(); i++) {
        char c = in[i];
        switch (c) {
            case '&':  out += "&amp;";  break;
            case '<':  out += "&lt;";   break;
            case '>':  out += "&gt;";   break;
            case '"':  out += "&quot;"; break;
            case '\'': out += "&#39;";  break;
            default:   out += c;        break;
        }
    }
    return out;
}

static String buildPage() {
    char latBuf[24], lonBuf[24], ssBuf[8], seBuf[8];
    snprintf(latBuf, sizeof(latBuf), "%.5f", SettingsHelper::getLatitude());
    snprintf(lonBuf, sizeof(lonBuf), "%.5f", SettingsHelper::getLongitude());
    snprintf(ssBuf, sizeof(ssBuf), "%d", SettingsHelper::getSleepStart());
    snprintf(seBuf, sizeof(seBuf), "%d", SettingsHelper::getSleepEnd());
    String tz = htmlEscape(String(SettingsHelper::getTimezone().c_str()));

    String page;
    page.reserve(6000);
    page += FPSTR(HTML_HEAD);
    page += FPSTR(PORTAL_LOGO_SVG);
    page += "<h2>Yanchy Settings</h2>";
    page += "<p class='hint'>Location, timezone &amp; sleep hours</p>";

    page += "<form action='/save' method='POST'>";

    page += "<label for='lat'>Latitude (−90 … 90)</label>";
    page += "<input id='lat' type='number' name='lat' step='0.00001' min='-90' max='90' value='";
    page += latBuf;
    page += "' required>";

    page += "<label for='lon'>Longitude (−180 … 180)</label>";
    page += "<input id='lon' type='number' name='lon' step='0.00001' min='-180' max='180' value='";
    page += lonBuf;
    page += "' required>";

    page += "<label for='tz'>Timezone (POSIX)</label>";
    page += "<input id='tz' type='text' name='tz' maxlength='63' value='";
    page += tz;
    page += "' placeholder='CET-1CEST,M3.5.0/2,M10.5.0/3' autocapitalize='none' autocorrect='off' required>";
    page += "<p class='note'>Ex. Europe/Paris : CET-1CEST,M3.5.0/2,M10.5.0/3</p>";

    page += "<label>Sleep hours (start → end, 0–24)</label>";
    page += "<div class='row'>";
    page += "<input type='number' name='sleep_start' min='0' max='23' value='";
    page += ssBuf;
    page += "' required>";
    page += "<input type='number' name='sleep_end' min='0' max='24' value='";
    page += seBuf;
    page += "' required>";
    page += "</div>";
    page += "<p class='note'>During this window the watch is considered &quot;asleep&quot; (steps paused, etc.)</p>";

    page += "<label for='owm'>OpenWeatherMap API key</label>";
    page += "<input id='owm' type='text' name='owm' maxlength='40' autocomplete='off'";
    page += " placeholder='32-char key (leave blank to keep current)'>";
    page += "<p class='note'>";
    if (!SettingsHelper::getOWMKey().empty()) {
        page += "A key is already set.";
    } else {
        page += "No key set yet — required for the weather fetch.";
    }
    page += "</p>";

    page += "<input type='submit' value='Save on Yanchy'></form>";

    if (SettingsHelper::hasStoredSettings()) {
        page += "<br><form action='/forget' method='POST'>"
                "<button class='forget' type='submit'>Reset to defaults (defines_private.h)</button></form>";
    }
    page += FPSTR(HTML_TAIL);
    return page;
}

static String buildMessagePage(const char *title, const String &line) {
    String page;
    page += FPSTR(HTML_HEAD);
    page += FPSTR(PORTAL_LOGO_SVG);
    page += "<h2>";
    page += title;
    page += "</h2><p>";
    page += line;
    page += "</p><p>Press <span class='btn-back'>Back</span> on your Yanchy.</p>";
    page += FPSTR(HTML_TAIL);
    return page;
}

std::string SettingsSetupOption::getTitle() {
    return ">Settings";
}

std::string SettingsSetupOption::getDescription(const StackPage &stackPage) {
    if (!_status.empty()) return _status;
    if (SettingsHelper::hasStoredSettings()) {
        char buf[28];
        snprintf(buf, sizeof(buf), "%.2f,%.2f s%d-%d",
                 SettingsHelper::getLatitude(),
                 SettingsHelper::getLongitude(),
                 SettingsHelper::getSleepStart(),
                 SettingsHelper::getSleepEnd());
        return std::string(buf);
    }
    return "AP: Yanchy";
}

bool SettingsSetupOption::onSelectButtonPressed(const StackPage &stackPage) {
    runConfigPortal();
    return false;
}

void SettingsSetupOption::runConfigPortal() {
    ESP_LOGI(TAG, "=== Settings Portal Started ===");

    extern Yanchy yanchy;

    // Same on-screen hint as the Notes portal while the SoftAP is up.
    _status = ">192.168.4.1";
    yanchy.updateMenu();
    yanchy.getScreen().update(true);

    WiFi.mode(WIFI_OFF);
    delay(100);

    ESP_LOGI(TAG, "Starting SoftAP '%s'...", AP_SSID);
    WiFi.mode(WIFI_AP);
    bool apOk = WiFi.softAP(AP_SSID);
    delay(300);
    IPAddress apIp = WiFi.softAPIP();
    ESP_LOGI(TAG, "softAP: %s | SSID: %s | IP: %s | mode: %d",
             apOk ? "OK" : "FAIL", WiFi.softAPSSID().c_str(),
             apIp.toString().c_str(), (int)WiFi.getMode());

    if (!apOk) {
        _status = "AP start failed";
        delay(2000);
        _status.clear();
        WiFi.mode(WIFI_OFF);
        return;
    }

    DNSServer dns;
    dns.start(53, "*", apIp);

    WebServer server(80);
    bool saved = false;
    bool forgotten = false;

    server.on("/", HTTP_GET, [&]() {
        server.send(200, "text/html", buildPage());
    });

    server.on("/save", HTTP_POST, [&]() {
        String latStr = server.arg("lat");
        String lonStr = server.arg("lon");
        String tz     = server.arg("tz");
        String ssStr  = server.arg("sleep_start");
        String seStr  = server.arg("sleep_end");
        String owm    = server.arg("owm");

        latStr.trim();
        lonStr.trim();
        tz.trim();
        ssStr.trim();
        seStr.trim();
        owm.trim();

        float lat = latStr.toFloat();
        float lon = lonStr.toFloat();
        int sleepStart = ssStr.toInt();
        int sleepEnd   = seStr.toInt();

        if (latStr.length() == 0 || lonStr.length() == 0 || tz.length() == 0 ||
            lat < -90.0f || lat > 90.0f || lon < -180.0f || lon > 180.0f ||
            sleepStart < 0 || sleepStart > 23 || sleepEnd < 0 || sleepEnd > 24) {
            server.send(400, "text/html",
                        buildMessagePage("Oops", "Invalid values. Check ranges and try again."));
            return;
        }

        // OpenWeatherMap API key is optional: blank keeps the current key.
        if (owm.length() > 40) {
            server.send(400, "text/html",
                        buildMessagePage("Oops", "API key too long (max 40 chars)."));
            return;
        }

        if (SettingsHelper::saveSettings(lat, lon, tz.c_str(), sleepStart, sleepEnd)) {
            if (owm.length() > 0 && !SettingsHelper::saveOWMKey(owm.c_str())) {
                server.send(500, "text/html", buildMessagePage("Error", "Could not save the API key."));
                return;
            }
            SettingsHelper::applyTimezone();
            // Reload the system alarms (SLEEP_START / SLEEP_END)
            yanchy.getAlarmHandler().reloadSystemAlarms();
            ESP_LOGI(TAG, "Settings saved");
            char msg[160];
            snprintf(msg, sizeof(msg),
                     "Saved:<br>Lat <b>%.5f</b> Lon <b>%.5f</b><br>"
                     "TZ <b>%s</b><br>Sleep <b>%d–%d</b>",
                     lat, lon, htmlEscape(tz).c_str(), sleepStart, sleepEnd);
            String full = String(msg);
            if (owm.length() > 0)      full += "<br>API key <b>updated</b>";
            else if (!SettingsHelper::getOWMKey().empty()) full += "<br>API key <b>kept</b>";
            else                       full += "<br><i>No API key set</i>";
            server.send(200, "text/html", buildMessagePage("OK !", full));
            saved = true;
        } else {
            server.send(500, "text/html", buildMessagePage("Error", "Could not save to the watch."));
        }
    });

    server.on("/forget", HTTP_POST, [&]() {
        SettingsHelper::clearSettings();
        SettingsHelper::applyTimezone();
        yanchy.getAlarmHandler().reloadSystemAlarms();
        server.send(200, "text/html",
                    buildMessagePage("Done", "Settings reset to defaults (defines_private.h)."));
        forgotten = true;
        saved = false;
    });

    auto redirectToPortal = [&]() {
        server.sendHeader("Location", String("http://") + apIp.toString() + "/");
        server.send(302, "text/plain", "");
    };

    static const char *const PROBE_URIS[] = {
        "/generate_204", "/gen_204",
        "/hotspot-detect.html", "/library/test/success.html",
        "/connecttest.txt", "/ncsi.txt", "/redirect",
        "/canonical.html", "/success.txt",
    };
    for (const char *uri : PROBE_URIS) {
        server.on(uri, HTTP_ANY, redirectToPortal);
    }

    server.on("/favicon.ico", HTTP_ANY, [&]() { server.send(204); });
    server.onNotFound(redirectToPortal);

    server.begin();
    ESP_LOGI(TAG, "WebServer ready — network '%s' visible", AP_SSID);

    const uint32_t startMs = millis();
    pinMode(BACK_BTN_PIN, INPUT);

    while (true) {
        dns.processNextRequest();
        server.handleClient();

        static uint32_t lastLog = 0;
        if (millis() - lastLog > 5000) {
            lastLog = millis();
            ESP_LOGI(TAG, "AP ok, clients=%d, uptime=%lu s",
                     WiFi.softAPgetStationNum(), (millis() - startMs) / 1000);
        }

        if (millis() - startMs > 2000) {
            if (digitalRead(BACK_BTN_PIN) == HIGH) {
                delay(50);
                if (digitalRead(BACK_BTN_PIN) == HIGH) {
                    ESP_LOGI(TAG, "Back — Stop");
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
    dns.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    delay(100);

    if (saved) {
        _status = "Saved ! Back to exit";
    } else if (forgotten) {
        _status = "Cleared ! Back to exit";
    } else {
        _status = "Cancelled";
    }
    yanchy.updateMenu();
    yanchy.getScreen().update(true);
    delay(1500);
    _status.clear();
}
