#!/usr/bin/env bash
#
#   ██  ██ ▄▄▄  ▄▄  ▄▄  ▄▄▄▄ ▄▄ ▄▄ ▄▄ ▄▄
#    ▀██▀ ██▀██ ███▄██ ██▀▀▀ ██▄██ ▀███▀
#     ██  ██▀██ ██ ▀██ ▀████ ██ ██   █
#
# Resource generator for Yanchy.
# Converts fonts (TTF) and images (PNG) found under resources/ into the
# generated header src/resources.h (gitignored, never edit it by hand).
#
# Run with --help for usage.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
RES_DIR="$PROJECT_DIR/resources"
OUT_HEADER="$PROJECT_DIR/src/resources.h"
# Versioned override listing the Latin-1 fonts (one path per line, relative to
# resources/fonts/). Created/edited by the interactive picker; hand-editable.
# When absent, the built-in EXT_FONTS defaults below are used.
EXT_FONT_FILE="$RES_DIR/ext_fonts.txt"

# Overridable from the environment: IM=magick FONTCONVERT=/path/to/fontconvert
IM_BIN="${IM:-magick}"
FONTCONVERT="${FONTCONVERT:-$PROJECT_DIR/.pio/libdeps/esp32dev/Adafruit GFX Library/fontconvert/fontconvert}"

# ANSI colours (same palette as tools/setup.sh)
readonly FG_ORANGE=$'\033[38;5;208m'
readonly FG_WHITE=$'\033[38;5;255m'
readonly FG_GREY=$'\033[38;5;250m'
readonly FG_GREEN=$'\033[38;5;84m'
readonly FG_RED=$'\033[38;5;203m'
readonly BOLD=$'\033[1m'
readonly ANSI_RESET=$'\033[0m'
readonly CURSOR_HIDE=$'\033[?25l'
readonly CURSOR_SHOW=$'\033[?25h'

# Restore the cursor on a best-effort basis. Ignore environments where
# /dev/tty is unavailable (piped / CI runs) so non-interactive modes stay quiet.
cleanup_terminal() {
    ( printf '%s%s' "$CURSOR_SHOW" "$ANSI_RESET" >/dev/tty ) 2>/dev/null || true
}
trap cleanup_terminal EXIT INT TERM

# Fonts extended to Latin-1 (0x20-0xFF) so accents / cedilla render in the
# Notes / Vault text renderer. Every other font keeps the default ASCII range
# (0x20-0x7E) to save flash. Paths are relative to resources/fonts/.
EXT_FONTS=(
    "8/Roboto_Condensed_Regular.ttf"
    "8/Roboto_Condensed_ExtraBold.ttf"
    "8/Roboto_Condensed_Italic.ttf"
    "8/Roboto_Condensed_ExtraBoldItalic.ttf"
    "8/Roboto_Condensed_Medium.ttf"
    "10/Roboto_Condensed_Bold.ttf"
    "12/Roboto_Condensed_Bold.ttf"
)

# Load the override file into EXT_FONTS when present (even if empty, meaning
# "no font extended"). Otherwise the built-in defaults above are kept.
load_ext_fonts() {
    [[ -f "$EXT_FONT_FILE" ]] || return 0
    EXT_FONTS=()
    local line
    while IFS= read -r line || [[ -n "$line" ]]; do
        line="${line%%#*}"
        line="${line#"${line%%[![:space:]]*}"}"
        line="${line%"${line##*[![:space:]]}"}"
        [[ -z "$line" ]] && continue
        EXT_FONTS+=("$line")
    done < "$EXT_FONT_FILE"
}

# --------------------------------------------------------------- helpers ---

die() { printf '%sError: %s%s\n' "$FG_RED" "$*" "$ANSI_RESET" >&2; exit 1; }
info() { printf '%s%s%s\n' "$FG_GREY" "$*" "$ANSI_RESET"; }
ok() { printf '%s  %s%s\n' "$FG_GREEN" "$*" "$ANSI_RESET"; }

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

Resource generator for Yanchy.

Scans resources/fonts/ (TTF, one sub-directory per pixel size) and
resources/images/ (PNG, recursive) and regenerates src/resources.h.
Private sub-directories (resources/fonts/private/, resources/images/private/)
are included when present. The header is written atomically: a temporary file
is built first and moved into place only on success.

Usage:
  ./tools/resources.sh              interactive menu (or generate everything if no TTY)
  ./tools/resources.sh -i           force the interactive menu
  ./tools/resources.sh --fonts      generate fonts only
  ./tools/resources.sh --images     generate images only
  ./tools/resources.sh --list       list discovered assets + symbol names (dry run)
  ./tools/resources.sh --check      verify src/resources.h is up to date (no write)
  ./tools/resources.sh --help       this help

Exit codes:
  0  success (or up to date with --check)
  1  failure, or outdated header with --check

Notes:
  * Requires ImageMagick (magick), xxd, and a C compiler to build fontconvert.
  * fontconvert is built on demand from .pio/libdeps/.../Adafruit GFX Library;
    run 'pio run' once first if PlatformIO dependencies are missing.
  * Latin-1 vs ascii per font: the interactive menu has "Choose Latin-1 fonts"
    (checkbox picker). The selection is stored in resources/ext_fonts.txt (one
    path per line, relative to resources/fonts/); that file overrides the built-in
    defaults and is hand-editable. --list marks each font [Latin-1] or [ascii].
  * Environment: IM (ImageMagick binary, default "magick"),
    FONTCONVERT (fontconvert binary path).
EOF
}

# ------------------------------------------------------- dependency checks --

check_dependencies() {
    command -v "$IM_BIN" >/dev/null 2>&1 || die "'$IM_BIN' not found. Install ImageMagick or set IM=/path/to/magick."
    command -v identify >/dev/null 2>&1 || die "'identify' not found (ImageMagick)."
    command -v xxd >/dev/null 2>&1 || die "'xxd' not found."
    command -v cc >/dev/null 2>&1 || command -v gcc >/dev/null 2>&1 || die "No C compiler found (cc/gcc) to build fontconvert."
}

ensure_fontconvert() {
    if [[ -x "$FONTCONVERT" ]]; then
        return 0
    fi
    local fc_dir
    fc_dir="$(dirname "$FONTCONVERT")"
    if [[ ! -d "$fc_dir" ]]; then
        die "fontconvert source not found at '$fc_dir'. Run 'pio run' once to install PlatformIO dependencies, or set FONTCONVERT=/path/to/fontconvert."
    fi
    info "Building fontconvert in $fc_dir ..."
    ( cd "$fc_dir" && make -j"$(nproc)" ) >/dev/null 2>&1 || die "Failed to build fontconvert in '$fc_dir'."
    [[ -x "$FONTCONVERT" ]] || die "fontconvert still missing after build."
    ok "fontconvert built."
}

# ---------------------------------------------------------- asset discovery --

# Print one asset per line: "<absolute path>\t<symbol base>"
# Size sub-directories are visited in numeric order (6, 8, 10, ... 64).
discover_fonts() {
    local dir base sub f
    # One level of size directories under resources/fonts/ (plus private/).
    for dir in "$RES_DIR/fonts" "$RES_DIR/fonts/private"; do
        [[ -d "$dir" ]] || continue
        # "size<TAB>path" pairs, sorted numerically by size.
        while IFS=$'\t' read -r base sub; do
            [[ "$base" == *.sh || "$base" == *.h ]] && continue
            while IFS= read -r -d '' f; do
                local name sym
                name="$(basename "$f")"
                name="${name%.ttf}"
                sym="${name^^}_${base}"
                printf '%s\t%s\n' "$f" "$sym"
            done < <(find "$sub" -maxdepth 1 -name '*.ttf' -print0 | sort -z)
        done < <(
            find "$dir" -mindepth 1 -maxdepth 1 -type d -print0 \
                | while IFS= read -r -d '' d; do printf '%s\t%s\n' "${d##*/}" "$d"; done \
                | sort -t$'\t' -k1,1n
        )
    done
}

discover_images() {
    local f name sym
    while IFS= read -r -d '' f; do
        name="$(basename "$f")"
        name="${name%.png}"
        [[ "$name" == "eink-2color" ]] && continue   # dithering palette, not a resource
        sym="${name^^}_IMAGE"
        printf '%s\t%s\n' "$f" "$sym"
    done < <(find "$RES_DIR/images" -name '*.png' ! -name '*.sh' ! -name '*.h' ! -name '*.txt' -print0 | sort -z)
}

is_ext_font() {
    local rel="$1" ef
    for ef in "${EXT_FONTS[@]}"; do
        [[ "$rel" == "$ef" ]] && return 0
    done
    return 1
}

# ------------------------------------------------------------- generation ---

# Build the whole header into $1 (a temp file path).
generate_header() {
    local tmp="$1"
    local do_fonts="$2" do_images="$3"

    {
        printf '#ifndef YANCHY_RESOURCES_H\n'
        printf '#define YANCHY_RESOURCES_H\n'
        printf '\nnamespace resources {\n\n'
    } > "$tmp"

    if [[ "$do_images" == 1 ]]; then
        local f sym w h
        while IFS=$'\t' read -r f sym; do
            w="$(identify -ping -format '%w' "$f")"
            h="$(identify -ping -format '%h' "$f")"
            printf '#define %s_WIDTH %s\n' "$sym" "$w" >> "$tmp"
            printf '#define %s_HEIGHT %s\n' "$sym" "$h" >> "$tmp"
            printf '\n' >> "$tmp"
            "$IM_BIN" "$f" -monochrome -threshold 50% -negate -depth 1 gray:- \
                | xxd -i -n "$sym" \
                | sed 's/unsigned/const unsigned/g' | sed '/_len = /d' >> "$tmp"
            printf '\n' >> "$tmp"
        done < <(discover_images)
    fi

    if [[ "$do_fonts" == 1 ]]; then
        local f sym rel extra
        while IFS=$'\t' read -r f sym; do
            rel="${f#"$RES_DIR/fonts/"}"
            extra=""
            if is_ext_font "$rel"; then
                extra="32 255"
            fi
            # shellcheck disable=SC2086
            "$FONTCONVERT" "$f" "$(basename "$(dirname "$f")")" $extra \
                | sed 's/\w*Bitmaps/'"${sym}"'_BITMAPS/' \
                | sed 's/\w*Glyphs/'"${sym}"'_GLYPHS/' \
                | sed 's/GFXfont \w*/GFXfont '"${sym}"'/' \
                | grep -v '// Approx.*' \
                | sed 's/PROGMEM //' >> "$tmp"
        done < <(discover_fonts)
    fi

    {
        printf '};\n\n'
        printf '#endif //YANCHY_RESOURCES_H\n'
    } >> "$tmp"
}

# ----------------------------------------------------------------- actions ---

list_assets() {
    local f sym rel count=0 ext_count=0
    printf '%sFonts:%s\n' "$FG_WHITE" "$ANSI_RESET"
    while IFS=$'\t' read -r f sym; do
        rel="${f#"$RES_DIR/fonts/"}"
        if is_ext_font "$rel"; then
            printf '  %-46s -> %s  %s[Latin-1]%s\n' "${f#"$RES_DIR/"}" "$sym" "$FG_GREEN" "$ANSI_RESET"
            ext_count=$((ext_count + 1))
        else
            printf '  %-46s -> %s  %s[ascii]%s\n' "${f#"$RES_DIR/"}" "$sym" "$FG_GREY" "$ANSI_RESET"
        fi
        count=$((count + 1))
    done < <(discover_fonts)
    info "  ($count font(s), $ext_count extended to Latin-1)"
    printf '\n%sImages:%s\n' "$FG_WHITE" "$ANSI_RESET"
    count=0
    while IFS=$'\t' read -r f sym; do
        printf '  %-46s -> %s\n' "${f#"$RES_DIR/"}" "$sym"
        count=$((count + 1))
    done < <(discover_images)
    info "  ($count image(s))"
}

check_up_to_date() {
    ensure_fontconvert
    local tmp
    tmp="$(mktemp "${OUT_HEADER}.XXXXXX")"
    trap 'rm -f "$tmp"' RETURN
    generate_header "$tmp" 1 1
    if cmp -s "$tmp" "$OUT_HEADER"; then
        ok "src/resources.h is up to date."
        return 0
    fi
    printf '%ssrc/resources.h is OUTDATED (run ./tools/resources.sh).%s\n' "$FG_RED" "$ANSI_RESET" >&2
    return 1
}

do_generate() {
    local do_fonts="$1" do_images="$2"
    check_dependencies
    if [[ "$do_fonts" == 1 ]]; then
        ensure_fontconvert
    fi

    local tmp
    tmp="$(mktemp "${OUT_HEADER}.XXXXXX")"
    trap 'rm -f "$tmp"' EXIT

    local start=$SECONDS
    generate_header "$tmp" "$do_fonts" "$do_images"

    local n_fonts=0 n_images=0
    if [[ "$do_fonts" == 1 ]]; then
        while IFS=$'\t' read -r _; do n_fonts=$((n_fonts + 1)); done < <(discover_fonts)
    fi
    if [[ "$do_images" == 1 ]]; then
        while IFS=$'\t' read -r _; do n_images=$((n_images + 1)); done < <(discover_images)
    fi

    mv "$tmp" "$OUT_HEADER"
    trap - EXIT

    local size
    size="$(wc -c < "$OUT_HEADER")"
    printf '\n'
    ok "Generated src/resources.h"
    info "  fonts:  $n_fonts"
    info "  images: $n_images"
    info "  size:   ${size} bytes"
    info "  time:   $((SECONDS - start))s"
}

# ------------------------------------------------------------ interactive ---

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
        n|N)
            printf 'NONE'
            ;;
        ''|$'\r'|$'\n')
            printf 'ENTER'
            ;;
        k|K) printf 'UP' ;;
        j|J) printf 'DOWN' ;;
        *) printf 'OTHER' ;;
    esac
}

# Single-choice selector: draws UI on /dev/tty, prints chosen label on stdout.
# Returns 1 if cancelled (esc).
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
            UP)   if (( cursor > 0 )); then ((cursor--)); fi ;;
            DOWN) if (( cursor + 1 < count )); then ((cursor++)); fi ;;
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

menu_height() {
    local rows h cap="$1"
    rows="$(tput lines 2>/dev/null || echo 24)"
    h=$((rows - 11))
    if (( h > cap )); then h=$cap; fi
    if (( h < 5 )); then h=5; fi
    echo "$h"
}

# Checkbox picker over the discovered fonts: ▣ = Latin-1, □ = ascii.
# Toggles FONT_EXT[] in place; returns 1 if cancelled (esc).
pick_fonts() {
    local cursor=0 top=0 height i idx box pcolor lcolor pointer key frame
    local render_lines first_draw=1
    height="$(menu_height "$FONT_COUNT")"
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
            if (( idx < FONT_COUNT )); then
                if (( FONT_EXT[idx] == 1 )); then
                    box="▣"; lcolor="$FG_GREEN"
                else
                    box="□"; lcolor="$FG_GREY"
                fi
                if (( idx == cursor )); then
                    pointer=">"; pcolor="$FG_ORANGE"
                else
                    pointer=" "; pcolor="$FG_WHITE"
                fi
                frame+=$'\r'"${pcolor}${pointer} ${lcolor}${box}${ANSI_RESET} ${pcolor}${FONT_REL[$idx]}${ANSI_RESET}"$'\033[K\n'
            else
                frame+=$'\r\033[K\n'
            fi
        done

        frame+=$'\r\033[K\n'
        frame+=$'\r'"${FG_GREY}↑/↓ navigate · space/x toggle · a all · n none · enter save · esc cancel${ANSI_RESET}"$'\033[K\n'

        printf '%s' "$frame" >/dev/tty

        key="$(read_key)"
        case "$key" in
            UP)   if (( cursor > 0 )); then ((cursor--)); fi ;;
            DOWN) if (( cursor + 1 < FONT_COUNT )); then ((cursor++)); fi ;;
            SPACE)
                if (( FONT_EXT[cursor] == 1 )); then FONT_EXT[cursor]=0; else FONT_EXT[cursor]=1; fi
                ;;
            ALL)  for ((i = 0; i < FONT_COUNT; i++)); do FONT_EXT[i]=1; done ;;
            NONE) for ((i = 0; i < FONT_COUNT; i++)); do FONT_EXT[i]=0; done ;;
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

# Interactive Latin-1 selection: pick fonts, save to resources/ext_fonts.txt,
# then regenerate the header so the choice takes effect.
choose_ext_fonts() {
    FONT_REL=(); FONT_EXT=(); FONT_COUNT=0
    local f sym rel
    while IFS=$'\t' read -r f sym; do
        rel="${f#"$RES_DIR/fonts/"}"
        FONT_REL+=("$rel")
        if is_ext_font "$rel"; then FONT_EXT+=(1); else FONT_EXT+=(0); fi
        FONT_COUNT=$((FONT_COUNT + 1))
    done < <(discover_fonts)

    if (( FONT_COUNT == 0 )); then
        info "No fonts found under resources/fonts/."; return 0
    fi

    pick_fonts || { info "Cancelled, selection unchanged."; return 0; }

    local tmp i n=0
    tmp="$(mktemp "${EXT_FONT_FILE}.XXXXXX")"
    {
        printf '# Latin-1 (0x20-0xFF) fonts for Yanchy resources.\n'
        printf '# One path per line, relative to resources/fonts/.\n'
        printf '# Managed by ./tools/resources.sh (interactive); hand-editable.\n'
        for ((i = 0; i < FONT_COUNT; i++)); do
            (( FONT_EXT[i] == 1 )) && printf '%s\n' "${FONT_REL[$i]}"
        done
    } > "$tmp"
    mv "$tmp" "$EXT_FONT_FILE"

    load_ext_fonts
    for ((i = 0; i < FONT_COUNT; i++)); do (( FONT_EXT[i] == 1 )) && n=$((n + 1)); done
    ok "Saved $n Latin-1 font(s) to resources/ext_fonts.txt"

    do_generate 1 1
}

interactive_mode() {
    [[ -t 0 && -t 1 ]] || die "Interactive mode needs a terminal (use --fonts/--images/--list/--check instead)."

    printf '%s%s%s%s\n' "$FG_ORANGE" "$BOLD" "$(print_banner)" "$ANSI_RESET" >/dev/tty
    printf '\n  %sResource generation%s\n\n' "$FG_WHITE" "$ANSI_RESET" >/dev/tty

    local choice
    choice="$(pick_single "What to do?" \
        "Generate everything (fonts + images)" \
        "Fonts only" \
        "Images only" \
        "Choose Latin-1 fonts" \
        "List assets (dry run)" \
        "Check if header is up to date")" || { info "Cancelled."; return 0; }

    case "$choice" in
        "Generate everything (fonts + images)") do_generate 1 1 ;;
        "Fonts only")                           do_generate 1 0 ;;
        "Images only")                          do_generate 0 1 ;;
        "Choose Latin-1 fonts")                 choose_ext_fonts ;;
        "List assets (dry run)")                list_assets ;;
        "Check if header is up to date")        check_up_to_date ;;
    esac
}

# ------------------------------------------------------------- CLI parsing --

DO_FONTS=1
DO_IMAGES=1
MODE="generate"
INTERACTIVE=0
ORIGINAL_ARGC=$#

while [[ $# -gt 0 ]]; do
    case "$1" in
        -h|--help)
            usage
            exit 0
            ;;
        -i|--interactive)
            INTERACTIVE=1
            ;;
        --fonts)
            DO_FONTS=1; DO_IMAGES=0
            ;;
        --images)
            DO_FONTS=0; DO_IMAGES=1
            ;;
        --list)
            MODE="list"
            ;;
        --check)
            MODE="check"
            ;;
        *)
            die "Unknown option: $1 (see --help)"
            ;;
    esac
    shift
done

[[ -d "$RES_DIR" ]] || die "resources/ directory not found at '$RES_DIR'."

# Apply the versioned Latin-1 override (resources/ext_fonts.txt) when present.
load_ext_fonts

# No arguments and a terminal -> interactive menu (mirrors tools/setup.sh).
# No arguments without a terminal -> generate everything (script-friendly).
if (( ORIGINAL_ARGC == 0 )) && (( INTERACTIVE == 0 )); then
    if [[ -t 0 && -t 1 ]]; then
        interactive_mode
        exit 0
    fi
    MODE="generate"
fi

if (( INTERACTIVE == 1 )); then
    interactive_mode
    exit 0
fi

case "$MODE" in
    list)   list_assets ;;
    check)  check_up_to_date ;;
    generate)
        if [[ "$DO_FONTS" == 0 && "$DO_IMAGES" == 0 ]]; then
            die "Nothing to generate (use --fonts or --images)."
        fi
        do_generate "$DO_FONTS" "$DO_IMAGES"
        ;;
esac