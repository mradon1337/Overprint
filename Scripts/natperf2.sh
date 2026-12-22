#!/bin/bash
# real map: without / with -OPSkyline, 3 rounds -> Saved/natperf2.txt ; and nature show empty/full
cd "$(dirname "$0")/.."
: > Saved/natperf2.txt
for i in 1 2 3; do
 for a in "-OPNoSky" "-OPSkyline"; do
  bash Scripts/natrun.sh 200 1920 1080 -OPPerf $a >/dev/null 2>&1
  echo "MAP $a $(grep OPPERF Saved/Logs/nat.log | cut -c60-200)" >> Saved/natperf2.txt
 done
 for a in "-OPNatureEmpty" "-OPNatureFull"; do
  bash Scripts/natrun.sh 200 1920 1080 -OPNatureShow -OPPerf $a >/dev/null 2>&1
  echo "SHOW $a $(grep OPPERF Saved/Logs/nat.log | cut -c60-200)" >> Saved/natperf2.txt
 done
done
echo DONE >> Saved/natperf2.txt
