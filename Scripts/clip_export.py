# clip_export.py - the simplified mannequin body (as make_char.py uses it) with bone weights -> Saved/clip/body.json, for Scripts/clip_test.py (offline). Run: bash Scripts/pyrun.sh Scripts/clip_export.py
import sys, os, json
import unreal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
SM = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"
dm = unreal.DynamicMesh()
dm, _ = unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(unreal.EditorAssetLibrary.load_asset(SM), dm, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
names = [str(b.name) for b in unreal.GeometryScript_BoneWeights.get_all_bones_info(dm)[1]]
unreal.GeometryScript_MeshSimplification.apply_simplify_to_triangle_count(dm, 11000, unreal.GeometryScriptSimplifyMeshOptions())
P = [(p.x, p.y, p.z) for p in unreal.GeometryScript_MeshQueries.get_all_vertex_positions(dm, False)[1].convert_vector_list_to_array()]
T = [(t.x, t.y, t.z) for t in unreal.GeometryScript_MeshQueries.get_all_triangle_indices(dm, False)[1].convert_triangle_list_to_array()]
W = []
for v in range(len(P)):
    acc = {}
    for w in unreal.GeometryScript_BoneWeights.get_vertex_bone_weights(dm, v)[1]: acc[w.bone_index] = acc.get(w.bone_index, 0) + w.weight
    W.append([(b, round(x, 4)) for b, x in acc.items() if x > 0.002])
out = os.path.join(HERE, "..", "Saved", "clip"); os.makedirs(out, exist_ok=True)
json.dump({"names": names, "P": P, "T": T, "W": W}, open(os.path.join(out, "body.json"), "w"))
print("PY: OK body verts %d tris %d maxid %d %d noweight %d" % (len(P), len(T), dm.get_triangle_count(), max(max(t) for t in T), sum(1 for w in W if not w)))
