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
#include "Yanchy.h"
#include "WiFiHelper.h"
#include "SettingsHelper.h"
#include "MenuOptions/MeteoCache.h"
#include "CronJobs.h"
#include "log.h"
#include <ArduinoNvs.h>


BMA423 Yanchy::_accelerometer;
bool Yanchy::_accelerometerStatus = false;
bool Yanchy::_displayFullInit = true;
int Yanchy::_lastResetDay = -1;
bool Yanchy::_ismenuVisibleRTC = false;
StepHistory Yanchy::_stepHistory;

SmallRTC Yanchy::_smallRTC;
static const char* TAG = "Yanchy";

// Conversion en jour julien (nombre de jours depuis une époque fixe)
int32_t getJulianDay(int year, int month, int day) {
    // Algorithme rapide (basé sur celui de Howard Hinnant)
    if (month <= 2) {
        year--;
        month += 10;
    } else {
        month -= 2;
    }
    int32_t era = (year >= 0 ? year : year - 399) / 400;
    uint32_t yoe = static_cast<uint32_t>(year - era * 400);
    uint32_t doy = (153 * month + 2) / 5 + day - 1;
    uint32_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<int32_t>(doe) - 719468;
}

// Conversion UTC (struct tm) → time_t SANS dépendre de la timezone système
// Algorithme Howard Hinnant days_from_civil (CORRIGÉ)
static time_t utc_mktime(const struct tm *tm_utc) {
    int year = tm_utc->tm_year + 1900;      // ex: 126 pour 2026
    int month = tm_utc->tm_mon + 1;         // 0-based → 1..12
    int day = tm_utc->tm_mday;
    int hour = tm_utc->tm_hour;
    int min = tm_utc->tm_min;
    int sec = tm_utc->tm_sec;

    // CORRECTION CRITIQUE : ajustement mois selon spec Howard Hinnant
    year -= (month <= 2);
    int32_t era = (year >= 0 ? year : year - 399) / 400;
    unsigned yoe = static_cast<unsigned>(year - era * 400);  // [0, 399]
    unsigned m_adj = static_cast<unsigned>(month + (month > 2 ? -3 : 9));  // [0, 11]
    unsigned doy = (153U * m_adj + 2U) / 5U + static_cast<unsigned>(day - 1);  // [0, 365]
    unsigned doe = yoe * 365U + yoe / 4U - yoe / 100U + doy;  // [0, 146096]
    int64_t days = era * 146097LL + static_cast<int64_t>(doe) - 719468LL;

    return days * 86400LL + hour * 3600LL + min * 60LL + sec;
}

Yanchy::Yanchy() : _display(WatchyDisplay(DISPLAY_CS, DISPLAY_DC, DISPLAY_RES, DISPLAY_BUSY)),
        _screenInfo(), _screen(&_display, _screenInfo, &_nvs), _ntp(&_smallRTC),
        _alarmHandler(&_smallRTC, &_accelerometer, &_accelerometerStatus, &_nvs),
        _menu(&_ntp, &_accelerometer, &_smallRTC, &_screen, &_nvs, &_alarmHandler) { }


void Yanchy::setup() {
    esp_sleep_wakeup_cause_t wakeupReason = esp_sleep_get_wakeup_cause();

    Serial.begin(115200);

    pinMode(VIB_MOTOR_PIN, OUTPUT);
    digitalWrite(VIB_MOTOR_PIN, LOW);
    gpio_hold_dis((gpio_num_t)VIB_MOTOR_PIN);

    Wire.begin(SDA, SCL);
    _nvs.begin();
    WiFiHelper::setNvs(&_nvs);
    SettingsHelper::setNvs(&_nvs);
    MeteoCache::setNvs(&_nvs);

    // ⚠️ CRITIQUE : Configurer la timezone AVANT toute fonction time()
    // (après NVS pour prendre en compte une valeur enregistrée via le portail)
    SettingsHelper::applyTimezone();
    _alarmHandler.reloadSystemAlarms();

    configureCronJobs(_cronScheduler);

    if (_displayFullInit) {
        _smallRTC.init();
    }

    if (_nvs.getInt("first_boot", 0) == 0) {
        tmElements_t now;
        _smallRTC.read(now);
        ESP_LOGI(TAG,"RTC: Y=%d, M=%d, D=%d %02d:%02d:%02d",
            now.Year, now.Month, now.Day, now.Hour, now.Minute, now.Second);
        if (!_smallRTC.rtcClockValid()) {
            // Bit VL du PCF8563 : horloge perdue (pile RTC déchargée),
            // l'heure lue n'est pas fiable. On ne stocke rien et on laisse
            // l'utilisateur resynchroniser via NTP.
            ESP_LOGW(TAG,"RTC time invalid (PCF8563 VL bit): first_boot not saved, NTP sync required");
        } else {
            time_t bootTime = SmallRTC::doMakeTime(now);

            // Stocke le premier démarrage dans la NVS (int64 : pas de retour 2038)
            _nvs.setInt("first_boot", static_cast<int64_t>(bootTime));
            ESP_LOGI(TAG,"firstboot (saved to NVS) : %llu", (unsigned long long)bootTime);
        }
    }

    _display.epd2.selectSPI(SPI, SPISettings(20000000, MSBFIRST, SPI_MODE0));
    _display.init(0, _displayFullInit, 10, true);
    _display.epd2.setBusyCallback(Yanchy::displayBusyCallbackHelper, this);

    updateData();

    // Vérifier les tâches planifiées à chaque démarrage/réveil,
    // quel que soit le motif (RTC, bouton, accéléromètre, timer...).
    // updateData() doit être appelé avant runDue() pour disposer de
    // l'heure locale et du niveau de batterie à jour.
    if (_cronScheduler.runDue(_screenInfo.time, _screenInfo.battery)) {
        // Une tâche peut être longue (Wi-Fi / météo) : relire les données
        // après son exécution avant de poursuivre l'initialisation.
        updateData();
    }

    _screenInfo.menuVisible = _ismenuVisibleRTC;

    updateMenu();

    handleWakeUp(wakeupReason);

    // Pendant un jeu ou le Vault : rester eveille (polling boutons + frames continues).
    // Sortie via Back (_active = false) puis deep sleep normal.
    if (PongOption::isActive()) {
        runPongLoop();
    } else if (TetrisOption::isActive()) {
        runTetrisLoop();
    } else if (SnakeOption::isActive()) {
        runSnakeLoop();
    } else if (BreakoutOption::isActive()) {
        runBreakoutLoop();
    } else if (FlappyOption::isActive()) {
        runFlappyLoop();
    } else if (BubbleLevelOption::isActive()) {
        runBubbleLevelLoop();
    } else if (VaultViewOption::isActive() && !VaultViewOption::isUnlocked()) {
        runVaultLoop();
    }

    deepSleep();
}


void Yanchy::handleWakeUp(esp_sleep_wakeup_cause_t reason) {
    switch (reason) {
        case ESP_SLEEP_WAKEUP_EXT0:
            // === DÉTECTION FIN DE SOMMEIL ===
            if (_screenInfo.time.hour == SettingsHelper::getSleepEnd() && _screenInfo.time.minute == 0) {
                if (_lastResetDay != _screenInfo.time.day) {
                    _accelerometer.resetStepCounter();
                    _lastResetDay = _screenInfo.time.day;
                }
            }
            _menu.tick(); // réveil RTC externe : aucun temps timer à ajouter
            updateData();
            updateMenu(); // Toujours afficher le menu au réveil RTC (optionnel)
            _alarmHandler.handle(&_screenInfo);
            _screen.update(true);
            break;

        case ESP_SLEEP_WAKEUP_EXT1: {
            uint64_t wakeupBit = esp_sleep_get_ext1_wakeup_status();
            bool bPartial = true;

            // Fallback : le latch RTC EXT1 rate parfois (surtout sur appuis courts).
            // Si le status est 0, on lit l'état actuel des pins tant que l'appui
            // est encore maintenu.
            if (wakeupBit == 0) {
                if (digitalRead(RIGHT_BTN_PIN)  == HIGH) wakeupBit |= RIGHT_BTN_MASK;
                if (digitalRead(LEFT_BTN_PIN)   == HIGH) wakeupBit |= LEFT_BTN_MASK;
                if (digitalRead(SELECT_BTN_PIN) == HIGH) wakeupBit |= SELECT_BTN_MASK;
                if (digitalRead(BACK_BTN_PIN)   == HIGH) wakeupBit |= BACK_BTN_MASK;
                if (digitalRead(ACC_INT_1_PIN)  == HIGH) wakeupBit |= ACC_INT_MASK;
                ESP_LOGW("Yanchy", "EXT1 status=0 → fallback pins = 0x%llx",
                         (unsigned long long)wakeupBit);
            }

            bool wokeByButton = wakeupBit & (RIGHT_BTN_MASK | LEFT_BTN_MASK | SELECT_BTN_MASK | BACK_BTN_MASK);

            ESP_LOGE("Yanchy", "EXT1 wakeupBit=0x%llx button=%d", (unsigned long long)wakeupBit, wokeByButton);

            // Réveil fantôme : rien à faire, on retourne en sleep sans refresh
            if (wakeupBit == 0) {
                return;
            }

            if (wakeupBit & ACC_INT_MASK) {
                _accelerometer.getINT(); // lit ET acquitte l'interruption
                // Un appui bouton est prioritaire : le choc de l'appui déclenche souvent
                // aussi l'accéléromètre, il ne faut pas perdre le bouton.
                if (!wokeByButton && (_accelerometer.isTilt() || _accelerometer.isDoubleClick())) {
                    if (_screenInfo.menuVisible) {
                        if (_menu.tick()) {
                            updateData();
                            updateMenu();
                            _screen.update(true);
                        }
                        return;
                    }
                    updateData();
                    _screen.update(true);
                    return;
                }
            }

            updateData();

            if (wokeByButton) {
                _menu.tick(); // applique les pas déjà accumulés avant l'appui

                bool prevNextChord = false;
                uint8_t selectChord = 0; // 1 = Prev+Select, 2 = Next+Select (Sokoban / Demineur)
                const bool selectChordGame = SokobanOption::isRunning() || MinesweeperOption::isRunning();
                if ((TetrisOption::isRunning() || Game2048Option::isRunning() || selectChordGame ||
                     Connect4Option::isRunning() || LightsOutOption::isRunning()) &&
                    (wakeupBit & (LEFT_BTN_MASK | RIGHT_BTN_MASK | (selectChordGame ? SELECT_BTN_MASK : 0ULL)))) {
                    delay(30);
                    const bool leftDown   = (digitalRead(LEFT_BTN_PIN) == HIGH);
                    const bool rightDown  = (digitalRead(RIGHT_BTN_PIN) == HIGH);
                    const bool selectDown = selectChordGame && (digitalRead(SELECT_BTN_PIN) == HIGH);
                    prevNextChord = leftDown && rightDown;
                    if (selectChordGame && !prevNextChord) {
                        if (leftDown && selectDown) {
                            selectChord = SokobanOption::CHORD_UNDO;
                        } else if (rightDown && selectDown) {
                            selectChord = SokobanOption::CHORD_RESTART;
                        }
                    }
                }

                if (prevNextChord) {
                    _menu.onPrevNextPressed();
                    updateMenu();
                    _screenInfo.menuVisible = true;
                } else if (selectChord != 0) {
                    _menu.onSelectChord(selectChord);
                    updateMenu();
                    _screenInfo.menuVisible = true;
                } else if (wakeupBit & BACK_BTN_MASK) {
                    if (_menu.isMainOption()) {
                        _screenInfo.menuVisible = false;
                        bPartial = false;
                    } else {
                        _menu.handleButtonPress(wakeupBit);
                        updateMenu();
                        _screenInfo.menuVisible = true;
                    }
                } else {
                    _menu.handleButtonPress(wakeupBit);
                    updateMenu();
                    _screenInfo.menuVisible = true;
                }
            }

            _screen.update(bPartial);
            break;
        }

        case ESP_SLEEP_WAKEUP_TIMER:
            ESP_LOGE("Yanchy", "ESP_SLEEP_WAKEUP_TIMER");
            // Timer : TimerOption / TripOption (Tetris/Pong restent eveillés).
            updateData();
            updateMenu();
            _screen.update(true);
            break;

        default:
            ESP_LOGE("Yanchy", "ESP_SLEEP_WAKEUP %d", reason);
            setupAccelerometer();
            updateData();
            updateMenu();
            _screen.update(false);
            break;
    }
}
/***************************
 Apps loop
***************************/
// Attend le relachement des boutons (1,5 s max) : l'appui qui vient d'ouvrir le jeu
// ne doit pas etre relu comme un nouvel appui (ex. fermeture immediate de l'ecran d'aide).
static void waitButtonsReleased() {
    const uint32_t t0 = millis();
    while ((digitalRead(RIGHT_BTN_PIN)  == HIGH || digitalRead(LEFT_BTN_PIN) == HIGH ||
            digitalRead(SELECT_BTN_PIN) == HIGH || digitalRead(BACK_BTN_PIN) == HIGH) &&
           (millis() - t0) < 1500) {
        delay(10);
    }
}

void Yanchy::runSnakeLoop() {
    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    pinMode(BACK_BTN_PIN, INPUT);

    bool prevSelect = false;
    bool prevBack = false;
    uint32_t lastPadMs = 0;
    uint32_t lastMs = millis();

    ESP_LOGE("Yanchy", "Snake loop start (no deep-sleep)");
    waitButtonsReleased();

    updateMenu();
    _screenInfo.menuVisible = true;
    _screen.update(true);

    while (SnakeOption::isActive()) {
        const bool right  = digitalRead(RIGHT_BTN_PIN)  == HIGH;
        const bool left   = digitalRead(LEFT_BTN_PIN)   == HIGH;
        const bool select = digitalRead(SELECT_BTN_PIN) == HIGH;
        const bool back   = digitalRead(BACK_BTN_PIN)   == HIGH;
        const uint32_t now = millis();
        uint64_t bits = 0;

        if ((left || right) && (now - lastPadMs >= 70)) {
            if (right) bits |= RIGHT_BTN_MASK;
            else       bits |= LEFT_BTN_MASK;
            lastPadMs = now;
        }

        if (select && !prevSelect) bits |= SELECT_BTN_MASK;
        if (back   && !prevBack)   bits |= BACK_BTN_MASK;
        prevSelect = select;
        prevBack   = back;

        bool needRedraw = false;
        if (bits != 0) {
            _menu.handleButtonPress(bits);
            needRedraw = true;
        }

        const uint32_t dt = now - lastMs;
        lastMs = now;
        if (SnakeOption::isRunning() && dt > 0) {
            if (_menu.tick(dt)) {
                needRedraw = true;
            }
        }

        if (needRedraw && SnakeOption::isActive()) {
            updateMenu();
            _screenInfo.menuVisible = true;
            _screen.update(true);
        }

        delay(5);
    }

    ESP_LOGE("Yanchy", "Snake loop end -> deep sleep");
}



void Yanchy::runVaultLoop() {
    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    pinMode(BACK_BTN_PIN, INPUT);

    bool prevSelect = digitalRead(SELECT_BTN_PIN) == HIGH;
    bool prevLeft   = digitalRead(LEFT_BTN_PIN)   == HIGH;
    bool prevRight  = digitalRead(RIGHT_BTN_PIN)  == HIGH;
    bool prevBack   = digitalRead(BACK_BTN_PIN)   == HIGH;

    ESP_LOGE("Yanchy", "Vault loop start (no deep-sleep)");

    while (VaultViewOption::isActive() && !VaultViewOption::isUnlocked()) {
        const bool right  = digitalRead(RIGHT_BTN_PIN)  == HIGH;
        const bool left   = digitalRead(LEFT_BTN_PIN)   == HIGH;
        const bool select = digitalRead(SELECT_BTN_PIN) == HIGH;
        const bool back   = digitalRead(BACK_BTN_PIN)   == HIGH;

        uint64_t bits = 0;

        if (right  && !prevRight)  bits |= RIGHT_BTN_MASK;
        if (left   && !prevLeft)   bits |= LEFT_BTN_MASK;
        if (select && !prevSelect) bits |= SELECT_BTN_MASK;
        if (back   && !prevBack)   bits |= BACK_BTN_MASK;

        prevRight  = right;
        prevLeft   = left;
        prevSelect = select;
        prevBack   = back;

        if (bits != 0) {
            _menu.handleButtonPress(bits);
            updateMenu();
            _screenInfo.menuVisible = true;
            _screen.update(true);
        }

        delay(10);
    }

    ESP_LOGE("Yanchy", "Vault loop end -> deep sleep");
}

void Yanchy::runPongLoop() {
    // Pins boutons en entree (deja le cas apres reveil, on force pour la boucle)
    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    pinMode(BACK_BTN_PIN, INPUT);

    bool prevSelect = false;
    bool prevBack = false;
    uint32_t lastPadMs = 0;

    ESP_LOGE("Yanchy", "Pong loop start (no deep-sleep)");
    waitButtonsReleased();

    while (PongOption::isActive()) {
        const bool right  = digitalRead(RIGHT_BTN_PIN)  == HIGH;
        const bool left   = digitalRead(LEFT_BTN_PIN)   == HIGH;
        const bool select = digitalRead(SELECT_BTN_PIN) == HIGH;
        const bool back   = digitalRead(BACK_BTN_PIN)   == HIGH;

        uint64_t bits = 0;
        const uint32_t now = millis();

        // Prev/Next : repetition tant que maintenu (deplacement fluide de la raquette)
        if ((left || right) && (now - lastPadMs >= 60)) {
            if (right) bits |= RIGHT_BTN_MASK;
            else       bits |= LEFT_BTN_MASK;
            lastPadMs = now;
        }

        // Select / Back : front montant uniquement
        if (select && !prevSelect) bits |= SELECT_BTN_MASK;
        if (back   && !prevBack)   bits |= BACK_BTN_MASK;
        prevSelect = select;
        prevBack   = back;

        if (bits != 0) {
            _menu.handleButtonPress(bits);
        }

        // Physique balle + IA (1 pas par frame)
        if (PongOption::isRunning()) {
            _menu.tick();
        }

        updateMenu();
        _screenInfo.menuVisible = true;
        _screen.update(true);

        // Court yield ; le callback BUSY de l'e-paper fait deja un light-sleep
        delay(5);
    }

    ESP_LOGE("Yanchy", "Pong loop end -> deep sleep");
}

void Yanchy::runBreakoutLoop() {
    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    pinMode(BACK_BTN_PIN, INPUT);

    bool prevSelect = false;
    bool prevBack = false;
    uint32_t lastPadMs = 0;

    ESP_LOGE("Yanchy", "Breakout loop start (no deep-sleep)");
    waitButtonsReleased();

    while (BreakoutOption::isActive()) {
        const bool right  = digitalRead(RIGHT_BTN_PIN)  == HIGH;
        const bool left   = digitalRead(LEFT_BTN_PIN)   == HIGH;
        const bool select = digitalRead(SELECT_BTN_PIN) == HIGH;
        const bool back   = digitalRead(BACK_BTN_PIN)   == HIGH;

        uint64_t bits = 0;
        const uint32_t now = millis();

        if ((left || right) && (now - lastPadMs >= 60)) {
            if (right) bits |= RIGHT_BTN_MASK;
            else       bits |= LEFT_BTN_MASK;
            lastPadMs = now;
        }

        if (select && !prevSelect) bits |= SELECT_BTN_MASK;
        if (back   && !prevBack)   bits |= BACK_BTN_MASK;
        prevSelect = select;
        prevBack   = back;

        if (bits != 0) {
            _menu.handleButtonPress(bits);
        }

        if (BreakoutOption::isRunning()) {
            _menu.tick();
        }

        updateMenu();
        _screenInfo.menuVisible = true;
        _screen.update(true);

        delay(5);
    }

    ESP_LOGE("Yanchy", "Breakout loop end -> deep sleep");
}

void Yanchy::runFlappyLoop() {
    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    pinMode(BACK_BTN_PIN, INPUT);
    bool prevSelect=false, prevBack=false;
    uint32_t lastFlapMs=0;
    ESP_LOGE("Yanchy", "Flappy loop start (no deep-sleep)");
    waitButtonsReleased();
    while (FlappyOption::isActive()) {
        const bool right=digitalRead(RIGHT_BTN_PIN)==HIGH;
        const bool left=digitalRead(LEFT_BTN_PIN)==HIGH;
        const bool select=digitalRead(SELECT_BTN_PIN)==HIGH;
        const bool back=digitalRead(BACK_BTN_PIN)==HIGH;
        const uint32_t now=millis();
        uint64_t bits=0;
        // Select, Prev ou Next font battre les ailes (anti-rebond logiciel).
        if ((right||left||select) && now-lastFlapMs>=110) {
            if(select) bits|=SELECT_BTN_MASK;
            else if(right) bits|=RIGHT_BTN_MASK;
            else bits|=LEFT_BTN_MASK;
            lastFlapMs=now;
        }
        if(back&&!prevBack) bits|=BACK_BTN_MASK;
        prevBack=back; prevSelect=select;
        if(bits) _menu.handleButtonPress(bits);
        _menu.tick();
        updateMenu();
        _screenInfo.menuVisible=true;
        _screen.update(true);
        delay(5);
    }
    ESP_LOGE("Yanchy", "Flappy loop end -> deep sleep");
}

void Yanchy::runBubbleLevelLoop() {
    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    pinMode(BACK_BTN_PIN, INPUT);

    bool prevBack = false;
    bool prevSelect = false;

    ESP_LOGE("Yanchy", "BubbleLevel loop start (no deep-sleep)");

    while (BubbleLevelOption::isActive()) {
        const bool back   = digitalRead(BACK_BTN_PIN) == HIGH;
        const bool select = digitalRead(SELECT_BTN_PIN) == HIGH;

        // Select : Start / Stop
        if (select && !prevSelect) {
            _menu.handleButtonPress(SELECT_BTN_MASK);
        }
        // Back : quitter
        if (back && !prevBack) {
            _menu.handleButtonPress(BACK_BTN_MASK);
        }
        prevSelect = select;
        prevBack = back;

        updateMenu();
        _screenInfo.menuVisible = true;
        _screen.update(true);

        delay(5);
    }

    ESP_LOGE("Yanchy", "BubbleLevel loop end -> deep sleep");
}

void Yanchy::runTetrisLoop() {
    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    pinMode(BACK_BTN_PIN, INPUT);

    bool prevSelect = false;
    bool prevBack = false;
    bool prevLeft = false;
    bool prevRight = false;
    uint32_t lastPadMs = 0;
    uint32_t lastMs = millis();

    ESP_LOGE("Yanchy", "Tetris loop start (no deep-sleep)");
    waitButtonsReleased();

    while (TetrisOption::isActive()) {
        const bool right  = digitalRead(RIGHT_BTN_PIN)  == HIGH;
        const bool left   = digitalRead(LEFT_BTN_PIN)   == HIGH;
        const bool select = digitalRead(SELECT_BTN_PIN) == HIGH;
        const bool back   = digitalRead(BACK_BTN_PIN)   == HIGH;
        const uint32_t now = millis();

        // Prev+Next simultanés : chute instantanée (comme avant)
        if (left && right) {
            if (!(prevLeft && prevRight)) {
                _menu.onPrevNextPressed();
            }
        } else {
            uint64_t bits = 0;

            // Gauche / droite : répétition tant que maintenu
            if ((left || right) && (now - lastPadMs >= 70)) {
                if (right) bits |= RIGHT_BTN_MASK;
                else       bits |= LEFT_BTN_MASK;
                lastPadMs = now;
            }

            // Select (rotation / replay) et Back : front montant
            if (select && !prevSelect) bits |= SELECT_BTN_MASK;
            if (back   && !prevBack)   bits |= BACK_BTN_MASK;

            if (bits != 0) {
                _menu.handleButtonPress(bits);
            }
        }

        prevSelect = select;
        prevBack   = back;
        prevLeft   = left;
        prevRight  = right;

        // Gravité en temps réel (millis continu en mode éveillé)
        const uint32_t dt = now - lastMs;
        lastMs = now;
        if (TetrisOption::isRunning() && dt > 0) {
            _menu.tick(dt);
        }

        updateMenu();
        _screenInfo.menuVisible = true;
        _screen.update(true);

        delay(5);
    }

    ESP_LOGE("Yanchy", "Tetris loop end -> deep sleep");
}

void Yanchy::deepSleep() {

    _ismenuVisibleRTC = _screenInfo.menuVisible;

    _display.hibernate();

    if (_displayFullInit) {
        esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
        _displayFullInit = false;
    }

    _cronScheduler.registerAlarms(_alarmHandler);
    _alarmHandler.setNextAlarm(_screenInfo.time);

    const uint64_t ignore = 0b11110001000000110000100111000010ULL
                          | (1ULL << RIGHT_BTN_PIN)    // 4
                          | (1ULL << LEFT_BTN_PIN)     // 26
                          | (1ULL << SELECT_BTN_PIN)   // 35
                          | (1ULL << BACK_BTN_PIN)     // 25
                          | (1ULL << ACC_INT_1_PIN)    // 14
                          | (1ULL << RTC_INT_PIN);     // 27

    for (int i = 0; i < GPIO_NUM_MAX; i++) {
        if ((ignore >> i) & 0b1)
            continue;
        pinMode(i, INPUT);
    }

    esp_sleep_enable_ext0_wakeup((gpio_num_t) RTC_INT_PIN, 0);
    esp_sleep_enable_ext1_wakeup(RIGHT_BTN_MASK | LEFT_BTN_MASK | BACK_BTN_MASK |
                                 SELECT_BTN_MASK | ACC_INT_MASK,
                                 ESP_EXT1_WAKEUP_ANY_HIGH);
    Serial.flush();

    if (TimerOption::isRunning() || TripOption::isRunning()) {
        esp_sleep_enable_timer_wakeup(10ULL * 1000000ULL);
    }
    // Jeux / Level restent eveillés via leurs run*Loop().

    esp_deep_sleep_start();
}

void Yanchy::updateBatteryVoltage() {
    float voltage = static_cast<float>(analogReadMilliVolts(BATT_ADC_PIN)) / 1000.0f * 2.0f;
    voltage *= 100.f;
    voltage = std::floor(voltage);
    voltage /= 100.f;

    voltage = std::clamp(voltage, 3.6f, 4.1f);
    voltage -= 3.6f;
    voltage = std::round(voltage * 200.0f);
    _screenInfo.battery = static_cast<uint8_t>(voltage);
}

void Yanchy::updateData() {
    const char* days[] ={"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};

    tmElements_t rtcTime;
    _smallRTC.read(rtcTime);

    DateTime time;
    time.second = rtcTime.Second;
    time.minute = rtcTime.Minute;
    time.hour = rtcTime.Hour;
    time.day = rtcTime.Day;
    time.month = rtcTime.Month;
    time.year = rtcTime.Year;
    time.dayOfTheWeek = rtcTime.Wday;

    ESP_LOGD("UpdateData","UTC: %s %02d/%02d/%04d %02d:%02d:%02d"
              ,days[time.dayOfTheWeek], time.day,time.month,2000+time.year, time.hour, time.minute, time.second);

    _screenInfo.time = getLocalTime(time);

    ESP_LOGD("UpdateData","localtime: %s %02d/%02d/%04d %02d:%02d:%02d"
        ,days[_screenInfo.time.dayOfTheWeek], _screenInfo.time.day,_screenInfo.time.month,2000+_screenInfo.time.year,
         _screenInfo.time.hour, _screenInfo.time.minute, _screenInfo.time.second);

    updateBatteryVoltage();

    _screenInfo.hasAlarm = !_nvs.getBlob("alarm").empty();

    _screenInfo.humanInSleep = (_screenInfo.time.hour >= SettingsHelper::getSleepStart()
                                && _screenInfo.time.hour < SettingsHelper::getSleepEnd());
    if (!_displayFullInit && _accelerometerStatus) {
        _screenInfo.steps = _accelerometer.getCounter();
        updateStepHistory();
        _screenInfo.temperature = _accelerometer.readTemperature();
    }

    if (_displayFullInit) {
        int64_t drift = _nvs.getInt("drift", 0);
        bool driftFast = _nvs.getInt("drift_fast", 0);
        if (drift != 0) {
            _smallRTC.setDrift(drift, driftFast, false);
        }
    }

}

void Yanchy::updateMenu() {
    _screenInfo.title = _menu.getTitle();
    _screenInfo.description = _menu.getDescription();
    _screenInfo.onMainOption = _menu.isMainOption();
    _screenInfo.currentOption = _menu.getCurrentItem();
}

void Yanchy::updateStepHistory() {
    if (!_accelerometerStatus) return;

    uint32_t currentSteps = _accelerometer.getCounter();
    int32_t today = getJulianDay(
        _screenInfo.time.year + 2000,
        _screenInfo.time.month,
        _screenInfo.time.day
    );

    if (today != _stepHistory.lastSavedDay) {
        if (_stepHistory.lastSavedDay != 0) {
            for (int i = 6; i > 0; --i) {
                _stepHistory.steps[i] = _stepHistory.steps[i-1];
            }
        }
        _stepHistory.steps[0] = 0;
        _stepHistory.lastSavedDay = today;
    }

    _stepHistory.steps[0] = currentSteps;
}


void Yanchy::setupAccelerometer() {
    if (!_accelerometer.begin(&Yanchy::readRegisterHelper, &Yanchy::writeRegisterHelper, delay)) {
        return;
    }

    Acfg cfg = {
        .odr = BMA4_OUTPUT_DATA_RATE_200HZ,
        .bandwidth = BMA4_ACCEL_OSR4_AVG1,
        .perf_mode = BMA4_CONTINUOUS_MODE,
        .range = BMA4_ACCEL_RANGE_2G,
    };

    _accelerometer.setAccelConfig(cfg);
    _accelerometer.wakeUp();
    _accelerometer.enableAccel();
    _accelerometerStatus = true;

    struct bma4_int_pin_config config = {
        .edge_ctrl = BMA4_EDGE_TRIGGER,
        .lvl       = BMA4_ACTIVE_HIGH,
        .od        = BMA4_PUSH_PULL,
        .output_en = BMA4_OUTPUT_ENABLE,
        .input_en  = BMA4_INPUT_DISABLE,
    };

    _accelerometer.setINTPinConfig(config, BMA4_INTR1_MAP);

    struct bma423_axes_remap remap_data = {
            .x_axis      = 1,
            .x_axis_sign = 0,
            .y_axis      = 0,
            .y_axis_sign = 0,
            .z_axis      = 2,
            .z_axis_sign = 1,
    };

    _accelerometer.setRemapAxes(&remap_data);
    _accelerometer.enableFeature(BMA423_STEP_CNTR, true);

    _accelerometer.enableFeature(BMA423_WAKEUP, true);
    _accelerometer.enableWakeupInterrupt();

    _accelerometer.enableFeature(BMA423_TILT, true);
    _accelerometer.enableTiltInterrupt();

    _accelerometer.resetStepCounter();
}

DateTime Yanchy::getLocalTime(DateTime utcTime) {
    struct tm tm_utc = {};
    tm_utc.tm_year = utcTime.year + 2000 - 1900;
    tm_utc.tm_mon  = utcTime.month - 1;
    tm_utc.tm_mday = utcTime.day;
    tm_utc.tm_hour = utcTime.hour;
    tm_utc.tm_min  = utcTime.minute;
    tm_utc.tm_sec  = utcTime.second;
    tm_utc.tm_isdst = 0;

    time_t utcTimeT = utc_mktime(&tm_utc);

    struct tm localTM;
    localtime_r(&utcTimeT, &localTM);

    ESP_LOGW("getLocalTime", "UTC  : %04d-%02d-%02d %02d:%02d:%02d (time_t=%lld)",
        utcTime.year + 2000, utcTime.month, utcTime.day,
        utcTime.hour, utcTime.minute, utcTime.second, (long long)utcTimeT);
    ESP_LOGW("getLocalTime", "Local: %04d-%02d-%02d %02d:%02d:%02d (DST=%d, TZ=%s)",
        localTM.tm_year + 1900, localTM.tm_mon + 1, localTM.tm_mday,
        localTM.tm_hour, localTM.tm_min, localTM.tm_sec, localTM.tm_isdst, getenv("TZ") ?: "unset");

    DateTime localTime;
    localTime.second = localTM.tm_sec;
    localTime.minute = localTM.tm_min;
    localTime.hour = localTM.tm_hour;
    localTime.day = localTM.tm_mday;
    localTime.month = localTM.tm_mon + 1;
    localTime.year = (localTM.tm_year + 1900) - 2000;
    localTime.dayOfTheWeek = localTM.tm_wday;

    return localTime;
}


uint16_t Yanchy::readRegisterHelper(uint8_t address, uint8_t reg, uint8_t *data, uint16_t len) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    Wire.endTransmission();
    Wire.requestFrom((uint8_t) address, (uint8_t) len);
    uint8_t i = 0;
    while (Wire.available()) {
        data[i++] = Wire.read();
    }
    return 0;
}

uint16_t Yanchy::writeRegisterHelper(uint8_t address, uint8_t reg, uint8_t *data, uint16_t len) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    Wire.write(data, len);
    return (0 != Wire.endTransmission());
}
