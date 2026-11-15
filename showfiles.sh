#!/bin/sh

find "src" -type f \( -name "*.cpp" -o -name "*.c" -o -name "*.h" \) \
   | while read -r FILE; do
  echo "-=-=-=-[ $FILE ]-=-=-=-"
  cat "$FILE"
  echo                       # Ligne vide pour séparer les fichiers
done

