#!/bin/bash
R=$(cd "$(dirname "$0")/.." && pwd -W)
OP_CHECK=1 timeout 900 "/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$R/Overprint.uproject" -run=pythonscript -script="$R/Scripts/make_fx_materials.py" -unattended -nosplash -nosound -AllowCommandletRendering 2>&1 | grep -E "make_fx|OK: |ERROR|ERREXPR|Fatal|rror:|Error" | grep -v Metadata | head -40
