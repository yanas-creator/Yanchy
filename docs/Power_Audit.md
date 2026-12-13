# Power Consumption Audit (code analysis + estimation)

> Audit sans instrumentation physique (pas de power profiler) : analyse du code
> + estimations à partir des datasheets (ESP32-D0WDQ6, PCF8563, BMA423,
> GDEH0154D67). Les chiffres sont des ordres de grandeur, pas des mesures.
> Méthode : cartographier les chemins d'éveil, estimer le budget par
> événement, identifier les gaspillis.

## 1. Architecture de consommation

La montre passe ~99.9% du temps en **deep sleep** (ESP32 ~10 µA + RTC +
capteurs). Chaque interaction = un réveil complet (boot ~100-300 ms à
240 MHz) puis retour au deep sleep. La conso moyenne est donc dominée par :

1. **Le deep sleep lui-même** (conso de base, permanente)
2. **La fréquence des réveils** (chaque réveil coûte ~10-50 mA·s)
3. **Les pics** (WiFi, refresh e-ink complet)

## 2. Deep sleep — conso de base

| Source | Estimation | Notes |
|---|---|---|
| ESP32 deep sleep | ~10 µA | `esp_deep_sleep_start()`, RTC only |
| PCF8563 (RTC) | ~0.25 µA | timer d'alarme actif (réveil RTC) |
| BMA423 (accéléromètre) | **~2-3 µA** | `BMA4_CONTINUOUS_MODE` @ 200 Hz + step detector + tilt/wakeup IRQ **activés en permanence** |
| GDEH0154D67 (écran) | ~1-5 µA | `hibernate()` envoyé avant sleep (commande 0x10) |
| Régulateur + pull-ups | ~1-10 µA | GPIO en `INPUT` avant sleep (déjà fait, lot 1) |
| **Total estimé** | **~15-25 µA** | |

**Budget batterie** : si la batterie est ~150 mAh (Watchy V2), 20 µA →
~312 jours de deep sleep seul. Les 5+ semaines annoncées sont donc
largement tenues **si les réveils sont rares**.

### ⚠️ Piste 1 : BMA423 en CONTINUOUS_MODE @ 200 Hz

`setupAccelerometer()` configure l'accéléromètre en `BMA4_CONTINUOUS_MODE`
à 200 Hz avec step detector + tilt + wakeup IRQ. C'est le mode le plus
consommant du BMA423 (~130 µA en continuous @ 200 Hz selon le datasheet,
~2-3 µA en low-power @ 0.78 Hz avec step detector seul).

**Estimation** : si le BMA423 consomme ~130 µA en continu au lieu de ~3 µA,
il represente **~85% de la conso de base** (130 µA vs ~20 µA pour le reste).
Sur 150 mAh : 130 µA → ~48 jours au lieu de ~312 jours.

**Optimisation possible** : passer en `BMA4_LOW_POWER_MODE` (ou
`BMA4_CYCLE_MODE`) avec un ODR réduit (12.5-25 Hz suffit pour le step
detector + tilt). Gain estimé : **~100 µA en continu** = le plus gros gain
potentiel de tout l'audit. Risque : le step detector peut perdre la
précision à faible ODR (à tester hardware).

## 3. Réveils — fréquence et coût

### Sources de réveil (deepSleep())
- **EXT0** : RTC_INT (alarme PCF8563) — réveils système (sleep start/end,
  alarmes utilisateur) + cron meteo.
- **EXT1** : 4 boutons + ACC_INT (tilt/double-tap).
- **Timer 10 s** : uniquement si `TimerOption` ou `TripOption` actif.

### Coût par réveil (estimation)

| Événement | Durée awake | Conso moyenne | Énergie |
|---|---|---|---|
| Bouton (refresh partiel) | ~300-500 ms | ~50-80 mA | ~10-20 mA·s |
| Bouton (refresh complet) | ~500-800 ms | ~60-90 mA | ~30-50 mA·s |
| Tilt/double-tap (menu visible) | ~300-500 ms | ~50-80 mA | ~10-20 mA·s |
| RTC wake (alarme/sleep start-end) | ~300-500 ms + refresh | ~50-80 mA | ~10-20 mA·s |
| Cron meteo (WiFi) | ~5-15 s | ~120-180 mA | ~600-2700 mA·s |

**Estimation journalière typique** (utilisation modérée) :
- ~20 interactions bouton/jour × 15 mA·s = 300 mA·s
- ~10 tilt/jour × 15 mA·s = 150 mA·s
- ~3 réveils RTC/jour × 15 mA·s = 45 mA·s
- 1 cron meteo/jour × 1500 mA·s = 1500 mA·s
- **Total ~2000 mA·s/jour = ~0.55 mAh/jour**

Sur 150 mAh : ~270 jours. Cohérent avec les 5+ semaines annoncées (marge
de sécurité + vieillissement batterie).

### ⚠️ Piste 2 : le cron meteo est le plus gros pic

`CRON_METEO_HOUR=7, CRON_METEO_MINUTE=0` : un réveil WiFi quotidien à 7h00.
Le WiFi (scan + connexion + DNS + HTTP) coûte ~120-180 mA pendant 5-15 s =
**600-2700 mA·s par jour**, soit **~30-90% du budget réveils quotidien**.

**Optimisations possibles** :
- Réduire la fréquence (1×/jour → 1×/2 jours ?) — mais l'usage météo le
  justifie probablement.
- Réduire la durée de connexion : `WiFi.setSleep(false)` est activé (latence
  réduite mais conso plus élevée pendant la connexion). Le remettre à
  `true` économiserait ~20-30 mA pendant les quelques secondes de connexion.
  Risque : timeout de connexion plus long.
- `setTxPower(19.5dBm)` = puissance max. Réduire à ~11-15 dBm économiserait
  ~20-40 mA pendant la connexion (portée réduite, à tester).

**Estimation gain** : ~100-500 mA·s/jour (5-25% du budget réveils).

## 4. Refresh e-ink — partiel vs complet

`Screen::update(partial)` :
- **Partiel** (`bPartial=true`, navigation menu) : `_Update_Part()` ~500 ms
  busy, mais le busy callback fait `esp_light_sleep_start()` → CPU endormi
  pendant le busy (lot 2). Coût réel : ~10-20 mA pendant ~500 ms.
- **Complet** (`bPartial=false`, BACK sur item principal, premier boot) :
  `_Update_Full()` ~2600 ms busy + `powerOff()` après. Coût : ~20-40 mA
  pendant ~2.6 s = ~50-100 mA·s.

**Constat** : le refresh complet est ~5× plus coûteux que le partiel, mais
il est déjà réservé aux cas où il est nécessaire (premier affichage, retour
au menu principal). Pas de gaspillage obvious ici.

**Piste 3 (mineure)** : le `powerOff()` après refresh complet coupure
l'alimentation de l'écran — bon. Mais le `hibernate()` avant deep sleep
envoie aussi une commande 0x10 — redondant mais négligeable.

## 5. WiFi — utilisation

- **NTP** : connexion courte (~3-10 s), puis `WIFI_OFF`.
- **Meteo cron** : voir piste 2.
- **Portails AP** (WiFi Setup, Settings, QR) : utilisateur actif, ponctuel.
- `WiFi.persistent(false)` + `setAutoReconnect(false)` : déjà bon (lot 1).
- Radio off ~99.9% du temps : confirmé par le code (tout se termine par
  `WIFI_OFF`/`disconnect()`).

**Constat** : pas de fuite WiFi. Le seul poste significatif est la durée des
connexions (piste 2).

## 6. Serial / logs

- `Serial.begin(115200)` toujours actif (lot 1 : coût marginal conservé pour
  le debug terrain).
- `ESP_LOGD/V` gated derrière `YANCHY_LOG_VERBOSE` (lot 1) : no-op en
  release.
- `ESP_LOGI/E/W` actifs : quelques printf par wake (~1-5 ms). Négligeable.

**Constat** : rien à faire.

## 7. Synthèse des pistes

| # | Piste | Gain estimé | Risque | Effort | État |
|---|---|---|---|---|---|
| 1 | **BMA423 : CONTINUOUS @ 200 Hz → LOW_POWER @ 50 Hz** | **~100 µA en continu** (le plus gros gain) | Moyen (précision step detector) | Moyen | **Implémenté + hardware-validated** (`52d77bb`) ✅ |
| 2 | **Cron meteo : `setSleep(true)` + tx power réduite** | ~100-500 mA·s/jour | Faible (latence connexion) | Faible | **Partiellement reverté** : modem sleep gardé, tx power remise à 19.5 dBm (15 dBm échoue sur hardware, v1.7.1) |
| 3 | Refresh e-ink | Négligeable (déjà optimisé) | — | — | — |
| 4 | WiFi / Serial / logs | Rien (déjà bon) | — | — | — |

## 8. Recommandation

**La piste 1 (BMA423) est de loin la plus intéressante** : ~100 µA en
continu = ~2.4 mAh/jour = ~16% du budget journalier. **Implémentée et
hardware-validated** dans `52d77bb` (LOW_POWER_MODE @ 50 Hz) : double-tap
et comptage de pas vérifiés OK par l'utilisateur.

**La piste 2 (meteo)** : le modem sleep (`setSleep(true)`) est gardé, mais la
tx power réduite à 15 dBm (`071c285`) **échoue sur hardware** (connexion
impossible) — remise à 19.5 dBm dans v1.7.1. Le gain tx power de cette piste
est donc perdu ; le modem sleep reste.

**Limites de cet audit** : sans mesure physique, les estimations ont une
marge de ±50%. Un power profiler (PPK2 ~60 €) permettrait de valider la
conso de base réelle et de prioriser précisément.
