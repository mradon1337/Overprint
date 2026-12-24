# make_char.py - builds the two skinned team characters (SKM_Char_Attack / SKM_Char_Defend) in /Game/Characters/Team.
# Body = decimated Epic mannequin (fabric under-suit, vertex colour masks), gear = Scripts/char_design.py meshes skinned rigidly to bones.
# Materials: slot 0 suit, 1 armour, 2 team paint, 3 visor.   Run: bash Scripts/pyrun.sh Scripts/make_char.py
import sys, os, math, importlib
import unreal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import char_lib, char_body, char_design
for mod in (char_lib, char_body, char_design): importlib.reload(mod)
from char_design import *

OUT = "/Game/Characters/Team"
SRC = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"
BODY_TRIS = (11000, 4200, 1800)       # LOD0..2 of the whole character are simplified from the full merged mesh (see below)
LOD_TRIS = {"Attack": (30000, 12000, 4500), "Defend": (32000, 12500, 4700)}

def read_body():
    sm = unreal.EditorAssetLibrary.load_asset(SRC)
    dm = unreal.DynamicMesh()
    dm, _ = unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(sm, dm, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    return sm, dm

def bone_index_map(dm):
    infos = unreal.GeometryScript_BoneWeights.get_all_bones_info(dm)[1]
    return {str(b.name): b.index for b in infos}, [str(b.name) for b in infos]

def body_colors(dm, bidx, names):
    """vertex colour masks on the under-suit: R glove, G boot, B panel tone (per bone), A 1"""
    n = len(unreal.GeometryScript_MeshQueries.get_all_vertex_positions(dm, True)[1].convert_vector_list_to_array())
    cols = []
    for v in range(n):
        ws = unreal.GeometryScript_BoneWeights.get_vertex_bone_weights(dm, v)[1]
        acc = {}
        for w in ws: acc[names[w.bone_index]] = acc.get(names[w.bone_index], 0) + w.weight
        def tot(pred): return sum(w for k, w in acc.items() if pred(k))
        glove = tot(lambda k: k.startswith(("hand_", "index_", "middle_", "ring_", "pinky_", "thumb_")))
        boot = tot(lambda k: k.startswith(("foot_", "ball_")))
        dom = max(acc, key=acc.get) if acc else "root"
        tone = (sum(ord(c) for c in dom.split("_twist")[0].rstrip("_lr")) % 17) / 17.0
        reg = 0.2 if dom.startswith(('head', 'neck')) else (0.6 if dom.startswith(('pelvis', 'spine', 'clavicle')) else 1.0)
        cols.append(unreal.LinearColor(min(1.0, glove), min(1.0, boot), tone, reg))
    return cols

def set_colors(dm, cols):
    cl = unreal.GeometryScript_List.convert_array_to_color_list(cols)
    unreal.GeometryScript_VertexColors.set_mesh_per_vertex_colors(dm, cl)

def copy_skin(dm, gm, names):
    """vertices marked "@prefix,prefix|_side" (char_design.skin) take the blended weights of the nearest body vertices whose main bone fits:
    the cloth then bends, twists and stretches exactly like the body it covers. The same bones on both sides of a seam give the same motion."""
    pos = unreal.GeometryScript_MeshQueries.get_all_vertex_positions(dm, True)[1].convert_vector_list_to_array()
    body = []
    for v, p in enumerate(pos):
        acc = {}
        for w in unreal.GeometryScript_BoneWeights.get_vertex_bone_weights(dm, v)[1]:
            if w.weight > 0.004: acc[names[w.bone_index]] = acc.get(names[w.bone_index], 0) + w.weight
        if acc: body.append((max(acc, key=acc.get), (p.x, p.y, p.z), acc))
    grids = {}; C = 4.0
    def grid(key):
        if key not in grids:
            pre, _, side = key[1:].partition("|"); pre = tuple(pre.split(",")); g = {}
            for b in body:
                if b[0].startswith(pre) and (not side or b[0].endswith(side) or not b[0].endswith(("_l", "_r"))):
                    g.setdefault(tuple(int(math.floor(c / C)) for c in b[1]), []).append(b)
            grids[key] = g
        return grids[key]
    memo = {}; n = 0
    for i, ws in enumerate(gm.W):
        key = ws[0][0]
        if not key.startswith("@"): continue
        p = gm.P[i]; mk = (key,) + tuple(round(c, 2) for c in p)
        if mk not in memo:
            g = grid(key); c0 = tuple(int(math.floor(c / C)) for c in p); near = []
            for R in range(1, 9):
                near = [(sum((a - b) ** 2 for a, b in zip(p, q[1])), k, q[2]) for x in range(-R, R + 1) for y in range(-R, R + 1) for z in range(-R, R + 1) for k, q in enumerate(g.get((c0[0] + x, c0[1] + y, c0[2] + z), ()))]
                if len(near) >= 6 and sorted(q[0] for q in near)[5] <= (R * C) ** 2: break
            acc = {}
            near.sort(key=lambda q: q[0])
            for d, _, a in near[:6]:
                for bn, w in a.items(): acc[bn] = acc.get(bn, 0) + w / (d + 1.0)
            top = sorted(acc.items(), key=lambda q: -q[1])[:8]; tot = sum(w for _, w in top)
            if not top: raise RuntimeError("no body under " + str(mk))
            memo[mk] = [(bn, w / tot) for bn, w in top]
        gm.W[i] = memo[mk]; n += 1
    print("PY: copied weights for %d of %d gear vertices" % (n, len(gm.W)))

def append_gear(dm, gm, bidx):
    """append GMesh to dm; per material one buffer; returns the number of vertices appended"""
    base = len(unreal.GeometryScript_MeshQueries.get_all_vertex_positions(dm, True)[1].convert_vector_list_to_array())
    cnt = 0; order = []
    for mid in sorted(set(gm.M)):
        idx = [i for i, mm in enumerate(gm.M) if mm == mid]
        used = {}; verts = []; nrm = []; uvs = []; cols = []; tris = []; ids = []
        for ti in idx:
            tri = []
            for vi in gm.T[ti]:
                if vi not in used:
                    used[vi] = len(verts); p = gm.P[vi]; verts.append(unreal.Vector(p[0], p[1], p[2]))
                    n = gm.N[vi]; nrm.append(unreal.Vector(n[0], n[1], n[2])); uv = gm.UV[vi]; uvs.append(unreal.Vector2D(uv[0], uv[1]))
                    c = gm.C[vi]; bn = max(gm.W[vi], key=lambda q: q[1])[0]; reg = 0.2 if bn.startswith(('head', 'neck')) else (0.6 if bn.startswith(('pelvis', 'spine', 'clavicle')) else 1.0); cols.append(unreal.LinearColor(c[0], c[1], c[2], reg)); ids.append(vi)
                tri.append(used[vi])
            tris.append(unreal.IntVector(tri[0], tri[1], tri[2]))
        b = unreal.GeometryScriptSimpleMeshBuffers()
        b.set_editor_property("vertices", verts); b.set_editor_property("normals", nrm); b.set_editor_property("uv0", uvs)
        b.set_editor_property("vertex_colors", cols); b.set_editor_property("triangles", tris)
        unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(dm, b, mid)
        order += ids
    for k, vi in enumerate(order):
        ws = gm.W[vi]
        tot = sum(w for _, w in ws) or 1.0
        bw = [unreal.GeometryScriptBoneWeight(bidx[bn], w / tot) for bn, w in ws if bn in bidx]
        unreal.GeometryScript_BoneWeights.set_vertex_bone_weights(dm, base + k, bw)
    return len(order)

def remap_body_materials(dm):
    r = unreal.GeometryScript_Materials.get_triangles_by_material_id(dm, 1)
    unreal.GeometryScript_Materials.set_material_id_on_triangles(dm, r[1], 0)

def merged(team, tris):
    sm, dm = read_body()
    bidx, names = bone_index_map(dm)
    remap_body_materials(dm)
    unreal.GeometryScript_MeshSimplification.apply_simplify_to_triangle_count(dm, BODY_TRIS[0], unreal.GeometryScriptSimplifyMeshOptions())
    set_colors(dm, body_colors(dm, bidx, names))
    gm = build_attack(build_envs()) if team == "Attack" else build_defend(build_envs())
    copy_skin(dm, gm, names)
    n = append_gear(dm, gm, bidx)
    print("PY: %s gear bounds x %.1f %.1f y %.1f %.1f z %.1f %.1f" % ((team,) + tuple(f(p[i] for p in gm.P) for i in range(3) for f in (min, max))))
    if tris and dm.get_triangle_count() > tris:
        unreal.GeometryScript_MeshSimplification.apply_simplify_to_triangle_count(dm, tris, unreal.GeometryScriptSimplifyMeshOptions())
    print("PY: %s lod tris %d (gear tris %d)" % (team, dm.get_triangle_count(), len(gm.T)))
    return sm, dm

ARM_PREFIX = ("upperarm", "lowerarm", "hand_", "index_", "middle_", "ring_", "pinky_", "thumb_")
def arms_only(dm, names):
    n = len(unreal.GeometryScript_MeshQueries.get_all_vertex_positions(dm, True)[1].convert_vector_list_to_array())
    isarm = []
    for v in range(n):
        ws = unreal.GeometryScript_BoneWeights.get_vertex_bone_weights(dm, v)[1]
        acc = {}
        for w in ws: acc[names[w.bone_index]] = acc.get(names[w.bone_index], 0) + w.weight
        dom = max(acc, key=acc.get) if acc else "root"
        isarm.append(dom.startswith(ARM_PREFIX))
    tl = unreal.GeometryScript_MeshQueries.get_all_triangle_indices(dm, True)[1].convert_triangle_list_to_array()
    bad = [i for i, t in enumerate(tl) if not (isarm[t.x] and isarm[t.y] and isarm[t.z])]
    unreal.GeometryScript_Materials.set_material_id_on_triangles(dm, unreal.GeometryScript_List.convert_array_to_index_list(bad), 9)
    unreal.GeometryScript_Materials.delete_triangles_by_material_id(dm, 9)
    unreal.GeometryScript_MeshEdits.compact_mesh(dm) if hasattr(unreal.GeometryScript_MeshEdits, "compact_mesh") else None

def build_arms(team):
    sm, dm = merged(team, 0)
    bidx, names = bone_index_map(dm)
    arms_only(dm, names)
    print("PY: arms %s tris %d" % (team, dm.get_triangle_count()))
    return sm, [dm]

def make_asset(name, sm, lods):
    skel = sm.get_editor_property("skeleton")
    opt = unreal.GeometryScriptCreateNewSkeletalMeshAssetOptions()
    opt.set_editor_property("materials", slot_materials())
    full = OUT + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(full): unreal.EditorAssetLibrary.delete_asset(full)
    res = unreal.GeometryScript_NewAssetUtils.create_new_skeletal_mesh_asset_from_mesh_lods(lods, skel, full, opt)
    unreal.EditorAssetLibrary.save_asset(full)
    print("PY: created", name, res[1]); return res[0]

def build(team):
    lods = []; sm = None
    for t in LOD_TRIS[team]:
        sm, dm = merged(team, 0 if not lods else t); lods.append(dm)
    return sm, lods, None

def slot_materials():
    # all four slots need a material here, otherwise the builder folds every triangle into one section
    return {k: unreal.EditorAssetLibrary.load_asset("/Game/Materials/MI_Char_" + v) for k, v in (("Suit", "Suit"), ("Armor", "Armor"), ("Team", "Team"), ("Visor", "Visor"))}

def save(team):
    sm, lods, gm = build(team)
    skel = sm.get_editor_property("skeleton")
    opt = unreal.GeometryScriptCreateNewSkeletalMeshAssetOptions()
    opt.set_editor_property("materials", slot_materials())
    name = "SKM_Char_" + team
    full = OUT + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(full): unreal.EditorAssetLibrary.delete_asset(full)
    res = unreal.GeometryScript_NewAssetUtils.create_new_skeletal_mesh_asset_from_mesh_lods(lods, skel, full, opt)
    asset = res[0]; print("PY: create", team, asset, res[1])
    try:
        for i, ss in enumerate((1.0, 0.30, 0.10)):
            info = asset.get_lod_info(i)
            if info: info.set_editor_property("screen_size", unreal.PerPlatformFloat(ss)); print("PY: lod", i, "screen", ss)
    except Exception as ex: print("PY: lod info failed " + str(ex))
    unreal.EditorAssetLibrary.save_asset(full)
    return asset

try:
    unreal.EditorAssetLibrary.make_directory(OUT)
    for t in ("Attack", "Defend"):
        save(t)
        sm, lods = build_arms(t); make_asset("SKM_Arms_" + t, sm, lods)
    print("PY: OK done")
except Exception as e:
    import traceback; traceback.print_exc(); print("PY: ERROR " + str(e))
