#!/bin/bash
"/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "D:/Overprint/Overprint.uproject" -run=pythonscript -script="D:/Overprint/Scripts/make_materials.py" -unattended -nosplash -AllowCommandletRendering 2>&1 | grep -E "make_materials|OK: |Fatal|rror:|rror X" | grep -v Metadata | head
