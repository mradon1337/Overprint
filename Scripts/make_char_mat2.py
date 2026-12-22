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

PRE = r"""
#define H2(p) frac(sin(dot((p), float2(127.1, 311.7))) * 43758.5453)
#define VN(p) lerp(lerp(H2(floor((p))), H2(floor((p)) + float2(1,0)), smoothstep(0,1,frac((p)).x)), lerp(H2(floor((p)) + float2(0,1)), H2(floor((p)) + float2(1,1)), smoothstep(0,1,frac((p)).x)), smoothstep(0,1,frac((p)).y))
float3 N = normalize(Nrm);
float aa = max(0.002, max(length(ddx(UV)), length(ddy(UV))));
int st = (int)(Style + 0.5);
float wearM = saturate(1.0 - VC.r);
float ao = saturate(VC.g);
float vr = VC.b;
"""
COL = r"""
float3 col = 0.5; float rough = 0.7;
if (st == 0) {
  // fabric under-suit: weave, soft folds, panel tone per body part; leather gloves (R), rubber boots (G)
  float2 q = UV * 900.0;
  float weave = lerp(0.5, VN(q), saturate(1.0 - aa * 900.0 / 1.2));
  float fold = lerp(0.5, VN(float2(UV.x * 60.0, UV.y * 14.0)), saturate(1.0 - aa * 60.0 / 1.5)) * 0.6 + lerp(0.5, VN(float2(UV.x * 150.0, UV.y * 30.0) + 7.0), saturate(1.0 - aa * 150.0 / 1.5)) * 0.4;
  float3 cloth = lerp(C1, C2, vr) * (0.90 + 0.14 * fold) * (0.95 + 0.08 * weave);
  float3 leather = float3(0.045, 0.040, 0.038) * (0.85 + 0.3 * fold);
  float3 rubber = float3(0.030, 0.032, 0.036) * (0.9 + 0.2 * weave);
  col = lerp(cloth, leather, saturate(VC.r * 1.4));
  col = lerp(col, rubber, saturate(VC.g * 1.4));
  rough = lerp(0.88, 0.55, saturate(VC.r)) ;
  // seam lines along the limbs
  float seam = 1.0 - smoothstep(0.0, 0.0016 + aa, abs(frac(UV.x * 40.0) - 0.5) - 0.495 + 0.5 * 0.0);
  col *= 1.0 - 0.0 * seam;
}
else if (st == 1) {
  // neutral armour kit: var < .2 rubber/strap, .2-.4 gunmetal plate, .4-.6 olive canvas, .6-.8 sand leather, > .8 bright metal
  float2 q = UV * 100.0;
  float grain = lerp(0.5, VN(q * 1.7), saturate(1.0 - aa * 170.0 / 1.2));
  float mot = lerp(0.5, VN(q * 0.31 + 3.0), saturate(1.0 - aa * 31.0 / 1.2));
  float3 rubber = float3(0.045, 0.048, 0.054);
  float3 plate = C1 * (0.88 + 0.22 * mot);
  float3 canvas = float3(0.18, 0.20, 0.15) * (0.9 + 0.2 * grain);
  float3 leath = float3(0.30, 0.22, 0.14) * (0.85 + 0.3 * mot);
  float3 metal = float3(0.55, 0.57, 0.60);
  float t = vr;
  col = rubber;
  col = lerp(col, plate, smoothstep(0.17, 0.23, t));
  col = lerp(col, canvas, smoothstep(0.37, 0.43, t));
  col = lerp(col, leath, smoothstep(0.57, 0.63, t));
  col = lerp(col, metal, smoothstep(0.77, 0.83, t));
  float edge = smoothstep(0.2, 0.9, wearM);
  col = lerp(col, metal * 0.9, edge * 0.8 * step(0.17, t) * step(t, 0.37));
  rough = lerp(0.62, 0.38, smoothstep(0.17, 0.23, t) * (1.0 - smoothstep(0.37, 0.43, t)));
  rough = lerp(rough, 0.9, smoothstep(0.37, 0.43, t) * (1.0 - smoothstep(0.77, 0.83, t)));
  rough = lerp(rough, 0.28, smoothstep(0.77, 0.83, t));
}
else if (st == 2) {
  // team paint: satin enamel with fine speckle, edge chips down to bare metal
  float2 q = UV * 100.0;
  float mot = lerp(0.5, VN(q * 0.5), saturate(1.0 - aa * 50.0 / 1.2));
  float chip = lerp(0.5, VN(q * 5.0 + 11.0), saturate(1.0 - aa * 500.0 / 1.2));
  col = Team * (0.90 + 0.16 * mot);
  float ex = smoothstep(0.45, 0.8, wearM * 1.3 + (chip - 0.5) * 0.7) * saturate(wearM * 2.0);
  col = lerp(col, float3(0.50, 0.52, 0.55), ex);
  rough = lerp(0.36, 0.45, ex);
}
else {
  // visor: dark tinted glass with a bright strip at the top
  col = float3(0.010, 0.014, 0.020) * (0.8 + 0.4 * ao); rough = 0.12;
}
col *= lerp(0.55, 1.0, ao);
return float4(col, rough);
"""
EMI = r"""
float3 N = normalize(Nrm); float3 V = normalize(Cam);
float f = pow(1.0 - saturate(dot(N, V)), 3.0);
// ONE ambient swap point: replace this line by the shared lighting function (branch swiatlo, Scripts/mat_light.py)
float3 amb = max(Amb * 1.2, lerp(float3(0.30, 0.25, 0.20), float3(0.30, 0.38, 0.52), N.z * 0.5 + 0.5));   // Amb = shared irradiance (mat_light.irradiance); hemisphere stays as the readable minimum
float3 b = Base.rgb;
float ao = saturate(VC.g); int st = (int)(Style + 0.5);
float3 e = b * amb * 1.5 * lerp(0.6, 1.0, ao) + b * Lift * 0.3;
e = max(e, b * 0.42);   // never below ~8-10 % of albedo brightness, even in full shade
e += Rim * RimStr * f * 1.1 + Rim * RimStr * 0.012;
e += float3(0.55, 0.65, 0.85) * 0.12 * pow(1.0 - saturate(dot(N, V)), 2.0) * saturate(0.5 - N.z * 0.5);   // cool rim on the shaded underside
if (st == 3) { float s = smoothstep(0.55, 0.9, UV.y * 0.0 + (1.0 - saturate(abs(VC.g - 0.5) * 2.0))); e += Team * (0.35 + 0.35 * f) * Glow; }
return e;
"""
MET = r"""
int st = (int)(Style + 0.5); float t = VC.b;
float m = 0.0;
if (st == 1) m = smoothstep(0.17, 0.23, t) * (1.0 - smoothstep(0.37, 0.43, t)) * 0.55 + smoothstep(0.77, 0.83, t) * 0.6;
if (st == 3) m = 0.2;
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
    team = vparam(m, "TeamColor", (0.05, 0.45, 1.0, 1), -900, 100)
    rim = vparam(m, "RimColor", (0.2, 0.7, 1.0, 1), -900, 200)
    rims = sparam(m, "RimStrength", 0.35, -900, 300)
    lift = sparam(m, "Lift", 0.25, -900, 400)
    glow = sparam(m, "Glow", 1.0, -900, 450)
    c1 = vparam(m, "C1", (0.05, 0.055, 0.065, 1), -900, 500)
    c2 = vparam(m, "C2", (0.09, 0.095, 0.105, 1), -900, 600)
    nrm = lib.create_material_expression(m, unreal.MaterialExpressionPixelNormalWS, -900, 700)
    cam = lib.create_material_expression(m, unreal.MaterialExpressionCameraVectorWS, -900, 800)
    vc = lib.create_material_expression(m, unreal.MaterialExpressionVertexColor, -900, 900)
    uv = lib.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -900, 1000)
    col = custom(m, PRE + COL, ["Nrm", "UV", "VC", "Style", "C1", "C2", "Team"], -400, 300, unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    for k, n in (("Nrm", nrm), ("UV", uv), ("VC", vc), ("Style", st), ("C1", c1), ("C2", c2), ("Team", team)): lib.connect_material_expressions(n, "", col, k)
    wp = lib.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -1400, 1300)
    irr = mat_light.irradiance(m, wp, nrm, -1400, 1500)
    emi = custom(m, EMI, ["Nrm", "Cam", "Base", "VC", "Style", "Lift", "Rim", "RimStr", "Team", "Glow", "UV", "Amb"], -400, 800, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    for k, n in (("Nrm", nrm), ("Cam", cam), ("Base", col), ("VC", vc), ("Style", st), ("Lift", lift), ("Rim", rim), ("RimStr", rims), ("Team", team), ("Glow", glow), ("UV", uv), ("Amb", irr)): lib.connect_material_expressions(n, "", emi, k)
    met = custom(m, MET, ["VC", "Style"], -400, 1100, unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    lib.connect_material_expressions(vc, "", met, "VC"); lib.connect_material_expressions(st, "", met, "Style")
    mrgb = lib.create_material_expression(m, unreal.MaterialExpressionComponentMask, -100, 250)
    mrgb.set_editor_property("r", True); mrgb.set_editor_property("g", True); mrgb.set_editor_property("b", True); mrgb.set_editor_property("a", False)
    lib.connect_material_expressions(col, "", mrgb, "")
    ma = lib.create_material_expression(m, unreal.MaterialExpressionComponentMask, -100, 400)
    ma.set_editor_property("r", False); ma.set_editor_property("g", False); ma.set_editor_property("b", False); ma.set_editor_property("a", True)
    lib.connect_material_expressions(col, "", ma, "")
    lib.connect_material_property(mrgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(ma, "", unreal.MaterialProperty.MP_ROUGHNESS)
    lib.connect_material_property(met, "", unreal.MaterialProperty.MP_METALLIC)
    lib.connect_material_property(emi, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.recompile_material(m); unreal.EditorAssetLibrary.save_asset(full)
    try: lib.get_statistics(m); print("PY: OK M_Char compiled")
    except Exception as ex: print("PY: ERROR shader " + " | ".join(l.strip()[:200] for l in str(ex).split("\n") if "error" in l.lower())[:1500])
    f = unreal.MaterialInstanceConstantFactoryNew()
    for nm, sv, c1v, c2v in (("Suit", 0, (0.06, 0.065, 0.075), (0.10, 0.105, 0.115)), ("Armor", 1, (0.17, 0.18, 0.20), (0.1, 0.1, 0.1)), ("Team", 2, (0.1, 0.1, 0.1), (0.1, 0.1, 0.1)), ("Visor", 3, (0.1, 0.1, 0.1), (0.1, 0.1, 0.1))):
        fn = PATH + "/MI_Char_" + nm
        mi = unreal.EditorAssetLibrary.load_asset(fn) if unreal.EditorAssetLibrary.does_asset_exist(fn) else tools.create_asset("MI_Char_" + nm, PATH, unreal.MaterialInstanceConstant, f)
        mi.set_editor_property("parent", m)
        lib.set_material_instance_scalar_parameter_value(mi, "Style", float(sv))
        lib.set_material_instance_vector_parameter_value(mi, "C1", unreal.LinearColor(*c1v, 1)); lib.set_material_instance_vector_parameter_value(mi, "C2", unreal.LinearColor(*c2v, 1))
        unreal.EditorAssetLibrary.save_asset(fn)
    print("PY: OK instances")
except Exception as e:
    import traceback; traceback.print_exc(); print("PY: ERROR " + str(e))
