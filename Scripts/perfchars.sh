#!/bin/bash
# Usage: Scripts/perfchars.sh   (studio platform, N dummies in view; prints OPSTUDIOPERF lines for N=0, 10 and 10 without gear)
R="$(cd "$(dirname "$0")/.." && pwd -W)"; cd "$R"
run() { # tag, extra args
  timeout 100 "/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe" "$R/Overprint.uproject" -game -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -unattended -nosplash -nosound -OPModelShots "${@:2}" -abslog="$R/Saved/Logs/perf_$1.log" > /dev/null 2>&1
  echo "$1: $(grep OPSTUDIOPERF "$R/Saved/Logs/perf_$1.log" | sed 's/.*OPSTUDIOPERF //')"
}
run n0 -OPStudioPerf=0
run n10 -OPStudioPerf=10
run n10nogear -OPStudioPerf=10 -OPNoGear
run n0b -OPStudioPerf=0
