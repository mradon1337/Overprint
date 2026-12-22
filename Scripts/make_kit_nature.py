# Generator of the nature / life / skyline kit.
# Run:  bash Scripts/kitrun_py.sh Scripts/make_materials_nature.py   (materials first, only when they changed)
#       bash Scripts/kitrun_py.sh Scripts/make_kit_nature.py        (all pieces)
#       OP_KIT_ONLY=Olive,Cypress bash Scripts/kitrun_py.sh Scripts/make_kit_nature.py   (only names containing these words)
# Writes static meshes to /Game/Kit/Nature, /Game/Kit/Life, /Game/Kit/Skyline (Content/Kit/...) and the piece table
# Source/Overprint/OPKitNaturePieces.inc (included by OPKitNature.cpp) + Saved/kit_pieces.json.
# Geometry comes from Scripts/nature_geo.py (pure python); pieces live in kit_pieces_nature.py / kit_pieces_life.py / kit_pieces_sky.py.
import unreal, sys, os, math, json, traceback, importlib

HERE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + "Scripts"
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import nature_geo as G
importlib.reload(G)
import kit_registry as R
importlib.reload(R)

EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
MAT_DIR = "/Game/Materials/Kit/"

def vec(p): return unreal.Vector(p[0], p[1], p[2])

def to_dynamic(mesh, slot_order):
    dm = unreal.DynamicMesh()
    used = 0
    for mid, slot in enumerate(slot_order):
        tris = mesh.sec.get(slot, [])
        if not tris:
            continue
        remap = {}; order = []
        for t in tris:
            for i in t:
                if i not in remap:
                    remap[i] = len(order); order.append(i)
        buf = unreal.GeometryScriptSimpleMeshBuffers()
        buf.set_editor_property("vertices", [vec(mesh.P[i]) for i in order])
        buf.set_editor_property("normals", [vec(mesh.N[i]) for i in order])
        buf.set_editor_property("uv0", [unreal.Vector2D(mesh.UV[i][0], mesh.UV[i][1]) for i in order])
        if mesh.use_uv1:
            buf.set_editor_property("uv1", [unreal.Vector2D(mesh.UV1[i][0], mesh.UV1[i][1]) for i in order])
            buf.set_editor_property("uv2", [unreal.Vector2D(mesh.UV1[i][2], 0.0) for i in order])
        buf.set_editor_property("vertex_colors", [unreal.LinearColor(*mesh.C[i]) for i in order])
        buf.set_editor_property("triangles", [unreal.IntVector(remap[a], remap[b], remap[c]) for a, b, c in tris])
        unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(dm, buf, mid)
        used += len(tris)
    return dm

def collision_proxy(spec):
    """returns a tiny Mesh for the collision generator: cylinder (r, h, z0) or box"""
    m = G.Mesh()
    kind = spec[0]
    if kind == "cyl":
        _, r, h, z0 = spec
        G.lathe(m, "c", [(r, z0), (r, z0 + h)], 16)
        G.lathe(m, "c", [(0.01, z0 + h), (r, z0 + h)], 16)
        G.lathe(m, "c", [(r, z0), (0.01, z0)], 16)
    else:
        _, sx, sy, sz, cx, cy, cz = spec
        G.box(m, "c", (cx, cy, cz), (sx, sy, sz))
    return m

def commit(p):
    folder = "/Game/Kit/" + p.folder
    name = "SM_" + p.name
    full = folder + "/" + name
    if not EAL.does_directory_exist(folder):
        EAL.make_directory(folder)
    sm = EAL.load_asset(full) if EAL.does_asset_exist(full) else None
    slots = list(p.slots.keys())
    mats = [unreal.load_asset(MAT_DIR + p.slots[s]) for s in slots]
    for lod, mesh in enumerate(p.lods):
        dm = to_dynamic(mesh, slots)
        if sm is None:
            no = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
            for k, v in (("enable_recompute_normals", False), ("enable_recompute_tangents", True), ("enable_remove_degenerates", False), ("generate_lightmap_u_vs", False), ("emit_transaction", False)):
                try: no.set_editor_property(k, v)
                except Exception: pass
            res = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dm, full, no)
            sm = res[0] if isinstance(res, (tuple, list)) else res
            if not sm:
                raise RuntimeError("create_new_static_mesh_asset failed: " + str(res))
        o = unreal.GeometryScriptCopyMeshToAssetOptions()
        o.set_editor_property("replace_materials", lod == 0)
        o.set_editor_property("new_materials", mats)
        o.set_editor_property("new_material_slot_names", [unreal.Name(s) for s in slots])
        o.set_editor_property("enable_recompute_normals", False)
        o.set_editor_property("enable_recompute_tangents", True)
        o.set_editor_property("enable_remove_degenerates", False)
        try:
            o.set_editor_property("generate_lightmap_u_vs", unreal.GeometryScriptGenerateLightmapUVOptions.DO_NOT_GENERATE_LIGHTMAP_U_VS)
        except Exception:
            print("PY: lightmap enum: " + str([n for n in dir(unreal.GeometryScriptGenerateLightmapUVOptions) if n.isupper()]))
        o.set_editor_property("emit_transaction", False)
        t = unreal.GeometryScriptMeshWriteLOD(); t.set_editor_property("lod_index", lod)
        unreal.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(dm, sm, o, t)
    sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    if sub:
        sub.set_lod_screen_sizes(sm, p.screen_sizes[:len(p.lods)])
    if p.collision:
        try:
            cm = to_dynamic(collision_proxy(p.collision), ["c"])
            co = unreal.GeometryScriptCollisionFromMeshOptions()
            co.set_editor_property("method", unreal.GeometryScriptCollisionGenerationMethod.CAPSULES if p.collision[0] == "cyl" else unreal.GeometryScriptCollisionGenerationMethod.ALIGNED_BOXES)
            co.set_editor_property("emit_transaction", False)
            unreal.GeometryScript_Collision.set_static_mesh_collision_from_mesh(cm, sm, co)
        except Exception as e:
            print("PY: collision failed for " + p.name + ": " + str(e))
    elif sub:
        sub.remove_collisions(sm)
    EAL.save_asset(full)
    return full

def main():
    only = [w for w in os.environ.get("OP_KIT_ONLY", "").split(",") if w]
    import kit_pieces_nature, kit_pieces_life, kit_pieces_sky
    R.PIECES.clear()
    for mod in (kit_pieces_nature, kit_pieces_life, kit_pieces_sky):
        importlib.reload(mod)
    done = []
    for p in R.PIECES:
        if only and not any(w.lower() in p.name.lower() for w in only):
            continue
        try:
            p.build()
            full = commit(p)
            done.append(p)
            tris = [m.tri_count() for m in p.lods]
            lo, hi = p.lods[0].bounds()
            print("PY: OK %s lods=%s tris=%s size=%.0fx%.0fx%.0f" % (p.name, len(p.lods), tris, hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]))
        except Exception as e:
            print("PY: ERROR piece " + p.name + ": " + str(e))
            traceback.print_exc()
    R.write_table([p for p in R.PIECES if p.built], os.path.dirname(HERE) + "/Source/Overprint/OPKitNaturePieces.inc", os.path.dirname(HERE) + "/Saved/kit_pieces.json")
    print("PY: done %d pieces" % len(done))

main()
