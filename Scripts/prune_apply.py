import unreal, re
ar = unreal.AssetRegistryHelpers.get_asset_registry()
A = "/Game/Characters/Mannequins/Anims/"
roots = ["/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple", "/Game/Weapons/Rifle/Meshes/SM_Rifle", "/Game/Weapons/Pistol/Meshes/SM_Pistol",
         "/Game/Materials/M_Suit", "/Game/Materials/M_Prop", "/Game/Materials/M_Flash"]
named = ["Rifle/MF_Rifle_Idle_ADS","Rifle/MM_Rifle_Fire","Rifle/MM_Rifle_Reload","Rifle/MM_Rifle_Equip","Rifle/Jump/MM_Rifle_Jump_Start","Rifle/Jump/MM_Rifle_Jump_Fall_Loop","Rifle/Jump/MM_Rifle_Jump_RecoveryAdditive",
 "Pistol/MF_Pistol_Idle_ADS","Pistol/MM_Pistol_Fire","Pistol/MM_Pistol_Reload","Pistol/MM_Pistol_Equip","Pistol/Jump/MM_Pistol_Jump_Start","Pistol/Jump/MM_Pistol_Jump_Fall_Loop","Pistol/Jump/MM_Pistol_Jump_RecoveryAdditive",
 "Unarmed/MM_Idle","Unarmed/Jump/MM_Jump","Unarmed/Jump/MM_Fall_Loop",
 "Death/MM_Death_Front_01","Death/MM_Death_Front_02","Death/MM_Death_Front_03","Death/MM_Death_Back_01","Death/MM_Death_Left_01","Death/MM_Death_Right_01"]
dirs = ["Fwd","Fwd_Right","Right","Bwd_Right","Bwd","Bwd_Left","Left","Fwd_Left"]
for d in ["Rifle","Pistol","Unarmed"]:
    for k in ["Walk","Jog"]:
        for x in dirs: named.append("%s/%s/MF_%s_%s_%s" % (d,k,d,k,x))
roots += [A + n for n in named]
seen = set(); stack = list(roots)
opts = unreal.AssetRegistryDependencyOptions(); opts.include_soft_package_references = False; opts.include_hard_package_references = True
opts.include_searchable_names = False; opts.include_soft_management_references = False; opts.include_hard_management_references = False
while stack:
    p = stack.pop()
    if p in seen: continue
    seen.add(p)
    for d in (ar.get_dependencies(unreal.Name(p), opts) or []):
        s = str(d)
        if s.startswith("/Game/") and s not in seen: stack.append(s)
allp = []
for sub in ["/Game/Characters", "/Game/Weapons"]:
    for a in ar.get_assets_by_path(sub, recursive=True): allp.append(str(a.package_name))
import os
proj = unreal.Paths.project_content_dir()
tot = 0; keep = 0
for p in sorted(allp):
    f = os.path.join(proj, p[len("/Game/"):] + ".uasset")
    sz = os.path.getsize(f) if os.path.exists(f) else 0
    if p in seen: keep += sz
    else:
        tot += sz; print("PY: UNREF %d %s" % (sz, p)); unreal.EditorAssetLibrary.delete_asset(p)
print("PY: unreferenced total %.1f MB, kept %.1f MB, roots %d closure %d" % (tot/1048576.0, keep/1048576.0, len(roots), len(seen)))
