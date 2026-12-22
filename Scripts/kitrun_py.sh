#!/bin/bash
# Usage: Scripts/kitrun_py.sh Scripts/x.py  -> runs python in the editor commandlet of THIS copy; prints PY:/error lines
R="$(cd "$(dirname "$0")/.." && pwd -W)"
"/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$R/Overprint.uproject" -run=pythonscript -script="$R/$1" -unattended -nosplash -AllowCommandletRendering -abslog="$R/Saved/Logs/py.log" > /dev/null 2>&1
grep -E "PY:|OK: |Error:|Traceback|LogPython: Error|Fatal" "$R/Saved/Logs/py.log" | cut -c1-400 | head -${2:-200}
