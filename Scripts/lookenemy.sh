#!/bin/bash
# Readability pictures of the look prototype: Scripts/lookenemy.sh <tag> [more args] -> Saved/Look/<tag>/{d,a,b,c}.png with standing dummies
# d: street with an enemy at 5, 15 and 35 m (and an ally at 10 m); a / b / c: the three views with enemies where they would stand
cd "$(dirname "$0")/.."; T=$1; shift; mkdir -p Saved/Look/$T;
bash Scripts/runwk.sh ${TT:-600} ${RX:-2560} ${RY:-1440} enemy_$T -OPTour -OPTourClean -NoLiveCoding "-OPShots=warm,75.5,47.5,165,-90,-1;d,75.5,47.5,165,-90,-1;a,75.5,20.5,165,0,-1;b,53.5,15.5,165,63,-2;c,86.9,13.5,155,-102,-20;s,4.5,53.5,165,-20,0;u,22.6,14.5,165,90,0;v,49.6,82.5,165,0,0" \
  "-OPDummies=73.9,42.6,e,75;76.6,37.5,a,100;75.0,32.5,e,95;76.0,12.8,e,90;82.0,23.0,e,180;90.0,18.5,e,185;56.5,19.0,e,-120;85.4,12.4,e,60;9.4,52.5,e,160;18.0,46.6,e,160;37.0,43.0,e,160;12.0,49.0,a,160;22.6,49.5,e,-90;21.0,44,e,-90;81.2,82.5,e,180" "$@"
i=1; for n in d a b c s u v; do mv Saved/Shots/tour_0${i}_$n.png Saved/Look/$T/$n.png; i=$((i+1)); done
ls Saved/Look/$T
