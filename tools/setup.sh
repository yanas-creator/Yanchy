#!/usr/bin/env bash
#
#   ██  ██ ▄▄▄  ▄▄  ▄▄  ▄▄▄▄ ▄▄ ▄▄ ▄▄ ▄▄
#    ▀██▀ ██▀██ ███▄██ ██▀▀▀ ██▄██ ▀███▀
#     ██  ██▀██ ██ ▀██ ▀████ ██ ██   █
#
# Feature selection helper for Yanchy builds.
# Interactive TUI menu in pure Bash (no external gum/whiptail binary required).
# Run with --help for usage.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"

OVERRIDE_HEADER="$PROJECT_DIR/.pio/features_override.h"

# Overridable from the environment: PIO=/path/to/pio PIO_ENV=other_env ./setup.sh
PIO_BIN="${PIO:-pio}"
PIO_ENV="${PIO_ENV:-esp32dev}"

# ANSI 256 colour codes & cursor sequences
readonly FG_ORANGE=$'\033[38;5;208m'
readonly FG_WHITE=$'\033[38;5;255m'
readonly FG_GREY=$'\033[38;5;250m'
readonly BOLD=$'\033[1m'
readonly UNDERLINE=$'\033[4m'
readonly ANSI_RESET=$'\033[0m'
readonly CURSOR_HIDE=$'\033[?25l'
readonly CURSOR_SHOW=$'\033[?25h'
readonly CLEAR_SCREEN=$'\033[2J\033[H'

cleanup_terminal() {
    printf '%s%s' "$CURSOR_SHOW" "$ANSI_RESET" >/dev/tty 2>/dev/null || true
}
trap cleanup_terminal EXIT INT TERM

# ------------------------------------------------------- feature registry --
FEATURES=(
    "TIDES|tides|Tide option"
    "QRCODE|qr,qrcode|QR Code submenu (view / generate)"
    "VAULT|vault|Vault submenu (view / set text)"
    "WEATHER|weather|Weather submenu (OpenWeatherMap)"
    "CRONJOBS|cron|Cron jobs scheduler (all scheduled tasks)"
    "LEVEL|level|Bubble level (accelerometer)"
    "SOLARCOMPASS|solar,solarcompass|Solar compass"
    "TRIP|trip|Trip computer"
    "STEPSGRAPH|steps,stepsgraph|Steps history graph"
    "NOTES|notes|Notes submenu (view / put text)"
    "SHOPPING|shopping,shop|Shopping list submenu (view / strike items)"
    "FASTWAVE|fastwave,fast|FastWave waveform tuner (dev tool)"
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
    "GAME_AWALE|awale,nim|Game: Awale (Nim / mancala)"
    "GAME_BLACKJACK|blackjack,bj|Game: Blackjack (21)"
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

# Feature dependencies "CHILD:PARENT": when PARENT is disabled, CHILD is
# forced off too (a child cannot run without its parent).
# No compile-time feature dependencies left: the meteo auto-fetch on/off is a
# runtime setting (Weather menu > AutoFetch), not a feature flag.
DEPENDENCIES=()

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
  ./tools/setup.sh              interactive menu
  ./tools/setup.sh --list       show features and current state
  ./tools/setup.sh --no-games   disable all games
  ./tools/setup.sh --no-tetris --no-vault   per-feature selection
  ./tools/setup.sh --reset      re-enable everything
  ./tools/setup.sh --run        build + upload to device

Notes:
  * --no-* flags define the complete selection: whatever is not listed is
    re-enabled. Without any --no-* flag the current selection is kept
    (so "--run" or "-t clean" do not wipe a selection made in the menu).
  * Any other argument is forwarded to `pio run` as-is (e.g. -t clean).
  * Environment: PIO (pio binary, default "pio"), PIO_ENV (default "esp32dev").
EOF
}

to_lower() { printf '%s' "$1" | tr '[:upper:]' '[:lower:]'; }

display_name() { printf '%s' "${FEATURE_ALIASES[$1]%%,*}"; }

resolve_feature() {
    local want idx a
    local -a als
    want="$(to_lower "$1")"
    for idx in "${!FEATURE_NAMES[@]}"; do
        IFS=',' read -ra als <<< "${FEATURE_ALIASES[$idx]}"
        for a in "${als[@]}"; do
            if [[ "$a" == "$want" ]]; then RESOLVED=$idx; return 0; fi
        done
        if [[ "$(to_lower "${FEATURE_NAMES[$idx]//_/-}")" == "${want//_/-}" ]]; then
            RESOLVED=$idx
            return 0
        fi
    done
    return 1
}

is_disabled() {
    [[ -f "$OVERRIDE_HEADER" ]] && grep -qE "^#define YANCHY_FEATURE_$1 0$" "$OVERRIDE_HEADER"
}

load_current_state() {
    local i
    for i in "${!FEATURE_NAMES[@]}"; do
        if is_disabled "${FEATURE_NAMES[$i]}"; then OFF[$i]=1; else OFF[$i]=0; fi
    done
}

feature_index() {
    local name="$1" i
    for i in "${!FEATURE_NAMES[@]}"; do
        if [[ "${FEATURE_NAMES[$i]}" == "$name" ]]; then RESOLVED=$i; return 0; fi
    done
    return 1
}

# Force each dependent feature off when its parent is off.
enforce_dependencies() {
    local dep child parent ci pi
    for dep in "${DEPENDENCIES[@]}"; do
        IFS=':' read -r child parent <<< "$dep"
        feature_index "$parent" || continue
        pi=$RESOLVED
        feature_index "$child" || continue
        ci=$RESOLVED
        if [[ "${OFF[$pi]}" == 1 ]]; then OFF[$ci]=1; fi
    done
}

all_enabled() {
    local i
    for ((i = 0; i < FEATURE_COUNT; i++)); do
        if [[ "${OFF[$i]}" == 1 ]]; then return 1; fi
    done
    return 0
}

all_games_enabled() {
    local i
    for i in "${GAME_IDX[@]}"; do
        if [[ "${OFF[$i]}" == 1 ]]; then return 1; fi
    done
    return 0
}

toggle_all_features() {
    local i target_off
    if all_enabled; then
        target_off=1
    else
        target_off=0
    fi
    for ((i = 0; i < FEATURE_COUNT; i++)); do
        OFF[$i]=$target_off
    done
}

toggle_all_games() {
    local i target_off
    if all_games_enabled; then
        target_off=1
    else
        target_off=0
    fi
    for i in "${GAME_IDX[@]}"; do
        OFF[$i]=$target_off
    done
}

write_override() {
    mkdir -p "$(dirname "$OVERRIDE_HEADER")"
    if [[ $# -eq 0 ]]; then
        rm -f "$OVERRIDE_HEADER"
        return 0
    fi
    local tmp s
    tmp="$(mktemp "$OVERRIDE_HEADER.XXXXXX")"
    {
        echo "// Auto-generated by tools/setup.sh -- do not edit."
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

apply_override() {
    enforce_dependencies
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

# ------------------------------------------------------------- TUI menu ---

read_key() {
    local key="" seq1="" seq2="" trash=""
    if ! IFS= read -rsn1 key </dev/tty; then
        printf 'ESC'
        return 0
    fi
    case "$key" in
        $'\x1b')
            if IFS= read -rsn1 -t 0.05 seq1 </dev/tty && [[ "$seq1" == "[" || "$seq1" == "O" ]]; then
                if IFS= read -rsn1 -t 0.05 seq2 </dev/tty; then
                    while IFS= read -rsn1 -t 0.01 trash </dev/tty; do :; done
                    case "$seq2" in
                        A) printf 'UP'; return 0 ;;
                        B) printf 'DOWN'; return 0 ;;
                    esac
                fi
            fi
            printf 'ESC'
            ;;
        ' '|x|X|$'\t')
            printf 'SPACE'
            ;;
        a|A)
            printf 'ALL'
            ;;
        g|G)
            printf 'GAMES'
            ;;
        ''|$'\r'|$'\n')
            printf 'ENTER'
            ;;
        k|K)
            printf 'UP'
            ;;
        j|J)
            printf 'DOWN'
            ;;
        *)
            printf 'OTHER'
            ;;
    esac
}

tui_banner() {
    printf '%s%s%s%s%s\n' "$CLEAR_SCREEN" "$FG_ORANGE" "$BOLD" "$(print_banner)" "$ANSI_RESET" >/dev/tty
    printf '\n  %s%s%sYanchy feature selection%s\n' "$FG_WHITE" "$BOLD" "$UNDERLINE" "$ANSI_RESET" >/dev/tty
}

menu_height() {
    local rows h
    rows="$(tput lines 2>/dev/null || echo 24)"
    h=$((rows - 11))
    if (( h > FEATURE_COUNT )); then h=$FEATURE_COUNT; fi
    if (( h < 5 )); then h=5; fi
    echo "$h"
}

# Checkbox list: ticked = enabled. Returns 1 if cancelled.
pick_features() {
    local cursor=0 top=0 height i idx box pointer color label key frame
    local render_lines first_draw=1
    height="$(menu_height)"
    render_lines=$((height + 2))

    printf '%s' "$CURSOR_HIDE" >/dev/tty

    while true; do
        if (( cursor < top )); then top=$cursor; fi
        if (( cursor >= top + height )); then top=$((cursor - height + 1)); fi

        frame=""
        if (( first_draw == 0 )); then
            frame+=$'\033['"${render_lines}A"
        fi
        first_draw=0

        for ((i = 0; i < height; i++)); do
            idx=$((top + i))
            if (( idx < FEATURE_COUNT )); then
                if [[ "${OFF[$idx]}" != 1 ]]; then
                    box="▣"
                else
                    box="□"
                fi

                if (( idx == cursor )); then
                    pointer=">"
                    color="$FG_ORANGE"
                elif [[ "${OFF[$idx]}" != 1 ]]; then
                    pointer=" "
                    color="$FG_WHITE"
                else
                    pointer=" "
                    color="$FG_GREY"
                fi

                label="$(printf '%-12s %s' "$(display_name "$idx")" "${DESCRIPTIONS[$idx]}")"
                frame+=$'\r'"${color}${pointer} ${box} ${label}${ANSI_RESET}"$'\033[K\n'
            else
                frame+=$'\r\033[K\n'
            fi
        done

        frame+=$'\r\033[K\n'
        frame+=$'\r'"${FG_GREY}↑/↓ navigate · space/x toggle · a all · g games · enter confirm · esc cancel${ANSI_RESET}"$'\033[K\n'

        printf '%s' "$frame" >/dev/tty

        key="$(read_key)"
        case "$key" in
            UP)
                if (( cursor > 0 )); then ((cursor--)); fi
                ;;
            DOWN)
                if (( cursor + 1 < FEATURE_COUNT )); then ((cursor++)); fi
                ;;
            SPACE)
                if [[ "${OFF[$cursor]}" == 1 ]]; then
                    OFF[$cursor]=0
                else
                    OFF[$cursor]=1
                fi
                enforce_dependencies
                ;;
            ALL)
                toggle_all_features
                ;;
            GAMES)
                toggle_all_games
                ;;
            ENTER)
                printf '%s' "$CURSOR_SHOW" >/dev/tty
                return 0
                ;;
            ESC)
                printf '%s' "$CURSOR_SHOW" >/dev/tty
                return 1
                ;;
        esac
    done
}

# Single-choice selector: draws UI on /dev/tty, prints chosen label on stdout.
pick_single() {
    local header="$1"
    shift
    local -a options=("$@")
    local count=${#options[@]}
    local cursor=0 i pointer color key frame first_draw=1

    printf '\n%s%s%s%s\n\n' "$CURSOR_HIDE" "$FG_GREY" "$header" "$ANSI_RESET" >/dev/tty

    while true; do
        frame=""
        if (( first_draw == 0 )); then
            frame+=$'\033['"${count}A"
        fi
        first_draw=0

        for ((i = 0; i < count; i++)); do
            if (( i == cursor )); then
                pointer=">"
                color="$FG_ORANGE"
            else
                pointer=" "
                color="$FG_GREY"
            fi
            frame+=$'\r'"${color}${pointer} ${options[$i]}${ANSI_RESET}"$'\033[K\n'
        done

        printf '%s' "$frame" >/dev/tty

        key="$(read_key)"
        case "$key" in
            UP)
                if (( cursor > 0 )); then ((cursor--)); fi
                ;;
            DOWN)
                if (( cursor + 1 < count )); then ((cursor++)); fi
                ;;
            ENTER)
                printf '%s' "$CURSOR_SHOW" >/dev/tty
                printf '%s' "${options[$cursor]}"
                return 0
                ;;
            ESC)
                printf '%s' "$CURSOR_SHOW" >/dev/tty
                return 1
                ;;
        esac
    done
}

ask_action() {
    local action
    action="$(pick_single "Next step" "Save only" "Build" "Upload to device" "Clean + build")" || return 0
    case "$action" in
        "Build")            run_pio run ;;
        "Upload to device") run_pio run --target upload -e "$PIO_ENV" ;;
        "Clean + build")    run_pio run -t clean && run_pio run ;;
        *)                  return 0 ;;
    esac
}

interactive_mode() {
    load_current_state

    tui_banner
    printf '\n' >/dev/tty

    pick_features || { echo "Cancelled, nothing saved."; return 0; }

    apply_override
    printf '\n' >/dev/tty
    print_summary
    ask_action
}

# ------------------------------------------------------------- CLI parsing --

PIO_ARGS=()
INTERACTIVE=0
CLI_RESET=0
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
            CLI_RESET=1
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
            PIO_ARGS+=("$1")
            ;;
    esac
    shift
done

if [[ $ORIGINAL_ARGC -eq 0 || $INTERACTIVE -eq 1 ]]; then
    [[ -t 0 && -t 1 ]] || die "Interactive mode needs a terminal (use --list or --no-* instead)."
    interactive_mode
    exit 0
fi

if (( SELECTION_GIVEN )); then
    apply_override
elif (( CLI_RESET )); then
    write_override
    echo "All features re-enabled (override header removed)."
    if (( ${#PIO_ARGS[@]} == 0 )); then exit 0; fi
else
    load_current_state
fi

print_summary

require_pio
cd "$PROJECT_DIR"
exec "$PIO_BIN" run "${PIO_ARGS[@]+"${PIO_ARGS[@]}"}"
