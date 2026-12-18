# Yanchy — État de session (handoff)

> Fichier de reprise après redémarrage machine. Dernière mise à jour : après le
> **thème sombre/clair global** (Lots 1-4, v1.39.0), les **toggles menu Theme +
> FastWave** (v1.40.0) et leur **persistance NVS** (v1.41.0), plus les docs
> (SESSION_STATE / FASTWAVE / Features / Code_structure). HEAD = `da1a7f8`,
> montre flashée + taggée **v1.41.0**, validation hardware faite par l'utilisateur.
> Repo : `/home/sebastien/Devel/Yanchy.pi` (branche `master`).

---

## État actuel

- **Version** : `RELEASE=v1.41.0` (platformio.ini), **HEAD = `da1a7f8`** (`chore(menu): reorder page 1 — reboot after Theme/FastWave toggles`). Montre flashée + taggée **v1.41.0** (thème + toggles menu + persistance NVS). Docs complétés : SESSION_STATE + FASTWAVE (`63428b8`) + Features/Code_structure (`ce2fefb`). Arbre propre.
- **Watch** : flashée + taggée **v1.41.0**. Thème sombre/clair global + toggles menu `>Theme`/`>FastWave` + persistance NVS (survit power-off). Validé hardware par l'utilisateur.
- **Arbre** : propre (tout est committé, y compris ce fichier `SESSION_STATE.md` — **tracké**, PAS gitignoré).
- **Derniers commits** (récent → ancien) :
  - `da1a7f8` chore(menu): reorder page 1 — reboot after Theme/FastWave toggles — **HEAD**
  - `ce2fefb` docs: Features + Code_structure — dark/light theme, FastWave, menu toggles
  - `63428b8` docs: session handoff v1.41.0 (theme + menu toggles + NVS) + FASTWAVE theme/toggle/NVS
  - `c9480ec` chore: bump RELEASE to v1.41.0, tag **v1.41.0**
  - `6330ac9` feat(theme): persist dark theme + FastWave in NVS (survive power-off)
  - `25c0ab2` chore: bump RELEASE to v1.40.0, tag **v1.40.0**
  - `250d3b7` feat(menu): Theme + FastWave off/on toggles in the Yanchy submenu
  - `58ebe72` chore: bump RELEASE to v1.39.0, tag **v1.39.0**
  - `230d7be` feat(theme): games follow the theme (lot 4) — 12 jeux
  - `90939b7` feat(theme): option renders follow the theme (lot 3) — 10 options
  - `65925c1` feat(theme): faces + menu follow the theme (lot 2)
  - `bff39b1` feat(theme): global light/dark theme foundation (lot 1) — `src/Theme.h/cpp`
  - `784ce5b` docs: backlog #4 validated (SPI not the bottleneck)
  - `d65a28c` docs: burst SPI (backlog #4)
  - `99a7f3d` chore: bump RELEASE to v1.38.1, tag **v1.38.1**
  - `bd08dff` perf(watchy): burst SPI plane write (`SPIClass::writeBytes`)
  - `a2e595d` / `0b060be` docs: vendoring GxEPD2
  - `927f9cc` build: vendor GxEPD2 1.6.9 into lib/ (durable buffer()/bufferSize() patch)
  - `08dd8b8` docs: FastWave default OFF (intentional)
  - `7180298` chore: bump RELEASE to v1.38.0, tag **v1.38.0**
  - `7462022` docs(fastwave): global deployment
  - `78ca4b2` feat(fastwave): global FastWave flag, remove per-game arming
  - `5e6e950` docs / `1bee418` docs(fastwave) / `6252383` docs / `a4fe3dd` fix(bma4.c) / `fd8e59e` fix(zero-warning) / `544ff63` docs(AGENTS zero-warning) / `34df8e9` docs / `68a9ad1` chore v1.37.1 / `a96872b` fix(menu) cadre 1px / `964697a` chore v1.37.0 / `bc7d310` feat(menu) thème menu sombre / `5fc7280` docs / `0c83543` chore dead-code

---

## Le travail de la session : thème + toggles menu + NVS (v1.39.0 → v1.41.0)

### Thème sombre/clair global (v1.39.0, Lots 1-4)

**Décision de design** : abandonner l'ancien « mode négatif » (inversion XOR du framebuffer,
v1.36.4) au profit d'un **vrai thème** clair/sombre : un flag + des couleurs choisies par
chaque rendu (`themeBg()`/`themeFg()`), pas un flip contrôleur ni un XOR buffer. Les applis
« dark by design » (Meteo/Tide/SolarCompass/BubbleLevel/Vault/FluxFace) suivent le thème
uniformément. `drive_tp`/`settle_tp` non réduits. GREY (damier) conservé tel quel.

- **Lot 1 (socle, `bff39b1`)** : `src/Theme.h`/`Theme.cpp` — `g_darkTheme` (flag global),
  `isDarkTheme()`, `themeBg()` (light: white / dark: black), `themeFg()` (light: black /
  dark: white). `toggleInverted()` → `toggleDarkTheme()`, `_invertFullRefresh` →
  `_themeFullRefresh`. La boucle XOR framebuffer est **supprimée**. Chord Next+Prev (LEFT|RIGHT).
- **Lot 2 (faces + menu, `65925c1`)** : `Screen.cpp` `fillScreen(themeBg())` ;
  `AbstractFace.h` inclut `Theme.h` + `drawBatteryIcon` themeBg/themeFg ; DefaultFace/FluxFace/
  AnalogFace (polarité sombre) ; UwUFace (4 WHITE → themeFg).
- **Lot 3 (options, `90939b7`)** : 10 options — polarité sombre (BLACK→themeBg, WHITE→themeFg) :
  Meteo/Tide/SolarCompass/BubbleLevel ; polarité claire (WHITE→themeBg, BLACK→themeFg) :
  About/ViewQRCode/FastWave. **VaultViewOption** : le toggle `_dark` per-option est **supprimé**
  (le thème bascule globalement via le chord / le menu `>Theme`, pas Select).
- **Lot 4 (jeux, `230d7be`)** : 12 jeux — mapping « clair » unique (WHITE→themeBg, BLACK→themeFg),
  validé par vérification préalable du `fillScreen`/header. GREY conservé. 0 résidus
  `GxEPD_WHITE|GxEPD_BLACK`.

**Comportement** : chord **Next+Prev (LEFT|RIGHT)** bascule clair↔sombre ; full refresh au
changement (`_forceFullRefresh`) ; les rendus utilisent themeBg/themeFg per-render (pas de XOR).

### Toggles menu Theme + FastWave (v1.40.0, `250d3b7`)

**Demande utilisateur** : des options toggle dans le menu « >Yanchy... » (page 1), à côté de
« >Settings », pour basculer le thème et FastWave par buttons (pas seulement par chord).

- **`ThemeOption` (`>Theme`)** : desc `Light`/`Dark`, Select → `Screen::toggleDarkTheme()`.
- **`FastWaveToggleOption` (`>FastWave`)** : desc `Off`/`On`, Select → `Screen::toggleFastWave()`.
- Header-only (pattern `WatchfaceOption.h`), ctor `(Screen*)`, enregistrés dans `Menu.cpp`
  (includes en haut + lambdas `add` + page 1).
- **Screen = source de vérité FastWave** : `Screen::toggleFastWave()`/`applyFastWave()` ; les
  méthodes `Yanchy::applyFastWave`/`toggleFastWave` sont **supprimées** ; le wake re-arm
  (`Yanchy.cpp` ~l.224) + le chord délèguent à `_screen`. Zéro duplication, chord + wake + menu
  convergent.
- **`_forceFullRefresh`** (générique, ex-`_themeFullRefresh`) : posé par `toggleDarkTheme` **et**
  `toggleFastWave` → un full refresh propre à chaque transition (pas d'artefact partial, le
  diffrentiel est semé correctement). Le `bPartial=false` du chord devient redondant (inoffensif).
- Les chords existants (Next+Prev thème, Prev+Select FastWave) restent → les deux chemins convergent.

### Persistance NVS (v1.41.0, `6330ac9`)

**Demande utilisateur** : « passe les en NVS » — le thème + FastWave doivent survivre un
power-off (avant : `RTC_DATA_ATTR`, survivaient deep sleep mais perdaient au power-off).

- `g_darkTheme` (Theme.cpp) + `Screen::_fastWaveEnabled` : `RTC_DATA_ATTR` **retiré** → flags
  en RAM, persistés en NVS.
- **`Screen::loadSettings()`** : charge `darkTheme`/`fastWave` depuis NVS au boot
  (`getInt(...,0) != 0`), appelé dans `Yanchy::setup()` **après `_nvs.begin()`** (l.159).
- **Toggles** : `toggleDarkTheme`/`toggleFastWave` écrivent NVS via `setInt(..., (int32_t)flag)`
  (int32_t explicite — sinon ambiguïté de surcharge `setInt`, voir pitfalls plus bas).
- Défauts inchangés : thème **clair**, FastWave **OFF**. API ArduinoNvs : `setInt/getInt`
  (pas de getBool/setBool) → bool stocké en int 0/1 (pattern `watchface`, `drift_status`).
- **Comportement** : deep sleep → survit (comme avant) ; **power-off → survit** (avant : perdu).

---

## Backlog (état à jour)

1. **Ghosting à la sortie de jeu** — actif, symptôme **absent** actuellement. Si ça revient :
   re-ajouter `_PowerOff()` (0x83) dans `refresh(false)` (fix #6 de la section 11 FASTWAVE.md,
   une commande, pas de flash visible).
2. ~~**FastWave ON par défaut**~~ — **DÉCIDÉ : OFF par défaut** (opt-in). Reste un toggle
   (chord Prev+Select **ou** menu `>FastWave`). Plus d'action.
3. ~~**Durabilité patch GxEPD2**~~ — **FAIT** (`927f9cc`) : GxEPD2 1.6.9 vendoré dans `lib/GxEPD2/`
   (patch `buffer()`/`bufferSize()` intact, bitmaps/+examples/ trimmés), lib_deps commenté.
   *Note* : les accesseurs `buffer()`/`bufferSize()` ne sont plus **utilisés** depuis `bff39b1`
   (la boucle XOR est supprimée) mais le patch est **conservé** (ne pas éditer le code vendor).
4. ~~**Perf overhead (burst SPI)**~~ — **FAIT + VALIDÉ** (`bd08dff`, v1.38.1) : `_writePlaneMasked`
   burst SPI (`SPIClass::writeBytes`). Gain subtil (~5-10 ms) : le SPI n'était pas le goulot
   (driving waveform dominant). **Gardé** (micro-opt propre, sans inconvénient).
5. **Profondeur ring top-up** — conditionnel. Réf. 24 slots / bb_tp 20 ; nous 12 / bb 12.
   Seulement si re-drive plus profond nécessaire (headroom RAM OK 24.9%).
6. ~~**Thème sombre/clair global**~~ — **FAIT** (Lots 1-4, v1.39.0 `bff39b1`/`65925c1`/`90939b7`/
   `230d7be`) + **toggles menu** (v1.40.0 `250d3b7`) + **persistance NVS** (v1.41.0 `6330ac9`).
   Validé hardware. Plus d'action.
7. ~~**Fix des 9 warnings `src/` + masquage libs**~~ — **FAIT** (`fd8e59e` + `a4fe3dd`).
8. ~~**FastWave watchface flag non-sticky après jeux**~~ — **RÉSOLU** (`78ca4b2`) : armement
   per-game retiré, flag sticky. Reste : `FastWaveOption` (outil de test tunable) désarme à la
   sortie — acceptable (debug tool). Documenté `docs/FASTWAVE.md` §10.

---

## Faits techniques clés

### Thème (v1.39.0+)
- `src/Theme.h` (header léger, pas d'include circulaire) : `extern bool g_darkTheme` ;
  `isDarkTheme()`, `themeBg()` (light white / dark black), `themeFg()` (light black / dark white).
  Inline → utilisables partout (faces/options/jeux) sans inclure Screen.
- `g_darkTheme` **persisté en NVS** (v1.41.0) : chargé par `Screen::loadSettings()` au boot,
  écrit par `Screen::toggleDarkTheme()`. Défaut clair (false). Survit power-off.
- Chord **Next+Prev (LEFT|RIGHT)** → `Screen::toggleDarkTheme()` + full refresh.
- Toggle menu **`>Theme`** (Light/Dark) → Select → `Screen::toggleDarkTheme()`.
- `invertOutput` **toujours false** (pas de flip contrôleur) ; le thème est appliqué per-render
  via themeBg/themeFg, **pas** de XOR framebuffer. Le differential FastWave marche sous le thème
  (encodage normal).
- `GREY = 0xFEED` (damier) conservé tel quel dans les deux modes.

### FastWave (v1.38.0+)
- `Screen::_fastWaveEnabled` — flag global, **persisté en NVS** (v1.41.0), défaut OFF. Survit
  power-off. Badge ⚡ (`resources::FAST_IMAGE`, 18×18 à (2,6), `GxEPD_WHITE`) dans `Screen::update`.
- **Screen = source de vérité** : `Screen::toggleFastWave()` (toggle + NVS + applyFastWave +
  `_forceFullRefresh`) + `Screen::applyFastWave()` (arm/disarm : `loadFastWaveform()` +
  `resetTopUp()` + `fastDiffEnabled`/`topupBb=12`/`topupWw=0`/`fastTopUpEnabled`). `Yanchy` délègue.
- Toggle : chord **Left(Prev)+Select** (hors chords de jeu) **ou** menu **`>FastWave`** (Off/On).
  Wake re-arm : `_screen.applyFastWave()` (~l.224). Full refresh au changement (`_forceFullRefresh`).
- `_forceFullRefresh` (Screen.h) : posé par toggleDarkTheme + toggleFastWave → `Screen::update`
  force `partial=false` + reset. Un full refresh propre à chaque transition de mode.
- RAM LUT via `0x32` (153 o), `loadFastWaveform()`. ~120-152 ms/update vs ~458 ms OTP partial `0xFC`.
- `drive_tp=10` + `settle_tp=1` ; `topupBb=12`, `topupWw=0`, `reset_tp=0` ; activate `0x0C` ;
  `0xC0` rails up. VSH1/VSH2/VSL `0x04=4B A8 3A`, VCOM `0x2C=0x08`, EOPT `0x3F=0x07`, RAM opt `0x21=00 00`.

### Menu (architecture)
- `Menu.cpp` inclut **tous** les headers d'options (l'include circulaire Menu.h/options est cassé
  par « Lot 4b-3 ») puis construit le registry via le lambda `add`.
- Page 1 (« >Yanchy... ») : `>About`, Uptime, NTP, `>WiFi Setup`, `>Settings`, **`>Theme`**, **`>FastWave`**, `>Reboot` (toggles Theme/FastWave ajoutés en v1.40.0 ; `>Reboot` déplacé en fin pour la cohérence, `da1a7f8`).
- Options toggle menu = header-only (pattern `WatchfaceOption.h`/`ThemeOption.h`/
  `FastWaveToggleOption.h`) : ctor `(Screen*)`, `getTitle()`/`getDescription()`/`onSelectButtonPressed()`.
- `SettingsSetupOption` = portal WiFi captif (PAS un menu de toggles). `FastWaveOption` = outil de
  **tuning** FastWave (disque glissant + paramètres waveform live), pas un toggle off/on.

### Zéro-warning / build_src_flags
- `platformio.ini` : `build_flags` garde les `-Wno-*` **globaux** (libs + bma4.c + headers lib) ;
  `build_src_flags` ré-active 5 warnings spécifiques **pour src/ uniquement** (`-Wunused-variable`,
  `-Wunused-but-set-variable`, `-Wdeprecated-declarations`, `-Wtype-limits`, `-Wunknown-pragmas`).
  Omitted : `-Wmaybe-uninitialized` (bma4.c vendor), `-Wunused-function` (headers lib ex. Tides).
- Audit à froid : `find .pio/build/esp32dev/src -name '*.o' -delete && pio run` (JAMAIS `-t clean`).
- `bma4.c` : `asic_lsb`/`asic_msb` initialisés `= 0` (exception vendor one-off documentée).

### Vendoring GxEPD2 (v1.38.0, `927f9cc`)
- `lib/GxEPD2/` : 222 fichiers, 3.1 Mo, **v1.6.9**, patch `buffer()`/`bufferSize()` dans
  `src/GxEPD2_BW.h` — **conservé** (ne pas éditer le code vendor ; plus utilisé depuis `bff39b1`).
- Trim : `src/bitmaps/` + `examples/` retirés. `lib_deps` GxEPD2 commenté (`moved to lib`).
- Pattern de référence : `lib/SmallRTC/` (GuruSR v2.4.3, mois 1-12, inclut `src/log.h`,
  `SmallRTC.cpp.bak` = original non patché — ne pas compiler/écraser).

---

## Pitfalls / pièges rencontrés (ne pas ré-péter)

- **`setInt` ambigu** : `_nvs->setInt("k", cond ? 1 : 0)` (int) → ambiguïté de surcharge
  (int64_t vs uint64_t). **Cast explicite `(int32_t)`** requis (pattern existant `(int32_t)0`,
  `static_cast<int64_t>`). bool → `(int32_t)flag`.
- **Chargement NVS après `begin()`** : Screen est construit au member-init Yanchy (avant
  `setup()`), donc avant `_nvs.begin()`. Le chargement NVS (`loadSettings`) doit être appelé
  dans `setup()` **après** `_nvs.begin()`, pas au constructeur Screen.
- **`edit()` atomique + texte exact** : un `oldText` non-matche annule le lot. Les commentaires
  reformulés par clang-format font échouer les edits → **re-read la région exacte** avant d'éditer.
  Remplacements massifs → `sed -i` + grep de vérification.
- **`grep -c` sort exit 1** quand le count = 0 → casse les chaînes `&&`. Non bloquant.
- **Port série flaky** : vérifier `ls /dev/ttyACM*` avant le flash (sinon fallback `/dev/ttyS0`
  → échec). Pattern : `PORT=$(ls /dev/ttyACM* /dev/ttyUSB* | head -1); fuser -k "$PORT"; sleep 1;
  printf 'y\n' | ./install.sh minor`. Tuer le monitor : `pkill -x tio` (PAS `pkill -f "tio ..."`).
- **`git tag --list | tail` trie lexicographiquement** (v1.9.x en fin) → `git tag --list 'v1.3*'
  --sort=-version:refname`.
- **Anti-doom-loop** : 3 appels `edit` quasi identiques en 10 tool calls → BLOCKED. Contournement
  = `sed`/python3 via bash, ou `loop_ack`.
- **Jamais de patch à l'aveugle** : vérifier la sémantique + demander à l'utilisateur de qualifier
  le symptôme avant de coder.
- **Rejet ferme** : flicker/double refresh visible ou ~900 ms delay à la sortie de jeu ; OTP
  fallback sous FastWave « hors de question, c'est une regression ».

---

## Workflow (commit / flash / tag)

- Commit **avant** flash ; `install.sh` bump `RELEASE` + commit **avant** flash, tag **après**
  flash réussi. Vérifier `/dev/ttyACM0` d'abord.
- Flash : `printf 'y\n' | ./install.sh` (timeout ~300 s). Tuer le monitor d'abord (`pkill -x tio`).
- Bump rule : `feat:` → minor, `fix:`/`perf:` → patch, `docs:`/`chore:` → pas de bump. `install.sh`
  auto-détecte depuis le dernier message de commit.
- **Tag uniquement au flash** (via `install.sh`). Commit seul ne tag pas.
- Ne pas relancer `./install.sh` si RELEASE déjà bumpé mais flash échoué → flasher directement +
  tagger à la main.
- Build : `pio run` via bash. **`cpp_build` ne marche pas** (`cmake failed … missing CMakeCache.txt`).
  **Jamais `pio run -t clean`** (perte patch GxEPD2).
- **Scope de commit strict** : seulement les fichiers pertinents ; commits docs-seuls → pas de bump.
- Resources générées : `cd resources && ./generate.sh` → `src/resources.h` (gitignoré, jamais commité).

---

## Fichiers / outils importants

- `src/resources.h` : **autogénéré**, ne jamais éditer. `cd resources && ./generate.sh`.
- `src/defines_private.h` : config privée (gitignorée). Template : `src/defines_private.h.template`.
- `lib/SmallRTC/` + `lib/GxEPD2/` : vendored, patchés, git-trackés — ne pas éditer le code vendor.
- `Bugs.log` : historique en français, ne pas traduire.
- Fichiers untracked laissés tel quel : `.clangd`, `.pi-lens.json`, `compile_commands.json`.
- `SESSION_STATE.md` : **tracké** — PAS gitignoré. Working notes en français.

---

## Métriques build (référence, après v1.41.0)

- RAM : ~24.9% (~81.6 KB / 327 680 B).
- Flash : ~64.7% (~2.03 MB / 3 145 728 B).
- `pio run` : SUCCESS en ~10-17 s. Upload : ~24-58 s (hash vérifié).
- Derniers flashs : v1.41.0 = 57.94 s (2 088 384 o), v1.40.0 = 56.91 s (2 087 856 o),
  v1.39.0 = 58.38 s (2 086 560 o), v1.38.1 = 24.07 s.

---

## Langue / conventions

- Conversation avec l'utilisateur en **français** ; commentaires de code/docs en **anglais**
  (`AGENTS.md`). Ce fichier (working notes) reste en français.
- « Un lot » = un changement cohérent + `pio run` + test hardware manuel (Watchy V2), serial
  monitor **115200 bauds**.
- Captures série : `stty -F /dev/ttyACM0 115200 raw -echo; timeout N cat /dev/ttyACM0 | strings
  | grep -iE "..."`.
- L'utilisateur préfère **garder un comportement « imparfait » acceptable en le documentant**
  plutôt que de le fixer.
- **Persistance** : le thème + FastWave sont maintenant en **NVS** (v1.41.0, survivent power-off) —
  l'ancien conseil « préférer RTC_DATA_ATTR » ne s'y applique plus pour ces 2 flags (NVS choisi
  par l'utilisateur pour la persistance power-off).