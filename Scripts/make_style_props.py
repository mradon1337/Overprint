# make_style_props.py - the props that only one art-direction prototype uses (branch styl), all made here from scratch:
# porcelain vessels (lathe), paper lantern, airship. Run: bash Scripts/stylemats.sh <n> props  -> /Game/Style/Props
import sys, os, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import unreal
import kit_lib as K
import style_fx

PATH = "/Game/Style/Props"
lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
V = style_fx.V

def material(name, code, unlit):
    full = PATH + "/" + name
    if EAL.does_asset_exist(full):
        EAL.delete_asset(full)
    m = tools.create_asset(name, PATH, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT if unlit else unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    def node(cls, y):
        return lib.create_material_expression(m, cls, -900, y)
    wp = node(unreal.MaterialExpressionWorldPosition, 0)
    vn = node(unreal.MaterialExpressionVertexNormalWS, 100)
    cam = node(unreal.MaterialExpressionCameraPositionWS, 200)
    uv = node(unreal.MaterialExpressionTextureCoordinate, 300)
    lp = node(unreal.MaterialExpressionTransformPosition, 400)
    lp.set_editor_property("transform_source_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    lp.set_editor_property("transform_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_INSTANCE)
    lib.connect_material_expressions(wp, "", lp, "")
    cd = []
    for i in range(3):
        e = node(unreal.MaterialExpressionPerInstanceCustomData, 500 + i * 60)
        e.set_editor_property("data_index", i); e.set_editor_property("const_default_value", 1.0); cd.append(e)
    a = node(unreal.MaterialExpressionAppendVector, 700); b = node(unreal.MaterialExpressionAppendVector, 760)
    lib.connect_material_expressions(cd[0], "", a, "A"); lib.connect_material_expressions(cd[1], "", a, "B")
    lib.connect_material_expressions(a, "", b, "A"); lib.connect_material_expressions(cd[2], "", b, "B")
    c = lib.create_material_expression(m, unreal.MaterialExpressionCustom, -400, 200)
    c.set_editor_property("code", code); c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ins = []
    names = ("P", "N", "Cam", "UV", "LP", "Col")
    for n in names:
        i = unreal.CustomInput(); i.set_editor_property("input_name", n); ins.append(i)
    c.set_editor_property("inputs", ins)
    for n, e in zip(names, (wp, vn, cam, uv, lp, b)):
        lib.connect_material_expressions(e, "", c, n)
    if unlit:
        lib.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    else:
        lib.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
        k = node(unreal.MaterialExpressionConstant, 900); k.set_editor_property("r", 0.30)
        mul = node(unreal.MaterialExpressionMultiply, 960)
        lib.connect_material_expressions(c, "", mul, "A"); lib.connect_material_expressions(k, "", mul, "B")
        lib.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        r = node(unreal.MaterialExpressionConstant, 1040); r.set_editor_property("r", 0.14)
        lib.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    lib.recompile_material(m)
    EAL.save_asset(full)
    print("OK: " + full)
    return m

# blue-and-white painting by local coordinates of the vessel (LP in mesh units, so it scales with the piece)
GLAZE = r"""
float3 ivory = %(ivory)s, cobalt = %(cobalt)s, deep = %(deep)s, gold = %(gold)s;
float z = LP.z, a = atan2(LP.y, LP.x), r = length(LP.xy);
float aa = max(fwidth(z), 0.2);
float ink = 0.0;
ink = max(ink, 1.0 - smoothstep(34.0 - aa, 34.0 + aa, z));
float petals = 34.0 + 22.0 * pow(abs(sin(a * 9.0)), 0.6);
ink = max(ink, (1.0 - smoothstep(petals - aa, petals + aa, z)) * 0.85);
float2 g = float2(a * 7.0 / 3.14159, (z - 105.0) / 30.0);
float2 f = frac(g) - 0.5;
float rr = length(f), an = atan2(f.y, f.x * ((frac(floor(g.x) * 0.5) < 0.25) ? 1.0 : -1.0));
float turn = frac(rr * 4.2 - an / 6.2831);
float spiral = (1.0 - smoothstep(0.17, 0.25, abs(turn - 0.5))) * (1.0 - smoothstep(0.42, 0.47, rr));
ink = max(ink, spiral * step(72.0, z) * step(z, 135.0));
ink = max(ink, 1.0 - smoothstep(3.0, 3.0 + aa, min(abs(z - 66.0), abs(z - 142.0))));
float gl = max(1.0 - smoothstep(1.6, 1.6 + aa, abs(z - 58.0)), 1.0 - smoothstep(1.6, 1.6 + aa, abs(z - 150.0)));
gl = max(gl, smoothstep(186.0, 188.0, z));
float3 c = lerp(ivory, lerp(cobalt, deep, 0.5 + 0.5 * sin(a * 3.0 + z * 0.05)), ink);
return lerp(c, gold, gl);
""" % dict(ivory=V((0.93, 0.91, 0.85)), cobalt=V((0.11, 0.26, 0.66)), deep=V((0.05, 0.12, 0.40)), gold=V((0.90, 0.68, 0.24)))

# paper lantern: ribs, hot core, dark caps; colour per instance
LANTERN = r"""
float z = LP.z, a = atan2(LP.y, LP.x);
float cap = step(20.0, abs(z));
float ribs = 0.80 + 0.20 * smoothstep(0.0, 0.5, abs(frac(z / 6.0) - 0.5) * 2.0) ;
float3 V = normalize(Cam - P);
float core = pow(saturate(abs(dot(normalize(N), V))), 1.5);
float3 c = Col * (0.72 + 0.95 * core) * ribs;
c += float3(0.45, 0.32, 0.10) * pow(core, 5.0) * saturate(1.0 - abs(z) / 22.0);
return lerp(c, float3(0.012, 0.008, 0.020), cap);
"""

# airship: flat painted panels, one violet shade tone
SHIP = r"""
float3 n = normalize(N);
float3 L = normalize(float3(-0.61, -0.43, 0.67));
float lit = smoothstep(-0.02, 0.02, dot(n, L));
float a = atan2(LP.z - 0.0, LP.y);
float3 paper = %(paper)s;
float3 c = lerp(Col, paper, step(0.5, frac(a * 6.0 / 6.2831)));
if (LP.z < -235.0) c = %(wood)s;
c = lerp(c, paper, step(abs(abs(LP.x) - 330.0), 22.0));
float seam = 1.0 - smoothstep(4.0, 7.0, abs(frac(LP.x / 140.0) - 0.5) * 140.0);
c = lerp(c, %(ink)s, seam * 0.5);
float d = saturate((length(Cam - P) - 6000.0) / 26000.0);
c *= lerp(float3(0.52, 0.45, 0.72), float3(1.02, 1.0, 0.94), lit);
return lerp(c, %(haze)s, d * 0.55);
""" % dict(paper=V((0.93, 0.88, 0.75)), wood=V((0.50, 0.33, 0.24)), ink=V((0.15, 0.12, 0.24)), haze=V((0.62, 0.74, 0.74)))

def lathe(name, profile, mat, seg=28, extra=None):
    m = K.Mesh()
    m.revolve(profile, seg=seg, closed=False, mat=0, crease=50.0)
    if extra:
        extra(m)
    counts = K.save_static_mesh(PATH, name, m, [mat])
    print("OK: %s tris %s" % (name, counts))

def circle(r, n=8):
    return [(r * math.cos(2 * math.pi * i / n), r * math.sin(2 * math.pi * i / n)) for i in range(n)]

try:
    EAL.make_directory(PATH)
    glaze = material("M_Glaze", GLAZE, False)
    lantern = material("M_Lantern", LANTERN, True)
    ship = material("M_Ship", SHIP, True)
    # vessels: about 2 m tall, origin at the foot
    lathe("SM_Vase", [(0, 0), (34, 0), (36, 8), (30, 18), (52, 55), (66, 95), (62, 122), (40, 146), (20, 160), (17, 180), (30, 194), (33, 198), (26, 199), (0, 190)], glaze)
    lathe("SM_Jar", [(0, 0), (48, 0), (52, 10), (80, 45), (92, 90), (86, 125), (60, 148), (40, 156), (38, 168), (50, 172), (50, 180), (34, 188), (14, 196), (16, 206), (0, 214)], glaze)
    def pot_parts(m):
        prof = circle(11.0, 8)
        spout = [(75, 0, 70), (105, 0, 82), (122, 0, 112), (132, 0, 145), (150, 0, 160)]
        m.sweep(prof, spout, up=(0, 1, 0), scales=[1.8, 1.4, 1.0, 0.8, 0.65])
        handle = [(-78, 0, 130), (-112, 0, 132), (-132, 0, 105), (-128, 0, 72), (-106, 0, 52), (-72, 0, 48)]
        m.sweep(prof, handle, up=(0, 1, 0))
    lathe("SM_Teapot", [(0, 0), (52, 0), (58, 12), (88, 55), (92, 92), (78, 128), (50, 146), (48, 152), (58, 156), (36, 170), (10, 176), (18, 190), (12, 202), (0, 206)], glaze, extra=pot_parts)
    lathe("SM_Lantern", [(0, -27), (10, -26), (11, -21), (20, -16), (26, -4), (26, 6), (20, 17), (11, 22), (10, 27), (0, 28)], lantern, seg=12)
    def ship_parts(m):
        for dy, dz in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            m.box((-520.0, dy * 150.0, dz * 150.0), (190.0, 8.0 if dy == 0 else 190.0, 190.0 if dy == 0 else 8.0), r=3.0)
        m.box((40.0, 0.0, -275.0), (330.0, 90.0, 70.0), r=28.0, seg=3)
        for sx in (-90.0, 170.0):
            m.box((sx, 0.0, -225.0), (6.0, 6.0, 60.0))
    ship_mesh = K.Mesh()
    body = [(0, -650)] + [(245.0 * math.sin(math.pi * t / 16.0) ** 0.75, -650.0 + 1300.0 * t / 16.0) for t in range(1, 16)] + [(0, 650)]
    ship_mesh.revolve(body, seg=24, closed=False, crease=50.0)
    ship_mesh.xform(R=K.rot(0, 90, 0))
    ship_parts(ship_mesh)
    counts = K.save_static_mesh(PATH, "SM_Airship", ship_mesh, [ship])
    print("OK: SM_Airship tris %s" % counts)
except Exception as e:
    import traceback
    traceback.print_exc()
    print("PY: ERROR make_style_props: " + str(e))
