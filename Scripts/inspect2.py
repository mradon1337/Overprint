import unreal
def p(s): print("PY: "+str(s))
for n in ["Rifle/Meshes/SKM_Rifle","Pistol/Meshes/SKM_Pistol"]:
    a=unreal.load_asset("/Game/Weapons/"+n)
    b=a.get_bounds()
    p((n, b.origin, b.box_extent, [str(m.material_interface.get_name()) for m in a.materials]))
