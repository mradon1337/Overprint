# Run: bash Scripts/fxmaterials.sh   (UnrealEditor-Cmd -run=pythonscript -script=Scripts/make_fx_materials.py)
# M_Fx      : one GPU-animated sprite material for every effect instance (puffs, stars, sparks, tracers, rings, bullet marks, chips).
#             All per-effect data comes from 16 per-instance custom floats, time from the material Time node: zero CPU cost after spawn.
# M_FxSmoke : opaque-looking masked shell for the smoke volume (painted world-space noise, dithered dissolve at start/end).
# Lit/ambient swap point: AMBIENT constant in FX_PIXEL / SMOKE (lighting agent: replace `Amb` by the shared ambient function).
import unreal

PATH = "/Game/Materials"
lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

def get_mat(name):
    full = PATH + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        mat = unreal.EditorAssetLibrary.load_asset(full)
        lib.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, PATH, unreal.Material, unreal.MaterialFactoryNew())
    return mat, full

def custom(mat, code, names, out_type, x=-400, y=0):
    c = lib.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property("code", code)
    c.set_editor_property("output_type", out_type)
    ins = []
    for n in names:
        i = unreal.CustomInput(); i.set_editor_property("input_name", n); ins.append(i)
    c.set_editor_property("inputs", ins)
    return c

def sparam(mat, name, default, x, y):
    e = lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", default)
    return e

# ---------------------------------------------------------------- shared helpers (text pasted in front of both custom nodes)
COMMON = r"""
#define H1(x) frac(sin((x) * 127.1 + seed * 17.3) * 43758.5453)
"""

# kinds: 0 puff, 1 star, 2 spark streak, 3 tracer, 4 ring, 5 bullet mark, 6 glow, 7 chip, 8 dust, 9 smoke column puff
FX_VERTEX = r"""
float seed = d3;
float kind = d2;
float age = Time - d0;
float life = max(d1, 0.001);
float a = age / life;
float3 O = float3(d4, d5, d6);
if (age < 0.0 || a >= 1.0 || VN.z < 0.9) return O - WPos;
float3 V = float3(d7, d8, d9);
float sz = d10;
float P = d11;
float2 uv = UV * 2.0 - 1.0;
float3 R = ResolvedView.ViewToTranslatedWorld[0].xyz;
float3 U = ResolvedView.ViewToTranslatedWorld[1].xyz;
float3 F = ResolvedView.ViewToTranslatedWorld[2].xyz;
float3 pos = O;
float3 ax = R; float3 ay = U;
float ez = 1.0 - (1.0 - a) * (1.0 - a);
if (kind > 3.5 && kind < 5.5)
{
  // flat: ring or bullet mark; V is the surface normal
  float3 N = normalize(V);
  float3 T = normalize(cross(N, (abs(N.z) < 0.9) ? float3(0, 0, 1) : float3(1, 0, 0)));
  float3 B = cross(N, T);
  float ra = seed * 6.2831;
  ax = T * cos(ra) + B * sin(ra); ay = -T * sin(ra) + B * cos(ra);
  if (kind < 4.5) sz = sz * (0.12 + 0.88 * ez);
  return pos + (ax * uv.x + ay * uv.y) * sz - WPos;
}
if (kind > 1.5 && kind < 3.5)
{
  float3 A; float hl; float hw = sz;
  if (kind < 2.5)
  {
    float t = age;
    pos = O + V * t + float3(0, 0, -0.5 * P * t * t);
    A = normalize(V + float3(0, 0, -P * t));
    hl = sz * 4.0; pos -= A * hl;
  }
  else
  {
    float spd = length(V);
    float head = min(spd * age, P);
    float tail = max(0.0, head - 260.0);
    float3 D = V / max(spd, 1.0);
    if (head - tail < 1.0) return O - WPos;
    pos = O + D * (head + tail) * 0.5; A = D; hl = (head - tail) * 0.5;
    hw = sz * (1.0 - 0.5 * a);
  }
  float3 S = normalize(cross(A, F));
  return pos + A * (uv.x * hl) + S * (uv.y * hw) - WPos;
}
// billboards
float drag = 3.0 / life;
float t2 = age;
if (kind < 0.5 || kind > 7.5)
{
  pos = O + V * ((1.0 - exp(-drag * t2)) / drag) + float3(0, 0, -0.5 * P * t2 * t2);
  float g0 = (kind > 8.5) ? 0.30 : ((kind > 7.5) ? 0.45 : 0.40);
  sz = sz * (g0 + (1.0 - g0) * sqrt(a));
}
else if (kind < 1.5) { sz = sz * (0.55 + 0.45 * sin(min(a * 3.0, 1.5708))) * (1.0 - 0.35 * a); }
else if (kind > 5.5 && kind < 6.5) { sz = sz * (0.5 + 0.7 * ez); }
else if (kind > 6.5)
{
  pos = O + V * t2 + float3(0, 0, -0.5 * P * t2 * t2);
}
float roll = (kind > 0.5 && kind < 1.5) ? seed * 6.2831 : seed * 1.3;
float cr = cos(roll), sr = sin(roll);
ax = R * cr + U * sr; ay = -R * sr + U * cr;
return pos + (ax * uv.x + ay * uv.y) * sz - WPos;
"""

FX_PIXEL = r"""
float seed = d3;
float kind = d2;
float age = Time - d0;
float life = max(d1, 0.001);
float a = saturate(age / life);
float2 p = UV * 2.0 - 1.0;
float3 col = float3(d12, d13, d14);
float alpha = d15;
float P = d11;
float r = length(p);
float ang = atan2(p.y, p.x);
float Amb = 1.0;   // AMBIENT swap point (lighting agent): scale of the unlit colours
float nearF = smoothstep(25.0, 130.0, Depth);
float fadeOut = (1.0 - a) * (1.0 - a);
float4 outc = float4(0, 0, 0, 0);
if (kind < 0.5 || kind > 7.5)
{
  float w = 1.0 + 0.16 * sin(ang * 3.0 + seed * 6.0) + 0.11 * sin(ang * 5.0 + seed * 11.0) + 0.06 * sin(ang * 9.0 + seed * 3.0);
  float rr = r / w;
  float body = 1.0 - smoothstep(0.80, 1.0, rr);
  float lit = smoothstep(-0.35, 0.55, dot(p, float2(-0.45, 0.80)) + 0.3 * sin(seed * 9.0));
  float3 c = lerp(col * 0.70, col, lit);
  c = lerp(c, col * 0.55, smoothstep(0.55, 0.95, rr) * 0.45 * (1.0 - lit));
  c += float3(0.07, 0.065, 0.05) * (1.0 - smoothstep(0.0, 0.5, rr)) * lit;
  float fin = smoothstep(0.0, 0.07, a);
  float k = (kind > 8.5) ? 0.8 : 1.0;
  outc = float4(c, alpha * body * fadeOut * fin * nearF * k);
}
else if (kind < 1.5)
{
  float n = 4.0 + floor(H1(1.0) * 3.0);
  float k = 0.5 + 0.5 * cos(ang * n);
  float rad = lerp(0.30, 1.0, pow(k, 3.0));
  float body = 1.0 - smoothstep(rad * 0.72, rad, r);
  float core = 1.0 - smoothstep(0.0, 0.34, r);
  float3 c = lerp(col, float3(1.0, 0.97, 0.88), saturate(core * 0.7 + (1.0 - r) * 0.1));
  outc = float4(c, saturate(body + core) * alpha * saturate(1.0 - a * a * 1.2) * nearF);
}
else if (kind < 3.5)
{
  float s = (p.x + 1.0) * 0.5;
  float prof = 1.0 - smoothstep(0.15, 1.0, abs(p.y));
  float along = (kind < 2.5) ? pow(s, 1.6) : pow(s, 2.2) * (1.0 - smoothstep(0.93, 1.0, s));
  float3 c = lerp(col, float3(1, 1, 0.95), pow(s, 6.0));
  float fo = (kind < 2.5) ? (1.0 - a) : saturate(1.0 - a * 0.3);
  outc = float4(c, prof * along * alpha * fo);
}
else if (kind < 4.5)
{
  float thick = max(P, 0.04);
  float inner = 1.0 - thick * (0.8 + 0.8 * a);
  float band = smoothstep(inner - 0.08, inner + 0.02, r) * (1.0 - smoothstep(0.93, 1.0, r));
  float3 c = lerp(col, float3(1, 1, 0.95), 0.5 * (1.0 - a));
  outc = float4(c, band * alpha * fadeOut * nearF);
}
else if (kind < 5.5)
{
  float w = 1.0 + 0.22 * sin(ang * 5.0 + seed * 20.0) + 0.14 * sin(ang * 9.0 + seed * 7.0) + 0.10 * sin(ang * 13.0 + seed);
  float rr = r / w;
  float core = 1.0 - smoothstep(0.38, 0.52, rr);
  float halo = (1.0 - smoothstep(0.5, 0.98, rr)) * 0.5;
  float fo = 1.0 - smoothstep(0.80, 1.0, a);
  float3 c = lerp(col * 1.6 + float3(0.12, 0.10, 0.07), col * 0.5, core);
  outc = float4(c, saturate(core + halo) * alpha * fo);
}
else if (kind < 6.5)
{
  float g = exp(-r * r * 3.2) * (1.0 - smoothstep(0.85, 1.0, r));
  outc = float4(lerp(col, float3(1, 1, 1), g), g * alpha * saturate(1.0 - a * a) * nearF);
}
else
{
  float ca = seed * 6.2831 + age * 14.0 * (seed - 0.5);
  float2 q = float2(cos(ca) * p.x - sin(ca) * p.y, sin(ca) * p.x + cos(ca) * p.y);
  float shape = 1.0 - smoothstep(0.78, 0.92, abs(q.x) + abs(q.y) * 1.5);
  float3 c = lerp(col * 0.7, col, step(0.0, q.y + q.x * 0.3));
  outc = float4(c, shape * alpha * (1.0 - smoothstep(0.65, 1.0, a)));
}
float gain = (kind > 0.5 && kind < 1.5) ? 1.9 : ((kind > 5.5 && kind < 6.5) ? 2.8 : 1.0);
outc.rgb *= Amb * gain;
return outc;
"""

def make_fx():
    mat, full = get_mat("M_Fx")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    mat.set_editor_property("disable_depth_test", False)
    try:
        mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
    except Exception:
        pass
    tm = lib.create_material_expression(mat, unreal.MaterialExpressionTime, -1200, -300)
    uv = lib.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1200, -150)
    wp = lib.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1200, 0)
    pd = lib.create_material_expression(mat, unreal.MaterialExpressionPixelDepth, -1200, 150)
    vnn = lib.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -1200, 220)
    ds = []
    for i in range(16):
        e = lib.create_material_expression(mat, unreal.MaterialExpressionPerInstanceCustomData, -1200, 300 + 60 * i)
        e.set_editor_property("data_index", i)
        e.set_editor_property("const_default_value", -1000.0 if i == 0 else 0.0)
        ds.append(e)
    names = ["Time", "UV", "WPos", "VN"] + ["d%d" % i for i in range(16)]
    v = custom(mat, COMMON + FX_VERTEX, names, unreal.CustomMaterialOutputType.CMOT_FLOAT3, -600, 0)
    lib.connect_material_expressions(tm, "", v, "Time"); lib.connect_material_expressions(uv, "", v, "UV"); lib.connect_material_expressions(wp, "", v, "WPos"); lib.connect_material_expressions(vnn, "", v, "VN")
    for i in range(16): lib.connect_material_expressions(ds[i], "", v, "d%d" % i)
    lib.connect_material_property(v, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    names2 = ["Time", "UV", "Depth"] + ["d%d" % i for i in range(16)]
    px = custom(mat, COMMON + FX_PIXEL, names2, unreal.CustomMaterialOutputType.CMOT_FLOAT4, -600, 500)
    lib.connect_material_expressions(tm, "", px, "Time"); lib.connect_material_expressions(uv, "", px, "UV"); lib.connect_material_expressions(pd, "", px, "Depth")
    for i in range(16): lib.connect_material_expressions(ds[i], "", px, "d%d" % i)
    rgb = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -300, 450)
    rgb.set_editor_property("r", True); rgb.set_editor_property("g", True); rgb.set_editor_property("b", True); rgb.set_editor_property("a", False)
    al = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -300, 600)
    al.set_editor_property("r", False); al.set_editor_property("g", False); al.set_editor_property("b", False); al.set_editor_property("a", True)
    lib.connect_material_expressions(px, "", rgb, ""); lib.connect_material_expressions(px, "", al, "")
    lib.connect_material_property(rgb, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.connect_material_property(al, "", unreal.MaterialProperty.MP_OPACITY)
    unreal.EditorAssetLibrary.save_asset(full)
    print("OK: " + full)

# ---------------------------------------------------------------- smoke: opaque puffs (union of spheres), painted cloud shading
SMOKE = r"""
#define HH(p) frac(sin(dot((p), float3(127.1, 311.7, 74.7))) * 43758.5453)
#define VN3(p) lerp(lerp(lerp(HH(floor(p)), HH(floor(p) + float3(1,0,0)), smoothstep(0,1,frac(p).x)), lerp(HH(floor(p) + float3(0,1,0)), HH(floor(p) + float3(1,1,0)), smoothstep(0,1,frac(p).x)), smoothstep(0,1,frac(p).y)), lerp(lerp(HH(floor(p) + float3(0,0,1)), HH(floor(p) + float3(1,0,1)), smoothstep(0,1,frac(p).x)), lerp(HH(floor(p) + float3(0,1,1)), HH(floor(p) + float3(1,1,1)), smoothstep(0,1,frac(p).x)), smoothstep(0,1,frac(p).y)), smoothstep(0,1,frac(p).z))
float3 SC[16] = { S0, S1, S2, S3, S4, S5, S6, S7, S8, S9, S10, S11, S12, S13, S14, S15 };
float SR[18] = { R0.x, R0.y, R0.z, R1.x, R1.y, R1.z, R2.x, R2.y, R2.z, R3.x, R3.y, R3.z, R4.x, R4.y, R4.z, R5.x, R5.y, R5.z };
float3 c;
float3 P = WPos;
bool inside = false;
[unroll] for (int j = 0; j < 16; ++j) inside = inside || (length(CamP - (Origin + G * SC[j])) < G * SR[j]);
if (inside)
{
  // inside the cloud: one uniform bright grey, identical for everybody (no pattern, no distance cue)
  c = float3(0.80, 0.82, 0.83);
}
else
{
  float3 acc = float3(0, 0, 0); float ws = 0.0; float tone = 0.0;
  [unroll] for (int i = 0; i < 16; ++i)
  {
    float3 ctr = Origin + G * SC[i]; float r = G * SR[i];
    float3 d = P - ctr; float l = max(length(d), 0.001);
    float w = exp(clamp(-(l - r) * 0.03, -20.0, 20.0));
    acc += w * (d / l); ws += w; tone += w * (HH(float3(i, 3.7, Seed)) - 0.5);
  }
  float3 n = normalize(acc / max(ws, 1e-6));
  float3 q = (P - Origin) * 0.0065 + float3(Seed * 7.1, Seed * 3.3, Seed * 5.7);
  q += n * (0.35 * sin(Time * 0.45 + Seed));                 // slow swelling inside the shading, not in the silhouette
  q.z += Time * 0.02;
  float f = VN3(q) * 0.60 + VN3(q * 2.3 + 5.0) * 0.28 + VN3(q * 5.1 + 9.0) * 0.12;
  float ndl = dot(n, normalize(SunDir));
  float lit = saturate(smoothstep(-0.15, 0.7, ndl) + (f - 0.5) * 0.55 + (tone / max(ws, 1e-6)) * 0.5 - (1.0 - saturate(n.z * 0.5 + 0.5)) * 0.12);
  float3 shade = float3(0.27, 0.36, 0.55);
  float3 mid = float3(0.76, 0.80, 0.85);
  float3 warm = float3(1.0, 0.96, 0.84);
  c = lerp(shade, mid, smoothstep(0.08, 0.55, lit));
  c = lerp(c, warm, smoothstep(0.55, 0.95, lit));
  float h = P.z - Origin.z;
  c *= lerp(0.70, 1.0, smoothstep(0.0, 140.0, h));
  c *= 1.0 - 0.22 * saturate((ws - 1.3) * 0.4);   // soft shade in the creases between puffs           // ground contact shade
  float rim = pow(1.0 - saturate(abs(dot(n, normalize(V)))), 3.0);
  c += float3(0.07, 0.07, 0.06) * rim;
}
float Amb = 1.0;   // AMBIENT swap point (lighting agent)
c *= Amb;
float nn = frac(52.9829189 * frac(dot(Parameters.SvPosition.xy, float2(0.06711056, 0.00583715))));
float keep = (nn >= Dissolve) ? 1.0 : 0.0;
return float4(c * float3(0.25, 0.29, 0.43), keep);   // night: moonlit smoke, not a white lamp
"""

def make_smoke():
    mat, full = get_mat("M_FxSmoke")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    wp = lib.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1200, 0)
    ts = lib.create_material_expression(mat, unreal.MaterialExpressionCameraPositionWS, -1200, 100)
    cv = lib.create_material_expression(mat, unreal.MaterialExpressionCameraVectorWS, -1200, 200)
    tm = lib.create_material_expression(mat, unreal.MaterialExpressionTime, -1200, 300)
    seed = sparam(mat, "Seed", 0.0, -1200, 400)
    diss = sparam(mat, "Dissolve", 0.0, -1200, 480)
    gr = sparam(mat, "G", 1.0, -1200, 560)
    def vp(name, default, y):
        e = lib.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -1200, y)
        e.set_editor_property("parameter_name", name)
        e.set_editor_property("default_value", unreal.LinearColor(*default))
        return e
    org = vp("Origin", (0, 0, 0, 0), 640)
    sun = vp("SunDir", (-0.4, -0.3, 0.8, 0), 720)
    sps = [vp("S%d" % i, (0, 0, 0, 1), 800 + 80 * i) for i in range(16)]
    rps = [vp("R%d" % i, (0, 0, 0, 1), 2200 + 80 * i) for i in range(6)]
    names = ["WPos", "CamP", "V", "Time", "Seed", "Dissolve", "G", "Origin", "SunDir"] + ["S%d" % i for i in range(16)] + ["R%d" % i for i in range(6)]
    c = custom(mat, SMOKE, names, unreal.CustomMaterialOutputType.CMOT_FLOAT4, -600, 200)
    for src, nm in ((wp, "WPos"), (ts, "CamP"), (cv, "V"), (tm, "Time"), (seed, "Seed"), (diss, "Dissolve"), (gr, "G"), (org, "Origin"), (sun, "SunDir")):
        lib.connect_material_expressions(src, "", c, nm)
    for i in range(16): lib.connect_material_expressions(sps[i], "", c, "S%d" % i)
    for i in range(6): lib.connect_material_expressions(rps[i], "", c, "R%d" % i)
    rgb = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -250, 150)
    rgb.set_editor_property("r", True); rgb.set_editor_property("g", True); rgb.set_editor_property("b", True); rgb.set_editor_property("a", False)
    al = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -250, 300)
    al.set_editor_property("r", False); al.set_editor_property("g", False); al.set_editor_property("b", False); al.set_editor_property("a", True)
    lib.connect_material_expressions(c, "", rgb, ""); lib.connect_material_expressions(c, "", al, "")
    lib.connect_material_property(rgb, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.connect_material_property(al, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    unreal.EditorAssetLibrary.save_asset(full)
    print("OK: " + full)


FOG = r"""
float3 SC[16] = { S0, S1, S2, S3, S4, S5, S6, S7, S8, S9, S10, S11, S12, S13, S14, S15 };
float SR[18] = { R0.x, R0.y, R0.z, R1.x, R1.y, R1.z, R2.x, R2.y, R2.z, R3.x, R3.y, R3.z, R4.x, R4.y, R4.z, R5.x, R5.y, R5.z };
// Amt: set by the game from the camera's distance to the smoke. Only the own weapon and hands (nearest 45 cm) stay clear.
return float4(0.13, 0.165, 0.28, Amt * smoothstep(20.0, 45.0, D));
"""

def make_fog():
    mat, full = get_mat("M_FxSmokeFog")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("disable_depth_test", True)
    cam = lib.create_material_expression(mat, unreal.MaterialExpressionCameraPositionWS, -1200, 0)
    dep = lib.create_material_expression(mat, unreal.MaterialExpressionSceneDepth, -1200, 100)
    gr = sparam(mat, "G", 1.0, -1200, 200)
    amt = sparam(mat, "Amt", 1.0, -1200, 260)
    def vp(name, y):
        e = lib.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -1200, y)
        e.set_editor_property("parameter_name", name)
        e.set_editor_property("default_value", unreal.LinearColor(0, 0, 0, 1))
        return e
    org = vp("Origin", 300)
    sps = [vp("S%d" % i, 380 + 80 * i) for i in range(16)]
    rps = [vp("R%d" % i, 1800 + 80 * i) for i in range(6)]
    names = ["CamP", "D", "G", "Origin"] + ["S%d" % i for i in range(16)] + ["R%d" % i for i in range(6)] + ["Amt"]
    c = custom(mat, FOG, names, unreal.CustomMaterialOutputType.CMOT_FLOAT4, -600, 100)
    for src, nm in ((cam, "CamP"), (dep, "D"), (gr, "G"), (org, "Origin"), (amt, "Amt")):
        lib.connect_material_expressions(src, "", c, nm)
    for i in range(16): lib.connect_material_expressions(sps[i], "", c, "S%d" % i)
    for i in range(6): lib.connect_material_expressions(rps[i], "", c, "R%d" % i)
    rgb = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -250, 100)
    rgb.set_editor_property("r", True); rgb.set_editor_property("g", True); rgb.set_editor_property("b", True); rgb.set_editor_property("a", False)
    al = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -250, 250)
    al.set_editor_property("r", False); al.set_editor_property("g", False); al.set_editor_property("b", False); al.set_editor_property("a", True)
    lib.connect_material_expressions(c, "", rgb, ""); lib.connect_material_expressions(c, "", al, "")
    lib.connect_material_property(rgb, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.connect_material_property(al, "", unreal.MaterialProperty.MP_OPACITY)
    unreal.EditorAssetLibrary.save_asset(full)
    print("OK: " + full)

# ---------------------------------------------------------------- muzzle flash planes on the weapon models (first and third person)
MUZZLE = r"""
float2 p = UV * 2.0 - 1.0;
float r = length(p);
float ang = atan2(p.y, p.x) + Seed * 6.2831;
float shapeV;
float core;
if (Shape < 0.5)
{
  float n = 4.0 + floor(frac(Seed * 13.7) * 3.0);
  float k = 0.5 + 0.5 * cos(ang * n);
  float rad = lerp(0.28, 1.0, pow(k, 3.0));
  shapeV = 1.0 - smoothstep(rad * 0.70, rad, r);
  core = 1.0 - smoothstep(0.0, 0.36, r);
}
else
{
  float w = 0.55 * (1.0 - abs(p.y));
  w = max(w, 0.0);
  shapeV = (1.0 - smoothstep(w * 0.55, w + 0.001, abs(p.x))) * (1.0 - smoothstep(0.55, 1.0, abs(p.y)));
  core = shapeV * (1.0 - smoothstep(0.0, 0.5, abs(p.y)));
}
float3 c = lerp(Color, float3(1.0, 0.97, 0.88), saturate(core * 1.3)) * 2.2;
return float4(c, saturate(shapeV + core) * Fade);
"""

def make_muzzle():
    mat, full = get_mat("M_FxMuzzle")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("two_sided", True)
    uv = lib.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -900, 0)
    seed = sparam(mat, "Seed", 0.0, -900, 120)
    fade = sparam(mat, "Fade", 1.0, -900, 200)
    shape = sparam(mat, "Shape", 0.0, -900, 280)
    col = lib.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -900, 360)
    col.set_editor_property("parameter_name", "Color")
    col.set_editor_property("default_value", unreal.LinearColor(1.0, 0.75, 0.25, 1))
    c = custom(mat, MUZZLE, ["UV", "Seed", "Fade", "Shape", "Color"], unreal.CustomMaterialOutputType.CMOT_FLOAT4, -500, 150)
    for src, nm in ((uv, "UV"), (seed, "Seed"), (fade, "Fade"), (shape, "Shape"), (col, "Color")):
        lib.connect_material_expressions(src, "", c, nm)
    rgb = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -250, 100)
    rgb.set_editor_property("r", True); rgb.set_editor_property("g", True); rgb.set_editor_property("b", True); rgb.set_editor_property("a", False)
    al = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -250, 250)
    al.set_editor_property("r", False); al.set_editor_property("g", False); al.set_editor_property("b", False); al.set_editor_property("a", True)
    lib.connect_material_expressions(c, "", rgb, ""); lib.connect_material_expressions(c, "", al, "")
    lib.connect_material_property(rgb, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.connect_material_property(al, "", unreal.MaterialProperty.MP_OPACITY)
    unreal.EditorAssetLibrary.save_asset(full)
    print("OK: " + full)

def check(name):
    m = unreal.load_asset(PATH + "/" + name)
    lib.recompile_material(m)
    print("ERREXPR " + name + " " + str(lib.get_material_error_expressions(m)))

for fn in (make_fx, make_smoke, make_fog, make_muzzle):
    try:
        fn()
    except Exception as e:
        unreal.log_error("ERROR: make_fx_materials " + fn.__name__ + ": " + str(e))
        print("ERROR: " + fn.__name__ + ": " + str(e))

import os
if os.environ.get('OP_CHECK'):
    for n in ('M_Fx', 'M_FxSmoke', 'M_FxMuzzle'):
        check(n)
