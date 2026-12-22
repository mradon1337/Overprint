#!/bin/bash
# bash Scripts/natperf.sh  -> Saved/natperf.txt (alternating empty / full, 3 rounds)
cd "$(dirname "$0")/.."
: > Saved/natperf.txt
for i in 1 2 3; do
 for a in "-OPNatureEmpty" "-OPNatureLane" "-OPNatureSky" "-OPNatureFull"; do
  bash Scripts/natrun.sh 200 1920 1080 -OPNatureShow -OPPerf $a >/dev/null 2>&1
  echo "$a $(grep OPPERF Saved/Logs/nat.log | cut -c60-200)" >> Saved/natperf.txt
 done
done
echo DONE >> Saved/natperf.txt
