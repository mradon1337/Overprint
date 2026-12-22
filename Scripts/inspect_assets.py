import unreal
reg = unreal.AssetRegistryHelpers.get_asset_registry()
base="/Game/Characters/Mannequins"
def p(s): print("PY: "+s)
sk = unreal.load_asset(base+"/Meshes/SK_Mannequin")
p("skeleton %s"%sk)
for n in ["SKM_Manny_Simple","SKM_Quinn_Simple"]:
    m = unreal.load_asset(base+"/Meshes/"+n)
    p("%s skel=%s bounds=%s"%(n, m.get_editor_property("skeleton"), m.get_bounds()))
    p(" mats=%s"%[str(x.material_interface.get_name()) for x in m.materials])
    p(" sockets=%s"%[s.socket_name for s in m.get_editor_property("sockets")] if hasattr(m,"sockets") else "")
m = unreal.load_asset(base+"/Meshes/SKM_Manny_Simple")
sks = m.get_editor_property("skeleton")
bones=[str(sks.get_editor_property("bone_tree")) ] if False else []
import re
for a in reg.get_assets_by_path(base+"/Anims", recursive=True):
    if a.asset_class_path.asset_name=="AnimSequence":
        s=a.get_asset()
        p("%s len=%.2f frames=%d rm=%s rate=%.1f addt=%s"%(str(a.package_name).split("/Anims/")[1], s.get_editor_property("sequence_length"), s.get_editor_property("number_of_sampled_frames") if False else 0, s.get_editor_property("enable_root_motion"), s.get_editor_property("rate_scale"), s.get_editor_property("additive_anim_type")))
for n in ["Rifle/Meshes/SKM_Rifle","Pistol/Meshes/SKM_Pistol"]:
    m=unreal.load_asset("/Game/Weapons/"+n)
    p("%s bounds=%s sockets=%s"%(n,m.get_bounds(),[ (s.socket_name,s.relative_location,s.relative_rotation) for s in m.get_editor_property("sockets")]))
