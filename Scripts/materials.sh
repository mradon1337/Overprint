#!/bin/bash
R=$(cd "$(dirname "$0")/.." && pwd -W)
"/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$R/Overprint.uproject" -run=pythonscript -script="$R/Scripts/make_materials.py" -unattended -nosplash -AllowCommandletRendering 2>&1 | grep -E "make_materials|OK: |ERROR|Fatal|rror:" | grep -v Metadata | head -20
