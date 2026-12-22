#!/bin/bash
cd "$(dirname "$0")/.."; O=Saved/Logs/perf5.txt; : > $O
for V in v_siteB_att v_plac v_siteA_def v_rynek_w v_studnia; do for m in dress nodress; do X=""; [ $m = nodress ] && X="-OPNoDress"
 bash Scripts/runwk.sh 85 1920 1080 p5_$m -OPPerf -OPPerfCam=$V $X >/dev/null 2>&1
 echo "$V $m $(grep -o 'OPPERF.*' Saved/Logs/p5_$m.log | tr '\n' ' ' | sed 's/frame dt[^|]*|//')" >> $O; done; done; echo finished >> $O
