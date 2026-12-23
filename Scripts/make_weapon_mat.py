# make_weapon_mat.py - M_Weapon master + 4 instances (MI_Weapon_Body / Accent / Steel / Glass). Run: bash Scripts/pyrun.sh Scripts/make_weapon_mat.py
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
"""
COL = r"""
// dark lacquer, brass and one lit accent per weapon
float3 col = 0.5; float rough = 0.7;
float2 q = UV * 100.0;
float mot = lerp(0.5, VN(q * 0.14 + 5.0), saturate(1.0 - aa * 14.0 / 1.2));
float brush = lerp(0.5, VN(float2(q.x * 1.6, q.y * 0.25) + 2.0), saturate(1.0 - aa * 160.0 / 1.2));
float edge = smoothstep(0.3, 0.95, wearM);
if (st == 0) {
  float tone = smoothstep(0.15, 0.75, VC.b);
  col = lerp(float3(0.012, 0.012, 0.022), float3(0.052, 0.050, 0.085), tone) * (0.75 + 0.5 * mot) * (0.9 + 0.2 * brush);
  col = lerp(col, float3(0.21, 0.17, 0.20), edge * 0.8);     // painted highlight where the lacquer is rubbed
  rough = 0.30;
}
else if (st == 1) {
  if (VC.b > 0.93) { col = Acc * 0.35; rough = 0.45; }       // the lit part (emissive below)
  else {
    // grips and plates: oxblood-brown lacquered wrap tinted by the weapon accent
    col = lerp(float3(0.085, 0.040, 0.022), Acc * 0.16, 0.45) * (0.7 + 0.6 * mot) * (0.85 + 0.3 * brush);
    col = lerp(col, float3(0.50, 0.29, 0.07), edge * 0.7);
    rough = 0.40;
  }
}
else if (st == 2) {
  col = float3(0.56, 0.33, 0.09) * (0.75 + 0.45 * brush) * (0.85 + 0.3 * mot);
  col = lerp(col, float3(0.90, 0.68, 0.30), edge * 0.6);
  rough = 0.30;
}
else { col = float3(0.020, 0.014, 0.010); rough = 0.08; }
col *= lerp(0.55, 1.0, ao);
return float4(col, rough);
"""
EMI = r"""
float3 N = normalize(Nrm); float3 V = normalize(Cam);
float NdV = saturate(dot(N, V));
float3 amb0 = Amb; amb0 = lerp(dot(amb0, float3(0.3, 0.59, 0.11)).xxx, amb0, 0.35);
float3 amb = max(amb0 * 1.2, lerp(float3(0.13, 0.11, 0.12), float3(0.19, 0.23, 0.38), N.z * 0.5 + 0.5));
float3 b = Base.rgb; float ao = saturate(VC.g); int st = (int)(Style + 0.5);
float3 e = b * amb * 1.4 * lerp(0.6, 1.0, ao) + b * Lift * 0.3;
// view model only (Key = 1): warm key from above the camera and a cool sheen, so the gun is well lit in the dark
float3 K = normalize(V + float3(0.0, 0.0, 1.2));
float k = pow(saturate(dot(N, K)), 2.0);
e += b * float3(1.00, 0.78, 0.55) * Key * 1.6 * k + float3(0.020, 0.024, 0.045) * Key * pow(saturate(dot(N, K)), 14.0);
// cool edge so that the silhouette separates from dark walls
e += float3(0.050, 0.070, 0.150) * pow(1.0 - NdV, 3.0);
if (st == 1 && VC.b > 0.93) e += Acc * Glow * (0.75 + 0.35 * NdV);
return e;
"""
MET = r"""
int st = (int)(Style + 0.5); float m = 0.0;
if (st == 0) m = 0.20;
if (st == 2) m = 0.80;
return m;
"""
try:
    name = "M_Weapon"; full = PATH + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        m = unreal.EditorAssetLibrary.load_asset(full); lib.delete_all_material_expressions(m)
    else:
        m = tools.create_asset(name, PATH, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    m.set_editor_property("used_with_instanced_static_meshes", False)
    st = sparam(m, "Style", 0.0, -900, 0)
    acc = vparam(m, "AccentColor", (0.9, 0.4, 0.1, 1), -900, 100)
    lift = sparam(m, "Lift", 0.25, -900, 400)
    glow = sparam(m, "Glow", 1.0, -900, 450)
    key = sparam(m, "Key", 0.0, -900, 480)
    c1 = vparam(m, "C1", (0.07, 0.075, 0.09, 1), -900, 500)
    nrm = lib.create_material_expression(m, unreal.MaterialExpressionPixelNormalWS, -900, 700)
    cam = lib.create_material_expression(m, unreal.MaterialExpressionCameraVectorWS, -900, 800)
    vc = lib.create_material_expression(m, unreal.MaterialExpressionVertexColor, -900, 900)
    uv = lib.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -900, 1000)
    col = custom(m, PRE + COL, ["Nrm", "UV", "VC", "Style", "C1", "Acc"], -400, 300, unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    for k, n in (("Nrm", nrm), ("UV", uv), ("VC", vc), ("Style", st), ("C1", c1), ("Acc", acc)): lib.connect_material_expressions(n, "", col, k)
    wp = lib.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -1400, 1300)
    irr = mat_light.irradiance(m, wp, nrm, -1400, 1500)
    emi = custom(m, EMI, ["Nrm", "Cam", "Base", "VC", "Style", "Lift", "Acc", "Glow", "Key", "Amb"], -400, 800, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    for k, n in (("Nrm", nrm), ("Cam", cam), ("Base", col), ("VC", vc), ("Style", st), ("Lift", lift), ("Acc", acc), ("Glow", glow), ("Key", key), ("Amb", irr)): lib.connect_material_expressions(n, "", emi, k)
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
    try: lib.get_statistics(m); print("PY: OK M_Weapon compiled")
    except Exception as ex: print("PY: ERROR shader " + " | ".join(l.strip()[:200] for l in str(ex).split("\n") if "error" in l.lower())[:1500])
    f = unreal.MaterialInstanceConstantFactoryNew()
    for nm, sv, c1v, c2v in (("Body", 0, (0.07, 0.075, 0.09), (0.1, 0.1, 0.1)), ("Accent", 1, (0.1, 0.1, 0.1), (0.1, 0.1, 0.1)), ("Steel", 2, (0.1, 0.1, 0.1), (0.1, 0.1, 0.1)), ("Glass", 3, (0.1, 0.1, 0.1), (0.1, 0.1, 0.1))):
        fn = PATH + "/MI_Weapon_" + nm
        mi = unreal.EditorAssetLibrary.load_asset(fn) if unreal.EditorAssetLibrary.does_asset_exist(fn) else tools.create_asset("MI_Weapon_" + nm, PATH, unreal.MaterialInstanceConstant, f)
        mi.set_editor_property("parent", m)
        lib.set_material_instance_scalar_parameter_value(mi, "Style", float(sv))
        lib.set_material_instance_vector_parameter_value(mi, "C1", unreal.LinearColor(*c1v, 1)); 
        unreal.EditorAssetLibrary.save_asset(fn)
    print("PY: OK instances")
except Exception as e:
    import traceback; traceback.print_exc(); print("PY: ERROR " + str(e))
