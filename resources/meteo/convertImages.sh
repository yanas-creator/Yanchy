#!/bin/bash

for f in $(find . -name '*.png');
do
    if [[ $f == *".sh"* ]] || [[ $f == *".h"* ]] || [[ $f == "eink-2color.png" ]] || [[ $f == *".txt"* ]]; then
        continue
    fi

    if [ ! -f "$f" ]; then
        continue
    fi

    echo "Processing $f"

    baseFilename="$(basename -- $f)"
    filename="${baseFilename%.*}"
    fne="${filename^^}_IMAGE"

    identify -ping -format '#define '${fne}'_WIDTH %w' $f >> ../meteo_resources.h
    echo -e '' >> ../meteo_resources.h

    identify -ping -format '#define '${fne}'_HEIGHT %h' $f >> ../meteo_resources.h
    echo -e '\n' >> ../meteo_resources.h
    #convert $f -dither FloydSteinberg -define dither:diffusion-amount=90% -remap eink_2color.png -negate -depth 1 gray:- | xxd -i -n $fne | sed 's/unsigned/const unsigned/g' | sed '/_len = /d' >> ../resources.h
    magick $f -monochrome -threshold 50% -negate -depth 1 gray:- | xxd -i -n $fne | sed 's/unsigned/const unsigned/g' | sed '/_len = /d' >> ../meteo_resources.h
    echo -e '' >> ../meteo_resources.h

done
