# prints pixel-shader instruction counts of the given materials: bash Scripts/pyrun.sh Scripts/mat_stats.py
import unreal
lib = unreal.MaterialEditingLibrary
names = ["/Engine/BasicShapes/BasicShapeMaterial", "/Game/Materials/M_Flat", "/Game/Materials/M_Paint", "/Game/Materials/M_PaintHemi", "/Game/Kit/Materials/M_Kit"] + ["/Game/Materials/M_Paint_S%d" % i for i in range(9)] + ["/Game/Kit/Materials/M_Kit_S%d" % i for i in range(12)]
for n in names:
    if not unreal.EditorAssetLibrary.does_asset_exist(n): continue
    m = unreal.load_asset(n)
    try:
        st = lib.get_statistics(m)
        print("PY: STAT %s ps=%d vs=%d samplers=%d" % (n.split("/")[-1], st.num_pixel_shader_instructions, st.num_vertex_shader_instructions, st.num_samplers))
    except Exception as e:
        print("PY: STAT %s ERROR %s" % (n, str(e)[:150]))
