#!/bin/bash
# Scripts/fxs.sh <scene> [cols] [out]: contact sheet of every picture of a scene (Saved/Shots/fx_<scene>_*.png)
cd /d/Overprint/Saved/Wk_mapa/Saved/Shots
N=$(ls fx_$1_*.png | sed 's/\.png//' | tr '\n' ',' | sed 's/,$//')
powershell -NoProfile -File ../../Scripts/fxsheet.ps1 -NamesCsv "$N" -Cols ${2:-3} -Out ${3:-s_$1.png}
