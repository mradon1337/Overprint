#!/bin/bash
# bash Scripts/perfview.sh <view> <pairs>  -> A-B-A-B of -OPPerfCam=<view> with dressing and with -OPNoDress (Saved/Logs/perfab_<view>.txt)
cd "$(dirname "$0")/.."; V=$1; N=${2:-4}; O=Saved/Logs/perfview_$V.txt; : > $O
for i in $(seq $N); do for m in dress nodress; do X=""; [ $m = nodress ] && X="-OPNoDress"
 bash Scripts/runwk.sh 90 1920 1080 pab_$m -OPPerf -OPPerfCam=$V $X >/dev/null 2>&1
 echo "$m $(grep -o 'OPPERF.*' Saved/Logs/pab_$m.log | sed 's/frame dt.*| gpu/gpu/')" >> $O; done; done; echo finished >> $O
