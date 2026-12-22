#!/bin/bash
# Usage: Scripts/swrun.sh <timeout s> <log name> <stop pattern|-> [extra args]
# Offscreen, no sound. Stops (only the process of THIS copy) when the pattern appears in the log or on timeout.
R=$(cd "$(dirname "$0")/.." && pwd -W)
T=$1; L=$2; PAT=$3; shift 3
rm -f "$R/Saved/Logs/$L.log"
"/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe" "$R/Overprint.uproject" -game -RenderOffscreen -windowed -ResX=${RESX:-1920} -ResY=${RESY:-1080} -unattended -nosplash -nosound -abslog="$R/Saved/Logs/$L.log" "$@" >/dev/null 2>&1 &
S=$(date +%s)
while true; do
  sleep 2
  [ -n "$PAT" ] && [ "$PAT" != "-" ] && grep -q "$PAT" "$R/Saved/Logs/$L.log" 2>/dev/null && break
  [ $(( $(date +%s) - S )) -gt "$T" ] && break
  powershell -NoProfile -Command "if(-not (Get-CimInstance Win32_Process -Filter \"name='UnrealEditor.exe'\" | ? { \$_.CommandLine -like '*Wk_swiatlo*' })){exit 1}" || break
done
sleep 1
powershell -NoProfile -Command "Get-CimInstance Win32_Process -Filter \"name='UnrealEditor.exe'\" | ? { \$_.CommandLine -like '*Wk_swiatlo*' } | % { Stop-Process -Id \$_.ProcessId -Force }"
