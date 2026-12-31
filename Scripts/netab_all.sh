#!/bin/bash
# Old against new network code in turns, same programs: Scripts/netab_all.sh <first number> <conditions...>   (c0 = 0 ms, c4 = 40 ms with jitter, cl = 40 ms with 2 % loss, ch = 250 ms frames on both ends)
# Only on a quiet machine: it prints the processor load before each pair; the user must not be playing anything.
cd "$(dirname "$0")/.."; i=$1; shift
for n in "$@"; do
case $n in c0) a="";; c4) a="-PktLag=20 -PktLagVariance=10";; cl) a="-PktLag=20 -PktLoss=2";; ch) a="-PktLag=20 -OPHitch=250";; *) exit 1;; esac
echo "$n$i $(date +%T) load $(powershell -c '(Get-CimInstance Win32_Processor).LoadPercentage')"
bash Scripts/netab.sh ${n}o$i "$a -OPNetOld" "-OPHeadDrill"
bash Scripts/netab.sh ${n}n$i "$a" "-OPHeadDrill"
i=$((i+1)); done
