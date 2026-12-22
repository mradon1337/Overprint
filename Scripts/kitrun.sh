#!/bin/bash
# Usage: Scripts/kitrun.sh <timeout s> <ResX> <ResY> [more args]  (offscreen, silent; shots go to Saved/Shots of this copy)
R="$(cd "$(dirname "$0")/.." && pwd -W)"; D=$1; X=$2; Y=$3; shift 3
timeout $D "/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe" "$R/Overprint.uproject" -game -RenderOffscreen -windowed -ResX=$X -ResY=$Y -unattended -nosplash -nosound -abslog="$R/Saved/Logs/kit.log" "$@" > /dev/null 2>&1
grep -E "OPTEST|OPPERF|OPKIT|Error:|Fatal|Assert|Ensure" "$R/Saved/Logs/kit.log" | grep -v EnhancedInput | cut -c1-260 | tail -${LINES_OUT:-30}
