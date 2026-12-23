#!/bin/bash
# Fixed pictures of the night look (courtyard A, its lane, close-ups): Scripts/nightshot.sh <tag> [set: main|close|map] [project root] [more args]
# -> Saved/Night/<tag>/tour_NN_<name>.png, 2560x1440, offscreen, silent.
cd "$(dirname "$0")/.."; T=$1; SET=${2:-main}; ROOT=${3:-.}; if [ $# -ge 3 ]; then shift 3; else shift $#; fi
case $SET in
 main)  S="a1,52.5,17.5,165,20,-2;a2,62.2,24.2,165,222,-2;eye_a3,53,23.5,165,-33,-3;lane1,30.5,22,165,0,-1;lane2,40,23.2,165,-6,-1";;
 close) S="floor,55,20,100,30,-55;wall,61.9,21.2,165,0,0;window,53.2,15.5,170,180,0;stall,30.9,18.3,165,-90,-18;crates,56,20.8,165,100,-18";;
 map)   S="rynek,30.5,57.5,165,0,-2;szewska,30.5,75.5,165,0,-2;siteB,71.5,71.5,165,20,-3;spawn,9.5,50.5,165,0,-2";;
 *) S="$SET";;
esac
OUT=$(pwd -W)/Saved/Night/$T; mkdir -p $OUT; rm -f $ROOT/Saved/Shots/tour_*.png
bash $ROOT/Scripts/runwk.sh ${OPT:-600} 2560 1440 night_$T -OPTour "-OPShots=$S" -NoLiveCoding "$@"
mv $ROOT/Saved/Shots/tour_*.png $OUT/ 2>/dev/null; ls $OUT
grep -E "Error:|Fatal|Assert" $ROOT/Saved/Logs/night_$T.log | grep -v "HttpListener\|ModelContext\|EnhancedInput" | cut -c1-220 | head -10
