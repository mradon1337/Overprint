#!/bin/bash
# Offscreen run in THIS copy of the project: Scripts/runwk.sh <seconds> <ResX> <ResY> <log name> [more args]
R=$(cd "$(dirname "$0")/.." && pwd -W); D=$1; X=$2; Y=$3; L=$4; shift 4
mkdir -p "$R/Saved/Logs"
timeout $D "/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe" "$R/Overprint.uproject" -game -RenderOffscreen -windowed -ResX=$X -ResY=$Y -unattended -nosplash -nosound -abslog="$R/Saved/Logs/$L.log" "$@" > /dev/null 2>&1
echo "exit $?"
