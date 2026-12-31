#!/bin/bash
# One network run for old/new comparisons, deletes nothing: [PLAY=90] [FPS=144] Scripts/netab.sh <tag> "<both ends>" ["<host only>" ["<client only>"]]
# Packet settings go to both ends: each end delays (or drops) only what it sends itself. Then: python Scripts/bodylog_an.py <tag>...
# The time counts from the client's first frame with other players in it, so a slow start on a busy machine does not shorten the run.
R="$(cd "$(dirname "$0")/.." && pwd -W)"; TAG=$1; L="$R/Saved/Logs"
EXE="/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe"
C="-game -RenderOffscreen -windowed -ResX=640 -ResY=360 -unattended -nosplash -nosound -NoLiveCoding -OPNoSpread -OPNetLog -OPBodyLog -OPHeadLog ${SETS:--ini:GameUserSettings:[Overprint]:Preset=0,[Overprint]:RenderScale=50,[/Script/Engine.GameUserSettings]:FrameRateLimit=${FPS:-144}} $2"
PORT=${PORT:-$((7800 + RANDOM % 200))}      # its own port: another test host on this machine must not get our client
export MSYS_NO_PATHCONV=1
for f in "$L/nethost_$TAG.body" "$L/netclient_$TAG.body"; do [ -f "$f" ] && : > "$f"; done
waitfor() { for i in $(seq 1 ${WAIT:-420}); do [ -s "$1" ] && return 0; sleep 1; done; echo "nothing in $1"; return 1; }
timeout 900 "$EXE" "$R/Overprint.uproject" "${URL:-/Engine/Maps/Entry?listen?Bots=1}" $C $3 -port=$PORT -abslog="$L/nethost_$TAG.log" > /dev/null 2>&1 & H=$!
K=
if waitfor "$L/nethost_$TAG.body"; then
	timeout 900 "$EXE" "$R/Overprint.uproject" "127.0.0.1:$PORT" $C -OPAuto $4 -abslog="$L/netclient_$TAG.log" > /dev/null 2>&1 & K=$!
	waitfor "$L/netclient_$TAG.body" && sleep ${PLAY:-90}
fi
kill $K $H 2>/dev/null; wait
