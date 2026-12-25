#!/bin/bash
# The look before "grafika2" (scalanie 2c667a5) on the current geometry in this copy: old material and mesh assets in place, no glow, runs "$@", puts the current ones back. Commit first!
cd "$(dirname "$0")/.."; OLD=${OLD:-2c667a5}; MATS="Content/Kit/Materials Content/Kit/Meshes Content/Materials Content/Light"
[ -z "$(git status --porcelain Content)" ] || { echo "Content has uncommitted changes"; exit 1; }
trap 'git checkout -q HEAD -- $MATS' EXIT
git checkout -q $OLD -- $MATS
if [ "$OLD" = 2c667a5 ]; then "$@" -OPNoGlow; else "$@"; fi
