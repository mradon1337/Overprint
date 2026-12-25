#!/bin/bash
# Recoil over the network: host + one client that plays by itself, 100 ms +-30 of delay; compares pattern point and offset shot by shot.
# bash /d/Overprint/Scripts/kolejka.sh gpu bash Scripts/recoilnet.sh [seconds]
R="$(cd "$(dirname "$0")/.." && pwd -W)"; T=${1:-100}; X="/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe"
A="-game -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -nosplash -nosound -NoLiveCoding -OPNetLog"
timeout $((T + 30)) "$X" "$R/Overprint.uproject" "/Engine/Maps/Entry?listen?Bots=1" $A -abslog="$R/Saved/Logs/rnet_host.log" > /dev/null 2>&1 &
sleep 14
timeout $T "$X" "$R/Overprint.uproject" "127.0.0.1" $A -OPAuto -PktLag=100 -PktLagVariance=30 -abslog="$R/Saved/Logs/rnet_client.log" > /dev/null 2>&1 &
wait
python "$R/Scripts/recoilnet_an.py" "$R/Saved/Logs/rnet_client.log" "$R/Saved/Logs/rnet_host.log"
