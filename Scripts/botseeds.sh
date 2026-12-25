#!/bin/bash
# Bot matches without graphics in this copy, one queue slot per seed: Scripts/botseeds.sh <name> <rounds per seed> <seed...>   -> Saved/Logs/<name>_<seed>.log   (OPX: more switches)
R=$(cd "$(dirname "$0")/.." && pwd -W); N=$1; RN=$2; shift 2
for s in "$@"; do
	bash /d/Overprint/Scripts/kolejka.sh test "/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe" "$R/Overprint.uproject" -game -nullrhi -unattended -nosplash -nosound -NoLiveCoding \
		-OPBotStats=$RN -OPBotSeed=$s -benchmark -fps=60 $OPX -abslog="$R/Saved/Logs/${N}_$s.log"
done
