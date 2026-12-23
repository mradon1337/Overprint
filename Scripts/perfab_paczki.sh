#!/bin/bash
# OLD=<package folder> [NEW=Dist_test/Windows] Scripts/perfab_paczki.sh <rounds> <out.txt> <camera...>: A-B of two packages on fixed cameras, 2560x1440,
# alternating old and new so that the load of the machine hits both alike.
cd "$(dirname "$0")/.."; ROOT=$(pwd -W); R=$1; O=$2; shift 2
[ -n "$OLD" ] || { echo "set OLD=<folder of the package to compare with>, e.g. OLD=Saved/Release/Overprint-v0.6.0"; exit 2; }
A=$OLD/Overprint/Binaries/Win64/Overprint.exe; B=${NEW:-Dist_test/Windows}/Overprint/Binaries/Win64/Overprint.exe
[ -x $A ] && [ -x $B ] || { echo "missing $A or $B"; exit 2; }
for r in $(seq $R); do for c in "$@"; do for v in old new; do
 E=$A; [ $v = new ] && E=$B
 L=$ROOT/Saved/Logs/ab_${v}.log; : > $L
 timeout 75 $E -RenderOffscreen -windowed -ResX=2560 -ResY=1440 -unattended -nosound -OPWatch -OPPerf -OPPerfCam=$c -abslog=$L >/dev/null 2>&1 &
 P=$!; for i in $(seq 74); do sleep 1; grep -q OPPERF2 $L 2>/dev/null && break; done; sleep 0.5; kill $P 2>/dev/null; wait $P 2>/dev/null
 echo "$r $c $v $(grep -h OPPERF $L | sed 's/.*Display: //' | tail -2 | tr '\n' ' ')" >> $O
done; done; done; echo DONE >> $O
