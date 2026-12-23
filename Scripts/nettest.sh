#!/bin/bash
# usage: [BOTS=0] nettest.sh <tag> "<client extra args>" [host extra args]
R="$(cd "$(dirname "$0")/.." && pwd -W)"
TAG=$1; CARGS=$2; HARGS=$3
EXE="/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe"
rm -f "$R"/Saved/Shots/client_*.png "$R"/Saved/Shots/host_*.png
timeout ${HT:-200} "$EXE" "$R/Overprint.uproject" "/Engine/Maps/Entry?listen?Bots=${BOTS:-1}" -game -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -nosplash -nosound -OPNoSpread $HARGS -abslog="$R/Saved/Logs/nethost_$TAG.log" > /dev/null 2>&1 &
echo host $!
sleep 12
timeout ${CT:-175} "$EXE" "$R/Overprint.uproject" "127.0.0.1" -game -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -nosplash -nosound -OPNoSpread -OPAuto -OPShots=5 $CARGS -abslog="$R/Saved/Logs/netclient_$TAG.log" > /dev/null 2>&1 &
echo client $!
wait
