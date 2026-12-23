#!/bin/bash
# Readability pictures of the look prototype: Scripts/lookenemy.sh <tag> [more args] -> Saved/Look/<tag>/{d,a,b,c}.png with standing dummies
# d: street with an enemy at 5, 15 and 35 m (and an ally at 10 m); a / b / c: the three views with enemies where they would stand
cd "$(dirname "$0")/.."; T=$1; shift; mkdir -p Saved/Look/$T; rm -f Saved/Shots/tour_0*.png
bash Scripts/runwk.sh ${TT:-600} ${RX:-2560} ${RY:-1440} enemy_$T -OPTour -OPTourClean -NoLiveCoding "-OPShots=d,75.5,47.5,165,-90,-1;a,75.5,20.5,165,0,-1;b,53.5,15.5,165,63,-2;c,86.9,13.5,155,-102,-20" \
  "-OPDummies=74.6,42.5,e,80;76.6,37.5,a,100;75.0,32.5,e,95;76.0,12.8,e,90;82.0,23.0,e,180;90.0,18.5,e,185;56.5,19.0,e,-120;85.4,12.4,e,60" "$@"
i=0; for n in d a b c; do mv Saved/Shots/tour_0${i}_$n.png Saved/Look/$T/$n.png; i=$((i+1)); done
ls Saved/Look/$T
