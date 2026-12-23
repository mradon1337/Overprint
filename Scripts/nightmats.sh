#!/bin/bash
# Rebuilds the materials of the night look: Scripts/nightmats.sh [kit|paint|nature|all]
cd "$(dirname "$0")/.."; W=${1:-all}; R=$(pwd -W)
run() { "/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$R/Overprint.uproject" -run=pythonscript -script="$R/Scripts/$1" -unattended -nosplash -nosound -NoLiveCoding -AllowCommandletRendering -abslog="$R/Saved/Logs/mat_$2.log" > /dev/null 2>&1
  echo "== $1"; grep -E "LogPython:.*(ERROR|Error)|LogPython: (OK|PY)|OK: |Traceback|Failed to compile|\[SM6\]|error X|Fatal" "$R/Saved/Logs/mat_$2.log" | cut -c30-400 | head -${3:-8}; }
[[ $W == all || $W == kit ]] && run make_kit_materials.py kit 16
[[ $W == all || $W == paint ]] && run make_materials.py paint
[[ $W == all || $W == nature ]] && run make_materials_nature.py nature
true
