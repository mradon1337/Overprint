#!/bin/bash
cd "$(dirname "$0")/.."
: > Saved/perf4k.txt
for i in 1 2 3; do for cfg in "hemi2:-OPHemi -OPLook=2" "vol2:-OPLook=2"; do
 n=${cfg%%:*}; a=${cfg#*:}; L=perf4k_${i}_${n}
 bash Scripts/swrun.sh 240 $L "OPPERF" -OPPerf $a >/dev/null 2>&1; sleep 4
 echo "$i $n $(grep -o 'OPPERF.*' Saved/Logs/$L.log | head -1)" >> Saved/perf4k.txt
done; done; echo DONE >> Saved/perf4k.txt
