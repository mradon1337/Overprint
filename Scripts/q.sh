# 2x2 sheet of one run: bash Scripts/q.sh <tag>
cd "$(dirname "$0")/.."; d=Saved/Style/$1; f=$(ls $d/tour_*.png | tr '\n' ',' | sed 's/,$//')
powershell -NoProfile -ExecutionPolicy Bypass -File Scripts/stylesheet.ps1 -Files "$f" -Out Saved/Style/$1.png
