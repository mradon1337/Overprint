#!/bin/bash
# Scripts/package_check.sh <package folder>/Windows <project copy that was cooked> [stamp file]: fails loudly when the package lacks
# something the game needs: the program, the containers, the engine's map and shapes, or any asset of Content/ that git tracks.
WIN=$1; SRC=$2; STAMP=$3; BAD=0
miss() { echo "PACKAGE MISSING: $*"; BAD=1; }
EXE=Overprint/Binaries/Win64/Overprint.exe; [ -s "$WIN/$EXE" ] || EXE=Overprint/Binaries/Win64/Overprint-Win64-Shipping.exe
for f in Overprint.exe $EXE Overprint/Content/Paks/Overprint-Windows.pak \
  Overprint/Content/Paks/Overprint-Windows.ucas Overprint/Content/Paks/Overprint-Windows.utoc Overprint/Content/Paks/global.ucas Overprint/Content/Paks/global.utoc; do
  if [ ! -s "$WIN/$f" ]; then miss "$f"
  elif [ -n "$STAMP" ] && [ "${f##*.}" != exe ] && [ ! "$WIN/$f" -nt "$STAMP" ]; then miss "$f (older than this build: left over from an earlier one)"; fi
done
T=$(mktemp -d); trap 'rm -r "$T"' EXIT
"/d/UE_5.9/Engine/Binaries/Win64/UnrealPak.exe" "$(cygpath -w "$WIN/Overprint/Content/Paks/Overprint-Windows.utoc")" -List > "$T/list" 2>&1
grep -oE '"[^"]+\.(uasset|umap)"' "$T/list" | tr -d '"' | tr 'A-Z' 'a-z' | sort -u > "$T/cooked"
# assets of the game by name (the case in the container may differ from the case on disk)
git -C "$SRC" ls-files 'Content/*.uasset' 'Content/*.umap' | tr 'A-Z' 'a-z' | sed 's|^|../../../overprint/|' | sort -u > "$T/want"
printf '../../../engine/content/%s\n' maps/entry.umap basicshapes/cube.uasset basicshapes/sphere.uasset basicshapes/cylinder.uasset enginefonts/roboto.uasset >> "$T/want"
sort -u -o "$T/want" "$T/want"
[ $(wc -l < "$T/want") -gt 5 ] || miss "the list of tracked assets of $SRC is empty"
comm -23 "$T/want" "$T/cooked" > "$T/gone"
if [ -s "$T/gone" ]; then miss "$(wc -l < "$T/gone") assets are not in the package:"; head -20 "$T/gone"; fi
[ $BAD = 0 ] && echo "package check: ok ($(wc -l < "$T/want") assets)"
exit $BAD
