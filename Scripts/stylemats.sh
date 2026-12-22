#!/bin/bash
# Builds the materials of one art-direction prototype into Content/Style/S<n> (branch styl): Scripts/stylemats.sh <1|2|3> [kit|paint|char|props|nature]
cd "$(dirname "$0")/.."; S=$1; W=${2:-all}
R=$(pwd -W)
run() { OP_STYLE=$S "/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$R/Overprint.uproject" -run=pythonscript -script="$R/Scripts/$1" -unattended -nosplash -nosound -NoLiveCoding -AllowCommandletRendering -abslog="$R/Saved/Logs/mat_$S$2.log" > /dev/null 2>&1
  grep -E "LogPython:.*(ERROR|Error)|LogPython: (OK|PY)|OK: |PY: |Traceback|Failed to compile|\[SM6\]|error X|Fatal" "$R/Saved/Logs/mat_$S$2.log" | cut -c30-400 | grep -v "compiled; instr" | head -${3:-12}; }
[[ $W == all || $W == kit ]] && run make_kit_materials.py kit
[[ $W == all || $W == paint ]] && run make_materials.py paint
[[ $W == all || $W == char ]] && run make_char_materials.py char
[[ $W == all || $W == props ]] && run make_style_props.py props
[[ $W == all || $W == nature ]] && run make_materials_nature.py nature
true
