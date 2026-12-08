#!/usr/bin/env bash
#
#   ██  ██ ▄▄▄  ▄▄  ▄▄  ▄▄▄▄ ▄▄ ▄▄ ▄▄ ▄▄
#    ▀██▀ ██▀██ ███▄██ ██▀▀▀ ██▄██ ▀███▀
#     ██  ██▀██ ██ ▀██ ▀████ ██ ██   █
#
# Feature selection helper for Yanchy builds.
# Run with --help for usage.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"

OVERRIDE_HEADER="$PROJECT_DIR/.pio/features_override.h"

# Overridable from the environment: PIO=/path/to/pio PIO_ENV=other_env ./select_features.sh
PIO_BIN="${PIO:-pio}"
PIO_ENV="${PIO_ENV:-esp32dev}"

# TUI widget templates (literal format strings — never expand variables inside them)
readonly UI_WIDGET_MULTISELECT_TPL_SELECTED=$'\e[33m > %s %s\e[39m'
readonly UI_WIDGET_MULTISELECT_TPL_DEFAULT=$'   \e[37m%s %s\e[39m'
readonly UI_WIDGET_TPL_CHECKED="▣"
readonly UI_WIDGET_TPL_UNCHECKED="□"
readonly HELP_TEXT='↑/↓ move · Space toggle · a all · g games · r reset · Enter done · q quit'
readonly HEADER_ROWS=6   # 3 logo lines + blank + title + blank

# ------------------------------------------------------- feature registry --
# One record per feature: "SUFFIX|aliases|description"
#   SUFFIX      -> YANCHY_FEATURE_<SUFFIX>
#   aliases     -> comma-separated, usable as --no-<alias> (first one is the
#                  display name shown by --list and in the menu)
#   description -> free text

FEATURES=(
    "TIDES|tides|Tide option"
    "QRCODE|qr,qrcode|QR Code submenu (view / generate)"
    "VAULT|vault|Vault submenu (view / set text)"
    "METEO|weather,meteo|Weather submenu (OpenWeatherMap + cron job)"
    "CRONJOBS|cron|Cron jobs scheduler (all scheduled tasks)"
    "LEVEL|level|Bubble level (accelerometer)"
    "SOLARCOMPASS|solar,solarcompass|Solar compass"
    "TRIP|trip|Trip computer"
    "STEPSGRAPH|steps,stepsgraph|Steps history graph"
    "GAME_TETRIS|tetris|Game: Tetris"
    "GAME_PONG|pong|Game: Pong"
    "GAME_SNAKE|snake|Game: Snake"
    "GAME_BREAKOUT|breakout|Game: Breakout"
    "GAME_FLAPPY|flappy|Game: Flappy"
    "GAME_2048|2048|Game: 2048"
    "GAME_SOKOBAN|sokoban|Game: Sokoban"
    "GAME_CONNECT4|connect4|Game: Connect4"
    "GAME_LIGHTSOUT|lightsout|Game: Lights Out"
    "GAME_MINESWEEPER|minesweeper|Game: Minesweeper"
)

FEATURE_NAMES=()
FEATURE_ALIASES=()
DESCRIPTIONS=()
GAME_IDX=()
for _rec in "${FEATURES[@]}"; do
    IFS='|' read -r _name _aliases _desc <<< "$_rec"
    FEATURE_NAMES+=("$_name")
    FEATURE_ALIASES+=("$_aliases")
    DESCRIPTIONS+=("$_desc")
    if [[ "$_name" == GAME_* ]]; then
        GAME_IDX+=("$(( ${#FEATURE_NAMES[@]} - 1 ))")
    fi
done
unset _rec _name _aliases _desc
FEATURE_COUNT=${#FEATURE_NAMES[@]}

# OFF[i]=1 -> feature i is disabled. Starts with everything enabled.
OFF=()
for ((_i = 0; _i < FEATURE_COUNT; _i++)); do OFF[_i]=0; done
unset _i

# --------------------------------------------------------------- helpers ---

die() { echo "Error: $*" >&2; exit 1; }

print_banner() {
    cat <<'EOF'
  ██  ██ ▄▄▄  ▄▄  ▄▄  ▄▄▄▄ ▄▄ ▄▄ ▄▄ ▄▄
   ▀██▀ ██▀██ ███▄██ ██▀▀▀ ██▄██ ▀███▀
    ██  ██▀██ ██ ▀██ ▀████ ██ ██   █
EOF
}

usage() {
    print_banner
    cat <<'EOF'

Feature selection helper for Yanchy builds.

Writes the disabled features into .pio/features_override.h
(picked up by src/features.h via -I .pio), then runs pio.
No source file needs to be edited.
Defaults come from src/features.h (everything enabled).

Usage:
  ./tools/select_features.sh              interactive TUI menu (checkboxes)
  ./tools/select_features.sh --list       show features and current state
  ./tools/select_features.sh --no-games   disable all games
  ./tools/select_features.sh --no-tetris --no-vault   per-feature selection
  ./tools/select_features.sh --reset      re-enable everything
  ./tools/select_features.sh --run        build + upload to device

Notes:
  * --no-* flags define the complete selection: whatever is not listed is
    re-enabled. Without any --no-* flag the current selection is kept
    (so "--run" or "-t clean" do not wipe a selection made in the TUI).
  * Any other argument is forwarded to `pio run` as-is (e.g. -t clean).
  * Environment: PIO (pio binary, default "pio"), PIO_ENV (default "esp32dev").
EOF
}

to_lower() { printf '%s' "$1" | tr '[:upper:]' '[:lower:]'; }

display_name() { printf '%s' "${FEATURE_ALIASES[$1]%%,*}"; }

# Sets RESOLVED to the feature index matching an alias (without "--no-").
resolve_feature() {
    local want idx a
    local -a als
    want="$(to_lower "$1")"
    for idx in "${!FEATURE_NAMES[@]}"; do
        IFS=',' read -ra als <<< "${FEATURE_ALIASES[$idx]}"
        for a in "${als[@]}"; do
            if [[ "$a" == "$want" ]]; then RESOLVED=$idx; return 0; fi
        done
        # Full suffix also accepted, e.g. --no-game-tetris
        if [[ "$(to_lower "${FEATURE_NAMES[$idx]//_/-}")" == "${want//_/-}" ]]; then
            RESOLVED=$idx
            return 0
        fi
    done
    return 1
}

is_disabled() {
    # $1 = feature suffix. Returns 0 if currently disabled in the override file.
    [[ -f "$OVERRIDE_HEADER" ]] && grep -qE "^#define YANCHY_FEATURE_$1 0$" "$OVERRIDE_HEADER"
}

load_current_state() {
    local i
    for i in "${!FEATURE_NAMES[@]}"; do
        if is_disabled "${FEATURE_NAMES[$i]}"; then OFF[$i]=1; else OFF[$i]=0; fi
    done
}

# Writes the override header for the given suffixes (none -> file removed).
# The file is left untouched when the content does not change, so its mtime
# does not trigger needless rebuilds.
write_override() {
    mkdir -p "$(dirname "$OVERRIDE_HEADER")"
    if [[ $# -eq 0 ]]; then
        rm -f "$OVERRIDE_HEADER"
        return 0
    fi
    local tmp s
    tmp="$(mktemp "$OVERRIDE_HEADER.XXXXXX")"
    {
        echo "// Auto-generated by tools/select_features.sh -- do not edit."
        echo "#ifndef YANCHY_FEATURES_OVERRIDE_H"
        echo "#define YANCHY_FEATURES_OVERRIDE_H"
        for s in "$@"; do
            echo "#define YANCHY_FEATURE_$s 0"
        done
        echo "#endif // YANCHY_FEATURES_OVERRIDE_H"
    } > "$tmp"
    if [[ -f "$OVERRIDE_HEADER" ]] && cmp -s "$tmp" "$OVERRIDE_HEADER"; then
        rm -f "$tmp"
    else
        mv "$tmp" "$OVERRIDE_HEADER"
    fi
}

# Writes the override from the OFF[] array (registry order, no duplicates).
apply_override() {
    local -a suffixes=()
    local i
    for i in "${!FEATURE_NAMES[@]}"; do
        if [[ "${OFF[$i]}" == 1 ]]; then suffixes+=("${FEATURE_NAMES[$i]}"); fi
    done
    write_override "${suffixes[@]+"${suffixes[@]}"}"
}

print_summary() {
    local -a names=()
    local i
    for i in "${!FEATURE_NAMES[@]}"; do
        if [[ "${OFF[$i]}" == 1 ]]; then names+=("$(display_name "$i")"); fi
    done
    if (( ${#names[@]} > 0 )); then
        echo "Disabled features: ${names[*]}"
    else
        echo "All features enabled."
    fi
}

list_features() {
    echo "Features (see src/features.h):"
    local i state
    for i in "${!FEATURE_NAMES[@]}"; do
        state="enabled"
        if is_disabled "${FEATURE_NAMES[$i]}"; then state="disabled"; fi
        printf '  [%2d] %-12s (%-8s) %s\n' "$((i + 1))" "$(display_name "$i")" "$state" "${DESCRIPTIONS[$i]}"
    done
}

require_pio() {
    command -v "$PIO_BIN" >/dev/null 2>&1 \
        || die "'$PIO_BIN' not found. Install PlatformIO or set PIO=/path/to/pio."
}

run_pio() {
    require_pio
    ( cd "$PROJECT_DIR" && "$PIO_BIN" "$@" )
}

# -------------------------------------------------------------- TUI menu ---
# Keys: arrows/h/j/k/l navigation, Space toggles, Enter validates, a/g/r/q shortcuts.
# Nothing is written until Enter: q / Esc / Ctrl-C leave the current selection untouched.

TUI_ACTIVE=0
CUR=0
TOP=0
VISIBLE=0
KEY=""
MENU=()

if (( BASH_VERSINFO[0] >= 4 )); then ESC_TIMEOUT=0.1; else ESC_TIMEOUT=1; fi

tui_enter() { printf '\e[?1049h\e[?25l'; TUI_ACTIVE=1; }
tui_leave() {
    if (( TUI_ACTIVE )); then printf '\e[?25h\e[?1049l'; TUI_ACTIVE=0; fi
}

# Reads one key press into $KEY.
read_key() {
    local c c1 seq=''
    KEY=''
    if ! IFS= read -rsn1 c; then KEY=eof; return 0; fi

    if [[ "$c" == $'\e' ]]; then
        # Escape sequence (arrows, Home, End, PgUp/PgDn) or a lone Esc.
        if ! IFS= read -rsn1 -t "$ESC_TIMEOUT" c1; then KEY=esc; return 0; fi
        if [[ "$c1" == '[' || "$c1" == 'O' ]]; then
            seq="$c1"
            while IFS= read -rsn1 -t "$ESC_TIMEOUT" c; do
                seq+="$c"
                if [[ "$c" == [A-Za-z~] ]]; then break; fi
            done
        fi
        case "$seq" in
            '[A'|'OA')        KEY=up ;;
            '[B'|'OB')        KEY=down ;;
            '[H'|'OH'|'[1~')  KEY=home ;;
            '[F'|'OF'|'[4~')  KEY=end ;;
            '[5~')            KEY=pgup ;;
            '[6~')            KEY=pgdn ;;
            *)                KEY=unknown ;;
        esac
        return 0
    fi

    case "$c" in
        '') KEY=enter ;;
        ' ') KEY=space ;;
        *)  KEY="$c" ;;
    esac
}

draw_header() {
    printf '\e[H\e[2J'
    print_banner
    echo
    printf '   ---[ \e[4m%s\e[24m ]---\n' "Yanchy feature selection"
    echo
}

draw_menu() {
    local rows cols avail end i mark tpl label max_label enabled=0
    rows="$(tput lines 2>/dev/null || echo 24)"
    cols="$(tput cols 2>/dev/null || echo 80)"

    # Scrolling window: the list never exceeds the terminal height.
    avail=$((rows - HEADER_ROWS - 2))
    if (( avail < 3 )); then avail=3; fi
    if (( avail > FEATURE_COUNT )); then avail=$FEATURE_COUNT; fi
    VISIBLE=$avail
    if (( CUR < TOP )); then TOP=$CUR; fi
    if (( CUR >= TOP + avail )); then TOP=$((CUR - avail + 1)); fi

    max_label=$((cols > 12 ? cols - 8 : cols))
    end=$((TOP + avail))

    printf '\e[%d;1H\e[J' "$((HEADER_ROWS + 1))"
    for ((i = TOP; i < end; i++)); do
        if [[ "${OFF[$i]}" == 1 ]]; then mark=$UI_WIDGET_TPL_UNCHECKED; else mark=$UI_WIDGET_TPL_CHECKED; fi
        label="${MENU[$i]:0:$max_label}"
        if (( CUR == i )); then tpl=$UI_WIDGET_MULTISELECT_TPL_SELECTED; else tpl=$UI_WIDGET_MULTISELECT_TPL_DEFAULT; fi
        # SC2059 intentionally disabled: the template is a constant format string
        # shellcheck disable=SC2059
        printf "\e[2K${tpl}\n" "$mark" "$label"
    done

    for ((i = 0; i < FEATURE_COUNT; i++)); do
        if [[ "${OFF[$i]}" != 1 ]]; then enabled=$((enabled + 1)); fi
    done
    printf '\e[%d;1H\e[2K  \e[37m%d/%d enabled\e[39m' "$((HEADER_ROWS + avail + 1))" "$enabled" "$FEATURE_COUNT"
    printf '\e[%d;1H\e[2K  \e[37m%s\e[39m' "$((HEADER_ROWS + avail + 2))" "${HELP_TEXT:0:$((cols - 3))}"
}

# All given features enabled -> disable them all; otherwise enable them all.
toggle_group() {
    local i any_off=0 new=1
    for i in "$@"; do
        if [[ "${OFF[$i]}" == 1 ]]; then any_off=1; fi
    done
    if (( any_off == 0 )); then new=1; else new=0; fi
    for i in "$@"; do OFF[$i]=$new; done
}

ask_action() {
    local action
    printf '> action: [b]uild, [u]pload, [c]lean+build, [k]eep (save only) [k]: '
    IFS= read -r action || { echo; return 0; }
    case "$action" in
        b|B) run_pio run ;;
        u|U) run_pio run --target upload -e "$PIO_ENV" ;;
        c|C) run_pio run -t clean && run_pio run ;;
        *)   return 0 ;;
    esac
}

interactive_mode() {
    local i
    load_current_state
    MENU=()
    for i in "${!FEATURE_NAMES[@]}"; do
        MENU+=("$(printf '%-12s %s' "$(display_name "$i")" "${DESCRIPTIONS[$i]}")")
    done
    CUR=0
    TOP=0

    # Always restore the terminal, including on Ctrl-C / kill.
    trap tui_leave EXIT
    trap 'tui_leave; exit 130' INT
    trap 'tui_leave; exit 143' TERM

    tui_enter
    draw_header
    draw_menu

    while true; do
        read_key
        case "$KEY" in
            up|k|h)    if (( CUR > 0 )); then CUR=$((CUR - 1)); fi ;;
            down|j|l)  if (( CUR < FEATURE_COUNT - 1 )); then CUR=$((CUR + 1)); fi ;;
            home)      CUR=0 ;;
            end)       CUR=$((FEATURE_COUNT - 1)) ;;
            pgup)      CUR=$((CUR - VISIBLE)); if (( CUR < 0 )); then CUR=0; fi ;;
            pgdn)      CUR=$((CUR + VISIBLE)); if (( CUR > FEATURE_COUNT - 1 )); then CUR=$((FEATURE_COUNT - 1)); fi ;;
            space)     if [[ "${OFF[$CUR]}" == 1 ]]; then OFF[$CUR]=0; else OFF[$CUR]=1; fi ;;
            a)         toggle_group "${!FEATURE_NAMES[@]}" ;;
            g)         toggle_group "${GAME_IDX[@]}" ;;
            r)         for ((i = 0; i < FEATURE_COUNT; i++)); do OFF[i]=0; done ;;
            enter)
                apply_override
                tui_leave
                trap - EXIT INT TERM
                print_summary
                ask_action
                return 0
                ;;
            q|esc|eof)
                tui_leave
                trap - EXIT INT TERM
                echo "Cancelled, nothing saved."
                return 0
                ;;
        esac
        draw_menu
    done
}

# ------------------------------------------------------------- CLI parsing --

PIO_ARGS=()
INTERACTIVE=0
RESET=0
SELECTION_GIVEN=0
ORIGINAL_ARGC=$#

while [[ $# -gt 0 ]]; do
    case "$1" in
        -i|--interactive)
            INTERACTIVE=1
            ;;
        --list)
            list_features
            exit 0
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        --no-games)
            for i in "${GAME_IDX[@]}"; do OFF[$i]=1; done
            SELECTION_GIVEN=1
            ;;
        --no-*)
            RESOLVED=-1
            resolve_feature "${1#--no-}" || die "Unknown feature: $1 (see --list)"
            OFF[$RESOLVED]=1
            SELECTION_GIVEN=1
            ;;
        --reset)
            RESET=1
            ;;
        --run)
            PIO_ARGS+=(--target upload -e "$PIO_ENV")
            ;;
        --)
            shift
            PIO_ARGS+=("$@")
            break
            ;;
        *)
            # Forward anything else to pio run (e.g. -e esp32dev, -t clean).
            PIO_ARGS+=("$1")
            ;;
    esac
    shift
done

# No arguments at all (or explicit -i) -> interactive TUI menu.
if [[ $ORIGINAL_ARGC -eq 0 || $INTERACTIVE -eq 1 ]]; then
    [[ -t 0 && -t 1 ]] || die "Interactive mode needs a terminal (use --list or --no-* instead)."
    interactive_mode
    exit 0
fi

if (( SELECTION_GIVEN )); then
    apply_override
elif (( RESET )); then
    write_override
    echo "All features re-enabled (override header removed)."
    # "--reset" alone only resets; combined with other args it carries on to pio.
    if (( ${#PIO_ARGS[@]} == 0 )); then exit 0; fi
else
    load_current_state   # keep whatever selection is already saved
fi

print_summary

require_pio
cd "$PROJECT_DIR"
exec "$PIO_BIN" run "${PIO_ARGS[@]+"${PIO_ARGS[@]}"}"
