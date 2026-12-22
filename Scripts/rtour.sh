#!/bin/bash
# regenerate wall/floor materials, run the tour into Saved/Tour/<tag>, make the contact sheet: Scripts/rtour.sh <tag>
cd "$(dirname "$0")/.."; T=$1
bash Scripts/materials.sh > /dev/null 2>&1; bash Scripts/kit.sh materials 2>&1 | grep -E "S0 |S1 |rror" | sort -u | cut -c1-140
bash Scripts/tourwk.sh $T -NoLiveCoding 2>&1 | head -2
cd Saved/Tour/$T && powershell -File ../../../Scripts/sheetwk.ps1 -Out sheet1.png -W 800 -Files tour_16_v_rynek_w.png,tour_18_v_zaulek.png,tour_03_Rynek.png,tour_19_v_along_w.png,tour_36_v_wall_1m.png,tour_33_v_plac.png
powershell -File ../../../Scripts/sheetwk.ps1 -Out sheet2.png -W 800 -Files tour_21_v_dziedz.png,tour_22_v_siteA_att.png,tour_26_v_siteB_att.png,tour_30_v_szewska.png,tour_37_v_wall_5m.png,tour_32_v_pasaz_a.png
