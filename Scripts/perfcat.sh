#!/bin/bash
# bash Scripts/perfcat.sh <view> : draw calls / gpu of the full dressing vs. each OPDressMarks category switched off (-OPMarksSkip=<cat>) and vs. -OPNoMarks
cd "$(dirname "$0")/.."; V=$1; O=Saved/Logs/perfcat_$V.txt; : > $O
for m in none all towers bridges spawn garage signs market plaza lanes; do X=""
 [ $m = all ] && X="-OPNoMarks"; { [ $m != none ] && [ $m != all ]; } && X="-OPMarksSkip=$m"
 bash Scripts/runwk.sh 80 1920 1080 pcat_$m -OPPerf -OPPerfCam=$V $X -NoLiveCoding >/dev/null 2>&1
 echo "$m $(grep -o 'OPPERF2.*' Saved/Logs/pcat_$m.log | tail -1)" >> $O; done; echo finished >> $O
