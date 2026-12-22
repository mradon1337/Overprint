#!/bin/bash
# Usage: Scripts/natrun.sh <timeout s> <ResX> <ResY> [more args]   offscreen, silent; shots in Saved/Shots/nat_*.png, log Saved/Logs/nat.log
R="$(cd "$(dirname "$0")/.." && pwd -W)"; D=$1; X=$2; Y=$3; shift 3
mkdir -p "$R/Saved/Shots"
timeout $D "/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe" "$R/Overprint.uproject" -game -RenderOffscreen -windowed -ResX=$X -ResY=$Y -unattended -nosplash -nosound -abslog="$R/Saved/Logs/nat.log" "$@" > /dev/null 2>&1
grep -E "OPKIT|OPPERF|Error:|Fatal|Assert|Ensure|Failed to compile|error:" "$R/Saved/Logs/nat.log" | grep -v EnhancedInput | cut -c1-260 | tail -${LINES_OUT:-30}
ls "$R/Saved/Shots" | grep nat_ | tail -20
