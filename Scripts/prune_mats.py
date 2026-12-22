import unreal
suit = unreal.EditorAssetLibrary.load_asset("/Game/Materials/M_Suit")
m = unreal.EditorAssetLibrary.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
old = m.get_editor_property("materials")
new = [unreal.SkeletalMaterial(material_interface=suit, material_slot_name=s.material_slot_name) for s in old]
m.set_editor_property("materials", new)
print("PY: after", [str(x.material_interface.get_path_name()) for x in m.get_editor_property("materials")])
unreal.EditorAssetLibrary.save_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
