#!/bin/bash
# Scripts/shots150.sh <folder tag> [name prefixes]: 2560x1440 eye-level pictures without characters -> Saved/Tour/<tag>
cd "$(dirname "$0")/.."; T=$1; shift
TT=580 RX=2560 RY=1440 bash /d/Overprint/Scripts/kolejka.sh gpu bash Scripts/tourwk.sh $T -NoLiveCoding -OPTourClean "-OPShots=$(python Scripts/shots150.py "$@")"
