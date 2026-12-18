# Yanchy — État de session (handoff)

> Fichier de reprise après redémarrage machine. Dernière mise à jour : après le
> **refactor FastWave global** (flag RTC unique, armement per-game retiré des 7 loops),
> HEAD = `78ca4b2`. Le **thème menu sombre** (v1.37.0/v1.37.1) reste flashé + taggé ;
> les commits `fix:` zéro-warning (`fd8e59e`, `a4fe3dd`) + `feat:` FastWave global
> (`78ca4b2`) ne sont pas encore flashés.
> Repo : `/home/sebastien/Devel/Yanchy.pi` (branche `master`).

---

## État actuel

- **Version** : `RELEASE=v1.37.1` (platformio.ini), **HEAD = `78ca4b2`** (`feat(fastwave): global FastWave flag, remove per-game arming`). Les commits non flashés (`fd8e59e` fix, `a4fe3dd` fix, `78ca4b2` feat) bumperaient **v1.38.0** (minor, auto-détecté depuis le `feat:`) au prochain flash via `./install.sh`.
- **Watch** : flashée + taggée **v1.37.1** (thème menu sombre + cadre 1px). Le refactor FastWave global + les fix zéro-warning ne sont pas encore flashés.
- **Arbre** : propre (tout est committé, y compris ce fichier `SESSION_STATE.md` — **tracké**, PAS gitignoré).
- **Derniers commits** (récent → ancien) :
  - `78ca4b2` feat(fastwave): global FastWave flag, remove per-game arming — **HEAD**
  - `5e6e950` docs: note FastWave watchface flag not sticky across game exits (kept as-is)
  - `1bee418` docs(fastwave): reflect global deployment (watchface/menu + games), fix badge
  - `6252383` docs: update session handoff (zero-warning audit, build_src_flags, bma4.c fix)
  - `a4fe3dd` fix(watchy): initialize asic regs in bma4.c (one-off vendor exception)
  - `fd8e59e` fix: eliminate src/ compiler warnings, scope suppression to libs via build_src_flags
  - `68a9ad1` chore: bump RELEASE to v1.37.1
  - `a96872b` fix(menu): 1px white frame around FluxFace menu box (v1.37.1) — flashé + taggé
  - `964697a` chore: bump RELEASE to v1.37.0
  - `bc7d310` feat(menu): dark menu theme via fg/bg params in drawMenuEntry (v1.37.0) — flashé + taggé
  - `5fc7280` docs: update session handoff (dead-code cleanup, HEAD 0c83543)
  - `0c83543` chore: remove dead code (unused methods, macros, YGAME shims)
  - `7931259` docs: FastWave inversion (v1.36.4) + session handoff
  - `cafbc12` fix(fastwave): invert at buffer level, differential works under inversion (v1.36.4)
  - `fdcb24d` fix(fastwave): bypass differential under invertOutput, fall back to OTP (v1.36.3) — **superseded** (~458 ms)
  - `6eb9be4` fastwave: replace F badge with lightning bolt icon (v1.36.2)
  - `303b59f` sprites for flappy game (v1.36.1)
  - `0aee521` docs: FastWave watchface mode, ghosting investigation, revert history
  - `927ee7a` Revert "fix(fastwave): double full refresh discharge, FastWave global"
  - `328e25a` fix(fastwave): double full refresh discharge — **REJETÉ**
  - `6aead18` feat(fastwave): differential watchface mode (v1.36.0)

---

## Le travail de la session : thème menu sombre (v1.37.0 → v1.37.1)

**Problème** : les aperçus menu des options peignaient en dur `GxEPD_BLACK`/`GxEPD_WHITE`.
Sur le fond **noir** de `FluxFace`, le texte/objets noirs étaient **invisibles**.

**Solution retenue (voie A, jugée la plus pérenne)** : passer `fg` (encre) / `bg` (fond) en
paramètres de `drawMenuEntry`, au lieu de couleurs codées en dur dans chaque option.
Sémantique : `fg` = encre (texte/objets), `bg` = fond/contraste derrière l'option.
- Boîtes blanches (Analog, Default) → `fg=GxEPD_BLACK, bg=GxEPD_WHITE` = rendu **inchangé**.
- FluxFace noir → `fg=GxEPD_WHITE, bg=GxEPD_BLACK`.

**Refactor en 2 phases** :
- **Phase 1 (mécanique)** : signature `drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg)` sur les **24 options** (`.h` + `.cpp`, via `AbstractOption.h:38`) + 3 call sites (Analog/Default/Flux). Rendu inchangé, build vert.
- **Phase 2 (sémantique)** : remplacement des couleurs codées en dur par `fg`/`bg`.

**Options adaptées (aperçu menu)** :
- **4 cœurs** : Timer (barre + bitmaps), Dice (`drawDiceFace(..., value, fg)` + cercles), StepsGraph (barres + ligne 10k + encadré jour), Moon (cercle + icône).
- **BubbleLevel + Trip** : `drawMenuEntry` → `fg` (texte + bitmaps HUMAN_WALK/STAND).
- **12 jeux** : `drawPreview(..., uint16_t fg)` + `setTextColor(fg)` (aperçu « High Score / Select: play »). Flappy géré à part (signature multiline + param `x` sans nom).
  - Awale, Blackjack, Breakout, Connect4, Flappy, Game2048, LightsOut, Minesweeper, Pong, Snake, Sokoban, Tetris.

**Rien à adapter (pas d'aperçu menu)** :
- **About, Meteo, SolarCompass, Tide, VaultView, ViewQRCode** : `drawMenuEntry` ne dessine que si `_active` (plein écran, contexte séparé) → dans le menu ils n'affichent rien.
- **FastWave** : pas d'override `drawMenuEntry` (base vide).
- **`drawGame`/`drawHelp`** (jeu actif, plein écran) : contextes séparés avec leur propre fond — **pas touchés** (hors périmètre du problème menu).

**FluxFace (`drawMenu`)** : backdrop `fillRect(0,122,200,78)` noir ; boîte = **cadre blanc 1px** via
`fillRoundRect(3,125,194,72,5, WHITE)` + `fillRoundRect(4,126,192,70,4, BLACK)` (noir inset 1px →
liseré blanc 1px uniforme) ; `setTextColor(WHITE)` ; appel option `drawMenuEntry(_display, 3, 125, true, WHITE, BLACK)` ; `setTextColor(WHITE)` **forcé après** l'appel option (l'option peut changer la couleur avant les descriptions).
- Note : le cadre est passé de **2px à 1px** (décision utilisateur : « 2px c'est un peu trop »). Méthode = blanc plein + noir inset (cadre uniforme, meilleur que 2 strokes concentriques).

**Commits** : `bc7d310` feat (v1.37.0, 52 fichiers, +134/−130) + `a96872b` fix cadre 1px (v1.37.1).
Bumps via `./install.sh` (auto-détecte `feat:`→minor, `fix:`→patch), tags v1.37.0 + v1.37.1 au flash.

---

## L'audit zéro-warning (HEAD `a4fe3dd`, non flashé)

**Règle ajoutée à `AGENTS.md`** (`544ff63`) : la section *Code Conventions* contient
`### Zero Compiler Warnings` — le build doit finir avec **zéro warning** sur `src/` ;
les warnings tiers sont hors périmètre (masqués via `platformio.ini`) ; ne jamais introduire
un nouveau warning.

**Audit à froid sans `pio run -t clean`** (préserve le patch GxEPD2) : supprimer uniquement
`.pio/build/esp32dev/src/*.o` puis `pio run` (les libs sont dans des dossiers `lib*` séparés).

**Test révélateur** : retirer temporairement les `-Wno-*` de `platformio.ini` → **44 warnings**
(9 dans `src/`, ~35 tiers/framework). Backup `/tmp/pio_backup.ini`, flags restaurés.

**Les 9 warnings `src/` → fixés (commit `fd8e59e`, 4 fichiers, +12/−9)** :
- `MinesweeperOption.cpp` : `char buf[40]` mort retiré (drawPreview).
- `TideOption.cpp` : `lastT`/`lastPeak`/`nextPeak` morts retirés (`nextT`gardé, utilisé).
- `Yanchy.cpp` : `prevSelect` mort retiré (Flappy lit `select` directement ; `prevBack`utilisé,
gardé) ; `days[]` → `[[maybe_unused]]` (utilisé seulement dans `ESP_LOGD`, compilé hors au
niveau log courant).
- `bma4.c` (3 warnings `maybe-uninitialized`) → **commit séparé `a4fe3dd`** (voir plus bas).

**Masquage « libs seulement » via `build_src_flags`** (dans `platformio.ini`) :
```ini
build_src_flags = -Wunused-variable -Wunused-but-set-variable -Wdeprecated-declarations -Wtype-limits -Wunknown-pragmas
```
- `build_src_flags` ne s'applique qu'aux TUs `src/` ; les flags **spécifiques** `-W<flag>`
gagnent sur les `-Wno-*` de `build_flags` (même spécificité → dernier sur la ligne de commande).
- `-Wmaybe-uninitialized` et `-Wunused-function` **volontairement omités** : ils fuiteraient
via `bma4.c` (vendor src/) et les headers lib tirés dans des TU src/ (ex. Tides `findStation`) ;
ceux-ci retombent sous le masquage global `-Wno-*`.
- Les `.cpp` des libs (`lib/SmallRTC`, libdeps) : masqués (build_src_flags ne leur applique pas).
- **Caveat** : un futur header lib inclus par src/ avec `unused-variable`/`unused-but-set`
fuiterait (build_src_flags s'applique aux TU src/). Aucune fuite aujourd'hui (0 warnings confirmés).

**Fix `bma4.c` (exception vendor one-off, commit `a4fe3dd`, 1 fichier, +6/−4)** :
- Initialisation `= 0` aux 4 déclarations `asic_lsb`/`asic_msb` (l.908/909 `get_feature_config_start_addr`,
l.942/943 `increment_feature_config_addr`) ; l.3131/3132 déjà initialisées (inchangées).
- Commentaire EN documentant l'exception : *« one-off exception to the no-vendor-edit rule »*.
- **Vérifié** : en ré-activant temporairement `-Wmaybe-uninitialized` pour src/, rebuild →
**0 warning bma4.c asic** → le warning est **mort** (pas juste masqué). Comportement inchangé
(`read_regs` écrit les regs ; `= 0` = filet de sécurité écrasé au cas normal).
- La règle AGENTS.md « ne pas modifier le vendor » **reste valable** — ce fix est une exception
one-off documentée dans le code, pas un changement de règle.

**Build final** : SUCCESS, **0 warnings** (src/ + libdeps + lib/), patch GxEPD2 intact.

---

## Le fix précédent (inversion + FastWave, v1.36.4, `cafbc12`)

**Problème** : le mode négatif (Next+Prev, `Screen::toggleInverted`) cassait le differential FastWave. Le RAM LUT + classification supposent la polarité normale (bit0=noir / bit1=blanc) ; sous `invertOutput` la frame est stockée inversée → le LUT drive les mauvaises transitions → pixels parkent mi-driven → ghosting cumulatif.

**Essais échoués / rejetés** :
- Swap rails LUT (`w.invert` dans `wave1681_build`) → ghosting, pas un swap propre — **insuffisant**.
- Fallback OTP sous inversion (`fdcb24d`, gate `!invertOutput`) → marche mais **~458 ms** — **rejeté** (regression).
- Double full refresh → flash visible ~900 ms — **rejeté**.

**Fix (v1.36.4) : inverser au niveau du framebuffer/contenu, pas du contrôleur.**

`Screen::update` inverse le buffer GFX après le draw du face, donc le contrôleur reçoit l'image inversée en **encodage normal** (bit1=blanc, bit0=noir). `invertOutput` reste **off** (pas de flip contrôleur) → le RAM LUT reste en polarité normale et le differential classify/drive correctement sous inversion. Le chemin rapide tourne **inconditionnellement** (gate OTP de `fdcb24d` retiré).

**Validé sur la montre** : inversion propre + Next rapide (~81-120 ms) + pas de ghosting. ✅

---

## ✅ Caveat GxEPD2 — patch durable (vendored, `927f9cc`)

Les accesseurs `buffer()` / `bufferSize()` (ajoutés à `GxEPD2_BW.h` pour exposer le
framebuffer — utilisé par `Screen.cpp` pour l'inversion au niveau contenu + le
differential FastWave) sont désormais **durables** : GxEPD2 1.6.9 est **vendoré dans
`lib/GxEPD2/`** (git-tracké, patch intact), comme `lib/SmallRTC/`. La ligne
`lib_deps = zinggjm/GxEPD2@^1.5.3` est commentée (`moved to lib`).

- **Trim** : `src/bitmaps/` (43M de data démo) + `examples/` (3.2M) retirés → `lib/GxEPD2/` = 3.1M / 222 fichiers.
- **Vérifié** : cache `.pio/libdeps/.../GxEPD2` supprimé (simule fresh clone) → PlatformIO utilise `lib/GxEPD2/`, build SUCCESS 0 warnings.
- Le patch survit au `pio run -t clean` / fresh clone. Plus de re-patch manuel nécessaire.

---

## Prochaines actions (backlog)

1. **Ghosting à la sortie de jeu** — non protégé après le revert (`927ee7a`). Si ça revient : re-ajouter `_PowerOff()` (fix 6, une commande, pas de flash visible) dans `refresh(false)`.
2. ~~**FastWave ON par défaut**~~ — **DÉCIDÉ : OFF par défaut** (opt-in via Prev+Select). Le refactor FastWave global (`78ca4b2`) implémente ce choix : flag RTC unique, default OFF. Plus d'action.
3. ~~**Durabilité patch GxEPD2**~~ — **FAIT** (`927f9cc`) : GxEPD2 1.6.9 vendoré dans `lib/GxEPD2/` (patch `buffer()`/`bufferSize()` intact, bitmaps/+examples/ trimmés), lib_deps commenté. Le patch survit au clean/clone. Plus d'action.
4. ~~**Perf overhead**~~ — **FAIT** (`bd08dff`, flashé + taggé v1.38.1, **validé hardware : pas de régression, gain subtil**) : `_writePlaneMasked` burst SPI (`SPIClass::writeBytes`, send-only dans la transaction tenue) au lieu du byte-par-byte ; cas sans masque = `writeBytes(fb)` direct, cas top-up = `fb^mask` dans `_topupScratch` (libre) puis burst. **Gain subtil (~5-10 ms)** : le SPI n'était pas le goulot (5000 oct @ 20 MHz ≈ 2 ms théorique, overhead byte-par-byte réel plus bas que l'estim. « ~40 ms » du backlog) ; le temps dominant = driving waveform (`_fastUpdateActivate` wait-busy, ~100+ ms, déjà tuné drive_tp 10 / settle_tp 1). **Gardé** : micro-opt propre, sans inconvénient.
5. **Profondeur ring top-up** — réf. 24 slots / bb_tp 20 ; nous 12 / bb 12. Seulement si re-drive plus profond nécessaire (RAM headroom ESP32).
6. **Thème menu sombre : option d'extension** — les options plein écran (About actif, Meteo, Tide, QR, Vault, jeux lancés) gardent leur design propre (fond blanc). Si un jour on veut un thème sombre global, il faudra traiter ces rendus plein écran séparément (hors périmètre menu actuel).
7. ~~**Fix des 9 warnings `src/` + masquage libs**~~ — **FAIT** (`fd8e59e` + `a4fe3dd`) : src/ clean, `build_src_flags` scope le masquage aux libs, bma4.c fixé. Plus d'action.
8. ~~**FastWave watchface flag non-sticky après jeux**~~ — **RÉSOLU** par le refactor FastWave global (`78ca4b2`) : les 7 loops de jeux ne touchent plus `fastDiffEnabled` (armement per-game retiré), donc le flag RTC global reste **sticky** à travers les sorties de jeu. Reste : `FastWaveOption` (outil de test tunable, pas un jeu) désarme encore à la sortie (`fastDiffEnabled=false`) — acceptable pour un outil de debug. Documenté dans `docs/FASTWAVE.md` section 10.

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

## Faits thème menu sombre (v1.37.x)

- Signature commune : `void XxxOption::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg)`.
- `fg` = encre, `bg` = fond. Boîtes blanches → `BLACK/WHITE` (inchangé) ; FluxFace → `WHITE/BLACK`.
- Avec DefaultFace, `selected` est toujours `true` (cf. commentaire TetrisOption) ; d'où le flag `_active` pour distinguer « option parcourue » / « en jeu ».
- `GreyStyle` (utilisé par FluxFace) : `GREY` = damier → **ne pas** utiliser pour échantiller des couleurs (pas de readback e-ink propre ; `getPixel` absent de GxEPD2).

## Faits zéro-warning / build_src_flags (v1.37.1+, `fd8e59e` + `a4fe3dd`)

- `platformio.ini` : `build_flags` garde les `-Wno-*` **globaux** (masquent libs + bma4.c + headers lib) ; `build_src_flags` ré-active 5 warnings spécifiques **pour src/ uniquement**.
- Flags ré-activés pour src/ : `-Wunused-variable`, `-Wunused-but-set-variable`, `-Wdeprecated-declarations`, `-Wtype-limits`, `-Wunknown-pragmas`.
- Omitted (laissés masqués) : `-Wmaybe-uninitialized` (bma4.c vendor), `-Wunused-function` (headers lib ex. Tides).
- Audit à froid : `find .pio/build/esp32dev/src -name '*.o' -delete && pio run` (JAMAIS `-t clean` → perte patch GxEPD2).
- `bma4.c` : `asic_lsb`/`asic_msb` initialisés `= 0` (exception vendor one-off, commentaire EN documenté).
- Build : SUCCESS ~34 s, **0 warnings**, RAM ~24.9%, Flash ~64.6%. Patch GxEPD2 intact (`buffer()` présent).

---

## Workflow (commit / flash / tag)

- Commit **avant** flash ; `install.sh` bump `RELEASE` + commit **avant** flash, tag **après** flash réussi. Vérifier `/dev/ttyACM0` d'abord.
- Flash : `printf 'y\n' | ./install.sh` (timeout ~300 s). Tuer le monitor d'abord avec **`pkill -x tio`** (PAS `pkill -f "tio ..."` → matche sa propre ligne shell → exit 143).
- Bump rule : `feat:` → minor, `fix:`/`perf:` → patch, `docs:`/`chore:` → pas de bump. `install.sh` auto-détecte depuis le dernier message de commit.
- **Tag uniquement au flash** (via `install.sh`). Commit seul ne tag pas.
- Port `/dev/ttyACM0` **flaky** : disparaît en deep sleep / débranché → `*** [upload] Error 2` / `[Errno 2] could not open port`. Demander à l'utilisateur de réveiller / rebrancher, puis retry ; ne pas retry à l'aveugle. Si occupé → `fuser -k /dev/ttyACM0 2>/dev/null; sleep 2`.
- `edit()` est **atomique** (un `oldText` non-matche annule le lot) ; `edits` = tableau d'objets. Edits overlap/adjacents dans le même batch peuvent échouer → re-read la région exacte et re-apply.
- **Échappement JSON** : pour matcher un littéral `\n` (backslash-n) dans un fichier, écrire `\\n` en JSON. `"\n"` = newline (1 char), `"\\n"` = backslash+n (2 chars).
- Build : `pio run` via bash. **L'outil `cpp_build` ne marche pas** → toujours `cmake failed (exit code 1) … not a CMake build directory (missing CMakeCache.txt)`. **Jamais `pio run -t clean`** (perte du patch GxEPD2).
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
- `SESSION_STATE.md` : **tracké** (committé, ex. `34df8e9`) — PAS gitignoré (contrairement à ce qui était écrit avant). Working notes en français.

---

## Métriques build (référence, après v1.37.1)

- RAM : ~24.9% (~81.6 KB / 327 680 B)
- Flash : ~64.6% (~2.03 MB / 3 145 728 B)
- `pio run` : SUCCESS en ~10-17 s. Upload : ~24 s (hash vérifié).

---

## Langue / conventions

- Conversation avec l'utilisateur en **français** ; commentaires de code en **anglais** (`AGENTS.md`). Ce fichier (working notes) reste en français.
- « Un lot » = un changement cohérent + `pio run` + test hardware manuel (Watchy V2), serial monitor **115200 bauds**.
- Captures série : `stty -F /dev/ttyACM0 115200 raw -echo; timeout N cat /dev/ttyACM0 | strings | grep -iE "..."`.
- Préférer `RTC_DATA_ATTR` plutôt que NVS pour l'état survivant au deep sleep.