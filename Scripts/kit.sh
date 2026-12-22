#!/bin/bash
# Regenerates the whole kit: materials, then meshes (+ OPKitTable_*.inc and Docs/stan/modele_tabela.md). Usage: bash Scripts/kit.sh [materials|meshes]
cd "$(dirname "$0")/.."
[ "$1" != "meshes" ] && bash Scripts/pyrun.sh Scripts/make_kit_materials.py 60; grep -E "LogPython: (OK|ERROR)" Saved/Logs/py.log | cut -c30-300
[ "$1" != "materials" ] && bash Scripts/pyrun.sh Scripts/make_kit.py 200; grep -E "LogPython: (OK|ERROR)" Saved/Logs/py.log | cut -c30-300
