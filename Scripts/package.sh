#!/bin/bash
# Builds a playable folder (Dist/Windows/Overprint.exe) from the last commit, in a separate copy, so work in the main folder can go on.
# Ends with an error when the build, the cook or Scripts/package_check.sh fails.
# REF=<branch or commit in the copy> packages something else than the current commit of the main folder; OUT=<folder> writes elsewhere (e.g. while the game is running).
set -e
ROOT=/d/Overprint; SRC=$ROOT/Saved/PackSrc; OUT=${OUT:-Dist}
REF=${REF:-$(git -C $ROOT rev-parse HEAD)}
if [ -d $SRC/.git ]; then git -C $SRC fetch -q origin && git -C $SRC checkout -q --detach $REF; else git clone -q $ROOT $SRC; fi
P="D:/Overprint/Saved/PackSrc/Overprint.uproject"; CFG=${1:-Development}
# built here, not by UAT, because only this waits when another build is running
for T in "OverprintEditor Win64 Development" "Overprint Win64 $CFG"; do
  "/d/UE_5.9/Engine/Build/BatchFiles/Build.bat" $T "$P" -WaitMutex -NoHotReloadFromIDE > $ROOT/Saved/package_build.log 2>&1 || true
  if ! grep -q "Result: Succeeded" $ROOT/Saved/package_build.log; then echo "BUILD FAILED: $T"; grep -E "error|LNK|Result:" $ROOT/Saved/package_build.log | cut -c1-250 | head -20; exit 1; fi
done
mkdir -p $ROOT/Saved; : > $ROOT/Saved/package.stamp
"/d/UE_5.9/Engine/Build/BatchFiles/RunUAT.bat" BuildCookRun -project="$P" -noP4 -platform=Win64 -clientconfig=$CFG -skipbuild -cook -stage -pak -iostore -package -archive -archivedirectory="D:/Overprint/$OUT" -nodebuginfo -unattended -utf8output > $ROOT/Saved/package.log 2>&1 || true
grep -E "error |Error:|ERROR|BUILD SUCCESSFUL|BUILD FAILED|ExitCode" $ROOT/Saved/package.log | cut -c1-250 | tail -20
grep -q "BUILD SUCCESSFUL" $ROOT/Saved/package.log || { echo "BUILD FAILED: cook or packaging, see Saved/package.log"; exit 1; }
bash "$(dirname "$0")/package_check.sh" $ROOT/$OUT/Windows $SRC $ROOT/Saved/package.stamp || { echo "BUILD FAILED: the package is incomplete"; exit 1; }
ls -la $ROOT/$OUT/Windows
