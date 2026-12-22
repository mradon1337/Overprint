#!/bin/bash
# Usage: Scripts/run.sh <seconds> <shot interval> [args]  (this copy; shots in Saved/Shots, log Saved/Logs/chr.log)
R="$(cd "$(dirname "$0")/.." && pwd -W)"; cd "$R"; rm -f Saved/Shots/*.png; D=$1; E=$2; shift 2
timeout $D "/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe" "$R/Overprint.uproject" -game -RenderOffscreen -windowed -ResX=1600 -ResY=900 -unattended -nosplash -nosound -OPShots=$E "$@" -abslog="$R/Saved/Logs/chr.log" > /dev/null 2>&1
grep -E "OPTEST|OPDUMP|OPANIM|Error:|Fatal|Assert|Ensure|missing|Can't find|LogOP" Saved/Logs/chr.log | grep -v EnhancedInput | cut -c1-260 | tail -${LINES_OUT:-60}
ls Saved/Shots | tail -3
