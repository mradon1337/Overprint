#!/bin/bash
# GPU time of the looks, alternating: Scripts/styleperf.sh <rounds> -> Saved/Logs/styleperf.txt
cd "$(dirname "$0")/.."; O=Saved/Logs/styleperf.txt; : > $O
for i in $(seq ${1:-3}); do for v in v_dziedz v_rynek_w; do for s in 0 1 2 3; do
 bash Scripts/runwk.sh 75 2560 1440 perf_$s -OPPerf -OPPerfCam=$v -OPStyle=$s -NoLiveCoding >/dev/null 2>&1
 echo "$i $v style$s $(grep -o 'OPPERF .*' Saved/Logs/perf_$s.log | tail -1 | grep -o 'gpu.*') | $(grep -o 'OPPERF2.*' Saved/Logs/perf_$s.log | tail -1)" >> $O
done; done; done; echo finished >> $O
