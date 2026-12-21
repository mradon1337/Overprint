#!/bin/bash
# Usage: Scripts/pyrun.sh Scripts/x.py  -> runs python in editor commandlet of this copy; prints lines with PY:
R="$(cd "$(dirname "$0")/.." && pwd -W)"
"/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$R/Overprint.uproject" -run=pythonscript -script="$R/$1" -unattended -nosplash -AllowCommandletRendering -abslog="$R/Saved/Logs/py.log" > /dev/null 2>&1
grep -E "PY:|Error:|Traceback|LogPython: Error" "$R/Saved/Logs/py.log" | cut -c1-400 | head -${2:-200}
