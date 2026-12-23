#!/bin/bash
# Scripts/pktest.sh <ref> <out dir> <tag> [game args]: packages a branch into its own folder, plays one bot match, collects the pictures.
cd "$(dirname "$0")/.."; ROOT=$(pwd -W); REF_=$1; O=$2; T=$3
[ -n "$T" ] || { echo "usage: Scripts/pktest.sh <ref> <out dir> <tag> [game args]"; exit 2; }
if ! REF=$REF_ OUT=$O bash Scripts/package.sh > Saved/pk_$T.txt 2>&1; then
  grep -E "error|BUILD|Error:|MISSING" Saved/pk_$T.txt | sort -u | tail -12 | cut -c1-250; echo "NIE ZBUDOWANO"; exit 1; fi
git -C Saved/PackSrc log --oneline | head -1
P=Saved/Podglad/$T-$(date +%H%M%S); mkdir -p $P; : > $P/.stamp
timeout 150 $O/Windows/Overprint/Binaries/Win64/Overprint.exe -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -unattended -nosound -OPWatch -OPPerf -OPShots=5 "${@:4}" -abslog="$ROOT/Saved/Logs/$T.log" >/dev/null 2>&1
find $O/Windows/Overprint/Saved/Shots -name "*.png" -newer $P/.stamp -exec cp {} $P/ \;
echo "$(ls $P | wc -l) pictures in $P"
grep -hE "OPLOAD done|OPLIGHT|OPLight|OPMATCH round|OPPERF|Fatal|Ensure|Error:" Saved/Logs/$T.log | grep -v EnhancedInput | cut -c30-230 | head -30
