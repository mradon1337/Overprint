# Run: UnrealEditor-Cmd.exe Overprint.uproject -run=pythonscript -script=Scripts/make_materials.py
import unreal

PATH = "/Game/Materials"
NAME = "M_Flat"

HLSL = """
float3 N = normalize(Normal);
float3 A = abs(N);
float shade = 1.0;
if (A.z >= A.x && A.z >= A.y) { shade = (N.z > 0.0) ? 1.0 : 0.6; }
else if (A.x >= A.y) { shade = 0.86; }
else { shade = 0.72; }
// halftone dots in world space (20 cm cells), faded out where they would flicker
float2 uv = ((A.z > 0.7) ? WorldPos.xy : ((A.x > A.y) ? WorldPos.yz : WorldPos.xz)) / 20.0;
float aa = max(length(ddx(uv)), length(ddy(uv)));
float d = length(frac(uv) - 0.5);
float dots = lerp(0.93, 1.0, smoothstep(0.22 - aa, 0.22 + aa, d));
dots = lerp(dots, 0.99, saturate(aa * 3.0));
if (Detail < 0.25) return Color;
return Color * shade * ((Detail > 0.75) ? dots : 1.0);
"""

try:
    lib = unreal.MaterialEditingLibrary
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    full = PATH + "/" + NAME
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        mat = unreal.EditorAssetLibrary.load_asset(full)
        lib.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
    if mat is None:
        raise RuntimeError("cannot create material")

    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("two_sided", True)  # seen from inside a smoke
    mat.set_editor_property("used_with_instanced_static_meshes", True)

    color = lib.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -800, 0)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(0.8, 0.8, 0.8, 1.0))

    normal = lib.create_material_expression(mat, unreal.MaterialExpressionPixelNormalWS, -800, 200)
    wpos = lib.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -800, 400)

    custom = lib.create_material_expression(mat, unreal.MaterialExpressionCustom, -400, 150)
    custom.set_editor_property("code", HLSL)
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ins = []
    for n in ("Normal", "WorldPos", "Color", "Detail"):
        i = unreal.CustomInput()
        i.set_editor_property("input_name", n)
        ins.append(i)
    custom.set_editor_property("inputs", ins)

    lib.connect_material_expressions(normal, "", custom, "Normal")
    lib.connect_material_expressions(wpos, "", custom, "WorldPos")
    lib.connect_material_expressions(color, "", custom, "Color")
    lib.connect_material_expressions(color, "A", custom, "Detail")
    lib.connect_material_property(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    lib.recompile_material(mat)
    unreal.EditorAssetLibrary.save_asset(full)
    unreal.log("OK: created " + full)
    print("OK: " + full)
except Exception as e:
    unreal.log_error("ERROR: make_materials failed: " + str(e))
    print("ERROR: " + str(e))
