#!/bin/bash
# Build the editor target of THIS copy: Scripts/buildwk.sh [Target]
R=$(cd "$(dirname "$0")/.." && pwd -W); T=${1:-OverprintEditor}
"/d/UE_5.9/Engine/Build/BatchFiles/Build.bat" $T Win64 Development "$R/Overprint.uproject" -WaitMutex -NoHotReloadFromIDE 2>&1 | grep -E "error|Unable|warning C|Result:|fatal|LNK|Total execution" | sort -u | head -80
