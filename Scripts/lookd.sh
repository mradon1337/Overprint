# (temporary helper) Low preset, street view d only
cd "$(dirname "$0")/.."; T=$1; shift; mkdir -p Saved/Look/$T; rm -f Saved/Shots/tour_00_d.png
INI=Saved/Config/WindowsEditor/GameUserSettings.ini; cp $INI Saved/Look/ini.bak
printf '\nPreset=0\nRenderScale=75\nAA=1\nShadows=1\nDecor=1\nEffects=0\nPostFx=0\n' >> $INI
bash Scripts/runwk.sh 600 1280 720 lookd_$T -OPTour -OPTourClean -NoLiveCoding "-OPShots=d,75.5,47.5,165,-90,-1" "$@"
cp Saved/Look/ini.bak $INI; mv Saved/Shots/tour_00_d.png Saved/Look/$T/d.png
