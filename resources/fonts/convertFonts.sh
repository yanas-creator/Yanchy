#!/bin/bash

fontconvert="../../.pio/libdeps/esp32dev/Adafruit GFX Library/fontconvert/fontconvert"
if [ -e "$fontconvert" ]; then
    echo "fontconvert exists"
else
    echo "fontconvert does not exist, creating it..."
    cd ../../.pio/libdeps/esp32dev/Adafruit\ GFX\ Library/fontconvert/
    make -j$(nproc)
    cd ../../../../../resources/fonts/
    if [ ! -e "$fontconvert" ]; then
        echo "Couldn't compile fontconvert, exiting"
        exit 1
    fi
fi

for d in *
do
    if [[ $d == *".sh"* ]] || [[ $d == *".h"* ]] || [[ $d == "private" ]]; then
        continue
    fi

    if [ -f "$d" ]; then
        continue
    fi

    echo "Processing directory $d"
    for f in "$d"/*
    do
        if [[ $f != *".ttf"* ]]; then
            continue
        fi
        echo "Processing file $f"
        baseFilename="$(basename -- $f)"
        filename="${baseFilename%.*}"
        filenameUpper="${filename^^}"
        # Fonts actually used by the Notes / Vault text renderer: extend ONLY
        # those to Latin-1 (0x20-0xFF) so accents / cedilla render. Every other
        # font keeps the default ASCII range (0x20-0x7E) to save flash.
        ext_fonts=(
            "8/Roboto_Condensed_Regular.ttf"
            "8/Roboto_Condensed_ExtraBold.ttf"
            "8/Roboto_Condensed_Italic.ttf"
            "8/Roboto_Condensed_ExtraBoldItalic.ttf"
            "8/Roboto_Condensed_Medium.ttf"
            "10/Roboto_Condensed_Bold.ttf"
            "12/Roboto_Condensed_Bold.ttf"
        )
        extra=""
        for ef in "${ext_fonts[@]}"; do
            if [[ $f == "$ef" ]]; then
                extra="32 255"
                break
            fi
        done
        ./"$fontconvert" $f $d $extra | sed 's/\w*Bitmaps/'${filenameUpper}'_'${d}'_BITMAPS/' | sed 's/\w*Glyphs/'${filenameUpper}'_'${d}'_GLYPHS/' | sed 's/GFXfont \w*/GFXfont '${filenameUpper}'_'${d}'/' | grep -v '// Approx.*' | sed 's/PROGMEM //' >> ../resources.h
    done
done
