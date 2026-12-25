#!/bin/bash
# GPU cost of three looks on the same geometry, alternating, 2560x1440 High: g2 = now, g1 = scalanie 2c667a5, g0 = v0.7.0 look (dcb296e). Scripts/lookperf3.sh [rounds]
# Commit Content first. Run as one command under "kolejka.sh cisza". Compare the minima.
cd "$(dirname "$0")/.."; N=${1:-3}
[ -z "$(git status --porcelain Content)" ] || { echo "Content has uncommitted changes"; exit 1; }
for r in $(seq $N); do
  bash Scripts/runwk.sh 400 2560 1440 p3_g2_$r -OPPerf -OPPerfAB -NoLiveCoding
  bash Scripts/lookg1.sh bash Scripts/runwk.sh 400 2560 1440 p3_g1_$r -OPPerf -OPPerfAB -NoLiveCoding
  bash Scripts/lookbase.sh bash Scripts/runwk.sh 400 2560 1440 p3_g0_$r -OPPerf -OPPerfAB -NoLiveCoding -OPNoGlow
done
for f in Saved/Logs/p3_g?_?.log; do echo "== $f"; grep -o "OPPERFAB.*" $f; done
