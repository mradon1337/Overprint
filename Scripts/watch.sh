#!/bin/bash
# Unattended bots match without a window: Scripts/watch.sh <seconds> <seconds between shots> [more args]
cd /d/Overprint; rm -f Saved/Shots/host_*.png; D=$1; E=$2; shift 2
timeout $D "/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe" "D:/Overprint/Overprint.uproject" -game -RenderOffscreen -windowed -ResX=1600 -ResY=900 -unattended -nosplash -nosound -OPShots=$E "$@" -abslog="D:/Overprint/Saved/Logs/watch.log"
grep -E "OPTEST|Error:|Fatal|Assert|Ensure|Mobility" Saved/Logs/watch.log | grep -v EnhancedInput | cut -c1-240 | tail -40
