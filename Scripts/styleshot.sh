#!/bin/bash
# The comparison views of the art-direction prototypes (branch styl): Scripts/styleshot.sh <style 0-3> <tag> [views] [more args]
# -> Saved/Style/<tag>/tour_NN_<view>.png, 2560x1440, offscreen, silent.
cd "$(dirname "$0")/.."; S=$1; T=$2; V=${3:-v_dziedz,v_rynek_w,v_along_w,v_teams}; if [ $# -ge 3 ]; then shift 3; else shift $#; fi
rm -f Saved/Shots/tour_*.png; mkdir -p Saved/Style/$T; rm -f Saved/Style/$T/*.png
bash Scripts/runwk.sh ${OPT:-600} 2560 1440 style_$T -OPTour -OPViews=$V -OPStyle=$S -NoLiveCoding "$@"
mv Saved/Shots/tour_*.png Saved/Style/$T/ 2>/dev/null; ls Saved/Style/$T
grep -E "OPSTYLE|Error:|Fatal|Assert" Saved/Logs/style_$T.log | grep -v "HttpListener\|ModelContext\|EnhancedInput" | cut -c1-220 | head -10
