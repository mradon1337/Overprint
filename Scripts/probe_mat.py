import unreal
lib = unreal.MaterialEditingLibrary
m = unreal.load_asset("/Game/Kit/Materials/M_Kit")
try:
    lib.get_statistics(m)
    print("OK: fine")
except Exception as e:
    t = str(e)
    import re
    for l in t.split("\n"):
        if "error" in l.lower() or "Material.ush" in l: print("ERROR: " + l[:300])
