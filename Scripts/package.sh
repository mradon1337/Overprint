#!/bin/bash
# Builds a playable folder (Dist/Windows/Overprint.exe) from the last commit, in a separate copy, so work in the main folder can go on.
set -e
ROOT=/d/Overprint; SRC=$ROOT/Saved/PackSrc
if [ -d $SRC/.git ]; then git -C $SRC fetch -q origin && git -C $SRC reset -q --hard origin/main; else git clone -q $ROOT $SRC; fi
"/d/UE_5.9/Engine/Build/BatchFiles/RunUAT.bat" BuildCookRun -project="D:/Overprint/Saved/PackSrc/Overprint.uproject" -noP4 -platform=Win64 -clientconfig=${1:-Development} -build -cook -stage -pak -iostore -package -archive -archivedirectory="D:/Overprint/Dist" -nodebuginfo -unattended -utf8output > $ROOT/Saved/package.log 2>&1 || true
grep -E "error |Error:|ERROR|BUILD SUCCESSFUL|BUILD FAILED|ExitCode" $ROOT/Saved/package.log | cut -c1-250 | tail -20
ls -la $ROOT/Dist/Windows 2>/dev/null
