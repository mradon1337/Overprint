#!/bin/bash
# Scripts/wydaj_pk.sh [branch]: release candidate. Packages the branch (default: the current commit) into Dist_test, runs the buy wheel test
# and one bot match. Read the output, then Scripts/wydaj.sh.
cd "$(dirname "$0")/.."; ROOT=$(pwd -W); L=$ROOT/Saved/Logs; X=Dist_test/Windows/Overprint/Binaries/Win64/Overprint.exe
REF=${1:+origin/$1}
REF=${REF:-$(git rev-parse HEAD)} OUT=Dist_test bash Scripts/package.sh | grep -E "error|FAILED|SUCCESSFUL|MISSING"
[ ${PIPESTATUS[0]} = 0 ] || { echo "STOP: paczka nie powstala"; exit 1; }
git -C Saved/PackSrc log --oneline -1 | cat
timeout 240 $X -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -unattended -nosound -OPWheelTest -abslog=$L/pk_wheel.log >/dev/null 2>&1
grep -h OPWHEEL $L/pk_wheel.log | grep -E "fail|done" | cut -c1-200
timeout 230 $X -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -unattended -nosound -OPWatch -OPShots=8 -abslog=$L/pk_match.log >/dev/null 2>&1
grep -hE "OPLOAD done|OPMATCH round|Fatal|Ensure|Error:" $L/pk_match.log | grep -v EnhancedInput | cut -c1-200 | tail
