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
  ./tools/resources.sh              generate everything (fonts + images)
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
discover_fonts() {
    local dir sub f
    # One level of size directories under resources/fonts/ (plus private/).
    for dir in "$RES_DIR/fonts" "$RES_DIR/fonts/private"; do
        [[ -d "$dir" ]] || continue
        for sub in "$dir"/*/; do
            [[ -d "$sub" ]] || continue
            sub="${sub%/}"
            local base
            base="$(basename "$sub")"
            [[ "$base" == *.sh || "$base" == *.h ]] && continue
            while IFS= read -r -d '' f; do
                local name sym
                name="$(basename "$f")"
                name="${name%.ttf}"
                sym="${name^^}_${base}"
                printf '%s\t%s\n' "$f" "$sym"
            done < <(find "$sub" -maxdepth 1 -name '*.ttf' -print0 | sort -z)
        done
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
    local f sym count=0
    printf '%sFonts:%s\n' "$FG_WHITE" "$ANSI_RESET"
    while IFS=$'\t' read -r f sym; do
        printf '  %-45s -> %s\n' "${f#"$RES_DIR/"}" "$sym"
        count=$((count + 1))
    done < <(discover_fonts)
    info "  ($count font(s))"
    printf '\n%sImages:%s\n' "$FG_WHITE" "$ANSI_RESET"
    count=0
    while IFS=$'\t' read -r f sym; do
        printf '  %-45s -> %s\n' "${f#"$RES_DIR/"}" "$sym"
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

# ------------------------------------------------------------- CLI parsing --

DO_FONTS=1
DO_IMAGES=1
MODE="generate"

while [[ $# -gt 0 ]]; do
    case "$1" in
        -h|--help)
            usage
            exit 0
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