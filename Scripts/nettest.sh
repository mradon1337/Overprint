#!/bin/bash
# usage: run.sh <tag> "<client extra args>" [host extra args]
TAG=$1; CARGS=$2; HARGS=$3
EXE="/d/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe"
rm -f /d/Overprint/Saved/Wk_postacie/Saved/Shots/client_*.png /d/Overprint/Saved/Wk_postacie/Saved/Shots/host_*.png
timeout ${HT:-200} "$EXE" "D:/Overprint/Saved/Wk_postacie/Overprint.uproject" "/Engine/Maps/Entry?listen?Bots=1" -game -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -nosplash -nosound -OPNoSpread $HARGS -abslog="D:/Overprint/Saved/Wk_postacie/Saved/Logs/nethost_$TAG.log" > /dev/null 2>&1 &
echo host $!
sleep 12
timeout ${CT:-175} "$EXE" "D:/Overprint/Saved/Wk_postacie/Overprint.uproject" "127.0.0.1" -game -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -nosplash -nosound -OPNoSpread -OPAuto -OPShots=5 $CARGS -abslog="D:/Overprint/Saved/Wk_postacie/Saved/Logs/netclient_$TAG.log" > /dev/null 2>&1 &
echo client $!
wait
