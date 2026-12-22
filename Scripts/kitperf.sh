#!/bin/bash
# bash Scripts/kitperf.sh N  -> N repeats of bare / empty / full, results in Saved/kit_perf.txt
cd "$(dirname "$0")/.."; : > Saved/kit_perf.txt
for i in $(seq 1 ${1:-2}); do for v in -OPKitBare -OPKitEmpty -OPKitFull; do
  rm -f Saved/Logs/kit.log
  bash Scripts/kitrun.sh 140 1920 1080 -OPKitShow -OPKitPerf -OPPerf $v > Saved/kit_one.txt 2>&1
  echo "$v $(grep -h -E 'OPKIT show built' Saved/kit_one.txt | cut -c40-120) $(grep -h OPPERF Saved/kit_one.txt | cut -c60-200)" >> Saved/kit_perf.txt
done; done; echo done >> Saved/kit_perf.txt
