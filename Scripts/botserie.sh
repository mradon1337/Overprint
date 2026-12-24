#!/bin/bash
# Bot series without graphics, one queue slot per game: Scripts/botserie.sh <tag> <rounds> <atk level> <def level> <seed> [seed...]
R=$(cd "$(dirname "$0")/.." && pwd -W); TAG=$1; N=$2; A=$3; D=$4; shift 4
mkdir -p "$R/Saved/Logs"
for S in "$@"; do
	L="$R/Saved/Logs/bot_${TAG}_$A${D}_$S.log"
	bash /d/Overprint/Scripts/kolejka.sh test "/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe" "$R/Overprint.uproject" -game -nullrhi -unattended -nosplash -nosound -NoLiveCoding \
		-OPBotStats=$N -OPBotLevelAtk=$A -OPBotLevelDef=$D -OPBotSeed=$S -benchmark -fps=60 $OPX -abslog="$L" > /dev/null 2>&1
	grep -a "OPBOTSTATS" "$L" | head -${LINES_OUT:-6}
done
