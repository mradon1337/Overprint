# (temporary helper) reference pictures: all levers off, contact off, Low preset
OFF="-OPNoContact -OPNoSpec -OPNoCloseDetail -OPNoHue -OPOldGrade -OPOldLight -OPNoLampShadow"
INI=Saved/Config/WindowsEditor/GameUserSettings.ini
TT=900 bash Scripts/lookenemy.sh v4off $OFF
TT=900 bash Scripts/lookwk.sh v4nc -OPNoContact
cp $INI Saved/Look/ini.bak
printf '\nPreset=0\nRenderScale=75\nAA=1\nShadows=1\nDecor=1\nEffects=0\nPostFx=0\n' >> $INI
TT=900 bash Scripts/lookenemy.sh v4low
TT=900 bash Scripts/lookenemy.sh v4lowoff $OFF
cp Saved/Look/ini.bak $INI
echo DONE
