#!/bin/bash
# Fixed-view tour of this copy: Scripts/tourwk.sh <tag> [more args]  -> Saved/Tour/<tag>/tour_NN_name.png (1920x1080, offscreen, silent)
cd "$(dirname "$0")/.."; T=$1; shift; rm -f Saved/Shots/tour_*.png; mkdir -p Saved/Tour/$T
bash Scripts/runwk.sh ${TT:-220} 1920 1080 tour_$T -OPTour "$@"
mv Saved/Shots/tour_*.png Saved/Tour/$T/ 2>/dev/null; ls Saved/Tour/$T | wc -l
grep -E "OPDRESS|Error:|Fatal|Assert" Saved/Logs/tour_$T.log | grep -v "HttpListener\|ModelContext\|EnhancedInput" | cut -c1-220 | head -10
