#!/bin/bash
# The three views of the look prototype at 1440p: Scripts/lookwk.sh <tag> [more args] -> Saved/Look/<tag>/{a,b,c}.png (a site A, b yard before it, c crate at a wall from 1.5 m)
cd "$(dirname "$0")/.."; T=$1; shift; mkdir -p Saved/Look/$T; rm -f Saved/Shots/tour_00_a.png Saved/Shots/tour_01_b.png Saved/Shots/tour_02_c.png
bash Scripts/runwk.sh ${TT:-260} ${RX:-2560} ${RY:-1440} look_$T -OPTour -OPTourClean -NoLiveCoding "-OPShots=a,75.5,20.5,165,0,-1;b,53.5,15.5,165,63,-2;c,86.9,13.5,155,-102,-20" "$@"
i=0; for n in a b c; do mv Saved/Shots/tour_0${i}_$n.png Saved/Look/$T/$n.png; i=$((i+1)); done
ls Saved/Look/$T; grep -E "OPLIGHT|OPCONTACT|Error:|Fatal|Assert" Saved/Logs/look_$T.log | grep -v "HttpListener\|ModelContext\|EnhancedInput" | cut -c1-220 | head -12
