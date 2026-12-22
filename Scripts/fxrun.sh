#!/bin/bash
# Effects show / bench in the Wk_mapa copy, offscreen: Scripts/fxrun.sh <timeout s> <log name> [args]
R="D:/Overprint/Saved/Wk_mapa"; cd "$R"; T=$1; L=$2; shift 2
timeout $T "/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe" "$R/Overprint.uproject" -game -RenderOffscreen -windowed -ResX=${RX:-1920} -ResY=${RY:-1080} -unattended -nosplash -nosound -NoVerifyGC "$@" -abslog="$R/Saved/Logs/$L.log"
grep -E "OPFXSHOW|OPFXBENCH|Error:|Fatal|Assert|Ensure|shader|Shader.*error" "$R/Saved/Logs/$L.log" | grep -v EnhancedInput | cut -c1-220 | tail -${TAILN:-40}
