#!/bin/bash
# The v0.7.0 look in this copy: puts the old material assets in place, runs "$@" with all levers off, puts the current ones back. Commit first!
cd "$(dirname "$0")/.."; OLD=c054131; MATS="Content/Kit/Materials Content/Kit/Meshes Content/Materials/Kit Content/Light/MPC_OPLight.uasset"
[ -z "$(git status --porcelain Content)" ] || { echo "Content has uncommitted changes"; exit 1; }
trap 'git checkout -q HEAD -- $MATS' EXIT
git checkout -q $OLD -- $MATS
"$@" -OPNoContact -OPNoSpec -OPNoCloseDetail -OPNoHue -OPOldGrade -OPOldLight -OPNoLampShadow
