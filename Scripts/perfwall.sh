#!/bin/bash
# A-B-A-B of old vs new wall/floor materials: Scripts/perfwall.sh <view> <pairs> <ResX> <ResY> <out>   (needs Saved/ab_old and Saved/ab_new, see Docs/stan/sciany.md)
cd "$(dirname "$0")/.."; V=$1; N=$2; X=$3; Y=$4; O=$5; : > $O
for i in $(seq $N); do for m in old new; do
  cp -r Saved/ab_$m/Content/. Content/
  bash Scripts/runwk.sh 150 $X $Y pw_$m -NoLiveCoding -OPPerf -OPPerfCam=$V >/dev/null 2>&1
  echo "$i $m $(grep -o 'OPPERF.*' Saved/Logs/pw_$m.log | tr '\n' ' ')" >> $O; done; done
cp -r Saved/ab_new/Content/. Content/; echo DONE >> $O
