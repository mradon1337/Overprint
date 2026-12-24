# GPU cost, alternating runs: Scripts/lookperf.sh  (new materials / v0.7.0 materials, twice each; 2560x1440, High)
cd "$(dirname "$0")/.."
OFF="-OPNoContact -OPNoSpec -OPNoCloseDetail -OPNoHue -OPOldGrade -OPOldLight -OPNoLampShadow"
MATS="Content/Kit/Materials Content/Kit/Meshes Content/Materials/Kit Content/Light"
for r in 1 2 3; do
  bash Scripts/runwk.sh 900 2560 1440 perf_new$r -OPPerf -OPPerfAB -NoLiveCoding
  git checkout -q c054131 -- $MATS
  bash Scripts/runwk.sh 900 2560 1440 perf_old$r -OPPerf -OPPerfAB -NoLiveCoding $OFF
  git checkout -q HEAD -- $MATS
done
grep -h "OPPERFAB" Saved/Logs/perf_*.log | head -0
for f in Saved/Logs/perf_{new,old}?.log; do echo "== $f"; grep -o "OPPERFAB.*" $f; done
echo DONE
