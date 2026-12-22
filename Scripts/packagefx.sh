#!/bin/bash
# Builds a playable folder (Dist/Windows/Overprint.exe) from the last commit, in a separate copy, so work in the main folder can go on.
# REF=<branch or commit in the copy> packages something else than main; OUT=<folder> writes elsewhere (e.g. while the game is running).
set -e
REF=${REF:-origin/main}; OUT=${OUT:-Dist}
ROOT=/d/Overprint/Saved/Wk_mapa; SRC=$ROOT/Saved/PackFx
if [ -d $SRC/.git ]; then git -C $SRC fetch -q origin && git -C $SRC checkout -q --detach $REF; else git clone -q $ROOT $SRC; fi
P="D:/Overprint/Saved/Wk_mapa/Saved/PackFx/Overprint.uproject"; CFG=${1:-Development}
# built here, not by UAT, because only this waits when another build is running
for T in "OverprintEditor Win64 Development" "Overprint Win64 $CFG"; do
  "/d/UE_5.9/Engine/Build/BatchFiles/Build.bat" $T "$P" -WaitMutex -NoHotReloadFromIDE > $ROOT/Saved/package_build.log 2>&1 || true
  if ! grep -q "Result: Succeeded" $ROOT/Saved/package_build.log; then echo "BUILD FAILED: $T"; grep -E "error|LNK|Result:" $ROOT/Saved/package_build.log | cut -c1-250 | head -20; exit 1; fi
done
"/d/UE_5.9/Engine/Build/BatchFiles/RunUAT.bat" BuildCookRun -project="$P" -noP4 -platform=Win64 -clientconfig=$CFG -skipbuild -cook -stage -pak -iostore -package -archive -archivedirectory="D:/Overprint/Saved/Wk_mapa/$OUT" -nodebuginfo -unattended -utf8output > $ROOT/Saved/package.log 2>&1 || true
grep -E "error |Error:|ERROR|BUILD SUCCESSFUL|BUILD FAILED|ExitCode" $ROOT/Saved/package.log | cut -c1-250 | tail -20
ls -la $ROOT/$OUT/Windows 2>/dev/null
