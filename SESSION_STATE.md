# Yanchy — État de session (handoff)

> Fichier de reprise après redémarrage machine. Dernière mise à jour : après le lot 4b-3 (code fait, build OK complet + build features réduites OK, **non commité — en attente de test hardware**).
> Repo : `/home/sebastien/Devel/Yanchy.pi` (branche `master`).

---

## Contexte projet

- **Yanchy** : firmware ESP32 pour montre e-ink Watchy V2, PlatformIO + Arduino, C++20 (`-std=gnu++2a`).
- Cible : `esp32dev`. Build : `pio run` (~13 s). Upload : `pio run --target upload -e esp32dev` ou `./install.sh`.
- **Pas de suite de tests auto** → test hardware manuel requis (Watchy V2), monitor série 115200 bauds.
- Langue de travail : **français**. Les commentaires de code doivent être en **anglais** (voir `AGENTS.md`).
- Règle du plan : **un lot = un changement cohérent + `pio run` + test hardware** avant le lot suivant.

---

## Lots terminés (commits)

| Lot | Commit | Contenu |
|---|---|---|
| 1+2 | `41fdeef` | Perf power : CPU 80 MHz dans les boucles d'éveil, logs `ESP_LOGD/V` gated derrière `YANCHY_LOG_VERBOSE`, `hasAlarm` via `getBlobSize`, busy callback armé une seule fois |
| (doc) | `efaafac` | Marque lot 2 hardware-verified |
| 3 audit | `c4f54f0` | `docs/Resources_Audit.md` |
| 3 cleanup | `e54a0d1` | Suppression 45 TTF + 4 PNG inutilisés, `resources.h` 2.8 MB → 663 KB |
| **4a** | **`f9c89db`** | **Virtuels game hooks dans `AbstractOption` + `.clang-format`** |
| **4b (4b-1+2)** | **`54bd422`** | **Registry eager `unique_ptr` + `buildMenu()` + dispatch virtuel `tick`/`onPrevNextPressed`/`onSelectChord`** — hardware-validated ✅ |
| **fix(log)** | **`8fa9007`** | **Cast `(int)getCpuFrequencyMhz()` (9×, warning `%d`/uint32_t préexistant) + includes 4b-3 de `Yanchy.cpp`** |
| **4b-3** | *(non commité, Menu.h/Menu.cpp)* | **Nettoyage includes : `Menu.h` réduit à `AbstractOption.h`+`MenuPage.h`+forward decls ; options incluses dans `Menu.cpp`** |

---

## Lot 4a — TERMINÉ et hardware-validated ✅

**Commit `f9c89db`** (16 fichiers, +62/−29). Test hardware fait par l'utilisateur (navigation menu + un jeu) : OK.

Contenu :
- `src/MenuOptions/AbstractOption.h` : ajout de 3 virtuels avec défaut no-op + `#include <cstdint>` :
  ```cpp
  virtual bool tick(uint32_t elapsedMs = 0) { (void)elapsedMs; return false; }
  virtual bool onPrevNextPressed() { return false; }
  virtual bool onSelectChord(uint8_t chord) { (void)chord; return false; }
  ```
- `override` ajouté dans 12 en-têtes de jeux : Tetris, Pong, Snake, Breakout, Flappy, Game2048, Sokoban, Connect4, LightsOut, Minesweeper, Awale, Blackjack.
- Suppression du `TimerOption::tick()` **mort** (jamais appelé, commentaire périmé) qui masquait le nouveau virtuel.
- `.clang-format` créé (voir section dédiée).

Ces virtuels ne sont **pas encore utilisés** — `Menu::tick()` accède toujours aux jeux par type. Ils serviront au lot 4b.

---

## Lot 4b — 4b-1+2 commités (`54bd422`, hardware-validated) ; 4b-3 fait, en attente test hardware

Objectif : casser le cycle d'inclusion `Menu.h → MenuOptions/*.h` et permettre à `Menu` de piloter les jeux via `AbstractOption*`.

### État au 2026-xx (dernière session)

**4b-1+2 — commit `54bd422`, hardware-validated ✅** :
- `Menu.h` : les ~48 membres option + le tableau `const MenuPage _pages[8]` remplacés par
  `std::vector<std::unique_ptr<AbstractOption>> _options;` + `std::vector<MenuPage> _pages;` + `buildMenu(...)`.
- `Menu.cpp` : ctor réduit + `buildMenu()` (lambda `add` : possession + pointeur brut), pages au **même layout positionnel** (quirk de décalage si feature désactivée : bug latent préservé à l'identique).
- `tick()`/`onPrevNextPressed()`/`onSelectChord()` via virtuels (équivalence stricte vérifiée). `static_assert` chords conservé.
- Métriques : RAM 21.8% (71 396 B), Flash 62.6% (1 968 611 B).

**4b-3 — fait, non commité, `pio run` SUCCESS (complet + features réduites)** :
- `Menu.h` : plus que `<string>/<map>/<vector>/<memory>` + `AbstractOption.h` + `MenuPage.h` + 6 forward decls (`NTP`, `BMA423`, `SmallRTC`, `Screen`, `ArduinoNvs`, `AlarmHandler`). **Cycle d'inclusion cassé.** `<stack>` et `ScreenInfo.h`/`features.h`/`Screen.h`/`AlarmHandler.h` retirés (inutilisés).
- `Menu.cpp` : inclut désormais `features.h`, `Watchy/bma.h` (typedef `Accel`), `AccelParser.h` + tous les en-têtes d'options (mêmes guards `#if` que l'ancien `Menu.h`). `UiOption.h` non réinclus (jamais utilisé, `_uiOption` commenté).
- `Yanchy.cpp` : includes d'options gardés pour les queries statiques (`TimerOption`, `TripOption`, `BubbleLevelOption`, `VaultViewOption` + les 12 jeux pour les macros `YGAME_*`). Tous les usages étaient déjà sous les mêmes guards — vérifié. **Ces includes sont commités dans `8fa9007`** (avec le fix cast `%d`/`getCpuFrequencyMhz()`, warning préexistant corrigé au passage).
- Note : `platformio.ini` a un bump `RELEASE=v1.6.0 → v1.7.0` **non commité** (fait par l'utilisateur, pas par l'agent).
- Vérifications : build complet SUCCESS ; build avec `--no-games --no-tides --no-qr --no-vault --no-meteo --no-level --no-solarcompass --no-trip --no-steps` SUCCESS ; `--reset` + rebuild SUCCESS. Métriques inchangées (refacto pure).

**Reste à faire** :
1. **Test hardware 4b-3** (refacto pure, risque faible mais la règle s'applique) puis commit `refactor(menu): lot 4b-3 - break Menu.h include cycle` (Menu.h + Menu.cpp restants). Décider si le bump `platformio.ini` v1.7.0 est commité avec ou séparément.
2. Lot 4 suivant du plan (voir `docs/Performance_Plan.md`).

### Constats techniques clés (déjà vérifiés)
- `Yanchy yanchy;` est un **global** dans `src/main.cpp:23` → les 48 options sont reconstruites à chaque éveil (deep sleep = reboot).
- `src/Menu.h` (~371 lignes) : ~40 `#include "MenuOptions/*.h"`, **48 membres option**, `const MenuPage _pages[8]` contenant des **adresses de membres** (ce qui force les options à être des membres).
- `src/Menu.cpp` (~404 lignes) : ctor `Menu::Menu(NTP*, BMA423*, SmallRTC*, Screen*, ArduinoNvs*, AlarmHandler*)`, corps ~92 lignes. Statiques : `_currentStackPage`, `_pageStack[7]`, `_buttonMap`.
- Le cycle est au niveau **.cpp seulement** : 17 `.cpp` d'options incluent `Yanchy.h` et utilisent `extern Yanchy yanchy;`.
- Appels sur `yanchy` depuis les options (59 au total) : `updateMenu()` ×21, `getScreen()` ×21, `getScreenInfo()` ×11, `getStepHistory()` ×3, `getAlarmHandler()` ×2, `getSmallRTC()` ×1.
- Les objets option sont légers (pointeurs + quelques strings) ; l'état lourd des jeux est en `RTC_DATA_ATTR static` (hors objet).
- `MenuPage` (`src/MenuPage.h`) = `struct MenuPage { std::vector<AbstractOption*> items; };`
- Les signatures des jeux correspondent déjà aux virtuels : `bool tick(uint32_t=0)`, `bool onPrevNextPressed()`, `bool onSelectChord(uint8_t)`. Chaque jeu vérifie `isRunning()`/`isActive()` en interne → itérer toutes les options via virtuel est sûr (les non-jeux renvoient `false`).
- `Menu::tick()` est appelé depuis `Yanchy.cpp` (~10 endroits). `onPrevNextPressed()` / `onSelectChord()` aussi.

### Design proposé
1. **Stockage** : `std::vector<std::unique_ptr<AbstractOption>> _options;` (possède tout) + `std::vector<MenuPage> _pages;` construit à runtime. Supprimer les ~40 includes d'options de `Menu.h`, ne garder que `AbstractOption.h`.
2. **`Menu.cpp`** : inclure tous les en-têtes d'options. `buildMenu()` crée chaque option via `make_unique`, stocke dans `_options`, construit `_pages` avec pointeurs bruts. Ajouter une option = 1 ligne `make_unique` + 1 entrée de page.
3. **`Menu::tick()` / `onPrevNextPressed()` / `onSelectChord()`** : itérer `_options` via les virtuels (plus d'accès typé aux jeux).

### Décision prise : registry **eager** (pas lazy)
Le lazy rapporte peu (objets légers) mais ajoute le plus de risque (pages ne peuvent pas pointer des options non créées → refacto navigation). Registry eager d'abord, lazy éventuellement plus tard si le profiling le justifie.

### Découpage en sous-lots testables (proposition)
- **4b-1** : conversion du stockage en `unique_ptr` + `buildMenu()` (pages pointent toujours sur les mêmes options, comportement identique). `pio run` + test navigation.
- **4b-2** : `tick()`/`onPrevNextPressed()`/`onSelectChord()` via virtuels (suppression des accès typés). `pio run` + test jeux.
- **4b-3** : nettoyage des includes dans `Menu.h` (casse du cycle). `pio run` + test complet.

L'utilisateur n'a pas encore tranché entre commits intermédiaires (4b-1/2/3) ou un seul commit 4b. **À confirmer avant de commencer.**

---

## `.clang-format` (créé au lot 4a, commité dans `f9c89db`)

- Emplacement : `/home/sebastien/Devel/Yanchy.pi/.clang-format`.
- **Approche** : `BasedOnStyle: None` + réglages minimalistes. C'est le seul moyen de préserver le layout manuel du dépôt (les styles LLVM/Google réorganisaient includes + map imbriquées, 657+ lignes de diff).
- Réglages : indentation **4 espaces**, pointeurs collés au type (`Adafruit_GFX* display`), `ColumnLimit: 0`, `SortIncludes: false`, `ReflowComments: false`, `BreakBeforeBraces: Attach`.
- Validé : formatage en place de 8 fichiers représentatifs → aucun changement.

### ⚠️ Piège pi-cpp-lsp
L'extension **pi-cpp-lsp re-formate à chaque édition** avec clang-format. Maintenant que `.clang-format` existe et est non destructif, plus de problème. **Mais** : si un jour le formatage casse un fichier, vérifier que `.clang-format` est bien présent et que `BasedOnStyle: None` est conservé. Ne jamais utiliser `cpp_format` avec un style explicite (google/llvm) sur ce dépôt.

---

## Fichiers / outils importants

- `src/resources.h` : **autogénéré**, ne jamais éditer à la main. Régénérer via `cd resources && ./generate.sh` (ImageMagick + xxd requis).
- `src/defines_private.h` : config privée (gitignorée). Template : `src/defines_private.h.template`.
- `lib/SmallRTC/` : copie vendored de GuruSR/SmallRTC v2.4.3, **patchée localement** (mois 1–12 au lieu de 0–11). `SmallRTC.cpp.bak` = original non patché, ne pas compiler/éditer.
- `Bugs.log` : historique en français, ne pas traduire.
- Fichiers untracked laissés tel quel : `.clangd`, `.pi-lens.json`, `compile_commands.json`.

---

## Métriques build (référence)

- RAM : 22.3% (72 932 B / 327 680 B)
- Flash : 62.4% (1 961 935 B / 3 145 728 B)
- `pio run` : SUCCESS en ~4–15 s.

---

## Prochaine action immédiate

1. **Test hardware du 4b-3** (refacto includes, comportement identique) : navigation menu + un jeu. Si OK → commit.
2. Ensuite : lot 5 du `docs/Performance_Plan.md` (structure « Lot 4 — Structural refactor (last, riskiest) » — vérifier ce qui reste après 4b).