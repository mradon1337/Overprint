# Lets OPLightContact read mesh triangles in the packaged game (bAllowCPUAccess); without it contact shading falls back to bounding boxes there.
# Run once after meshes were merged / added: bash Scripts/kitrun_py.sh Scripts/make_contact_access.py
import unreal
n = 0; seen = 0
for path in ["/Game/Kit", "/Game/Weapons", "/Game/LevelPrototyping"]:
    for a in unreal.EditorAssetLibrary.list_assets(path, recursive=True, include_folder=False):
        d = unreal.EditorAssetLibrary.find_asset_data(a)
        if str(d.asset_class_path.asset_name) != "StaticMesh":
            continue
        seen += 1
        sm = unreal.EditorAssetLibrary.load_asset(a)
        if sm.get_editor_property("allow_cpu_access"):
            continue
        sm.set_editor_property("allow_cpu_access", True)
        unreal.EditorAssetLibrary.save_asset(a)
        n += 1
unreal.log("OK: contact CPU access set on %d of %d static meshes" % (n, seen))
