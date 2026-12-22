import unreal
sm = unreal.load_asset("/Game/Kit/Nature/SM_BougainWall")
print("PY: mats", [m.get_name() if m else None for m in sm.static_materials and [x.material_interface for x in sm.static_materials]])
mi = unreal.load_asset("/Game/Materials/Kit/MI_BougainOrange")
lib = unreal.MaterialEditingLibrary
print("PY: acc", lib.get_material_instance_scalar_parameter_value(mi, "AccAmt"), lib.get_material_instance_scalar_parameter_value(mi, "Mode"), lib.get_material_instance_vector_parameter_value(mi, "CAccent"))
print("PY: parent", mi.get_editor_property("parent").get_name())
