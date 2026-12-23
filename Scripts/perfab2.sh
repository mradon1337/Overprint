#!/bin/bash
# usage: Scripts/perfab2.sh  - n0 / n10 in changing order (A B B A A B B A), prints OPSTUDIOPERF per run
R="$(cd "$(dirname "$0")/.." && pwd -W)"; cd "$R"
i=0
for cfg in 0 10 10 0 0 10 10 0; do
  i=$((i+1))
  timeout 170 "/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe" "$R/Overprint.uproject" -game -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -unattended -nosplash -nosound -OPModelShots -OPStudioPerf=$cfg -abslog="$R/Saved/Logs/perf2_$i.log" > /dev/null 2>&1
  echo "run$i n$cfg: $(grep OPSTUDIOPERF "$R/Saved/Logs/perf2_$i.log" | sed 's/.*OPSTUDIOPERF //')"
done
