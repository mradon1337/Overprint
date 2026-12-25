"""mat_light - the ONE shared ambient-light function of every Overprint material (22.12.2026, branch swiatlo).

Importable module, depends only on `unreal` (and the Python standard library). Usage in a material script that runs in the editor
(UnrealEditor-Cmd ... -run=pythonscript -script=...):

    import sys, os
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))     # Scripts/ is not on sys.path by default
    import mat_light
    mat_light.ensure_assets()                                           # once per run (idempotent): /Game/Light/* placeholders + MPC
    E = mat_light.irradiance(mat, wpos_expr, normal_expr, x, y)        # float3: ambient irradiance / pi (sky + bounce, volume or hemisphere fallback)
    amb = mat_light.lit_color(mat, base_expr, normal_expr, wpos_expr, base_out="", x=.., y=..)   # = Base * E   (use as / add to EMISSIVE)

  wpos_expr  : MaterialExpressionWorldPosition (absolute world position; vertex or pixel, both fine)
  normal_expr: world normal (VertexNormalWS or PixelNormalWS)
  min_light  : floor of E per channel so nothing is ever crushed to black (default 0.05; the MPC value LightMin scales it at runtime)

There is NO per-material binding: the volume textures are the persistent assets /Game/Light/T_LightVolR|G|B|F (referenced as the
default texture of the sampler nodes) and the numbers (origin, extent, ready flag, gain) come from the Material Parameter Collection
/Game/Light/MPC_OPLight. The game (UOPLightSubsystem) swaps the data inside those assets after the bake and writes the MPC. A material
that calls irradiance() therefore needs no OPLightBind() and no MID parameter; before the bake is done (and outside the volume) the
function falls back to a plain hemisphere ambient.

Layout of the data (written by OPLight.cpp, keep both in sync): probes every 50 cm in X/Y, K = 8 layers of 50 cm that FOLLOW the floor
(layer 0 starts at the floor height of the probe column), RGBA16F x3 = SH L1 per colour channel (a0, ax, ay, az); T_LightVolF (X x Y x 1,
R16F) holds the floor height in cm per column and is sampled with a point filter.
"""
import unreal

LIGHT_DIR = "/Game/Light"
MPC_PATH = LIGHT_DIR + "/MPC_OPLight"
TEX = {"R": LIGHT_DIR + "/T_LightVolR", "G": LIGHT_DIR + "/T_LightVolG", "B": LIGHT_DIR + "/T_LightVolB", "F": LIGHT_DIR + "/T_LightVolF",
       "C": LIGHT_DIR + "/T_Contact", "W": LIGHT_DIR + "/T_ContactWide"}
LAYER_CM = 50.0
LAYERS = 8

_lib = unreal.MaterialEditingLibrary


def ensure_assets():
    """Create (if missing) the placeholder volume textures and the MPC. Safe to call on every run."""
    ok = True
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    if not unreal.EditorAssetLibrary.does_directory_exist(LIGHT_DIR):
        unreal.EditorAssetLibrary.make_directory(LIGHT_DIR)
    for key, path in TEX.items():
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            continue
        name = path.rsplit("/", 1)[1]
        try:
            fac = unreal.VolumeTextureFactory() if hasattr(unreal, "VolumeTextureFactory") else None
            t = tools.create_asset(name, LIGHT_DIR, unreal.VolumeTexture, fac)
            if t is None:
                raise RuntimeError("create_asset returned None")
            t.set_editor_property("srgb", False)
            t.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST if key == "F" else unreal.TextureFilter.TF_BILINEAR)
            t.set_editor_property("never_stream", True)
            t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_HDR)
            t.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
            unreal.EditorAssetLibrary.save_asset(path)
            print("mat_light: created " + path)
        except Exception as e:  # noqa
            print("mat_light: ERROR creating " + path + ": " + str(e))
            ok = False
    if not unreal.EditorAssetLibrary.does_asset_exist(MPC_PATH):
        try:
            m = tools.create_asset("MPC_OPLight", LIGHT_DIR, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
            vec = []
            for nm, v in (("LightOrigin", (-5600.0, -5000.0, 0.0, 0.0)),
                          ("LightInvExt", (1.0 / 11200.0, 1.0 / 10000.0, 1.0 / (LAYER_CM * LAYERS), 0.0)),
                          ("LightParams", (1.0, 0.05, 1.0, 0.0))):
                p = unreal.CollectionVectorParameter()
                p.set_editor_property("parameter_name", nm)
                p.set_editor_property("default_value", unreal.LinearColor(*v))
                vec.append(p)
            m.set_editor_property("vector_parameters", vec)
            unreal.EditorAssetLibrary.save_asset(MPC_PATH)
            print("mat_light: created " + MPC_PATH)
        except Exception as e:  # noqa
            print("mat_light: ERROR creating MPC: " + str(e))
            ok = False
    mpc = unreal.load_asset(MPC_PATH)
    vec = list(mpc.get_editor_property("vector_parameters"))
    if not any(str(v.get_editor_property("parameter_name")) == "Muzzle" for v in vec):
        p = unreal.CollectionVectorParameter()   # xyz = last muzzle flash, w = its world time (written by OPFx::MuzzleGlow)
        p.set_editor_property("parameter_name", "Muzzle")
        p.set_editor_property("default_value", unreal.LinearColor(0.0, 0.0, -100000.0, -100.0))
        vec.append(p)
        mpc.set_editor_property("vector_parameters", vec)
        unreal.EditorAssetLibrary.save_asset(MPC_PATH)
        print("mat_light: added Muzzle to " + MPC_PATH)
    have = [str(v.get_editor_property("parameter_name")) for v in vec]
    added = False
    for nm, v in (("ContactOrigin", (0.0, 0.0, 0.0, 0.0)), ("ContactInv", (1.0, 1.0, 1.0, 0.0)), ("Look", (0.0, 0.0, 0.0, 1.0))):
        if nm not in have:
            p = unreal.CollectionVectorParameter()
            p.set_editor_property("parameter_name", nm)
            p.set_editor_property("default_value", unreal.LinearColor(*v))
            vec.append(p)
            added = True
    if added:
        mpc.set_editor_property("vector_parameters", vec)
        unreal.EditorAssetLibrary.save_asset(MPC_PATH)
        print("mat_light: added contact parameters to " + MPC_PATH)
    return ok


def _custom(mat, code, names, out_type, x, y):
    c = _lib.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property("code", code)
    c.set_editor_property("output_type", out_type)
    ins = []
    for n in names:
        i = unreal.CustomInput()
        i.set_editor_property("input_name", n)
        ins.append(i)
    c.set_editor_property("inputs", ins)
    return c


def _mpc(mat, name, x, y):
    e = _lib.create_material_expression(mat, unreal.MaterialExpressionCollectionParameter, x, y)
    e.set_editor_property("collection", unreal.load_asset(MPC_PATH))
    e.set_editor_property("parameter_name", name)
    return e


_UV = """
float3 q = P + N * 20.0;
return float3((q.xy - Org.xy) * Inv.xy, 0.5);
"""
_UVW = """
float3 q = P + N * 20.0;
float2 uv = (q.xy - Org.xy) * Inv.xy;
float zc = (q.z - F.r) * Inv.z;
return float3(uv, clamp(zc, 0.5 / %d.0, 1.0 - 0.5 / %d.0));   // half a layer in: never blends the lowest with the highest layer, whatever the sampler says
""" % (LAYERS, LAYERS) + """
"""
_IRR = """
float3 n = normalize(N);
float3 E = float3(dot(TR.yzw, n) + TR.x, dot(TG.yzw, n) + TG.x, dot(TB.yzw, n) + TB.x);
// behind a strong lantern the L1 lobe goes below zero, red first: the wall turned teal there. A share of the mean keeps the hue.
E = max(E, 0.24 * float3(TR.x, TG.x, TB.x)) * Prm.x;
// fallback: plain hemisphere (night), used before the bake is ready and outside the volume
float3 hemi = lerp(float3(0.095, 0.078, 0.10), float3(0.105, 0.125, 0.27), n.z * 0.5 + 0.5);
float2 o = max(max(-UVW.xy, UVW.xy - 1.0), 0.0) / max(Inv.xy, 1e-8);
float w = saturate(1.0 - max(o.x, o.y) / 200.0) * Inv.w;
E = lerp(hemi, max(E, hemi * 0.25), w);
E = max(E, MinE * Prm.y);
// dev views (-OPLightDbg=1|2|3|4 sets Prm.w): 1 = volume coordinates, 2 = a0 of the volume x4, 3 = normal, 4 = hemisphere weight
if (Prm.w > 0.5) { if (Prm.w < 1.5) return UVW; if (Prm.w < 2.5) return float3(TR.x, TG.x, TB.x) * 4.0; if (Prm.w < 3.5) return n * 0.5 + 0.5; return w.xxx; }
return E;
"""


def irradiance(mat, wpos_expr, normal_expr, x=-1400, y=1500, wpos_out="", normal_out=""):
    """float3 expression: ambient irradiance / pi from the baked volume (SH L1, sky + bounces), hemisphere fallback."""
    org = _mpc(mat, "LightOrigin", x, y)
    inv = _mpc(mat, "LightInvExt", x, y + 60)
    prm = _mpc(mat, "LightParams", x, y + 120)
    f3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
    uv = _custom(mat, _UV, ("P", "N", "Org", "Inv"), f3, x + 250, y)
    _lib.connect_material_expressions(wpos_expr, wpos_out, uv, "P")
    _lib.connect_material_expressions(normal_expr, normal_out, uv, "N")
    _lib.connect_material_expressions(org, "", uv, "Org")
    _lib.connect_material_expressions(inv, "", uv, "Inv")

    def vol(key, ypos, uvexpr):
        t = _lib.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameterVolume, x + 500, ypos)
        t.set_editor_property("parameter_name", "LightVol" + key)
        t.set_editor_property("texture", unreal.load_asset(TEX[key]))
        _lib.connect_material_expressions(uvexpr, "", t, "")
        return t

    fl = vol("F", y + 250, uv)
    uvw = _custom(mat, _UVW, ("P", "N", "Org", "Inv", "F"), f3, x + 800, y)
    for nm, e, o in (("P", wpos_expr, wpos_out), ("N", normal_expr, normal_out), ("Org", org, ""), ("Inv", inv, "")):
        _lib.connect_material_expressions(e, o, uvw, nm)
    _lib.connect_material_expressions(fl, "RGBA", uvw, "F")
    samples = [vol(ch, y + 400 + i * 120, uvw) for i, ch in enumerate("RGB")]
    irr = _custom(mat, _IRR, ("TR", "TG", "TB", "N", "UVW", "Inv", "Prm", "MinE"), f3, x + 1100, y)
    for nm, t in zip(("TR", "TG", "TB"), samples):
        _lib.connect_material_expressions(t, "RGBA", irr, nm)
    _lib.connect_material_expressions(normal_expr, normal_out, irr, "N")
    _lib.connect_material_expressions(uvw, "", irr, "UVW")
    _lib.connect_material_expressions(inv, "", irr, "Inv")
    _lib.connect_material_expressions(prm, "", irr, "Prm")
    mn = _lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, x + 800, y + 800)
    mn.set_editor_property("constant", unreal.LinearColor(0.112, 0.108, 0.180, 0.0))   # night blue floor: no corner may hide a player
    _lib.connect_material_expressions(mn, "", irr, "MinE")
    irradiance.samples = samples   # SH L1 of the pixel (R, G, B), for materials that want the dominant light (highlights)
    return irr


# Contact darkening from the fine occupancy (OPLightContact): one sample just off the surface (the band where two things touch),
# one further out in the blurred half resolution level. The surface itself never counts (it lies on a voxel centre or behind the sample).
_CONTACT = """
if (K.x <= 0.0 || Inv.w < 0.5) return 1.0;
float up = 1.0 - abs(N.z);   // on walls look a little upwards: shade gathers under sills and roofs, not as a halo all round them
float dg = 1.0 - max(abs(N.x), max(abs(N.y), abs(N.z)));   // a 45 degree wall is a staircase of voxels (steps 17.7 cm): stand further off, or it shows as stripes
float3 p0 = (P + N * (15.0 + 20.0 * dg) + float3(0.0, 0.0, 7.0 * up) - Org.xyz) * Inv.xyz;
float3 p1 = (P + N * (42.0 + 30.0 * dg) + float3(0.0, 0.0, 18.0 * up) - Org.xyz) * Inv.xyz;
float near_ = Texture3DSampleLevel(VC, VCSampler, p0, 0).r;
float wide = Texture3DSampleLevel(VW, VWSampler, p1, 0).r;
float ao = max((1.0 - 0.56 * saturate(near_ * 1.45)) * (1.0 - 0.46 * saturate((wide - 0.04) * 2.7)), 0.44);   // floor: the inside of a drum or a stall stays readable
return lerp(1.0, ao, K.x);
"""


def contact(mat, wpos_expr, vnormal_expr, x=-1400, y=2900):
    """float expression: 1 = open, down to about 0.25 in the crease between two things. Environment materials only (never players)."""
    c = _custom(mat, _CONTACT, ("P", "N", "K", "Org", "Inv", "VC", "VW"), unreal.CustomMaterialOutputType.CMOT_FLOAT1, x + 500, y)
    src = {"P": wpos_expr, "N": vnormal_expr, "K": _mpc(mat, "Look", x, y), "Org": _mpc(mat, "ContactOrigin", x, y + 60), "Inv": _mpc(mat, "ContactInv", x, y + 120)}
    for i, (nm, key) in enumerate((("VC", "C"), ("VW", "W"))):
        t = _lib.create_material_expression(mat, unreal.MaterialExpressionTextureObject, x, y + 200 + i * 90)
        t.set_editor_property("texture", unreal.load_asset(TEX[key]))
        src[nm] = t
    for nm, e in src.items():
        _lib.connect_material_expressions(e, "", c, nm)
    return c


# Night mood for plants and hanging cloth, the same idea as KNEE in make_kit_materials.py: blue-violet where the lantern light runs out,
# calmer colour (sat), a soft knee next to a lantern. Same luminance as before in the shade. Switch: Look.w (-OPNoHue).
_MOOD = """
if (K.w < 0.5) return Base * E;
float3 lw = float3(0.30, 0.59, 0.11);
float el = dot(E, lw);
float dim = 1.0 - smoothstep(0.10, 0.48, el);
E = lerp(E, el * float3(0.90, 0.92, 1.70), 0.40 * dim);
float3 c = lerp(dot(Base, lw).xxx, Base, SAT);
float3 r = c * E / (1.0 + max(el - 0.40, 0.0) * 1.1);
r.g = max(r.g, min(r.r, r.b));
return r;
"""


def mood_color(mat, base_expr, normal_expr, wpos_expr, sat=0.8, x=-1400, y=1500):
    e = irradiance(mat, wpos_expr, normal_expr, x, y)
    m = _custom(mat, _MOOD.replace("SAT", "%.2f" % sat), ("Base", "E", "K"), unreal.CustomMaterialOutputType.CMOT_FLOAT3, x + 1400, y)
    for nm, ex in (("Base", base_expr), ("E", e), ("K", _mpc(mat, "Look", x + 1100, y + 300))):
        _lib.connect_material_expressions(ex, "", m, nm)
    return m


# light through a thin leaf: the same volume read from behind (SH L1 with the sign turned), tinted yellow-green; costs no extra texture sample
_THROUGH = """
float3 n = normalize(N);
float3 a0 = float3(TR.x, TG.x, TB.x), l = float3(dot(TR.yzw, n), dot(TG.yzw, n), dot(TB.yzw, n));
float3 Eb = max(a0 - l, 0.0) * Prm.x;
float warm = saturate((Eb.r - Eb.b) * 3.0);
float3 o = M + Base * Tint * Eb * AMT * (0.35 + 0.65 * warm) * K.w;
float lum = dot(o, float3(0.30, 0.59, 0.11));
return o / (1.0 + max(lum - 0.045, 0.0) * 7.0);   // next to a lantern the leaves stay leaves, not neon
"""


def leaf_color(mat, base_expr, normal_expr, wpos_expr, tint_expr, sat=0.9, amount=1.0, x=-1400, y=1500):
    m = mood_color(mat, base_expr, normal_expr, wpos_expr, sat, x, y)
    s = irradiance.samples
    c = _custom(mat, _THROUGH.replace("AMT", "%.2f" % amount), ("M", "Base", "N", "Tint", "TR", "TG", "TB", "Prm", "K"), unreal.CustomMaterialOutputType.CMOT_FLOAT3, x + 1700, y)
    for nm, ex, o in (("M", m, ""), ("Base", base_expr, ""), ("N", normal_expr, ""), ("Tint", tint_expr, ""), ("TR", s[0], "RGBA"), ("TG", s[1], "RGBA"), ("TB", s[2], "RGBA"),
                      ("Prm", _mpc(mat, "LightParams", x + 1500, y + 300), ""), ("K", _mpc(mat, "Look", x + 1500, y + 360), "")):
        _lib.connect_material_expressions(ex, o, c, nm)
    return c


def lit_color(mat, base_expr, normal_expr, wpos_expr, base_out="", x=-1400, y=1500, wpos_out="", normal_out=""):
    """Base * E as one expression (add it to the emissive output; the engine adds the sun itself)."""
    e = irradiance(mat, wpos_expr, normal_expr, x, y, wpos_out, normal_out)
    m = _lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, x + 1400, y)
    _lib.connect_material_expressions(base_expr, base_out, m, "A")
    _lib.connect_material_expressions(e, "", m, "B")
    return m
