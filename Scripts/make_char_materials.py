import unreal, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mat_light
import style_fx
STYLE = style_fx.STYLE
mat_light.ensure_assets()
lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
PATH = style_fx.DIR if STYLE else "/Game/Materials"

def new_mat(name):
    full = PATH + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        unreal.EditorAssetLibrary.delete_asset(full)   # (delete_all_material_expressions asserts "!IsRooted" on these assets)
    m = tools.create_asset(name, PATH, unreal.Material, unreal.MaterialFactoryNew())
    return m, full

def vec(m, name, col, x, y):
    n = lib.create_material_expression(m, unreal.MaterialExpressionVectorParameter, x, y)
    n.set_editor_property("parameter_name", name)
    n.set_editor_property("default_value", unreal.LinearColor(*col))
    return n

def sca(m, name, v, x, y):
    n = lib.create_material_expression(m, unreal.MaterialExpressionScalarParameter, x, y)
    n.set_editor_property("parameter_name", name)
    n.set_editor_property("default_value", v)
    return n

def custom(m, code, names, x, y, out=unreal.CustomMaterialOutputType.CMOT_FLOAT3):
    c = lib.create_material_expression(m, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property("code", code)
    c.set_editor_property("output_type", out)
    ins = []
    for n in names:
        i = unreal.CustomInput(); i.set_editor_property("input_name", n); ins.append(i)
    c.set_editor_property("inputs", ins)
    return c

SUIT_BASE = """
float h = WorldPos.z - ObjPos + Drop + AllTeam * 1000.0;
float3 N = normalize(Normal);
// two tone suit: dark legs/boots/belt/head, team colour on torso and sleeves, dark gloves
float torso = smoothstep(86.0, 90.0, h);
float belt = (1.0 - smoothstep(0.0, 1.0, abs(h - 98.0) / 3.0)) * (1.0 - AllTeam);
float head = smoothstep(156.0, 160.0, h) * (1.0 - AllTeam);
float stripe = 1.0 - smoothstep(0.0, 1.0, abs(h - 128.0) / 2.5);
float3 c = lerp(Dark, Team, torso);
c = lerp(c, Dark, belt);
c = lerp(c, Dark * 1.6, head * (1.0 - AllTeam));
c = lerp(c, Team * 1.25 + 0.05, stripe * torso * 0.7);
// painted look: light from above, cool shade underneath
float up = saturate(N.z * 0.5 + 0.5);
c *= lerp(0.72, 1.08, up);
return c;
"""
SUIT_EMIS = """
float3 N = normalize(Normal);
float3 V = normalize(CamVec);
float f = pow(1.0 - saturate(dot(N, V)), 3.4);
// E = ambient from the light volume (sky + bounce); floor under it so a character in shade is never a dark silhouette
float3 amb = max(E, float3(0.16, 0.17, 0.21));
return Base * amb * 1.25 + Base * Lift * 0.3 + Rim * RimStrength * f * 1.2 + Rim * RimStrength * 0.015;
"""

if STYLE:
    SUIT_BASE, SUIT_EMIS = style_fx.SUIT_BASE[STYLE], style_fx.SUIT_EMIS[STYLE]
try:
    # ------------------------------------------------------------ suit
    m, full = new_mat("M_Suit")
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    m.set_editor_property("used_with_skeletal_mesh", True)
    team = vec(m, "TeamColor", (0.05, 0.45, 1.0, 1), -900, 0)
    dark = vec(m, "DarkColor", (0.03, 0.035, 0.05, 1), -900, 100)
    rim = vec(m, "RimColor", (0.2, 0.7, 1.0, 1), -900, 200)
    rims = sca(m, "RimStrength", 0.35, -900, 300)
    drop = sca(m, "Drop", 0.0, -900, 400)
    lift = sca(m, "Lift", 0.22, -900, 500)
    nrm = lib.create_material_expression(m, unreal.MaterialExpressionPixelNormalWS, -900, 600)
    wp = lib.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -900, 700)
    op = sca(m, "BaseZ", 0.0, -900, 800)
    cam = lib.create_material_expression(m, unreal.MaterialExpressionCameraVectorWS, -900, 900)
    c1 = custom(m, SUIT_BASE, ["WorldPos", "ObjPos", "Drop", "Normal", "Team", "Dark", "AllTeam"], -400, 200)
    lib.connect_material_expressions(wp, "", c1, "WorldPos"); lib.connect_material_expressions(op, "", c1, "ObjPos")
    lib.connect_material_expressions(drop, "", c1, "Drop"); lib.connect_material_expressions(nrm, "", c1, "Normal")
    allt = sca(m, "AllTeam", 0.0, -900, 1000)
    lib.connect_material_expressions(allt, "", c1, "AllTeam")
    lib.connect_material_expressions(team, "", c1, "Team"); lib.connect_material_expressions(dark, "", c1, "Dark")
    c2 = custom(m, SUIT_EMIS, ["Normal", "CamVec", "Base", "Lift", "Rim", "RimStrength", "E"], -400, 700)
    suitE = mat_light.irradiance(m, wp, nrm, -2600, 1500)
    lib.connect_material_expressions(suitE, "", c2, "E")
    lib.connect_material_expressions(nrm, "", c2, "Normal"); lib.connect_material_expressions(cam, "", c2, "CamVec")
    lib.connect_material_expressions(c1, "", c2, "Base"); lib.connect_material_expressions(lift, "", c2, "Lift")
    lib.connect_material_expressions(rim, "", c2, "Rim"); lib.connect_material_expressions(rims, "", c2, "RimStrength")
    rough = sca(m, "Roughness", 0.62, -400, 900)
    lib.connect_material_property(c1, "", unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(c2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    lib.recompile_material(m); unreal.EditorAssetLibrary.save_asset(full)
    print("PY: OK " + full)

    # ------------------------------------------------------------ prop (weapons, grenades)
    m, full = new_mat("M_Prop")
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    m.set_editor_property("used_with_static_lighting", False)
    col = vec(m, "Color", (0.2, 0.2, 0.25, 1), -600, 0)
    met = sca(m, "Metallic", 0.0, -600, 150)
    rg = sca(m, "Roughness", 0.5, -600, 250)
    em = sca(m, "Emissive", 0.0, -600, 350)
    lf = sca(m, "Lift", 0.12, -600, 450)
    mul = lib.create_material_expression(m, unreal.MaterialExpressionMultiply, -300, 350)
    lib.connect_material_expressions(col, "", mul, "A"); lib.connect_material_expressions(em, "", mul, "B")
    mul2 = lib.create_material_expression(m, unreal.MaterialExpressionMultiply, -300, 450)
    pn = lib.create_material_expression(m, unreal.MaterialExpressionPixelNormalWS, -600, 600)
    wpp = lib.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -600, 700)
    propE = mat_light.irradiance(m, wpp, pn, -2600, 1500)
    # held weapon / grenade: light of the volume at its position, never darker than a cool floor (no black silhouette in shade)
    amb = custom(m, """
return C.rgb * max(E, float3(0.20, 0.21, 0.26)) * 1.2;
""", ["E", "C"], -450, 520)
    lib.connect_material_expressions(propE, "", amb, "E"); lib.connect_material_expressions(col, "", amb, "C")
    lib.connect_material_expressions(col, "", mul2, "A"); lib.connect_material_expressions(lf, "", mul2, "B")
    add = lib.create_material_expression(m, unreal.MaterialExpressionAdd, -100, 400)
    lib.connect_material_expressions(mul, "", add, "A"); lib.connect_material_expressions(mul2, "", add, "B")
    if STYLE:
        rmp = custom(m, style_fx.PROP[STYLE], ["C"], -300, 0)
        lib.connect_material_expressions(col, "", rmp, "C")
        col = rmp
        for node in (mul, mul2): lib.connect_material_expressions(col, "", node, "A")
        lib.connect_material_expressions(col, "", amb, "C")
        rough, lit = style_fx.PROP_GLOSS[STYLE]
        rg.set_editor_property("default_value", rough)
        sl = custom(m, "return C * %f;" % lit, ["C"], 0, 650)
        lib.connect_material_expressions(col, "", sl, "C")
        add3 = lib.create_material_expression(m, unreal.MaterialExpressionAdd, 250, 600)
        lib.connect_material_expressions(add, "", add3, "A"); lib.connect_material_expressions(sl, "", add3, "B")
        add = add3
    lib.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(met, "", unreal.MaterialProperty.MP_METALLIC)
    lib.connect_material_property(rg, "", unreal.MaterialProperty.MP_ROUGHNESS)
    add2 = lib.create_material_expression(m, unreal.MaterialExpressionAdd, 100, 500)
    lib.connect_material_expressions(add, "", add2, "A"); lib.connect_material_expressions(amb, "", add2, "B")
    lib.connect_material_property(add2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.recompile_material(m); unreal.EditorAssetLibrary.save_asset(full)
    print("PY: OK " + full)
    # ------------------------------------------------------------ muzzle flash (additive star)
    m, full = new_mat("M_Flash")
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property("two_sided", True)
    col = vec(m, "Color", (1.0, 0.75, 0.3, 1), -600, 0)
    uv = lib.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -600, 200)
    star = custom(m, """
float2 p = (UV - 0.5) * 2.0;
float r = length(p);
float a = atan2(p.y, p.x);
float R = 0.16 + 0.84 * pow(abs(cos(2.5 * a)), 10.0);
float f = saturate(1.0 - r / R);
float core = saturate(1.0 - r / 0.32);
return saturate(f * 1.4 + core * core);
""", ["UV"], -300, 200, unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    lib.connect_material_expressions(uv, "", star, "UV")
    mul = lib.create_material_expression(m, unreal.MaterialExpressionMultiply, -100, 0)
    lib.connect_material_expressions(col, "", mul, "A"); lib.connect_material_expressions(star, "", mul, "B")
    mul2 = lib.create_material_expression(m, unreal.MaterialExpressionMultiply, 100, 0)
    k = sca(m, "Gain", 3.0, -100, 150)
    lib.connect_material_expressions(mul, "", mul2, "A"); lib.connect_material_expressions(k, "", mul2, "B")
    lib.connect_material_property(mul2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.connect_material_property(star, "", unreal.MaterialProperty.MP_OPACITY)
    lib.recompile_material(m); unreal.EditorAssetLibrary.save_asset(full)
    print("PY: OK " + full)
except Exception as e:
    print("PY: ERROR " + str(e))
    import traceback; traceback.print_exc()
