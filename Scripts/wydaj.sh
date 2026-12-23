#!/bin/bash
# Scripts/wydaj.sh <version> <description>: Dist_test -> ZIP -> run of the unpacked ZIP -> GitHub release -> Dist.
# Publishes to the public repository (Scripts/publish.sh). Notes of the release: Saved/Release/opis-<version>.md.
V=$1; DESC=$2; [ -n "$V" ] && [ -n "$DESC" ] || { echo "usage: Scripts/wydaj.sh vX.Y.Z \"description\""; exit 2; }
cd "$(dirname "$0")/.."; ROOT=$(pwd -W); W=$(cygpath -w "$(pwd)"); R=Saved/Release; REPO=${REPO:-mradon1337/Overprint}
[ -f $R/opis-$V.md ] || { echo "STOP: brak $R/opis-$V.md"; exit 1; }
rc() { MSYS2_ARG_CONV_EXCL='*' robocopy "$W\\Dist_test\\Windows" "$1" /E /XD "$W\\Dist_test\\Windows\\Overprint\\Saved" "$W\\Dist_test\\Windows\\Engine\\Saved" $2 $3 $4 /R:1 /W:1 /NFL /NDL /NJH /NJS /NP; }
rc "$W\\Saved\\Release\\Overprint-$V" /XF 'Manifest_*.txt' '*.pdb'
cp Docs/wydanie/LICENCJA.txt $R/Overprint-$V/
find $R/Overprint-$V -iname Saved -o -iname "*.pdb" -o -iname "*.log"
(cd $R; /c/Windows/System32/tar.exe -a -c -f Overprint-$V-win64.zip Overprint-$V; mkdir -p proba-$V; /c/Windows/System32/tar.exe -x -f Overprint-$V-win64.zip -C proba-$V; diff -rq Overprint-$V proba-$V/Overprint-$V && echo ZGODNE)
timeout 170 $R/proba-$V/Overprint-$V/Overprint/Binaries/Win64/Overprint.exe -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -unattended -nosound -OPWatch -OPShots=30 -abslog=$ROOT/Saved/Logs/zip.log >/dev/null 2>&1
grep -hE "OPLOAD done|OPMATCH round|Fatal|Ensure|Error:" Saved/Logs/zip.log | grep -v EnhancedInput | cut -c1-160
grep -q "OPMATCH round" Saved/Logs/zip.log || { echo "STOP: brak rundy"; exit 1; }
set -o pipefail
bash Scripts/publish.sh $V "$DESC" 2>&1 | tail -4 || exit 1
set +o pipefail
gh release create $V $R/Overprint-$V-win64.zip -R $REPO --verify-tag --prerelease --title "Overprint $V" --notes-file $R/opis-$V.md
gh release view $V -R $REPO --json assets -q '.assets[0].digest'; sha256sum $R/Overprint-$V-win64.zip | cut -c1-64
if tasklist | grep -qi "^Overprint"; then echo "GRA DZIALA: Dist nie ruszony"
else
  rc "$W\\Dist\\Windows"
  for f in $(cd Dist_test/Windows && find . -path ./Overprint/Saved -prune -o -path ./Engine/Saved -prune -o -type f \( -name "*.exe" -o -name "*.pak" -o -name "*.ucas" -o -name "*.utoc" \) -print); do cmp -s Dist_test/Windows/$f Dist/Windows/$f || echo ROZNE $f; done
  echo DIST GOTOWY
fi
[ -d Dist_test/Windows/Overprint/Saved/OPLight ] && mkdir -p Dist/Windows/Overprint/Saved/OPLight && cp -r Dist_test/Windows/Overprint/Saved/OPLight/. Dist/Windows/Overprint/Saved/OPLight/
