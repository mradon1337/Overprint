import unreal
for n in ("T_KitNoiseBank", "T_KitNoiseBankD"):
    tp = "/Game/Kit/Textures/" + n
    if unreal.EditorAssetLibrary.does_asset_exist(tp): unreal.EditorAssetLibrary.delete_asset(tp)
print("PY: deleted noise banks")
