# Yanchy — État de session (handoff)

> Fichier de reprise après redémarrage machine. Dernière mise à jour : après le cleanup
> **code mort** (commit `0c83543`, non flashé). Le fix **inversion + FastWave** (v1.36.4,
> `cafbc12`) reste flashé + validé sur la montre.
> Repo : `/home/sebastien/Devel/Yanchy.pi` (branche `master`).

---

## État actuel

- **Version** : `RELEASE=v1.36.4` (platformio.ini), **HEAD = `0c83543`** (cleanup code mort, `chore:`, pas de bump).
- **Arbre** : propre **sauf** `src/Faces/FluxFace.cpp` = WIP visuel non commité (boîte menu `GREY`→`GxEPD_WHITE`, `setTextColor` commenté) — expérimentation utilisateur, à commiter/revert/discarder à part.
- **Watch** : toujours flashée avec `cafbc12` (le cleanup `0c83543` n'est PAS flashé). Validé : inversion propre + Next rapide + pas de ghosting.
- **Pas de tag** créé. Tag via `./install.sh` au prochain flash (auto-détecte `chore:` → patch).
- **Derniers commits** (récent → ancien) :
  - `0c83543` chore: remove dead code (unused methods, macros, YGAME shims) — **HEAD**, non flashé
  - `cafbc12` fix(fastwave): invert at buffer level, differential works under inversion (v1.36.4) — flashé + validé
  - `fdcb24d` fix(fastwave): bypass differential under invertOutput, fall back to OTP (v1.36.3) — **superseded** (lent, ~458 ms)
  - `6eb9be4` fastwave: replace F badge with lightning bolt icon (v1.36.2)
  - `303b59f` sprites for flappy game (v1.36.1, amended)
  - `0aee521` docs: FastWave watchface mode, ghosting investigation, revert history
  - `927ee7a` Revert "fix(fastwave): double full refresh discharge, FastWave global"
  - `328e25a` fix(fastwave): double full refresh discharge, FastWave global — **REJETÉ**
  - `6aead18` feat(fastwave): differential watchface mode, Left+Select toggle, F badge (v1.36.0)

---

## Le fix de la session (inversion + FastWave, v1.36.4)

**Problème** : le mode négatif (Next+Prev, `Screen::toggleInverted`) cassait le differential FastWave. Le RAM LUT + classification supposent la polarité normale (bit0=noir / bit1=blanc) ; sous `invertOutput` la frame est stockée inversée → le LUT drive les mauvaises transitions → pixels parkent mi-driven → ghosting cumulatif.

**Essais échoués / rejetés** :
- Swap rails LUT (`w.invert` dans `wave1681_build`) → ghosting, pas un swap propre — **insuffisant**.
- Fallback OTP sous inversion (`fdcb24d`, gate `!invertOutput`) → marche mais **~458 ms** — **rejeté** (regression).
- Double full refresh → flash visible ~900 ms — **rejeté**.

**Fix (v1.36.4) : inverser au niveau du framebuffer/contenu, pas du contrôleur.**

`Screen::update` inverse le buffer GFX après le draw du face, donc le contrôleur reçoit l'image inversée en **encodage normal** (bit1=blanc, bit0=noir). `invertOutput` reste **off** (pas de flip contrôleur) → le RAM LUT reste en polarité normale et le differential classify/drive correctement sous inversion. Le chemin rapide tourne **inconditionnellement** (gate OTP de `fdcb24d` retiré).

**Implémentation** :
- `GxEPD2_BW` expose `buffer()` / `bufferSize()` (patch dans la lib vendored — voir caveat durable ci-dessous).
- `Screen::update` : `epd2.invertOutput = false` toujours, puis après le draw (+ badge FastWave) inverse le buffer octet par octet si `_inverted`.
- Le toggle force toujours un full refresh (`_invertFullRefresh`) → changement de polarité propre ; les shadows differential se resynchronisent sur ce full refresh.
- Code mort LUT-invert (`_fastLutInvert`, `w.invert = invertOutput`, rebuild check) **nettoyé** (Display.cpp/h revenus à l'état avant l'essai).

**Fichiers du commit `cafbc12`** (3 fichiers, +19/−12) : `platformio.ini` (bump v1.36.4), `src/Screen.cpp` (inversion buffer + invertOutput=false), `src/Watchy/Display.cpp` (gate OTP retiré). `src/Watchy/Display.h` revenu au HEAD (pas de diff).

**Validé sur la montre** : inversion propre + Next rapide (~81-120 ms) + pas de ghosting. ✅

---

## ⚠️ Caveat CRITIQUE — patch GxEPD2 non durable

Les accesseurs `buffer()` / `bufferSize()` ont été ajoutés à
`.pio/libdeps/esp32dev/GxEPD2/src/GxEPD2_BW.h` — **gitignoré, régénéré au `pio run -t clean`
ou fresh clone**. **Le patch est PERDU au clean.** Sans lui, le build échoue dans
`Screen.cpp` (`_display->buffer()` pas membre de `GxEPD2_BW`).

**Pour rebuild après redémarrage / clean** : re-patcher `.pio/libdeps/esp32dev/GxEPD2/src/GxEPD2_BW.h` — ajouter après `pageHeight()` :
```cpp
// Patch (Yanchy): expose the framebuffer so the application can invert it
// at the content level (negative mode) without a controller-side bit flip.
uint8_t* buffer() { return _buffer; }
uint32_t bufferSize() { return sizeof(_buffer); }
```
(`_buffer` est `private` à la l.815, `uint8_t _buffer[(WIDTH/8)*page_height];`.)

**Pour durable** : vendor GxEPD2 dans `lib/GxEPD2/` (comme `lib/SmallRTC/`) et patcher là. Pas fait encore — backlog.

---

## Prochaines actions (backlog)

1. **Ghosting à la sortie de jeu** — non protégé après le revert (`927ee7a`). Si ça revient : re-ajouter `_PowerOff()` (fix 6, une commande, pas de flash visible) dans `refresh(false)`.
2. **FastWave ON par défaut** — en attente (décision utilisateur : attendre).
3. **Durabilité patch GxEPD2** — vendor GxEPD2 dans `lib/` ou re-patcher après clean.
4. **Perf overhead** — burst SPI au lieu de byte-par-byte (~40 ms overhead non-waveform ; déjà 240 MHz dans les boucles de jeu).
5. **Profondeur ring top-up** — réf. 24 slots / bb_tp 20 ; nous 12 / bb 12. Seulement si re-drive plus profond nécessaire (RAM headroom ESP32).

---

## Faits techniques clés (FastWave, validés — ne pas régresser)

- RAM LUT via `0x32` (153 octets), `loadFastWaveform()`. ~120-152 ms/update vs ~458 ms OTP partial `0xFC`.
- `drive_tp = 10` + `settle_tp = 1` (= 11 frames) ; `topupBb = 12` (ring full), `topupWw = 0` ; `reset_tp = 0` (requis avec trail chasing) ; activate `0x0C` (jamais `0xFC`/`0x1C`/`0xF8` — reload OTP LUT) ; `0xC0` pour lever les rails.
- VSH1/VSH2/VSL `0x04 = 4B A8 3A` (+17/+5/−17 V) ; VCOM `0x2C = 0x08` (−0.2 V, cure DC creep) ; EOPT `0x3F = 0x07` (keep pixel voltage) ; RAM opt `0x21 = 00 00`.
- Full OTP refresh seulement à la **sortie** ; **entrée** = partial seed.
- Jeux à 240 MHz + `fastDiagEnabled = false`.
- Déployé à : Sokoban, Tétris, Pong, Breakout, Snake, Flappy, Bubble Level, mode watchface (v1.36.0).
- Docs : `docs/FASTWAVE.md` (~430 lignes, sections 1-15). Référence : `/tmp/Fastwave-Eink-Driver/`.

## Faits inversion (v1.36.4)

- `Screen::_inverted` (`RTC_DATA_ATTR`, survit deep sleep, reset power-off). Toggle : Next+Prev chord → `_screen.toggleInverted()` + `_invertFullRefresh = true`.
- `invertOutput` (flag `WatchyDisplay`) **toujours false** maintenant — l'inversion est faite au buffer (niveau contenu), pas au contrôleur.
- Badge FastWave : `resources::FAST_IMAGE` (lightning bolt 18×18 à (2,6)), `GxEPD_WHITE`, drawn dans `Screen::update` quand `_fastWaveWatchface`.
- Toggle FastWave watchface : Left(Prev)+Select tenus ensemble, seulement hors game chords.

---

## Workflow (commit / flash / tag)

- Commit **avant** flash ; `install.sh` bump `RELEASE` + commit **avant** flash, tag **après** flash réussi. Vérifier `/dev/ttyACM0` d'abord.
- Flash : `printf 'Y\n' | ./install.sh` (timeout ~300 s). Tuer le monitor d'abord avec **`pkill -x tio`** (PAS `pkill -f "tio ..."` → matche sa propre ligne shell → exit 143).
- Bump rule : `feat:` → minor, `fix:`/`perf:` → patch, `docs:`/`chore:` → pas de bump. `install.sh` auto-détecte depuis le dernier message de commit.
- **Tag uniquement au flash** (via `install.sh`). Commit seul ne tag pas.
- Port `/dev/ttyACM0` **flaky** : disparaît en deep sleep / débranché → `*** [upload] Error 2` / `[Errno 2] could not open port`. Demander à l'utilisateur de réveiller / rebrancher, puis retry ; ne pas retry à l'aveugle. Si occupé → `fuser -k /dev/ttyACM0 2>/dev/null; sleep 2`.
- `edit()` est **atomique** (un `oldText` non-matche annule le lot) ; `edits` = tableau d'objets. Edits overlap/adjacents dans le même batch peuvent échouer → re-read la région exacte et re-apply.
- **Échappement JSON** : pour matcher un littéral `\n` (backslash-n) dans un fichier, écrire `\\n` en JSON. `"\n"` = newline (1 char), `"\\n"` = backslash+n (2 chars).
- Build : `pio run` via bash. **L'outil `cpp_build` ne marche pas** → toujours `cmake failed (exit code 1) … not a CMake build directory (missing CMakeCache.txt)`.
- Upload : `pio run -e esp32dev -t upload --upload-port /dev/ttyACM0`, ou `./install.sh`.
- **Scope de commit strict** : seulement les fichiers pertinents ; commits docs-seuls → pas de bump, pas de flash.
- **Jamais de patch à l'aveugle** : vérifier la sémantique (datasheet, code Yanchy/GxEPD2/Adafruit GFX) *et* demander à l'utilisateur de qualifier le symptôme avant de coder.
- **Anti-doom-loop** : ne pas répéter la même action/texte ; re-read le vrai output ; choisir UNE action différente ; si bloqué, **demander à l'utilisateur**.
- **Rejet ferme** : tout flicker/double refresh visible ou ~900 ms delay à la sortie de jeu est inacceptable. OTP fallback sous inversion (~458 ms) = « hors de question, c'est une regression » — la vitesse doit être préservée à tout prix.
- **FastWave reste OFF par défaut** — décision utilisateur : attendre.
- Resources générées : `bash resources/generate.sh` → `resources/images/convertImages.sh` → régénère `src/resources.h` (gitignoré, jamais commité). Width/height = macros `#define` globaux ; seuls les arrays vivent dans `namespace resources`.

---

## Fichiers / outils importants

- `src/resources.h` : **autogénéré**, ne jamais éditer à la main. Régénérer via `cd resources && ./generate.sh` (ImageMagick + xxd requis).
- `src/defines_private.h` : config privée (gitignorée). Template : `src/defines_private.h.template`.
- `lib/SmallRTC/` : copie vendored de GuruSR/SmallRTC v2.4.3, **patchée localement** (mois 1–12 au lieu de 0–11). `SmallRTC.cpp.bak` = original non patché, ne pas compiler/éditer.
- `Bugs.log` : historique en français, ne pas traduire.
- Fichiers untracked laissés tel quel : `.clangd`, `.pi-lens.json`, `compile_commands.json`.
- `SESSION_NOTES.md` / `SESSION_STATE.md` : gitignored, working notes (ce fichier).

---

## Métriques build (référence)

- RAM : 24.9% (81 628 B / 327 680 B)
- Flash : 64.6% (2 033 151 B / 3 145 728 B)  ← après cleanup `0c83543` (−44 B vs `cafbc12`)
- `pio run` : SUCCESS en ~16 s. Upload : ~24 s (hash vérifié).

---

## Langue / conventions

- Conversation avec l'utilisateur en **français** ; commentaires de code en **anglais** (`AGENTS.md`).
- « Un lot » = un changement cohérent + `pio run` + test hardware manuel (Watchy V2), serial monitor **115200 bauds**.
- Captures série : `stty -F /dev/ttyACM0 115200 raw -echo; timeout N cat /dev/ttyACM0 | strings | grep -iE "..."`.
- Préférer `RTC_DATA_ATTR` plutôt que NVS pour l'état survivant au deep sleep.