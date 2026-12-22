#!/bin/bash
# kit.sh then editor build, quiet. ~5 min.
cd "$(dirname "$0")/.."; bash Scripts/kit.sh > Saved/kit_run.txt 2>&1
"/d/UE_5.9/Engine/Build/BatchFiles/Build.bat" OverprintEditor Win64 Development "D:/Overprint/Saved/Wk_modele/Overprint.uproject" -WaitMutex 2>&1 | grep -E "error|Result" > Saved/kit_build.txt
echo finished >> Saved/kit_build.txt
