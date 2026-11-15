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
#include <algorithm>
#include <vector>
#include "WiFiSetupOption.h"
#include "PortalLogo.h"
#include "WiFiHelper.h"
#include "defines.h"
#include "Yanchy.h"
#include "log.h"

static const char *TAG = "WIFI-SETUP";
static const char *AP_SSID = "Yanchy";
static const uint32_t PORTAL_TIMEOUT_MS = 5UL * 60UL * 1000UL;   // évite de vider la batterie si on oublie

static const char HTML_HEAD[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang='fr'>
<head>
<meta charset='utf-8'>
<meta name='viewport' content='width=device-width, initial-scale=1'>
<title>Yanchy WiFi</title>
<style>
 body{font-family:sans-serif;text-align:center;padding:24px;background:#f4f4f9;}
 .logo{width:110px;height:auto;margin:0 auto 12px;display:block;}
 h2{margin-bottom:4px;}
 .hint{color:#666;font-size:13px;margin-bottom:12px;}
 .net{display:block;width:92%;max-width:420px;margin:6px auto;padding:10px;background:#fff;border:1px solid #ccc;border-radius:6px;text-align:left;cursor:pointer;font-size:15px;}
 .net small{color:#888;float:right;}
 input[type=text],input[type=password]{width:92%;max-width:420px;padding:12px;font-size:16px;margin:6px 0;border:1px solid #ccc;border-radius:6px;box-sizing:border-box;}
 input[type=submit],button.link{background:#007BFF;color:#fff;border:0;padding:14px 24px;font-size:16px;border-radius:6px;cursor:pointer;margin-top:10px;}
 .password-group{position:relative;width:92%;max-width:420px;margin:6px auto;text-align:left;}
 .password-group .password-input{width:100%;margin:0;padding:12px 45px 12px 12px;font-size:16px;border:1px solid #ccc;border-radius:6px;box-sizing:border-box;}
 .toggle-btn{position:absolute;right:8px;top:50%;transform:translateY(-50%);background:none;border:none;padding:6px;cursor:pointer;display:flex;align-items:center;justify-content:center;color:#555;}
 .toggle-btn:hover{color:#000;}
 .icon-eye-open{display:none;}
 .icon-eye-slash{display:block;}
 .toggle-btn.visible .icon-eye-open{display:block;}
 .toggle-btn.visible .icon-eye-slash{display:none;}
 .password-input::-ms-reveal{display:none;}
 a.small{display:inline-block;margin-top:14px;color:#007BFF;font-size:13px;}
 button.forget{background:#c0392b;color:#fff;border:0;padding:8px 14px;font-size:13px;border-radius:6px;margin-top:18px;}
 .btn-back{display:inline-block;background:#000;color:#fff;font-weight:bold;padding:4px 12px;border-radius:6px;font-family:monospace;}
</style>
</head>
<body>
)rawliteral";

static const char HTML_TAIL[] PROGMEM = "</body></html>";

// Champ mot de passe avec œil SVG afficher / masquer
static const char HTML_PASSWORD_FIELD[] PROGMEM = R"rawliteral(
<div class="password-group">
 <input type="password" id="p" name="pass" class="password-input" maxlength="63" placeholder="Password" autocapitalize="none" autocorrect="off">
 <button type="button" id="togglePassword" class="toggle-btn" aria-label="Afficher le mot de passe" aria-pressed="false">
  <svg class="icon-eye-open" width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">
   <path d="M2.062 12.348a1 1 0 0 1 0-.696 10.75 10.75 0 0 1 19.876 0 1 1 0 0 1 0 .696 10.75 10.75 0 0 1-19.876 0z"/>
   <circle cx="12" cy="12" r="3"/>
  </svg>
  <svg class="icon-eye-slash" width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">
   <path d="M10.586 10.586a3 3 0 1 0 4.243 4.243"/>
   <path d="M9.88 4.27a10.71 10.71 0 0 1 2.12-.27 10.74 10.74 0 0 1 9.94 7.35 1 1 0 0 1 0 .696 10.7 10.7 0 0 1-2.12 3.61"/>
   <path d="M14.12 19.73A10.74 10.74 0 0 1 2.06 12a1 1 0 0 1 0-.696 10.7 10.7 0 0 1 2.12-3.61"/>
   <line x1="2" y1="2" x2="22" y2="22"/>
  </svg>
 </button>
</div>
<script>
 (function () {
  var input = document.getElementById('p');
  var btn = document.getElementById('togglePassword');
  btn.addEventListener('click', function () {
   var isPassword = input.type === 'password';
   input.type = isPassword ? 'text' : 'password';
   btn.classList.toggle('visible');
   btn.setAttribute('aria-pressed', isPassword ? 'true' : 'false');
   btn.setAttribute('aria-label', isPassword ? 'Hide Pasword' : 'Show Password');
  });
 })();
</script>
)rawliteral";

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

struct ScannedNet {
    String ssid;
    int32_t rssi;
    bool open;
};

// Scan bloquant (~2-3 s), doublons fusionnés (on garde le meilleur signal), triés par RSSI
static std::vector<ScannedNet> scanNetworks() {
    std::vector<ScannedNet> nets;
    int n = WiFi.scanNetworks(false, false);
    ESP_LOGI(TAG, "Scan: %d network(s)", n);
    for (int i = 0; i < n; i++) {
        String ssid = WiFi.SSID(i);
        if (ssid.length() == 0) continue;                 // réseau caché
        bool found = false;
        for (auto &e : nets) {
            if (e.ssid == ssid) {
                if (WiFi.RSSI(i) > e.rssi) e.rssi = WiFi.RSSI(i);
                found = true;
                break;
            }
        }
        if (!found) nets.push_back({ssid, WiFi.RSSI(i), WiFi.encryptionType(i) == WIFI_AUTH_OPEN});
    }
    WiFi.scanDelete();
    std::sort(nets.begin(), nets.end(),
              [](const ScannedNet &a, const ScannedNet &b) { return a.rssi > b.rssi; });
    return nets;
}

static String buildPage(const std::vector<ScannedNet> &nets) {
    String page;
    page.reserve(9000);
    page += FPSTR(HTML_HEAD);
    page += FPSTR(PORTAL_LOGO_SVG);
    page += "<h2>Yanchy WiFi</h2>"
            "<p class='hint'>Portal: <b>http://192.168.4.1</b></p>"
            "<p class='hint'>Choose your network</p>";

    if (nets.empty()) {
        page += "<p class='hint'>No network found. Type the name below.</p>";
    }
    for (const auto &n : nets) {
        String ssid = htmlEscape(n.ssid);
        int quality = min(max(2 * ((int)n.rssi + 100), 0), 100);
        page += "<div class='net' onclick=\"document.getElementById('s').value=this.dataset.s;document.getElementById('p').focus()\" data-s=\"";
        page += ssid;
        page += "\">";
        page += ssid;
        page += n.open ? "" : " &#128274;";
        page += "<small>";
        page += String(quality);
        page += "%</small></div>";
    }

    page += "<form action='/save' method='POST'>"
            "<input id='s' type='text' name='ssid' maxlength='32' placeholder='Network name (SSID)' "
            "autocapitalize='none' autocorrect='off' required><br>";
    page += FPSTR(HTML_PASSWORD_FIELD);
    page += "<input type='submit' value='Save on Yanchy'></form>";

    if (WiFiHelper::hasStoredCredentials()) {
        page += "<br><form action='/forget' method='POST'>"
                "<button class='forget' type='submit'>Forget saved network (";
        page += htmlEscape(WiFiHelper::getSsid());
        page += ")</button></form>";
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

std::string WiFiSetupOption::getTitle() {
    return ">WiFi Setup";
}

std::string WiFiSetupOption::getDescription(const StackPage &stackPage) {
    if (!_status.empty()) return _status;
    if (WiFiHelper::hasStoredCredentials()) {
        String ssid = WiFiHelper::getSsid();
        if (ssid.length() > 15) ssid = ssid.substring(0, 15);
        return std::string("Net: ") + ssid.c_str();
    }
    return "AP: Yanchy";
}

bool WiFiSetupOption::onSelectButtonPressed(const StackPage &stackPage) {
    runConfigPortal();
    return false;
}

void WiFiSetupOption::runConfigPortal() {
    ESP_LOGI(TAG, "=== WiFi Portal Started ===");

    extern Yanchy yanchy;

    // 1. Afficher l'URL AVANT d'allumer le Wi-Fi.
    //    Jamais de refresh e-ink pendant que l'AP tourne (casse la radio).
    _status = "-> 192.168.4.1";
    yanchy.updateMenu();
    yanchy.getScreen().update(true);

    // 2. Scan en mode STA (bloquant ~3 s), puis on repart de zéro en AP seul :
    //    c'est la séquence de GetQRCodeOption, dont l'AP est bien visible
    WiFi.mode(WIFI_STA);
    delay(100);
    std::vector<ScannedNet> nets = scanNetworks();
    WiFi.mode(WIFI_OFF);
    delay(100);

    // 3. SoftAP en 192.168.4.1 (comme WiFiManager) pour que le navigateur
    //    ouvre automatiquement le portail captif.
    const IPAddress apIp(192, 168, 4, 1);
    const IPAddress apGw(192, 168, 4, 1);
    const IPAddress apMask(255, 255, 255, 0);

    ESP_LOGI(TAG, "Starting SoftAP '%s' @ 192.168.4.1 ...", AP_SSID);
    WiFi.mode(WIFI_AP);
    WiFi.softAPConfig(apIp, apGw, apMask);
    bool apOk = WiFi.softAP(AP_SSID, nullptr, 1 /* channel */, 0 /* not hidden */, 4 /* max clients */);
    delay(300);

    ESP_LOGI(TAG, "softAP: %s | SSID: %s | IP: %s | mode: %d",
             apOk ? "OK" : "FAIL", WiFi.softAPSSID().c_str(),
             WiFi.softAPIP().toString().c_str(), (int)WiFi.getMode());

    if (!apOk) {
        _status = "AP start failed";
        // Safe: AP n'a pas demarre, on peut rafraichir l'ecran
        yanchy.updateMenu();
        yanchy.getScreen().update(true);
        delay(2000);
        _status.clear();
        WiFi.mode(WIFI_OFF);
        return;
    }

    // Pas de refresh e-ink ici : SPI display + radio AP = WiFi instable.

    // DNS : toute requête de nom → 192.168.4.1 (comme WiFiManager::setupDNSD)
    DNSServer dns;
    dns.setErrorReplyCode(DNSReplyCode::NoError);
    dns.start(53, "*", apIp);

    WebServer server(80);
    bool saved = false;
    bool forgotten = false;
    String savedSsid;

    // IP du portail (fixe, evite le bug 0.0.0.0 de client().localIP() sur certains cores)
    const String apIpStr = "192.168.4.1";
    const String portalUrl = "http://192.168.4.1/";

    // Comme WiFiManager::captivePortal() :
    // si le Host n'est pas déjà l'IP de l'AP → 302 vers http://192.168.4.1/ puis client.stop()
    // retourne true si une redirection a été envoyée.
    auto captivePortal = [&]() -> bool {
        String host = server.hostHeader();
        // Retirer un éventuel ":port"
        const int colon = host.indexOf(':');
        if (colon > 0) host = host.substring(0, colon);

        if (host.length() == 0 || host == apIpStr) {
            return false; // déjà sur l'IP → servir la page
        }

        ESP_LOGI(TAG, "Captive redirect: Host=%s -> %s", host.c_str(), portalUrl.c_str());
        server.sendHeader(F("Cache-Control"), F("no-cache, no-store, must-revalidate"));
        server.sendHeader(F("Pragma"), F("no-cache"));
        server.sendHeader(F("Expires"), F("-1"));
        server.sendHeader(F("Location"), portalUrl, true);
        server.send(302, F("text/plain"), ""); // corps vide (style WM)
        server.client().stop();
        return true;
    };

    auto sendPortalPage = [&]() {
        server.sendHeader(F("Cache-Control"), F("no-cache, no-store, must-revalidate"));
        server.send(200, F("text/html"), buildPage(nets));
    };

    // / et sondes : d'abord captivePortal(), sinon page du portail
    auto handleRootOrProbe = [&]() {
        if (captivePortal()) return;
        sendPortalPage();
    };

    server.on("/", HTTP_GET, handleRootOrProbe);

    server.on("/save", HTTP_POST, [&]() {
        if (captivePortal()) return;
        String ssid = server.arg("ssid");
        String pass = server.arg("pass");
        ssid.trim();
        if (ssid.length() == 0 || ssid.length() > 32 || pass.length() > 63) {
            server.send(400, "text/html",
                        buildMessagePage("Oops", "Invalid network name or password length."));
            return;
        }
        if (WiFiHelper::saveCredentials(ssid, pass)) {
            ESP_LOGI(TAG, "Network '%s' saved", ssid.c_str());
            server.send(200, "text/html",
                        buildMessagePage("OK !", "Saved: <b>" + htmlEscape(ssid) + "</b><br>The watch will now test the connection."));
            saved = true;
            savedSsid = ssid;
        } else {
            server.send(500, "text/html", buildMessagePage("Error", "Could not save to the watch."));
        }
    });

    server.on("/forget", HTTP_POST, [&]() {
        if (captivePortal()) return;
        WiFiHelper::clearCredentials();
        server.send(200, "text/html", buildMessagePage("Done", "Saved network forgotten."));
        forgotten = true;
        saved = false;
    });

    // Sondes de connectivité OS (Android / iOS / Windows / Firefox…)
    // Même traitement que handleRoot : redirect si Host ≠ IP, sinon page.
    static const char *const PROBE_URIS[] = {
        "/generate_204", "/gen_204",
        "/hotspot-detect.html", "/library/test/success.html",
        "/connecttest.txt", "/ncsi.txt", "/redirect",
        "/canonical.html", "/success.txt",
        "/fwlink", "/fwlink/", "/mobile/status.php",
    };
    for (const char *uri : PROBE_URIS) {
        server.on(uri, HTTP_ANY, handleRootOrProbe);
    }

    server.on("/favicon.ico", HTTP_ANY, [&]() { server.send(204); });

    // 404 : comme WiFiManager::handleNotFound → captivePortal puis 404 minimal
    server.onNotFound([&]() {
        if (captivePortal()) return;
        server.send(404, F("text/plain"), F("Not Found"));
    });

    server.begin();
    ESP_LOGI(TAG, "WebServer ready — http://192.168.4.1/  SSID '%s'", AP_SSID);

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
    // Test de connexion APRÈS la fermeture de l'AP (on ne mélange jamais AP et rafraîchissement e-ink)
    if (saved) {
        _status = "Testing WiFi...";
        yanchy.updateMenu();
        yanchy.getScreen().update(true);

        // La radio vient de couper l'AP : on la laisse se stabiliser, puis 2 tentatives
        // (~10 s chacune, mêmes identifiants et même code que pour le NTP)
        delay(500);
        bool ok = false;
        for (int attempt = 1; attempt <= 2 && !ok; attempt++) {
            ESP_LOGI(TAG, "Connection to '%s' : attempt %d/2", savedSsid.c_str(), attempt);
            ok = WiFiHelper::connect();
            WiFiHelper::disconnect();
            if (!ok) delay(500);
        }
        ESP_LOGI(TAG, "Connection to '%s': %s", savedSsid.c_str(), ok ? "OK" : "FAIL");

        if (ok) {
            if (savedSsid.length() > 15) savedSsid = savedSsid.substring(0, 15);
            _status = std::string("OK: ") + savedSsid.c_str();
        } else {
            _status = "Connect failed";
        }
    } else if (forgotten) {
        _status = "WiFi forgotten";
    } else {
        _status.clear();   // le menu montre "Net: <ssid>" ou "AP: Yanchy-Setup"
    }
    ESP_LOGI(TAG, "=== Portal ended (%s) ===", saved ? "saved" : "unchanged");
}
