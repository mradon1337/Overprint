# make_char_mat2.py - M_Char master + 4 instances (MI_Char_Suit / Armor / Team / Visor) for the skinned team characters. Run: bash Scripts/pyrun.sh Scripts/make_char_mat2.py
import unreal
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mat_light
mat_light.ensure_assets()
lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
PATH = "/Game/Materials"

def sparam(m, name, v, x, y):
    n = lib.create_material_expression(m, unreal.MaterialExpressionScalarParameter, x, y); n.set_editor_property("parameter_name", name); n.set_editor_property("default_value", v); return n
def vparam(m, name, c, x, y):
    n = lib.create_material_expression(m, unreal.MaterialExpressionVectorParameter, x, y); n.set_editor_property("parameter_name", name); n.set_editor_property("default_value", unreal.LinearColor(*c)); return n
def custom(m, code, names, x, y, out):
    c = lib.create_material_expression(m, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property("code", code); c.set_editor_property("output_type", out)
    ins = []
    for n in names:
        i = unreal.CustomInput(); i.set_editor_property("input_name", n); ins.append(i)
    c.set_editor_property("inputs", ins); return c

# relief of the surface in cm: folds, seams with stitches, hem puckers, leather grain, hammered plate with rivets and an engraved line.
# UV = metres along the part, E = cm to the border of the part (second UV channel), t = finish (vertex colour B). Evaluated three times for the slope.
BUMP = r"""
#define H2(p) frac(sin(dot((p), float2(127.1, 311.7))) * 43758.5453)
#define ENC(x) pow(max(x, 0.0001), 1.0 / 2.2)
struct Rf {
  float vn(float2 p) { float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f); return lerp(lerp(H2(i), H2(i + float2(1,0)), f.x), lerp(H2(i + float2(0,1)), H2(i + float2(1,1)), f.x), f.y); }
  float groove(float d, float w) { return saturate(1 - abs(d) / w); }
  float h(float2 uv, float2 e, float t, float aa) {
    float2 c = uv * 100.0; float r = 0; float fine = saturate(1.4 - aa * 100.0 / 0.12), mid = saturate(1.4 - aa * 100.0 / 0.6);
    bool plate = t > 0.2 && t < 0.4, cloth = t > 0.4 && t < 0.76, hide = t < 0.2;
    if (cloth || hide) {
      float fo = vn(float2(c.x * 0.13, c.y * 0.30) + 7.0 * t); r += (cloth ? 0.42 : 0.20) * abs(fo * 2 - 1) * smoothstep(0.0, 3.0, min(e.x, e.y) + 0.6);
      r += mid * 0.05 * sin(c.x * 4.2 + 3 * fo) * exp(-e.y * 1.1) * step(e.y, 8.5);
      r -= mid * 0.10 * groove(e.x, 0.16) * step(e.x, 8.5);
      float2 st = float2(groove(e.y - 1.15, 0.09) * step(0.32, frac(c.x / 0.8)), groove(e.x - 0.75, 0.09) * step(0.32, frac(c.y / 0.8)));
      r += fine * 0.05 * max(st.x, st.y) - mid * 0.03 * max(groove(e.y - 1.15, 0.22), groove(e.x - 0.75, 0.22));
      if (hide) r += fine * 0.035 * vn(c * 3.2);
      else r += fine * 0.014 * (sin(c.x * 26.0) * sin(c.y * 26.0));
    }
    if (plate || t > 0.76) {
      r += mid * (plate ? 0.10 : 0.04) * vn(c * 0.42);
      float m = min(e.x, e.y); r -= mid * 0.06 * groove(m - 1.9, 0.14);
      if (plate) { float2 q = e.y < e.x ? float2((frac(c.x / 4.0) - 0.5) * 4.0, e.y - 1.05) : float2((frac(c.y / 4.0) - 0.5) * 4.0, e.x - 1.05); r += mid * 0.16 * sqrt(saturate(1 - dot(q, q) / 0.10)); }
    }
    return r;
  }
} rf;
float3 N = normalize(Nrm);
if (Style < 0.5 || Style > 1.5) return N;
float2 dux = ddx(UV), duy = ddy(UV), dex = ddx(E), dey = ddy(E);
float aa = max(length(dux), length(duy)), t = ENC(VC.b);
float k = saturate(1.6 - aa * 100.0 / 0.5);            // gone from about 20 m on: far figures stay as clean as they were
if (k <= 0.0 || t > 0.93) return N;
float h0 = rf.h(UV, E, t, aa), hx = rf.h(UV + dux, E + dex, t, aa) - h0, hy = rf.h(UV + duy, E + dey, t, aa) - h0;
float3 px = ddx(WP), py = ddy(WP), r1 = cross(py, N), r2 = cross(N, px); float det = dot(px, r1);
float3 g = sign(det) * (hx * r1 + hy * r2) * k; float l = length(g), mx = abs(det) * 1.1; if (l > mx) g *= mx / l;
return normalize(abs(det) * N - g);
"""
PRE = r"""
// the mesh keeps its colours as sRGB bytes and the sampler decodes them: without this every finish slid down one step (plate looked like leather, brass like cloth)
VC = pow(max(VC, 0.0001), 1.0 / 2.2);
#define H2(p) frac(sin(dot((p), float2(127.1, 311.7))) * 43758.5453)
#define VN(p) lerp(lerp(H2(floor((p))), H2(floor((p)) + float2(1,0)), smoothstep(0,1,frac((p)).x)), lerp(H2(floor((p)) + float2(0,1)), H2(floor((p)) + float2(1,1)), smoothstep(0,1,frac((p)).x)), smoothstep(0,1,frac((p)).y))
float3 N = normalize(Nrm);
float aa = max(0.002, max(length(ddx(UV)), length(ddy(UV))));
float a1 = max(length(ddx(UV)), length(ddy(UV))) * 100.0;       // cm per pixel
int st = (int)(Style + 0.5);
float wearM = saturate(1.0 - VC.r);
float ao = saturate(VC.g);
float vr = VC.b;
"""
COL = r"""
// painted night look: broad brush mottling, a top-down gradient and hand-painted light edges on every bevel
float3 col = 0.5; float rough = 0.7;
float broad = lerp(0.5, VN(UV * 11.0 + vr * 7.0), saturate(1.0 - aa * 11.0 / 1.2));
float brush = lerp(0.5, VN(float2(UV.x * 55.0, UV.y * 13.0) + 3.0), saturate(1.0 - aa * 55.0 / 1.2));
float weave = lerp(0.5, VN(UV * 620.0), saturate(1.0 - aa * 620.0 / 1.2));
float edge = smoothstep(0.25, 0.95, wearM);
float2 c = UV * 100.0; float m = min(E.x, E.y); float fine = saturate(1.4 - a1 / 0.14), mid = saturate(1.4 - a1 / 0.6);
if (st == 0) {
  // under-suit (only seen at the joints): indigo cloth, leather gloves (R) and boots (G)
  float3 cloth = lerp(C1, C2, vr) * (0.82 + 0.36 * broad) * (0.94 + 0.12 * weave);
  col = lerp(cloth, float3(0.050, 0.032, 0.028) * (0.8 + 0.4 * brush), saturate((VC.r + VC.g) * 1.4));
  rough = 0.85;
}
else if (st == 1) {
  // gear, finish by vertex colour B: < .2 leather, .3 slate lacquered plate, .5 indigo cloth, .68 slate-blue cloth, .84 brass, 1 paper lantern
  float t = vr;
  float3 leather = float3(0.062, 0.036, 0.029);
  float3 plate = float3(0.075, 0.095, 0.150);
  float3 cloth = float3(0.040, 0.046, 0.125);
  float3 cloth2 = float3(0.095, 0.115, 0.215);
  float3 brass = float3(0.42, 0.23, 0.06);
  float3 lamp = float3(0.90, 0.42, 0.07);
  col = leather; rough = 0.62;
  col = lerp(col, plate, step(0.2, t));   col = lerp(col, cloth, step(0.4, t)); col = lerp(col, cloth2, step(0.59, t));
  col = lerp(col, brass, step(0.76, t));  col = lerp(col, lamp, step(0.93, t));
  float isCloth = step(0.4, t) * (1.0 - step(0.76, t)), isHide = 1.0 - step(0.2, t), isPlate = step(0.2, t) * (1.0 - step(0.4, t)), isBrass = step(0.76, t) * (1.0 - step(0.93, t));
  float seen = 1.0 - step(0.93, t);
  col *= (0.78 + 0.44 * broad) * lerp(1.0, 0.86 + 0.28 * brush, isCloth) * lerp(1.0, 0.92 + 0.16 * weave, isCloth);
  // cloth: printed wave scales on the light cloth, a darker dyed hem, light thread in the seams, faded ridges of the folds
  if (t > 0.59 && t < 0.76) {
    float2 g = c / float2(5.2, 2.6); float row = floor(g.y); float best = 0;
    [unroll] for (int k = 0; k < 2; ++k) { float ry = row - k; float2 q = float2(frac(g.x + 0.5 * fmod(abs(ry), 2.0)) - 0.5, (g.y - ry) * 0.5); float d = length(q) * 2.0; if (d < 1.0 && best == 0) best = 0.35 + 0.65 * smoothstep(0.14, 0.04, abs(frac(d * 3.0) - 0.5) * 0.34); }
    col *= lerp(1.0, 0.84 + 0.42 * best, 0.75 * mid);
  }
  float hemD = E.y < 8.5 ? smoothstep(1.75, 1.45, E.y) : 0.0;
  col *= 1.0 - 0.30 * hemD * isCloth * mid;
  float dash = max(smoothstep(0.10, 0.05, abs(E.y - 1.15)) * step(0.32, frac(c.x / 0.8)), smoothstep(0.10, 0.05, abs(E.x - 0.75)) * step(0.32, frac(c.y / 0.8)));
  col = lerp(col, isHide > 0.5 ? float3(0.30, 0.18, 0.09) : float3(0.24, 0.25, 0.36), dash * fine * (isCloth + isHide) * 0.85);
  col *= 1.0 - 0.45 * smoothstep(0.22, 0.0, E.x) * (isCloth + isHide) * mid;
  // leather: rubbed lighter in patches; plate: lacquer chipped at the rims, rivets and a line inlaid with brass
  float patch = VN(c * float2(0.55, 0.9) + 11.0);
  col *= lerp(1.0, 0.75 + 0.75 * patch * patch, isHide * mid);
  float chip = smoothstep(0.50, 0.62, VN(c * 1.7) + 0.75 * smoothstep(1.3, 0.0, m) - 0.35) * isPlate * mid;
  col = lerp(col, float3(0.15, 0.18, 0.25), chip * 0.6);
  col = lerp(col, float3(0.42, 0.25, 0.08), smoothstep(0.15, 0.07, abs(m - 1.9)) * isPlate * mid * 0.8);
  col = lerp(col, float3(0.13, 0.17, 0.27), isPlate * 0.35 * smoothstep(0.55, 0.8, brush) * mid);
  col *= lerp(1.0, 0.70 + 0.5 * patch, isBrass * mid);
  // painted edge light: cold on plates, soft on cloth, warm on brass and leather
  float3 hi = col * 2.1 + float3(0.020, 0.028, 0.060) * (1.0 - isHide) + float3(0.040, 0.022, 0.012) * isHide;
  col = lerp(col, hi, edge * lerp(0.75, 0.35, isCloth) * lerp(1.0, 0.55, isPlate) * lerp(1.0, 0.55 + 0.8 * brush, mid));
  // from afar the bright finishes would wash out the faction colour: metal, brass and light cloth sink into the dark base
  float away = smoothstep(700.0, 2500.0, Dist);
  col *= 1.0 - away * (0.62 * isPlate + 0.80 * isBrass + 0.40 * step(0.59, t) * (1.0 - step(0.76, t)));
  rough = lerp(rough, 0.36 + 0.25 * broad, isPlate);
  rough = lerp(rough, 0.88, isCloth);
  rough = lerp(rough, 0.32 + 0.25 * patch, isBrass);
}
else {
  // faction glow (2 panels, 3 eyes): the colour comes out of the emissive, the albedo stays low so light does not wash it out
  col = Team * 0.10; rough = 0.55;
}
col *= lerp(0.55, 1.12, saturate(N.z * 0.5 + 0.5)) * lerp(0.60, 1.0, ao);
// own arms (Key = 1) sit right in front of the lens with a key light on them: darker cloth, or the sleeve draws the eye
if (st < 2) col *= lerp(1.0, (st == 1 && VC.b > 0.76 && VC.b < 0.93) ? 0.28 : 0.55, Key);   // the brass cuff most of all
return float4(col, rough);
"""
EMI = r"""
VC = pow(max(VC, 0.0001), 1.0 / 2.2);
float3 N = normalize(Nrm); float3 V = normalize(Cam);
float NdV = saturate(dot(normalize(NrmV), V));      // the outline follows the plain shape, not the stitches
float f = pow(1.0 - NdV, 4.0);
int st = (int)(Style + 0.5);
float ao = saturate(VC.g);
float3 b = Base.rgb;
// shared irradiance (mat_light) with a cool night floor, so the darkest corner still shows the form
float3 amb = max(Amb * 1.2, lerp(float3(0.16, 0.13, 0.16), float3(0.23, 0.27, 0.42), N.z * 0.5 + 0.5));
float3 e = b * amb * 1.5 * lerp(0.6, 1.0, ao) + b * Lift * 0.3;
// painted two-tone: a warm lantern bounce from one side
e += b * float3(1.00, 0.52, 0.18) * 0.55 * saturate(dot(N, float3(0.64, 0.48, -0.20)));
// view model only (Key = 1): a key light that travels with the camera, the hands stay readable at night
float3 K = normalize(V + float3(0.0, 0.0, 1.1));
e += b * float3(1.00, 0.80, 0.58) * Key * 1.3 * pow(saturate(dot(N, K)), 2.0);
// polished plate and brass catch the night sky and the lanterns below it: broad painted sheen instead of an even plastic gradient
if (st == 1) {
  float t = VC.b, metal = step(0.2, t) * (1.0 - step(0.4, t)) + step(0.76, t) * (1.0 - step(0.93, t));
  float3 R = reflect(-V, N); float up = smoothstep(0.35, 0.75, R.z), dn = smoothstep(-0.10, -0.55, R.z);
  e += metal * b * Amb * (float3(1.1, 1.5, 2.4) * up * 1.6 + float3(2.0, 1.1, 0.4) * dn * 0.9);
}
if (st >= 2) {
  float grad = 0.86 + 0.28 * saturate(N.z * 0.5 + 0.5);
  e = Team * Glow * grad * (st == 3 ? 1.30 : 1.0) * lerp(0.75, 1.0, ao);
  e *= 1.0 - 0.35 * smoothstep(0.55, 0.95, saturate(1.0 - VC.r));   // darker lip: reads as a set-in panel, not a flat sticker
}
else if (st == 1 && VC.b > 0.93) e = float3(1.00, 0.50, 0.09) * (0.85 + 0.3 * NdV);   // paper lantern on the belt
// faction rim: every part of the body carries the outline colour, strongest at grazing angles
// gentle boost with distance (full at about 35 m): a wider, brighter rim and a faint team fill, so a far figure still pops.
// Nothing is added outside the mesh and the values stay near the old ones, so bloom does not fatten the silhouette.
float far = smoothstep(800.0, 3500.0, Dist);
if (st >= 2) e *= 1.0 + 0.30 * far;
e += Team * RimStr * (lerp(f, pow(1.0 - NdV, 2.0), far * 0.6) * (1.0 + 0.25 * far) + 0.07 * far);
return e;
"""
MET = r"""
int st = (int)(Style + 0.5); float t = pow(max(VC.b, 0.0001), 1.0 / 2.2);
float m = 0.0;
if (st == 1) m = step(0.2, t) * (1.0 - step(0.4, t)) * 0.25 + step(0.76, t) * (1.0 - step(0.93, t)) * 0.65;
return m;
"""
try:
    name = "M_Char"; full = PATH + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        m = unreal.EditorAssetLibrary.load_asset(full); lib.delete_all_material_expressions(m)
    else:
        m = tools.create_asset(name, PATH, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    m.set_editor_property("used_with_skeletal_mesh", True)
    st = sparam(m, "Style", 0.0, -900, 0)
    team = vparam(m, "TeamColor", (0.05, 0.85, 1.0, 1), -900, 100)
    rims = sparam(m, "RimStrength", 0.8, -900, 300)
    lift = sparam(m, "Lift", 0.25, -900, 400)
    glow = sparam(m, "Glow", 1.0, -900, 450)
    key = sparam(m, "Key", 0.0, -900, 480)
    c1 = vparam(m, "C1", (0.040, 0.046, 0.125, 1), -900, 500)
    c2 = vparam(m, "C2", (0.070, 0.085, 0.170, 1), -900, 600)
    m.set_editor_property("tangent_space_normal", False)
    nrmv = lib.create_material_expression(m, unreal.MaterialExpressionVertexNormalWS, -1400, 700)
    cam = lib.create_material_expression(m, unreal.MaterialExpressionCameraVectorWS, -900, 800)
    vc = lib.create_material_expression(m, unreal.MaterialExpressionVertexColor, -900, 900)
    uv = lib.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -900, 1000)
    uv1 = lib.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -1400, 1000); uv1.set_editor_property("coordinate_index", 1)
    wp0 = lib.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -1400, 800)
    nrm = custom(m, BUMP, ["Nrm", "UV", "E", "VC", "Style", "WP"], -900, 700, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    for k, n in (("Nrm", nrmv), ("UV", uv), ("E", uv1), ("VC", vc), ("Style", st), ("WP", wp0)): lib.connect_material_expressions(n, "", nrm, k)
    lib.connect_material_property(nrm, "", unreal.MaterialProperty.MP_NORMAL)
    col = custom(m, PRE + COL, ["E", "Nrm", "UV", "VC", "Style", "C1", "C2", "Team", "Key", "Dist"], -400, 300, unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    for k, n in (("E", uv1), ("Nrm", nrm), ("UV", uv), ("VC", vc), ("Style", st), ("C1", c1), ("C2", c2), ("Team", team), ("Key", key)): lib.connect_material_expressions(n, "", col, k)
    wp = lib.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -1400, 1300)
    irr = mat_light.irradiance(m, wp, nrmv, -1400, 1500)
    emi = custom(m, EMI, ["NrmV", "Nrm", "Cam", "Base", "VC", "Style", "Lift", "RimStr", "Team", "Glow", "Key", "Amb", "Dist"], -400, 800, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    cpos = lib.create_material_expression(m, unreal.MaterialExpressionCameraPositionWS, -1100, 1180)
    dist = lib.create_material_expression(m, unreal.MaterialExpressionDistance, -900, 1150)
    lib.connect_material_expressions(wp, "", dist, "A"); lib.connect_material_expressions(cpos, "", dist, "B"); lib.connect_material_expressions(dist, "", col, "Dist")
    for k, n in (("NrmV", nrmv), ("Dist", dist), ("Nrm", nrm), ("Cam", cam), ("Base", col), ("VC", vc), ("Style", st), ("Lift", lift), ("RimStr", rims), ("Team", team), ("Glow", glow), ("Key", key), ("Amb", irr)): lib.connect_material_expressions(n, "", emi, k)
    met = custom(m, MET, ["VC", "Style"], -400, 1100, unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    lib.connect_material_expressions(vc, "", met, "VC"); lib.connect_material_expressions(st, "", met, "Style")
    mrgb = lib.create_material_expression(m, unreal.MaterialExpressionComponentMask, -100, 250)
    mrgb.set_editor_property("r", True); mrgb.set_editor_property("g", True); mrgb.set_editor_property("b", True); mrgb.set_editor_property("a", False)
    lib.connect_material_expressions(col, "", mrgb, "")
    ma = lib.create_material_expression(m, unreal.MaterialExpressionComponentMask, -100, 400)
    ma.set_editor_property("r", False); ma.set_editor_property("g", False); ma.set_editor_property("b", False); ma.set_editor_property("a", True)
    lib.connect_material_expressions(col, "", ma, "")
    spec = lib.create_material_expression(m, unreal.MaterialExpressionConstant, -100, 550)
    spec.set_editor_property("r", 0.15)   # matte painted cloth, no plastic highlight
    lib.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    lib.connect_material_property(mrgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(ma, "", unreal.MaterialProperty.MP_ROUGHNESS)
    lib.connect_material_property(met, "", unreal.MaterialProperty.MP_METALLIC)
    lib.connect_material_property(emi, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.recompile_material(m); unreal.EditorAssetLibrary.save_asset(full)
    try: lib.get_statistics(m); print("PY: OK M_Char compiled")
    except Exception as ex: print("PY: ERROR shader " + " | ".join(l.strip()[:200] for l in str(ex).split("\n") if "error" in l.lower())[:1500])
    f = unreal.MaterialInstanceConstantFactoryNew()
    for nm, sv, c1v, c2v in (("Suit", 0, (0.040, 0.046, 0.125), (0.070, 0.085, 0.170)), ("Armor", 1, (0.1, 0.1, 0.1), (0.1, 0.1, 0.1)), ("Team", 2, (0.1, 0.1, 0.1), (0.1, 0.1, 0.1)), ("Visor", 3, (0.1, 0.1, 0.1), (0.1, 0.1, 0.1))):
        fn = PATH + "/MI_Char_" + nm
        mi = unreal.EditorAssetLibrary.load_asset(fn) if unreal.EditorAssetLibrary.does_asset_exist(fn) else tools.create_asset("MI_Char_" + nm, PATH, unreal.MaterialInstanceConstant, f)
        mi.set_editor_property("parent", m)
        lib.set_material_instance_scalar_parameter_value(mi, "Style", float(sv))
        lib.set_material_instance_vector_parameter_value(mi, "C1", unreal.LinearColor(*c1v, 1)); lib.set_material_instance_vector_parameter_value(mi, "C2", unreal.LinearColor(*c2v, 1))
        unreal.EditorAssetLibrary.save_asset(fn)
    print("PY: OK instances")
except Exception as e:
    import traceback; traceback.print_exc(); print("PY: ERROR " + str(e))
