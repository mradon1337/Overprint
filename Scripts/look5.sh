#!/bin/bash
# All eight views of the look work at 1440p: Scripts/look5.sh <tag> [more args] -> Saved/Look/<tag>/*.png (a, b, c and five tour views)
cd "$(dirname "$0")/.."; T=$1; shift; mkdir -p Saved/Look/$T; rm -f Saved/Shots/tour_0?_*.png
S="a,75.5,20.5,165,0,-1;b,53.5,15.5,165,63,-2;c,86.9,13.5,155,-102,-20;na_spawn_a,4.5,53.5,165,-20,0;na_targ_n,26.5,26.5,165,-75,0;v_siteB_def,85.5,82.5,165,215,-4;na_along_e,38.5,21.5,165,0,0;c_plac,76.5,54.5,165,200,2"
bash Scripts/runwk.sh ${TT:-600} ${RX:-2560} ${RY:-1440} look_$T -OPTour -OPTourClean -NoLiveCoding "-OPShots=$S" "$@"
i=0; for n in a b c na_spawn_a na_targ_n v_siteB_def na_along_e c_plac; do mv Saved/Shots/tour_0${i}_$n.png Saved/Look/$T/$n.png; i=$((i+1)); done
ls Saved/Look/$T; grep -E "OPLIGHT|OPCONTACT|Error:|Fatal|Assert" Saved/Logs/look_$T.log | grep -v "HttpListener\|ModelContext\|EnhancedInput" | cut -c1-220 | head -12
