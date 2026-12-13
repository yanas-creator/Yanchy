#!/usr/bin/env bash
set -euo pipefail

# --- Configuration ---
FONT_SRC="RobotoFlex-VariableFont_GRAD,XOPQ,XTRA,YOPQ,YTAS,YTDE,YTFI,YTLC,YTUC,opsz,slnt,wdth,wght.ttf"           # Police Roboto Flex variable
OUT_DIR="./fonts"             # Dossier PlatformIO


FONTCONVERT="../../.pio/libdeps/esp32dev/Adafruit GFX Library/fontconvert/fontconvert"

if [ -e "$FONTCONVERT" ]; then
    echo "fontconvert exists"
else
    echo "fontconvert does not exist, creating it..."
    cd ../../.pio/libdeps/esp32dev/Adafruit\ GFX\ Library/fontconvert/
    make -j$(nproc)
    cd ../../../../../resources/fonts/
    if [ ! -e "$FONTCONVERT" ]; then
        echo "Couldn't compile fontconvert, exiting"
        exit 1
    fi
fi

# --- Réglages communs ---
OPSZ=8      # Ouverture maximale des contreformes pour écran 200x200
WGHT=750    # Graisse marquée (bien lisible en 1-bit)
WDTH=95     # Largeur quasi normale pour garder une bonne assise
GRAD=100    # Renforce le contour sans élargir le caractère

# --- Vérifications ---
[[ -f "$FONT_SRC" ]] || { echo "Erreur : '$FONT_SRC' introuvable." >&2; exit 1; }
[[ -x "$FONTCONVERT" ]] || { echo "Erreur : '$FONTCONVERT' introuvable ou non exécutable." >&2; exit 1; }
command -v fonttools &> /dev/null || { echo "Erreur : 'fonttools' non installé." >&2; exit 1; }

mkdir -p "$OUT_DIR"

# Dossier temporaire unique supprimé automatiquement à la fin
TMP_DIR=$(mktemp -d)
trap 'rm -rf "$TMP_DIR"' EXIT

generate_variant() {
    local NAME="$1"
    local SIZE_PT="$2"
    local YTFI_VAL="$3"
    local YOPQ_VAL="$4"

    # Le nom du fichier .ttf définit le nom de la police dans le .h
    local CLEAN_TTF="$TMP_DIR/RobotoFlex_${NAME}.ttf"

    echo "Génération de RobotoFlex_${NAME} (${SIZE_PT}pt | YTFI=$YTFI_VAL | YOPQ=$YOPQ_VAL)..."
    fonttools varLib.instancer "$FONT_SRC" \
        YTFI="$YTFI_VAL" \
        YOPQ="$YOPQ_VAL" \
        opsz="$OPSZ" \
        wght="$WGHT" \
        wdth="$WDTH" \
        GRAD="$GRAD" \
        -o "$CLEAN_TTF"

    local OUT_FILE="$OUT_DIR/RobotoFlex_${NAME}_${SIZE_PT}pt.h"
    "$FONTCONVERT" "$CLEAN_TTF" "$SIZE_PT" 48 57 > "$OUT_FILE"
    echo " -> $OUT_FILE"
}

# 1. Police haute (~78 px de haut)
generate_variant "Normal" 42 788 90

# 2. Police condensée en hauteur (~40 px de haut)
generate_variant "Compact" 32 560 45

echo "Terminé ! Les 2 polices propres sont prêtes dans '$OUT_DIR'."
