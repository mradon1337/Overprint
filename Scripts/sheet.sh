#!/bin/bash
# bash Scripts/sheet.sh <tag> <out.png> <name-part> <name-part> ...   (contact sheet of Saved/Tour/<tag>/tour_*<name-part>*.png, 960 px wide cells)
cd "$(dirname "$0")/../Saved"; T=$1; O=$2; shift 2; L=""
for n in "$@"; do f=$(ls Tour/$T/*${n}*.png | head -1); L="$L,$f"; done
powershell -NoProfile -File ../Scripts/sheetwk.ps1 -Out $O -W 960 -Files "${L#,}"
