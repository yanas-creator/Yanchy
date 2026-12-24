# Progression — session audit & lots de correctifs

Suite de l'audit (`AUDIT.md`). Les correctifs sont appliqués lot par lot, chacun
commité puis flashé + tagué + pushé sur la montre.

## État actuel

- **Version sur le poignet : `v1.62.24`** (tag git poussé, firmware flashé,
  logs de diagnostic retirés).
- Build : 0 warning, RAM 24.9 %, Flash 57.4 %.
- Working tree propre.

## Lots terminés

### Lot 1 — frontières de journée + portails
- `e8e4333 fix(steps): roll step history on the counter's day boundary, not midnight`
  - Nouvelle règle partagée `SettingsHelper::isBeforeSleepEnd(hour)`.
  - Reset des steps, roll de l'historique et labels du graphe alignés sur la
    journée du compteur (pas minuit). → tag `v1.62.12`.
- `4d4415b fix(portals): expire vault and QR portals after 5 minutes`
  - `PORTAL_TIMEOUT_MS = 5 min` ajouté à VaultPut et GetQRCode.
  - NotesPut **volontairement sans timeout** (éditeur navigateur). → tag `v1.62.13`.

### Lot 2 — code du vault hors du source suivi
- `174689a fix(vault): move unlock code out of tracked source into defines_private.h`
  - `VAULT_CODE` macrosé, plus de littéral dans le source suivi.
  - Template livré avec placeholder ; la vraie valeur vit dans
    `src/defines_private.h` (gitignoré). Pas de fallback : build échoue bruyamment.
  - Commentaire « 81 combinaisons » corrigé (règle 3^N) + avertissement :
    seules les lettres S/P/N sont utilisables. → tag `v1.62.14`.

### Lot 3 — trip + alarme
- `ac801be fix(trip): keep steps walked across the daily BMA423 counter reset`
  - Rebaseline `_lastStepCount = 0` quand le compteur redémarre (pertes ≤ un
    intervalle d'échantillonnage de 10 s au lieu de jeter le delta).
- `4a07be5 fix(alarm): auto-dismiss the ringing alarm after 5 minutes`
  - `runAlarmLoop()` sort après 5 min, moteur arrêté, log d'avertissement.
  → tag `v1.62.15`.

### Lot 4 — refactors « lean »
- `16b1aef refactor(ntp): drop duplicate breakTime, reuse doBreakTime`
  - `NTP::breakTime` et `NTP::doBreakTime` identiques ; `breakTime` supprimé.
- `4fd9aa7 refactor(portal): merge Vault/Notes put portals into a shared TextPortal`
  - `TextPortal.h/.cpp` partagé ; VaultPut/NotesPut deviennent des wrappers.
  - Vault = timeout 5 min, pas de préremplissage ; Notes = préremplissage, pas
    de timeout. −474 lignes de duplication. → tag `v1.62.16`.

## Vault (coffre-fort) — rappel

- Texte stocké en NVS (blob, ~15 Ko max) écrit via portail navigateur `VaultPut`,
  affiché par `VaultViewOption` (Markdown, pagination).
- Déverrouillage : code `VAULT_CODE` (macro dans `defines_private.h`, gitignoré).
  6 touches parmi S/P/N → 3⁶ = 729 combinaisons. Back ne fait jamais partie du
  code (il quitte toujours l'écran). Résultat révélé seulement à la fin.
- Faiblesses connues (non corrigées, optionnelles) : le code est en clair dans le
  firmware (`strings firmware.bin`) ; pas de verrouillage après échecs (`_fails`
  compté mais inutilisé).

## Accéléromètre — cap « mort » puis latence de réveil (post-lots)

### Cap BMA423 « mort » (résolu, `v1.62.19`)
- Symptôme : plus de pas **et** plus de double-tap. Cause racine : la config du
  cap était perdue alors que `BMA4_INTERNAL_STAT` (0x2A) lisait encore `0x01`,
  donc le chemin « skip » (batterie branchée) croyait le cap configuré et ne
  réparait jamais — aucun reflash ne pouvait réparer.
- Fix : `BMA423::hardReset()` extrait de `resetStepCounter()` (softReset +
  `bma422_init` + config file + `applyWatchConfiguration`). L'option menu
  « Reset steps » (`ResetStepsOption`, header-only) appelle maintenant
  `hardReset()` instead of `resetStepCounter()`. → reset utilisateur déclenché,
  pas de re-config auto au boot (préserve le pas du jour).
- Confirmé sur la montre : pas + double-tap revenus après menu → Reset steps.

### Latence du geste « lever devant les yeux » (tilt) — conclusion : plancher physique
- Le geste déclenche **TILT** (`irqMask=0x08`, `tilt=1`, `dbl=0`) — confirmé par
  log temporaire. **Le tilt n'a aucun registre de sensibilité** (seul le bit EN à
  0x3A) ; `bma423_wakeup_set_sensitivity()` ne vise que le wake-up. Donc pas de
  knob de sensibilité pour le tilt.
- Mesures de latence wake→écran (logs temporaires, puis retirés) :

  | Poste | Durée |
  |---|---|
  | boot+setup ESP32 | ~168 ms |
  | dessin du watchface | ~51 ms |
  | `display(partial)` | ~216 ms dont differential **103 ms** + `writeImage` ~113 ms |
  | **total firmware** | **~450 ms** |
  | + reboot ESP32 (deep-sleep→setup) | ~100–300 ms |
  | + settling physique e-paper | ~0,5–1 s |
  | **total perçu** | **~1–1,5 s** |

- Le « lent » est **majoritairement physique** : settling e-paper + reboot ESP32.
  Le firmware (~450 ms) est déjà optimisé — le FastWave differential (81 ms busy)
  est la waveform la plus rapide possible. Leviers restants tous marginaux
  (`writeImage` 113 ms via `GxEPD2_BW.h:364 display()` qui réécrit la frame si
  `hasFastPartialUpdate` ; boot+setup 168 ms). **Décision utilisateur : accepter
  le plancher e-paper, pas d'optimisation.**
- Les logs TEMP(diag) ajoutés pour ces mesures ont été **retirés** (ménage).

## Reste (optionnel, hors lots)

1. Lockout anti-force-brute du vault (utiliser `_fails`, ex. blocage 30 s après
   5 échecs ; persistance RTC nécessaire à travers le deep sleep).
2. `readRegisterHelper` (`Yanchy.cpp:1606-1616`) : retourner non-zéro sur lecture
   I2C incomplète (`bma4_defs.h:355 BMA4_OK == 0`).
3. Note dans `AUDIT.md` sur le rejet HTTPS OWM (testé par l'utilisateur : toujours
   repli HTTP) pour ne pas le re-signaler.

## Comment reprendre

```bash
pio run                 # build (0 warning attendu)
./flash --push --yes    # bump auto depuis le dernier commit, flash, tag, push
```
Port série par défaut `/dev/ttyACM0` (override : `PORT=/dev/ttyXXX`).