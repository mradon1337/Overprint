# make_air_materials.py - glow cards of the lanterns, mirror water, broad planter leaves.  Run: bash Scripts/kitrun_py.sh Scripts/make_air_materials.py
# Creates /Game/Kit/Materials/M_Glow, M_KitWater (+ MI_Kit_Water), M_KitLeaf (+ MI_Kit_CvLeaf). Data for the cards and the mirror texture come from OPAir.cpp.
import unreal, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mat_light
mat_light.ensure_assets()
PATH = "/Game/Kit/Materials"
lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
F1, F3, F4 = (getattr(unreal.CustomMaterialOutputType, "CMOT_FLOAT%d" % i) for i in (1, 3, 4))
MP = unreal.MaterialProperty

def get_mat(name):
    full = PATH + "/" + name
    if EAL.does_asset_exist(full):
        mat = EAL.load_asset(full); lib.delete_all_material_expressions(mat)
    else: mat = tools.create_asset(name, PATH, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    return mat, full

def node(mat, cls, x, y, **p):
    e = lib.create_material_expression(mat, cls, x, y)
    for k, v in p.items(): e.set_editor_property(k, v)
    return e
def custom(mat, code, src, out, x, y):
    """src: {input name: expression or (expression, output pin)}"""
    c = node(mat, unreal.MaterialExpressionCustom, x, y, code=code, output_type=out)
    ins = []
    for n in src:
        i = unreal.CustomInput(); i.set_editor_property("input_name", n); ins.append(i)
    c.set_editor_property("inputs", ins)
    for n, e in src.items():
        e, o = e if isinstance(e, tuple) else (e, "")
        lib.connect_material_expressions(e, o, c, n)
    return c
def lin(c): return unreal.LinearColor(c[0] ** 2.2, c[1] ** 2.2, c[2] ** 2.2, 1.0)
def vparam(mat, name, d, y): return node(mat, unreal.MaterialExpressionVectorParameter, -1500, y, parameter_name=name, default_value=unreal.LinearColor(*d))
def done(mat, full):
    lib.recompile_material(mat); EAL.save_asset(full)
    st = lib.get_statistics(mat)
    print("OK: %s compiled; instr ps=%d vs=%d samplers=%d" % (full, st.num_pixel_shader_instructions, st.num_vertex_shader_instructions, st.num_samplers))
def instance(name, mat, vec):
    full = PATH + "/" + name
    mi = EAL.load_asset(full) if EAL.does_asset_exist(full) else tools.create_asset(name, PATH, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    lib.clear_all_material_instance_parameters(mi)
    mi.set_editor_property("parent", mat)
    for k, v in vec.items(): lib.set_material_instance_vector_parameter_value(mi, k, lin(v))
    EAL.save_asset(full)

# ---------------------------------------------------------------- glow: camera-facing additive card, soft where it meets anything (also a player), gone right in front of the eye
GLOW_V = """
float3 C = float3(d0, d1, d2);
float3 f = C - Cam; f /= max(length(f), 1.0);
float3 r = cross(float3(0.0, 0.0, 1.0), f); r /= max(length(r), 0.05);
float3 u = cross(f, r);
float2 q = (UV - 0.5) * 2.0;
return C + r * q.x * d3 + u * q.y * d4 - WPos;
"""
GLOW_P = """
float2 q = (UV - 0.5) * 2.0;
float rr = saturate(1.0 - dot(q, q));
float r1 = sqrt(dot(q, q));
float a = rr * rr * (0.03 + 0.05 / (r1 * r1 + 0.05));   // steep next to the paper, long thin tail: air, not a disc
float ph = d8 * 6.2831;
bool haze = d3 > d4 * 1.5;
if (haze) a = rr * rr * (0.62 + 0.38 * sin(q.x * 3.1 + ph + T * 0.10) * sin(q.x * 1.7 - q.y * 2.3 + ph * 2.0 - T * 0.07));   // slow drifting air
else a *= 1.0 + 0.05 * sin(T * 5.3 + ph) * sin(T * 3.1 + ph * 3.0);
float soft = haze ? 220.0 : 70.0;
a *= saturate((SD - PD) / soft) * saturate((PD - 140.0) / (haze ? 500.0 : 160.0));
return float3(d5, d6, d7) * a;
"""
def make_glow():
    mat, full = get_mat("M_Glow")
    for k, v in (("shading_model", unreal.MaterialShadingModel.MSM_UNLIT), ("blend_mode", unreal.BlendMode.BLEND_ADDITIVE), ("two_sided", True), ("max_world_position_offset_displacement", 500.0)):
        mat.set_editor_property(k, v)
    d = {"d%d" % i: node(mat, unreal.MaterialExpressionPerInstanceCustomData, -1500, 300 + 60 * i, data_index=i, const_default_value=0.0) for i in range(9)}
    uv = node(mat, unreal.MaterialExpressionTextureCoordinate, -1500, 0); tm = node(mat, unreal.MaterialExpressionTime, -1500, 60)
    v = custom(mat, GLOW_V, dict(UV=uv, WPos=node(mat, unreal.MaterialExpressionWorldPosition, -1500, 120), Cam=node(mat, unreal.MaterialExpressionCameraPositionWS, -1500, 180), **{k: d[k] for k in ("d0", "d1", "d2", "d3", "d4")}), F3, -700, 0)
    lib.connect_material_property(v, "", MP.MP_WORLD_POSITION_OFFSET)
    p = custom(mat, GLOW_P, dict(UV=uv, T=tm, SD=node(mat, unreal.MaterialExpressionSceneDepth, -1500, 900), PD=node(mat, unreal.MaterialExpressionPixelDepth, -1500, 960), **{k: d[k] for k in ("d3", "d4", "d5", "d6", "d7", "d8")}), F3, -700, 500)
    lib.connect_material_property(p, "", MP.MP_EMISSIVE_COLOR)
    done(mat, full)

# ---------------------------------------------------------------- water: two crossing ripple trains, a painted mirror of the place (OPAir), deep colour looking down
WATER = """
float t = T;
float3 V = P - Cam; float dist = length(V); V /= max(dist, 1.0);
float2 q = P.xy; float2 g = float2(0.0, 0.0);
// analytic slopes of a few slow waves, each direction with its own pace; far away they fade so nothing glitters
float2 k0 = float2(0.071, 0.043), k1 = float2(-0.052, 0.094), k2 = float2(0.163, -0.121), k3 = float2(0.23, 0.31);
g += k0 * cos(dot(q, k0) + t * 0.9) * 0.60 + k1 * cos(dot(q, k1) - t * 1.1) * 0.50;
float wob = sin(q.x * 0.031 + t * 0.3) + sin(q.y * 0.027 - t * 0.23);
g += (k2 * cos(dot(q, k2) + t * 1.7 + wob) * 0.24 + k3 * cos(dot(q, k3) - t * 2.3 + wob * 2.0) * 0.10) * saturate(1.6 - dist / 1500.0);
float3 n = normalize(float3(-g * 0.9, 1.0));
float3 R = reflect(V, n); R.z = abs(R.z) + 0.02;
float3 C = P - MP.xyz;
float3 D = normalize(C + R * 480.0);   // parallax: the lanterns hang a few metres away, not at infinity
float2 uv = float2(atan2(D.y, D.x) / 6.2831853 + 0.5, asin(saturate(D.z)) / 1.5707963);
float3 mir = Texture2DSampleLevel(Mirror, MirrorSampler, uv, 0).rgb;
float fr = 0.16 + 0.84 * pow(1.0 - saturate(dot(-V, n)), 3.0);
float3 deep = lerp(Deep, Shallow, saturate(0.5 + 6.0 * g.x + 4.0 * g.y)) * (0.35 + 1.1 * dot(E, float3(0.30, 0.59, 0.11)));   // the lamp light on the water itself must not turn the navy grey
float3 c = deep + mir * fr * 1.15;
return c / (1.0 + 0.15 * dot(c, float3(0.30, 0.59, 0.11)));
"""
def make_water():
    mat, full = get_mat("M_KitWater")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    wp = node(mat, unreal.MaterialExpressionWorldPosition, -1500, 0); vn = node(mat, unreal.MaterialExpressionVertexNormalWS, -1500, 60)
    tex = node(mat, unreal.MaterialExpressionTextureObjectParameter, -1500, 200, parameter_name="Mirror", texture=unreal.load_asset("/Engine/EngineResources/Black"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR if False else unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    E = mat_light.irradiance(mat, wp, vn, -2700, 1500)
    c = custom(mat, WATER, dict(P=wp, Cam=node(mat, unreal.MaterialExpressionCameraPositionWS, -1500, 120), T=node(mat, unreal.MaterialExpressionTime, -1500, 160), Mirror=tex, MP=vparam(mat, "MirrorPos", (0, 0, 0, 1), 300),
        Deep=vparam(mat, "Deep", (0.01, 0.02, 0.05, 1), 400), Shallow=vparam(mat, "Shallow", (0.02, 0.05, 0.08, 1), 500), E=E), F3, -700, 0)
    lib.connect_material_property(c, "", MP.MP_EMISSIVE_COLOR)
    done(mat, full)
    instance("MI_Kit_Water", mat, dict(Deep=(0.07, 0.12, 0.27), Shallow=(0.10, 0.20, 0.36)))

# ---------------------------------------------------------------- broad leaves (planter): vertex colour R = towards the tip, G = shade, B = random per leaf; UV across / along
LEAF = """
float x = abs(UV.x - 0.5) * 2.0, v = UV.y; float rnd = VCb;
float aa = max(length(fwidth(UV)), 0.0005);
float fine = saturate(1.0 - aa * 14.0);
float3 col = lerp(C1, C2, saturate(rnd * 0.9 + 0.25 * v));
col *= lerp(float3(0.82, 0.95, 1.10), float3(1.16, 1.05, 0.80), frac(rnd * 7.3 + IR));            // each leaf its own green
float vein = abs(frac(x * 4.5 + v * v * 1.2) - 0.5) * 2.0;
col *= 1.0 + (0.20 * smoothstep(0.25, 0.95, vein) - 0.10) * fine;                                  // bowed side veins
col = lerp(col, C3, 0.55 * (1.0 - smoothstep(0.03, 0.09 + aa, x)) * (1.0 - 0.6 * v));               // light midrib
col = lerp(col, C3, smoothstep(0.80, 0.93, x + 0.05 * sin(v * 23.0 + rnd * 40.0)) * 0.70);          // pale uneven rim
col *= lerp(0.55, 1.0, smoothstep(0.0, 0.45, v)) * VCg;
return col;
"""
LEAF_LIT = """
float3 V = normalize(Cam - P); float3 n = normalize(N); if (dot(n, V) < 0.0) n = -n;
float3 a0 = float3(TR.x, TG.x, TB.x);
float3 Ln = float3(dot(TR.yzw, n), dot(TG.yzw, n), dot(TB.yzw, n));
float3 Ef = max(a0 + Ln, 0.24 * a0) * Prm.x, Eb = max(a0 - Ln, 0.0) * Prm.x;
Ef = max(Ef, float3(0.112, 0.108, 0.180) * Prm.y);
float el = dot(Ef, float3(0.30, 0.59, 0.11)); float dim = 1.0 - smoothstep(0.10, 0.48, el);
Ef = lerp(Ef, el * float3(0.90, 0.95, 1.55), 0.35 * dim);
float3 c = Base * Ef + Base * float3(1.25, 1.10, 0.35) * Eb * 0.85;                                 // lantern light coming through the blade
float3 d = 0.3 * TR.yzw + 0.59 * TG.yzw + 0.11 * TB.yzw; float3 L = d / max(length(d), 1e-5);
float s = pow(saturate(dot(n, normalize(L + V))), 26.0);
c += float3(length(TR.yzw), length(TG.yzw), length(TB.yzw)) * s * 0.16 + float3(0.020, 0.030, 0.060) * pow(1.0 - saturate(dot(n, V)), 3.0);   // waxy glint, night rim
return c / (1.0 + max(el - 0.40, 0.0) * 1.1);
"""
LEAF_WIND = """
float ph = VCb * 6.2831 + dot(WP.xy, float2(0.011, 0.007)); float w = VCr * VCr;
float near_ = saturate((2800.0 - distance(WP, Cam)) / 600.0);
return float3(0.35, 0.25, 1.0) * (sin(T * 1.1 + ph) * 0.9 + sin(T * 2.3 + ph * 2.0) * 0.35) * w * near_;
"""
def make_leaf():
    mat, full = get_mat("M_KitLeaf")
    for k, v in (("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE), ("two_sided", True), ("max_world_position_offset_displacement", 6.0)): mat.set_editor_property(k, v)
    wp = node(mat, unreal.MaterialExpressionWorldPosition, -1500, 0); vn = node(mat, unreal.MaterialExpressionVertexNormalWS, -1500, 60)
    vc = node(mat, unreal.MaterialExpressionVertexColor, -1500, 120); uv = node(mat, unreal.MaterialExpressionTextureCoordinate, -1500, 180)
    cam = node(mat, unreal.MaterialExpressionCameraPositionWS, -1500, 240); ir = node(mat, unreal.MaterialExpressionPerInstanceRandom, -1500, 300); tm = node(mat, unreal.MaterialExpressionTime, -1500, 330)
    base = custom(mat, LEAF, dict(UV=uv, VCg=(vc, "G"), VCb=(vc, "B"), IR=ir, C1=vparam(mat, "C1", (0.05, 0.12, 0.06, 1), 400), C2=vparam(mat, "C2", (0.08, 0.16, 0.06, 1), 500), C3=vparam(mat, "C3", (0.3, 0.35, 0.2, 1), 600)), F3, -800, 100)
    w = custom(mat, LEAF_WIND, dict(WP=wp, Cam=cam, T=tm, VCr=(vc, "R"), VCb=(vc, "B")), F3, -800, -300)
    lib.connect_material_property(w, "", MP.MP_WORLD_POSITION_OFFSET)
    mat_light.irradiance(mat, wp, vn, -2700, 1500); S = mat_light.irradiance.samples
    lit = custom(mat, LEAF_LIT, dict(P=wp, N=vn, Cam=cam, Base=base, TR=(S[0], "RGBA"), TG=(S[1], "RGBA"), TB=(S[2], "RGBA"), Prm=mat_light._mpc(mat, "LightParams", -1500, 1400)), F3, -500, 900)
    ao = mat_light.contact(mat, wp, vn, -2700, 3300)
    em = node(mat, unreal.MaterialExpressionMultiply, -250, 900); lib.connect_material_expressions(lit, "", em, "A"); lib.connect_material_expressions(ao, "", em, "B")
    lib.connect_material_property(em, "", MP.MP_EMISSIVE_COLOR); lib.connect_material_property(base, "", MP.MP_BASE_COLOR)
    sub = custom(mat, "return B * float3(1.3, 1.2, 0.5);", dict(B=base), F3, -500, 400); lib.connect_material_property(sub, "", MP.MP_SUBSURFACE_COLOR)
    r = node(mat, unreal.MaterialExpressionConstant, -300, 500, r=0.48); lib.connect_material_property(r, "", MP.MP_ROUGHNESS)
    s = node(mat, unreal.MaterialExpressionConstant, -300, 560, r=0.25); lib.connect_material_property(s, "", MP.MP_SPECULAR)
    done(mat, full)
    instance("MI_Kit_CvLeaf", mat, dict(C1=(0.19, 0.42, 0.33), C2=(0.32, 0.55, 0.30), C3=(0.72, 0.76, 0.50)))

for f in (make_glow, make_water, make_leaf):
    try: f()
    except Exception as e:
        import traceback; traceback.print_exc(); print("ERROR: %s: %s" % (f.__name__, str(e)[:1500]))
