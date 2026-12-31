#!/bin/bash
# Map and dressing checks of this copy without graphics: Scripts/checkwk.sh -> Saved/Logs/chk_map.log, chk_dress.log
R=$(cd "$(dirname "$0")/.." && pwd -W); E=/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe
G="-game -nullrhi -unattended -nosplash -nosound -NoLiveCoding"
[ "$1" != dress ] && bash /d/Overprint/Scripts/kolejka.sh test timeout 400 "$E" "$R/Overprint.uproject" $G -OPWatch -OPMapCheck -abslog="$R/Saved/Logs/chk_map.log"
[ "$1" != map ] && bash /d/Overprint/Scripts/kolejka.sh test timeout 400 "$E" "$R/Overprint.uproject" $G -OPDressCheck -abslog="$R/Saved/Logs/chk_dress.log"
grep -hE "OPCHECK" Saved/Logs/chk_map.log 2>/dev/null | sed 's/.*Display: //' | grep -E "MISS|FAIL|RESULT|capsule|long line"
grep -hE "OPDRESS|OPGROUND|OPMARKS|OPWALLCHECK|OPSCENE|OPLANTERNS|OPNATCHECK|OPSTACK" Saved/Logs/chk_dress.log 2>/dev/null | sed 's/.*Display: //'
