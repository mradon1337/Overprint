#!/bin/bash
# Usage: Scripts/build.sh [Name ...]   no names = full editor build, names = compile only these .cpp files
# builds the project this script lies in, so a working copy never builds the main one by mistake
R=$(cygpath -m "$(cd "$(dirname "$0")/.." && pwd)")
T=${TARGET:-OverprintEditor}; A=(); for n in "$@"; do A+=("-SingleFile=$R/Source/Overprint/${n}.cpp"); done
"/d/UE_5.9/Engine/Build/BatchFiles/Build.bat" $T Win64 Development "$R/Overprint.uproject" -WaitMutex -NoHotReloadFromIDE "${A[@]}" 2>&1 | grep -E "error|Unable|warning C|Result:|fatal|LNK" | sort -u | head -80
