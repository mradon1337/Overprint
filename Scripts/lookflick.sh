#!/bin/bash
# Shimmer test: two views, each also with the camera moved by 2 and 5 mm: Scripts/lookflick.sh <tag> [args] -> Saved/Look/<tag>/{e0,e1,e2,w0,w1,w2}.png
cd "$(dirname "$0")/.."; T=$1; shift; mkdir -p Saved/Look/$T
S="e0,38.5,21.5,165,0,0;e1,38.5,21.502,165,0,0;e2,38.505,21.5,165,0,0;w0,85.5,82.5,165,215,-4;w1,85.502,82.5,165,215,-4;w2,85.5,82.505,165,215,-4"
bash Scripts/runwk.sh 600 2560 1440 flick_$T -OPTour -OPTourClean -NoLiveCoding "-OPShots=$S" "$@"
i=0; for n in e0 e1 e2 w0 w1 w2; do mv Saved/Shots/tour_0${i}_$n.png Saved/Look/$T/$n.png; i=$((i+1)); done; ls Saved/Look/$T
