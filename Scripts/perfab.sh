#!/bin/bash
# A-B-A-B GPU/frame time: Scripts/perfab.sh <pairs> <out file> [extra args e.g. -ResX=3840 -ResY=2160]
# configs per pair: hemi (old, look 2), vol look0, vol look1, vol look2
P=$1; O=$2; shift 2
cd "$(dirname "$0")/.."
: > "$O"
for i in $(seq 1 $P); do
  for cfg in "hemi2:-OPHemi -OPLook=2" "vol0:-OPLook=0" "vol1:-OPLook=1" "vol2:-OPLook=2" "hemi0:-OPHemi -OPLook=0"; do
    n=${cfg%%:*}; a=${cfg#*:}
    L=perf_${i}_${n}; bash Scripts/swrun.sh 200 $L "OPPERF" -OPPerf $a "$@" >/dev/null 2>&1
    sleep 4
    echo "$i $n $(grep -o 'OPPERF.*' Saved/Logs/$L.log | head -1)" >> "$O"
  done
done
echo DONE >> "$O"
