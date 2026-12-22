#!/bin/bash
# A-B-A-B of the greenery+skyline in the real map: A = -OPNoNature -OPNoSky, B = default. $1 = view name
cd "$(dirname "$0")/.."
V=${1:-v_rynek_w}
: > Saved/natperf3.txt
for i in 1 2 3; do
 for a in "-OPNoNature -OPNoSky" ""; do
  bash Scripts/natrun.sh 300 1920 1080 -OPPerf -OPPerfCam=$V $a >/dev/null 2>&1
  echo "$V [$a] $(grep OPPERF Saved/Logs/nat.log | tail -1 | cut -c50-330)" >> Saved/natperf3.txt
 done
done
echo DONE >> Saved/natperf3.txt
