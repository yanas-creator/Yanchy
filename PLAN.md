# Plan d'actions — audit Yanchy

Audit complet du repo (ponytail-audit, one-shot, aucun changement de code).
Build actuel : `pio run` SUCCESS, zero warnings. RAM 24,9 %, Flash 57,7 %.
Aucun marqueur `shortcut:`/`ponytail:` dans le repo → rien d'exclu comme dette documentée.

## Ce que fait le repo

Firmware ESP32 pour montre e-ink Watchy V2 (Yanchy) : heure, pas (BMA423),
~40 options de menu (jeux, météo OpenWeatherMap, marées, vault/notes via
portail texte, timer, trip computer, alarmes + rappels médicaments, config
WiFi/NTP, calibration de dérive RTC), gestion deep-sleep ciblant 5+ semaines
de batterie. ~25 700 lignes dans `src/`, PlatformIO + Arduino, C++20.

**Charge supposée** : une montre, un porteur. Deep sleep la plupart du temps ;
WiFi uniquement sur action utilisateur. La « charge » veut dire : routines
quotidiennes (roll des pas, alarmes, auto-fetch), batterie, robustesse face
aux valeurs NVS/RTC corrompues — pas de concurrence.

Note : un audit précédent (`AUDIT.md`) existe et la plupart de ses constats
sont réellement corrigés (code vault déplacé dans l'en-tête gitignoré, timeouts
des portails, roll de l'historique des pas, auto-dismiss des alarmes,
validation des entrées).

---

## Must fix

### 1. Le timer ne se termine jamais si l'utilisateur navigue ailleurs — la batterie fond **[FAIT]**
**Ce que c'est :** `TimerOption.cpp:183` appelle `finish()` uniquement depuis
`drawMenuEntry(..., selected)`. Les faces ne dessinent que l'option
sélectionnée (`DefaultFace.cpp:48`).
**Problème :** lancer un timer → appuyer Next pour voir une autre option → le
timer n'est plus sélectionné → `finish()` ne tourne jamais → `_running` reste
true → `deepSleep()` (`Yanchy.cpp:1387-1391`) réarme un réveil timer 10 s →
la montre se réveille toutes les 10 s avec un **refresh e-ink complet**
(`Yanchy.cpp:562-568`, `screen.update(true)`) indéfiniment. La notification
« Timer done » n'apparaît jamais.
**Fix appliqué :** test d'expiration déplacé du dessin vers le chemin de réveil
`ESP_SLEEP_WAKEUP_TIMER` dans `Yanchy.cpp` (`TimerOption::isExpired` +
`TimerOption::finish()` rendus static). Build OK, zero warnings.
**Si on saute :** quoi que ce soit qui lance un timer et regarde autre chose
après tue la batterie en quelques heures et perd le rappel. Chemin d'usage
quotidien, pas un cas limite.

### 2. Clé API OWM et position envoyées en HTTP clair — **tradeoff accepté, documenté**
**Ce que c'est :** `UpdateMeteoOption.cpp:130` :
`http://api.openweathermap.org%s` avec `?lat=...&lon=...&appid=<key>`.
**Contexte (décision mainteneur) :** HTTPS/TLS ne marche pas fiablement sur ce
hardware — c'est la raison du HTTP. Ce n'est donc **pas un bug à corriger**.
**Résiduel assumé :** la clé API et la position voyagent en clair ; risque de
sniffing réseau accepté.
**Action faite :** marqueur `shortcut:` ajouté sur la ligne (en anglais, règle
AGENTS.md) — les audits futurs ne le re-flaguent plus.
**Option intermédiaire (non testée, à envisager un jour) :** `WiFiClientSecure`
avec `setInsecure()` — chiffrement du transport sans vérification de
certificat ; marche peut-être là où le TLS complet échoue (si l'échec venait de
la vérif CA / heure, pas du handshake). À tester sur hardware avant de valoir.

---

## Should fix

### 3. Portail Notes : pas de timeout + préfill — **tradeoff accepté (rôle éditeur)**
**Ce que c'est :** `NotesPutOption.cpp:40-41` passe `prefill=true, timeoutMs=0`
exprès ; `TextPortal.cpp:139` pré-remplit la note courante ; `TextPortal.cpp:32`
AP ouvert (`AP_PASSWORD = nullptr`).
**Décision mainteneur :** ce portail sert aussi d'**éditeur de notes** — un
timeout couperait une session d'édition, et le préfill est nécessaire pour
éditer une note existante. Donc timeout + préfill = design assumé, **pas un
bug à corriger**.
**Action faite :** marqueur `shortcut:` ajouté sur `runConfigPortal()` (en
anglais, règle AGENTS.md) — les audits futurs ne re-flaguent plus.
**Résidus assumés (non couverts par l'argument éditeur) :**
(a) un portail abandonné (pas d'appui Back) garde la montre éveillée + l'AP
actif **indéfiniment** → usure batterie ;
(b) l'AP ouvert expose la note pré-remplie en `GET /` — **mitigé : portée WiFi
faible, l'accès exige une proximité physique**.
**Décision AP :** pas de mot de passe — la portée du softAP est faible, donc
l'exposition requiert une proximité physique. `AP_PASSWORD` reste disponible
si jamais voulu (WPA2, 8+ caractères).

### 4. Sunrise/Sunset ignore le fuseau configuré et la DST **[FAIT]**
**Ce que c'est :** `SunsetOption.cpp:37` :
`Dusk2Dawn myloc(lat, lon, +1)` — fuseau codé en dur à UTC+1, `isDST` toujours
`false`.
**Problème :** le reste de la montre respecte le réglage TZ (`getLocalTime()` →
`localtime_r` avec `setenv TZ`). Donc un utilisateur qui règle un autre fuseau
via le portail Settings a des heures sunrise/sunset fausses de la différence de
fuseau — et même un utilisateur CET est faux **tout l'été** (CEST = UTC+2,
heures affichées 1 h en avance). Données silencieusement fausses.
**Fix appliqué :** offset UTC réel calculé pour la date cible via
`SettingsHelper::utcMktime` (algo Hinnant exposé depuis `Yanchy.cpp`) +
`localtime_r` ; `offHours` inclut la DST, `isDST` reste `false`. `tm_gmtoff`/
`timegm` absents du toolchain → méthode sans ambiguïté (différence des deux
horloges murales linéarisées). Validé hôte : Paris hiver +1 / été +2, GMT 0.
Build OK, zéro warning.
**Vérif hardware restante :** contrôler sunrise/sunset aux deux bornes DST
(hiver/été) — la détermination DST vient de `localtime_r`, même chemin que
l'horloge affichée.
**Si on saute :** l'option Sunrise/Sunset affiche des heures fausses hors CET
et pendant la DST, sans erreur qui le révèle.

---

## Nice to have

### 5. Code mort : `onSelectButtonPressed` dupliqué commenté
**Ce que c'est :** `AlarmSetOption.cpp:100-111` — une seconde définition complète
de `AlarmSetOption::onSelectButtonPressed` dans `/* */` ; la vivante est à :113.
**Problème :** deux définitions de la même fonction dans un fichier ; readers et
future editors doivent deviner laquelle est réelle.
**Fix :** supprimer le bloc commenté.
**Si on saute :** confusion uniquement ; pas d'effet runtime.

### 6. `compile_commands.json` (1,5 Mo) committé dans git
**Ce que c'est :** artefact de build tracké (`git ls-files` confirme), flags
périmés, gonflement du repo.
**Problème :** les clones portent 1,5 Mo de données générées ; clangd/outils
peuvent lire des flags de compilation périmés.
**Fix :** `git rm --cached compile_commands.json` + ajouter au `.gitignore`
(régénéré automatiquement).
**Si on saute :** gonflement du repo et données d'outils trompeuses.

### 7. Commentaires « partition nvs 20 Ko » périmés
**Ce que c'est :** `TextPortal.cpp:33-34` et `VaultViewOption.cpp` claiment une
partition NVS ~20 Ko ; `partitions.csv` a `nvs = 0x20000` = 128 Ko.
**Problème :** notes de capacité trompeuses pour les futures éditions
(`MAX_TEXT_BYTES = 15000` reste safe, juste sur-conservatif).
**Fix :** corriger les commentaires (ou relever le cap en connaissance de cause).
**Si on saute :** confusion future uniquement.

### 8. Messages de log en français dans le code tracké
**Ce que c'est :** `GetQRCodeOption.cpp:197` et `TextPortal.cpp:232` :
`"WebServer pret — reseau '%s' visible"`.
**Problème :** AGENTS.md exige des logs en anglais ; ces deux violent la règle
du repo lui-même.
**Fix :** traduire les deux chaînes.
**Si on saute :** violation de convention uniquement.

### 9. `loadMeteoAuto` ne valide pas hour/minute
**Ce que c'est :** `MeteoAutoConfig.h:28-34` charge le blob NVS sans clamp.
**Problème :** un blob corrompu/futur (hour > 23) fait rejeter l'enregistrement
cron → l'auto-fetch meurt silencieusement, et le menu AutoFetch affiche une
heure impossible comme `25:99`.
**Fix :** clamp au chargement (`hour = min(hour,23)`, `minute = min(minute,59)`)
ou valider la longueur/valeurs du blob.
**Si on saute :** après corruption NVS, l'auto-fetch meurt silencieusement avec
un affichage absurde.

### 10. Timer 0 min se déclenche instantanément
**Ce que c'est :** `TimerOption.cpp` — `onNextButtonPressed` wrap 255→0, donc
0 min est sélectionnable ; `startTimer()` avec `_minutes = 0` →
`totalSeconds = 0` → premier dessin → `remainingSeconds == 0` → `finish()` →
vibration 5 s immédiate.
**Problème :** un start 0-min accidentel produit une vibration inutile et un
« done » instantané.
**Fix :** exiger ≥ 1 minute au start (clamp ou ignorer 0).
**Si on saute :** petit wart UX.

---

## Verdict

Le firmware est en bonne forme — les constats de l'audit précédent sont
réellement corrigés, les jeux et portails sont bounds-checked, et la gestion
NVS corrompu est présente dans la plupart des endroits. Deux vrais problèmes
restent : la **fuite batterie du timer** (#1, régression d'usage quotidien) et
l'**OWM en clair** (#2, déjà signalé une fois et toujours ouvert). Les deux
sont des fix petits et locaux. #3 et #4 méritent d'être faits avant que
quoique un un outside CET ou avec des notes sensibles n'utilise la montre.

**Lean :** -12 lignes, -0 dépendances possibles. (Seul le code mort de #5 est
supprimable ; toutes les libs sont requises par le hardware.)

**Non vérifié :** internals du driver `bma4` (fichier Bosch-derived volumineux),
internals vendored `GxEPD2` (présence du patch vérifiée selon AGENTS.md, pas le
code lui-même), maths `Dusk2Dawn`/`moonPhaser` au-delà de leurs interfaces, les
branches interactives de `tools/resources.sh` et `tools/setup.sh`, exactitude de
`docs/*.md`, et tout ce qui requiert la montre physique (pas de hardware dispo).

---

# Plan d'actions (ordre d'exécution)

## Priorité 1 : batterie et sécurité (à faire maintenant)

**1. Timer qui ne se termine jamais** (`TimerOption.cpp:183`) — **FAIT ✅**
- Fix appliqué : test de complétion dans `handleWakeUp()` case
  `ESP_SLEEP_WAKEUP_TIMER` ; `finish()`/`stopTimer()`/`isExpired()` statics.
- Vérif hardware restante : lancer timer 1 min, appuyer Next, attendre →
  vibration + fenêtre « Timer done » doivent arriver ; plus de réveil 10 s
  après l'échéance.
- Commit : `fix(timer): finish outside draw path, stop 10s wake loop`

**2. OWM en HTTP clair** (`UpdateMeteoOption.cpp:130`) — **tradeoff accepté**
- HTTPS ne marche pas fiablement sur ce hardware (décision mainteneur) → pas
  de fix. Marqueur `shortcut:` ajouté sur la ligne ; résiduel (clé + position
  en clair) assumé.
- Option intermédiaire non testée : `WiFiClientSecure` + `setInsecure()`
  (chiffrement sans vérif cert) — à essayer sur hardware si envie.
- Commit : `docs(meteo): document HTTP tradeoff (TLS unreliable on hardware)`

## Priorité 2 : données privées et exactitude

**3. Portail Notes** (`NotesPutOption.cpp:40`) — **tradeoff accepté (éditeur)**
- timeout + préfill = design éditeur assumé (décision mainteneur) → pas de fix.
  Marqueur `shortcut:` ajouté sur `runConfigPortal()`.
- Résidus assumés : portail abandonné = éveil infini ; AP ouvert expose le
  préfill en `GET /` (mitigé : portée WiFi faible → proximité physique requise).
- Décision AP : **pas de mot de passe** (portée softAP faible). `AP_PASSWORD`
  disponible si jamais voulu.
- Commit : `docs(notes): document editor tradeoff (no timeout, prefill)`

**4. Sunrise/Sunset ignore le fuseau** (`SunsetOption.cpp:37`) — **FAIT ✅**
- Fix appliqué : offset UTC réel pour la date cible (`SettingsHelper::utcMktime`
  exposé + `localtime_r`), DST incluse dans `offHours`, `isDST=false`.
- `utc_mktime` moved de `Yanchy.cpp` (static) → `SettingsHelper::utcMktime`
  (primitive partagée) ; `getLocalTime` recallé.
- Validé hôte (Paris hiver +1 / été +2, GMT 0) ; build OK zéro warning.
- Vérif hardware : bornes DST hiver/été.
- Commit : `fix(sunset): use configured timezone and DST`

## Priorité 3 : nettoyage (lot unique, un commit) — **FAIT ✅**

**5.** Supprimer le bloc commenté dupliqué `AlarmSetOption.cpp:100-111` — **FAIT ✅**
**6.** `git rm --cached compile_commands.json` + `.gitignore` — **FAIT ✅** (1,5 Mo
   d'artefact de build dé-tracké, fichier conservé sur disque, régénéré auto).
**7.** Corriger les commentaires « 20 KB nvs » (`TextPortal.cpp:33`,
   `VaultViewOption.cpp`) → 128 Ko (`partitions.csv`) — **FAIT ✅**.
**8.** Traduire les logs français — **FAIT ✅** : l'audit n'en comptait que 2, le
   grep en révèle **5** : `GetQRCodeOption.cpp:122,130,197` + `TextPortal.cpp:162,232`.
   Tous traduits (`SettingsSetupOption.cpp:310` servait déjà de référence anglaise).
**9.** Clamp hour/minute dans `loadMeteoAuto` (`MeteoAutoConfig.h:28`) — **FAIT ✅**
   (`hour>23→23`, `minute>59→59`).
**10.** Timer 0 min : clamp ≥ 1 au start (`TimerOption.cpp startTimer()`) — **FAIT ✅**.

Build après lot : SUCCESS, zéro warning (flash −32 o, code mort retiré).
Vérif hardware : menu Alarme (select), portal QR/Notes (logs), Meteo AutoFetch
(heure), Timer 0 min (ne doit plus vibrer instantanément).

## Règles de process (AGENTS.md)

- Chaque commit qui change du code user-visible = bump MINOR ; fixes = PATCH.
  `./flash` détecte auto depuis le message.
- Build doit rester **zero warnings** : `pio run` après chaque lot.
- Un seul check de vérification par changement, pas de boucles.
- Tags git au flash (`./flash` le fait).

Ordre suggéré : point 1 **fait** ; point 2 documenté (tradeoff) ; puis 3+4
(PATCH), puis lot 5–10 en un commit `chore:`/`fix:` (PATCH).

**Skipped :** pas de tests (pas de suite automatisée dans le repo — vérif
manuelle sur hardware obligatoire pour les fix 1 et 2). Risque connu : le fix
TLS (2) ajoute du code tiers non testé ici ; à valider sur le vrai device avant
de flasher.