#!/bin/bash
# bash Scripts/perfview.sh <view> <pairs>  -> A-B-A-B of -OPPerfCam=<view> with dressing and with -OPNoMarks (Saved/Logs/perfab_<view>.txt)
cd "$(dirname "$0")/.."; V=$1; N=${2:-4}; O=Saved/Logs/perfmarks_$V.txt; : > $O
for i in $(seq $N); do for m in dress nomarks; do X=""; [ $m = nomarks ] && X="-OPNoMarks"
 bash Scripts/runwk.sh 90 1920 1080 pab_$m -OPPerf -OPPerfCam=$V $X -NoLiveCoding >/dev/null 2>&1
 echo "$m $(grep -o 'OPPERF.*' Saved/Logs/pab_$m.log | sed 's/frame dt.*| gpu/gpu/')" >> $O; done; done; echo finished >> $O
