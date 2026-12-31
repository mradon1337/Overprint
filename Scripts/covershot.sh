#!/bin/bash
# Close-ups of every cover piece from 2 m: Scripts/covershot.sh <tag> [more args] -> Saved/Look/<tag>/cv_*.png
cd "$(dirname "$0")/.."; T=$1; shift; mkdir -p Saved/Look/$T Saved/Shots
bash Scripts/runwk.sh 300 2560 1440 cover_$T -OPCoverShot -NoLiveCoding "$@"
mv Saved/Shots/cv_*.png Saved/Shots/br_*.png Saved/Look/$T/; ls Saved/Look/$T | wc -l
