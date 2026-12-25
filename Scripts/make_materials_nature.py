# Materials of the nature / life / skyline kit.
# Run: bash Scripts/kitrun_py.sh Scripts/make_materials_nature.py   (headless editor commandlet, this copy)
# Creates /Game/Materials/Kit: MF_OPAmbient (shared ambient function, REPLACE THIS ONE when the lighting agent delivers its own),
# M_Leaf, M_Cloth, M_Far, M_Mote, M_Bird and all instances MI_* used by Scripts/make_kit_nature.py.
import unreal, os, math, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mat_light
mat_light.ensure_assets()

PATH = "/Game/Materials/Kit"
lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
if not EAL.does_directory_exist(PATH):
    EAL.make_directory(PATH)

def lin(c):
    """palette colours are written as seen on screen (sRGB); materials need linear"""
    return unreal.LinearColor(c[0] ** 2.2, c[1] ** 2.2, c[2] ** 2.2, 1.0)

def get_mat(name):
    full = PATH + "/" + name
    if EAL.does_asset_exist(full):
        mat = EAL.load_asset(full)
        lib.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, PATH, unreal.Material, unreal.MaterialFactoryNew())
    return mat, full

def custom(mat, code, names, out_type, x=-400, y=0, desc="custom"):
    if "VC" in names:   # the VertexColor node cannot be passed as float4 directly: four scalar inputs + a prelude
        names = [n for n in names if n != "VC"] + ["VCr", "VCg", "VCb", "VCa"]
        code = "float4 VC = float4(VCr, VCg, VCb, VCa);\n" + code
    c = lib.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property("code", code)
    c.set_editor_property("output_type", out_type)
    c.set_editor_property("description", desc)
    ins = []
    for n in names:
        i = unreal.CustomInput(); i.set_editor_property("input_name", n); ins.append(i)
    c.set_editor_property("inputs", ins)
    return c

class Net:
    """small helper to place parameters and connect them to custom nodes by name"""
    def __init__(self, mat):
        self.mat = mat; self.y = 0; self.cache = {}
    def sp(self, name, default):
        if name in self.cache: return self.cache[name]
        e = lib.create_material_expression(self.mat, unreal.MaterialExpressionScalarParameter, -1500, self.y); self.y += 70
        e.set_editor_property("parameter_name", name); e.set_editor_property("default_value", default)
        e.set_editor_property("group", "Kit")
        self.cache[name] = e; return e
    def vp(self, name, default):
        if name in self.cache: return self.cache[name]
        e = lib.create_material_expression(self.mat, unreal.MaterialExpressionVectorParameter, -1500, self.y); self.y += 70
        e.set_editor_property("parameter_name", name); e.set_editor_property("default_value", unreal.LinearColor(*default))
        e.set_editor_property("group", "Kit")
        self.cache[name] = e; return e
    def node(self, cls, **props):
        e = lib.create_material_expression(self.mat, cls, -1500, self.y); self.y += 70
        for k, v in props.items(): e.set_editor_property(k, v)
        return e

def link(src, out, dst, inp):
    if inp == "VC":
        for o, n in (("R", "VCr"), ("G", "VCg"), ("B", "VCb"), ("A", "VCa")):
            lib.connect_material_expressions(src, o, dst, n)
        return
    lib.connect_material_expressions(src, out, dst, inp)

# ---------------------------------------------------------------- MF_OPAmbient
# ONE place for the ambient light approach of M_Paint (the SkyLight contributes nothing in this project):
# base colour * hemisphere colour from the world normal (ground brown -> sky blue). The lighting agent replaces this function.
AMBIENT = r"""
float nz = saturate(N.z * 0.5 + 0.5);
float3 g = float3(0.20, 0.16, 0.13);
float3 s = float3(0.26, 0.36, 0.56);
return Base * lerp(g, s, nz);
"""
def make_ambient_function():
    full = PATH + "/MF_OPAmbient"
    if EAL.does_asset_exist(full):
        fn = EAL.load_asset(full)
        lib.delete_all_material_expressions_in_function(fn)
    else:
        fn = tools.create_asset("MF_OPAmbient", PATH, unreal.MaterialFunction, unreal.MaterialFunctionFactoryNew())
    fn.set_editor_property("description", "Shared ambient (hemisphere) light: Base * lerp(ground, sky, N.z). Output goes to Emissive.")
    i1 = lib.create_material_expression_in_function(fn, unreal.MaterialExpressionFunctionInput, -800, 0)
    i1.set_editor_property("input_name", "Base"); i1.set_editor_property("input_type", unreal.FunctionInputType.FUNCTION_INPUT_VECTOR3)
    i1.set_editor_property("sort_priority", 0)
    i2 = lib.create_material_expression_in_function(fn, unreal.MaterialExpressionFunctionInput, -800, 150)
    i2.set_editor_property("input_name", "WorldNormal"); i2.set_editor_property("input_type", unreal.FunctionInputType.FUNCTION_INPUT_VECTOR3)
    i2.set_editor_property("sort_priority", 1)
    c = lib.create_material_expression_in_function(fn, unreal.MaterialExpressionCustom, -400, 50)
    c.set_editor_property("code", AMBIENT.replace("N.z", "N.z"))
    c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ins = []
    for n in ("Base", "N"):
        ci = unreal.CustomInput(); ci.set_editor_property("input_name", n); ins.append(ci)
    c.set_editor_property("inputs", ins)
    link(i1, "", c, "Base"); link(i2, "", c, "N")
    o = lib.create_material_expression_in_function(fn, unreal.MaterialExpressionFunctionOutput, 0, 50)
    o.set_editor_property("output_name", "Ambient")
    link(c, "", o, "")
    lib.update_material_function(fn)
    EAL.save_asset(full)
    print("OK: " + full)
    return fn

def ambient_call(mat, fn, base, base_out, normal, normal_out, x=-300, y=800):
    """instantiate MF_OPAmbient in a material. Returns the call expression (output 0 = ambient colour)"""
    call = lib.create_material_expression(mat, unreal.MaterialExpressionMaterialFunctionCall, x, y)
    call.set_material_function(fn)
    link(base, base_out, call, "Base"); link(normal, normal_out, call, "WorldNormal")
    return call

# ---------------------------------------------------------------- M_Leaf
WIND = r"""
// two layers: slow branch sway (R weight, quadratic) and fast leaf flutter (G weight). Calm, never faster than a slow breath.
float t = Time * WindSpeed;
float ph = IR * 6.2831 + VC.b * 6.2831;
float2 dir = normalize(float2(0.8, 0.6));
float gust = 0.65 + 0.35 * sin(t * 0.21 + dot(WP.xy, dir) * 0.0011);
float s1 = sin(t * 0.8 + IR * 6.28 + dot(WP.xy, dir) * 0.0017) * gust;
float s2 = sin(t * 1.3 + IR * 3.0 + 1.7);
float w1 = VC.r * VC.r;
float3 off = float3(dir * s1 * SwayAmp * w1, -abs(s1) * SwayAmp * 0.18 * w1 + s2 * SwayAmp * 0.1 * w1);
float f = sin(t * 3.4 + ph * 3.0) * 0.6 + sin(t * 2.3 + ph * 5.0) * 0.4;
off += float3(f * 0.6, f * 0.45, f * 0.7) * FlutterAmp * VC.g * VC.r * gust;
return off * saturate((3200.0 - distance(WP, Cam)) / 700.0);   // wind only within ~30 m
"""

LEAF = r"""
#define H1(x) frac(sin((x) * 12.9898 + 4.1414) * 43758.5453)
float asp = max(Aspect, 0.2);
float2 p = float2((UV.x - 0.5) / asp, UV.y);              // card length = 1 unit
float fw = max(length(ddx(p)), length(ddy(p)));
float aa = max(fw * 0.85, 0.0007);
bool front = Parameters.TwoSidedSign >= 0.0;
float seed = IR * 41.0 + VC.b * 17.0;
float isAccOut = 0.0;
float best = 1e3;
float3 col = CTop;
float shade = 1.0;
int mode = (int)(Mode + 0.5);
float fillShape = 1.0;
if (mode == 0)
{
  // sprig: a stem with alternate leaf pairs and a tip leaf
  float sp = Sp;
  float j0 = floor(p.y / sp);
  float stemd = abs(p.x - 0.0) - StemW * (1.0 - 0.6 * p.y);
  stemd = max(stemd, max(-p.y, p.y - 1.0));
  best = stemd; col = CStem;
  [unroll] for (int k = 0; k < 3; k++)
  {
    float jj = j0 - k;
    [unroll] for (int s = 0; s < 2; s++)
    {
      float side = (s == 0) ? -1.0 : 1.0;
      float hsh = H1(jj * 3.7 + s * 11.3 + seed);
      float yk = (jj + 0.5 * s + 0.12 * hsh) * sp;
      float L = Ll * (0.78 + 0.45 * H1(jj * 5.1 + s * 2.0 + seed * 1.3)) * (1.0 - 0.42 * yk);
      float ang = radians(Ang + (hsh - 0.5) * 22.0);
      float2 d = float2(side * sin(ang), cos(ang));
      float2 n = float2(-d.y, d.x);
      float2 q = p - float2(0.0, yk);
      float a = dot(q, d); float b = dot(q, n);
      float tt = saturate(a / L);
      float hw = Ww * pow(max(sin(3.14159 * pow(tt, Skew)), 0.0), 0.85) * (0.85 + 0.3 * H1(jj * 9.1 + s * 4.0 + seed));
      float sd = max(abs(b) - hw, max(-a, a - L));
      if (yk >= -0.02 && yk <= 1.0 && sd < best)
      {
        best = sd;
        float vt = H1(jj * 1.7 + s * 6.0 + seed * 0.7);
        col = lerp(CTop, CTop2, vt);
        float mid = 1.0 - smoothstep(0.0, 0.18, abs(b) / max(hw, 1e-4));
        shade = lerp(0.74, 1.10, tt) * (0.93 + 0.12 * mid);
      }
      // accent (flower / bract / fruit) at the leaf tip
      if (AccAmt > 0.01)
      {
        float2 ac = float2(0.0, yk) + d * (L * 0.9);
        float ar = AccR * (0.7 + 0.6 * H1(jj * 2.3 + s * 8.0 + seed * 3.0));
        float gate = step(H1(jj * 7.7 + s * 3.0 + seed * 0.3), AccAmt);
        [unroll] for (int c = 0; c < 3; c++)
        {
          float2 off = float2(sin(c * 2.4 + jj), cos(c * 2.4 + jj * 1.3)) * ar * 0.9;
          float ad = length(p - ac - off) - ar;
          if (gate > 0.5 && ad < best)
          {
            best = ad; col = CAccent * (0.82 + 0.35 * H1(c * 1.9 + jj + seed)); shade = 0.92 + 0.2 * saturate(1.0 - (length(p - ac - off) / ar));
          }
        }
      }
    }
  }
  // tip leaf continues the stem
  {
    float L = Ll * 1.05; float2 q = p - float2(0.0, 1.0 - L * 0.9);
    float tt = saturate(q.y / L);
    float hw = Ww * 0.9 * pow(max(sin(3.14159 * pow(tt, Skew)), 0.0), 0.85);
    float sd = max(abs(q.x) - hw, max(-q.y, q.y - L));
    if (sd < best) { best = sd; col = lerp(CTop, CTop2, 0.5); shade = lerp(0.8, 1.1, tt); }
  }
  float2 e = float2(p.x * asp * 1.9, (p.y - 0.5) * 1.9); fillShape = saturate(1.6 - dot(e, e));
}
else if (mode == 1)
{
  // blades: Nb blades fanned out of the bottom (grass, agave)
  [unroll] for (int i = 0; i < 6; i++)
  {
    if (i >= (int)(Nb + 0.5)) break;
    float fi = (Nb > 1.5) ? (i / (Nb - 1.0) - 0.5) : 0.0;
    float hh = 0.62 + 0.38 * H1(i * 1.9 + seed);
    float lean = (fi * Spread) + (H1(i * 3.3 + seed * 2.0) - 0.5) * 0.06;
    float yy = p.y / hh;
    float cx = fi * Spread * 0.5 + lean * yy * yy;
    float hw = Ww * pow(saturate(1.0 - yy), 0.85) * smoothstep(0.0, 0.05, p.y + 0.02);
    float tooth = (AccAmt > 0.5) ? (1.0 + 0.16 * (frac(p.y * 14.0) - 0.5)) : 1.0;
    float sd = max(abs(p.x - cx) - hw * tooth, max(-p.y, p.y - hh));
    if (sd < best)
    {
      best = sd;
      float rel = abs(p.x - cx) / max(hw, 1e-4);
      float vt = H1(i * 4.1 + seed);
      col = lerp(CTop, CTop2, vt);
      if (AccAmt > 0.5) col = lerp(col, CAccent, smoothstep(0.82, 0.97, rel));
      shade = lerp(0.66, 1.12, saturate(yy)) * (0.88 + 0.2 * (1.0 - rel));
    }
  }
  float2 e = float2(p.x * asp * 1.9, (p.y - 0.5) * 1.9); fillShape = saturate(1.6 - dot(e, e));
}
else if (mode == 3)
{
  // clump: a lobed cloud of painted leaf dabs (dense base mass of a crown, behind the detailed sprigs)
  float2 q = float2(UV.x - 0.5, UV.y - 0.5) * 2.0;
  float r = length(q); float an = atan2(q.y, q.x);
  float edge = 0.76 + 0.10 * sin(an * 9.0 + seed) + 0.07 * sin(an * 17.0 + seed * 2.3) + 0.04 * sin(an * 29.0 + seed * 1.7);
  best = (r - edge) * 0.5;
  float2 cell = floor(q * 6.5 + seed);
  float dab = H1(cell.x * 7.1 + cell.y * 13.3 + seed);
  col = lerp(CTop, CTop2, saturate(0.45 + q.y * 0.55 + (dab - 0.5) * 0.5));
  shade = 0.82 + 0.3 * dab;
  float2 e = q; fillShape = saturate(1.6 - dot(e, e));
}
else if (mode == 4)
{
  // flame: a tall tapered frond card with a feathery serrated edge (cypress)
  float xn = p.x * asp * 2.0;
  float y = saturate(p.y);
  float serr = 0.84 + 0.16 * frac(y * Nb + H1(floor(y * Nb) + seed) * 0.5);
  float hw = Ww * pow(max(sin(3.14159 * pow(y, 0.72)), 0.0), 0.8) * serr;
  best = (abs(xn) - hw) * 0.5 / asp;
  best = max(best, max(-p.y, p.y - 1.0) );
  float stripe = 0.86 + 0.14 * step(0.5, frac(y * Nb * 0.7 + abs(xn) * 2.5 + H1(seed)));
  col = lerp(CTop2, CTop, saturate(1.0 - abs(xn) * 0.9)) * stripe;
  shade = lerp(0.8, 1.1, y);
  fillShape = saturate(1.4 - abs(xn));
}
else if (mode == 5)
{
  // cluster: one card = a twig with many small leaves painted by cell. Nb cells across, Ll leaf length, Ww half width (cell units),
  // Ang direction jitter (deg), Sp = share of empty cells (gaps), AccAmt = share of accent bracts/flowers, StemW twig width
  float2 q = (UV - 0.5) * 2.0;
  float Ncl = max(Nb, 3.0);
  float2 g = UV * Ncl;
  float2 gi = floor(g);
  float rr = length(q); float an = atan2(q.y, q.x);
  float env = 0.92 + 0.10 * sin(an * 5.0 + seed) + 0.06 * sin(an * 11.0 + seed * 2.0);
  float bestH = 0.0; float tipT = 0.5; float edgeT = 0.0; float isAcc = 0.0;
  float fwg = max(length(ddx(g)), length(ddy(g)));
  if (rr < env + 0.12)
  {
  [unroll] for (int dy = -1; dy <= 1; dy++)
  {
    [unroll] for (int dx = -1; dx <= 1; dx++)
    {
      float2 c = gi + float2(dx, dy);
      float3 p3 = frac((float3(c.xyx) + seed) * float3(0.1031, 0.1030, 0.0973));
      p3 += dot(p3, p3.yzx + 33.33);
      float2 hA = frac((p3.xx + p3.yz) * p3.zy);
      float3 q3 = frac((float3(c.yxy) + seed * 1.7 + 7.3) * float3(0.1031, 0.1030, 0.0973));
      q3 += dot(q3, q3.yzx + 33.33);
      float2 hB = frac((q3.xx + q3.yz) * q3.zy);
      float h0 = hA.x, h1 = hA.y, h2 = hB.x, h3 = hB.y;
      float2 ctr = c + 0.5 + (float2(h0, h1) - 0.5) * 0.7;
      float2 lp = g - ctr;
      float reach = Ll * 0.8 + 0.1;
      if (dot(lp, lp) > reach * reach) continue;
      float2 pq = (ctr / Ncl - 0.5) * 2.0;
      float ok = step(length(pq), env - 0.02) * step(Sp, h2);
      if (ok < 0.5) continue;
      float acc = step(h3, AccAmt * (0.35 + 0.65 * smoothstep(0.1, 0.9, length(pq))));
      float ang = radians(90.0 + (h1 - 0.5) * 2.0 * Ang) + (acc > 0.5 ? (h0 - 0.5) * 3.0 : 0.0);
      float2 d = float2(cos(ang), sin(ang));
      float2 nn = float2(-d.y, d.x);
      float a = dot(lp, d) + Ll * 0.5; float b = dot(lp, nn);
      float len = Ll * (0.8 + 0.4 * h2) * (acc > 0.5 ? 0.8 : 1.0);
      float tt = saturate(a / len);
      float skw = acc > 0.5 ? 0.9 : Skew;
      float s0 = sin(3.14159 * pow(tt, skw));
      float hw = Ww * (acc > 0.5 ? 1.15 : 1.0) * (s0 > 0.0 ? sqrt(s0) : 0.0);
      float sd = max(abs(b) - hw, max(-a, a - len));
      if (sd < best)
      {
        best = sd; bestH = h3; tipT = tt; isAcc = acc; isAccOut = acc;
        edgeT = saturate(-sd / max(hw, 1e-3) * 1.6);
        float vein = 1.0 - smoothstep(0.0, 0.05, abs(b));
        col = lerp(CTop, CTop2, saturate(0.2 + h1 * 0.8)) * (h2 > 0.82 ? 1.28 : 1.0);
        if (acc > 0.5) col = CAccent * (0.8 + 0.4 * h0);
        shade = (0.62 + 0.52 * tt) * (0.78 + 0.22 * edgeT) * (0.80 + 0.40 * h0);
        col = lerp(col, CTop2 * 1.3, vein * 0.4 * (1.0 - acc));
      }
    }
  }
  }
  if (StemW > 0.0005)
  {
    float sdl = abs(q.x * Ncl * 0.5) - StemW * Ncl * 0.5;
    sdl = max(sdl, max(-q.y - 1.0, q.y - 1.0));
    if (UV.y < 0.98 && sdl < best && rr < env) { best = sdl; col = CStem; shade = 0.9; }
  }
  fillShape = saturate((env - rr) * 3.0);
  best = best / max(fwg, 1e-4) * (fw / 1.0) * 0.0 + best * 0.0 + best;
}
else
{
  // flower head: radial petals around the card centre
  float2 q = float2(UV.x - 0.5, UV.y - 0.5);
  float r = length(q) * 2.0; float ang = atan2(q.y, q.x);
  float np = max(Nb, 3.0);
  float pet = 0.58 + 0.42 * abs(cos(np * ang * 0.5 + seed));
  float sd = (r - pet) * 0.5;
  best = sd;
  float cen = smoothstep(0.32, 0.26, r);
  col = lerp(lerp(CTop, CTop2, saturate(r * 1.2)), CAccent, cen);
  shade = 0.9 + 0.2 * saturate(1.0 - r);
  fillShape = 1.0;
}
float aaE = aa;
float farF = saturate((fw - FarA) / FarB);
if (mode == 5)
{
  float2 gg = UV * max(Nb, 3.0);
  float fwc = min(length(ddx(gg)), length(ddy(gg)));
  aaE = max(fwc * 0.8, 0.002);
  farF = saturate((fwc - 0.40) / 0.55);
}
float m = 1.0 - smoothstep(-aaE, aaE, best);
// far away the fine silhouette would shimmer: blend to a soft, stable cloud of the average colour
m = lerp(m, FarFill * fillShape, farF);
if (!front) col = lerp(col, CBack * shade, saturate(BackAmt));
else col = col * shade;
col = lerp(col, CTop * 0.8 + CTop2 * 0.2, farF * 0.6);
if (mode != 2) col = lerp(dot(col, float3(0.3, 0.59, 0.11)).xxx, col, 0.88);                          // a little less saturated
col *= lerp(float3(0.92, 0.98, 1.06), float3(1.07, 1.02, 0.90), saturate(shade * 1.1 - 0.4));   // cool in the dark parts, warm in the light ones
float ao = pow(saturate(VC.a), 1.15);
col *= lerp(0.38, 1.05, ao);
float tw = H1(floor(VC.b * 37.0) + floor(IR * 19.0) * 3.0);
col *= lerp(float3(0.86, 0.96, 1.12), float3(1.20, 1.06, 0.78), tw);   // every twig its own green, from blue-green to olive
col *= mode == 5 && isAccOut > 0.5 ? float3(0.80, 0.66, 0.55) : float3(0.36, 0.52, 0.60);   // night: leaves sink into blue-green
return float4(max(col, 0.0), m);
"""

def make_leaf(fn_amb):
    mat, full = get_mat("M_Leaf")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("use_alpha_to_coverage", True)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    mat.set_editor_property("opacity_mask_clip_value", 0.5)
    mat.set_editor_property("max_world_position_offset_displacement", 40.0)
    N = Net(mat)
    vc = N.node(unreal.MaterialExpressionVertexColor)
    uv = N.node(unreal.MaterialExpressionTextureCoordinate)
    ir = N.node(unreal.MaterialExpressionPerInstanceRandom)
    tm = N.node(unreal.MaterialExpressionTime)
    wp = N.node(unreal.MaterialExpressionWorldPosition)
    # wind (vertex stage)
    wnames = ("Time", "WP", "VC", "IR", "WindSpeed", "SwayAmp", "FlutterAmp", "Cam")
    w = custom(mat, WIND, wnames, unreal.CustomMaterialOutputType.CMOT_FLOAT3, -500, -400, "wind")
    link(tm, "", w, "Time"); link(wp, "", w, "WP"); link(vc, "", w, "VC"); link(ir, "", w, "IR"); link(N.node(unreal.MaterialExpressionCameraPositionWS), "", w, "Cam")
    link(N.sp("WindSpeed", 1.0), "", w, "WindSpeed"); link(N.sp("SwayAmp", 3.5), "", w, "SwayAmp"); link(N.sp("FlutterAmp", 0.9), "", w, "FlutterAmp")
    lib.connect_material_property(w, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    # shape + colour (pixel stage)
    lnames = ("UV", "VC", "IR", "Aspect", "Mode", "Sp", "Ll", "Ww", "Ang", "Skew", "StemW", "Nb", "Spread", "AccAmt", "AccR", "FarA", "FarB", "FarFill", "BackAmt", "CTop", "CTop2", "CBack", "CStem", "CAccent")
    c = custom(mat, LEAF, lnames, unreal.CustomMaterialOutputType.CMOT_FLOAT4, -500, 0, "leaf")
    link(uv, "", c, "UV"); link(vc, "", c, "VC"); link(ir, "", c, "IR")
    defaults = dict(Aspect=1.5, Mode=0.0, Sp=0.11, Ll=0.26, Ww=0.034, Ang=38.0, Skew=0.8, StemW=0.006, Nb=3.0, Spread=0.3, AccAmt=0.0, AccR=0.05, FarA=0.05, FarB=0.08, FarFill=0.62, BackAmt=1.0)
    for k, v in defaults.items(): link(N.sp(k, v), "", c, k)
    link(N.vp("CTop", (0.1, 0.3, 0.1, 1)), "", c, "CTop"); link(N.vp("CTop2", (0.2, 0.4, 0.15, 1)), "", c, "CTop2")
    link(N.vp("CBack", (0.5, 0.6, 0.45, 1)), "", c, "CBack"); link(N.vp("CStem", (0.2, 0.15, 0.1, 1)), "", c, "CStem")
    link(N.vp("CAccent", (0.9, 0.5, 0.2, 1)), "", c, "CAccent")
    base = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -150, 0)
    for k in "rgb": base.set_editor_property(k, True)
    base.set_editor_property("a", False)
    link(c, "", base, "")
    ma = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -150, 150)
    for k in "rgb": ma.set_editor_property(k, False)
    ma.set_editor_property("a", True)
    link(c, "", ma, "")
    lib.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(ma, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    # normal: keep the bent vertex normal on BOTH faces (undo the two sided flip) -> soft crown shading
    nrm = custom(mat, "return float3(0.0, 0.0, Parameters.TwoSidedSign * Keep);", ("Keep",), unreal.CustomMaterialOutputType.CMOT_FLOAT3, -300, 350, "bentnormal")
    link(N.sp("KeepBent", 1.0), "", nrm, "Keep")
    lib.connect_material_property(nrm, "", unreal.MaterialProperty.MP_NORMAL)
    # light through the leaves
    trans = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -150, 300)
    link(base, "", trans, "A"); link(N.vp("CTrans", (0.45, 0.6, 0.12, 1)), "", trans, "B")
    sub = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -20, 300)
    link(trans, "", sub, "A"); link(N.sp("TransAmt", 2.2), "", sub, "B")
    lib.connect_material_property(sub, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    # ambient (shared function) into emissive
    vn = lib.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -700, 600)
    amb = mat_light.leaf_color(mat, base, vn, wp, N.vp("CTrans", (0.45, 0.6, 0.12, 1)), 0.72, 0.40, x=-3000, y=1500)
    ambg = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -100, 650)
    link(amb, "", ambg, "A"); link(N.sp("AmbGain", 1.7), "", ambg, "B")
    lib.connect_material_property(ambg, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    r = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -150, 500); r.set_editor_property("r", 0.62)
    lib.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    sp = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -150, 560); sp.set_editor_property("r", 0.18)
    lib.connect_material_property(sp, "", unreal.MaterialProperty.MP_SPECULAR)
    EAL.save_asset(full)
    print("OK: " + full)
    return mat

# ---------------------------------------------------------------- M_Cloth
CLOTH_WIND = r"""
// calm cloth: travelling ripple, strongest at free edges (VC.r), a bit of lift; pins stay at rope (R=0)
float t = Time * WindSpeed;
float2 dir = normalize(float2(0.8, 0.6));
float gust = 0.7 + 0.3 * sin(t * 0.19 + dot(WP.xy, dir) * 0.0013);
float ph = IR * 6.28 + dot(WP.xy, dir) * 0.012;
float w = VC.r;
float swing = sin(t * 0.9 + ph) * gust;
float ripple = sin(t * 2.1 + ph * 2.0 + VC.g * 9.0) * 0.5 + sin(t * 3.3 + VC.g * 14.0 + IR * 9.0) * 0.25;
float3 off = float3(dir * (swing * Sway * w * w + ripple * Flut * w), 0.0);
off.z = -abs(swing) * Sway * 0.15 * w * w + ripple * Flut * 0.5 * w;
return off * saturate((3200.0 - distance(WP, Cam)) / 700.0);
"""
CLOTH = r"""
#define H1(x) frac(sin((x) * 12.9898 + 4.1414) * 43758.5453)
#define H2(p) frac(sin(dot((p), float2(127.1, 311.7))) * 43758.5453)
#define VN(p) lerp(lerp(H2(floor((p))), H2(floor((p)) + float2(1,0)), smoothstep(0,1,frac((p)).x)), lerp(H2(floor((p)) + float2(0,1)), H2(floor((p)) + float2(1,1)), smoothstep(0,1,frac((p)).y)), smoothstep(0,1,frac((p)).y))
float2 uv = UV;
float fw = max(length(ddx(uv)), length(ddy(uv)));
int st = (int)(Style + 0.5);
float3 col = C1;
float seed = IR * 31.0;
// weave: fine threads, fade out with distance
float2 wv = uv * Weave;
float fade = saturate(1.0 - fw * Weave * 0.9);
float warp = 0.5 + 0.5 * sin(wv.x * 6.2831);
float weft = 0.5 + 0.5 * sin(wv.y * 6.2831);
float thread = lerp(0.5, lerp(warp, weft, step(0.5, frac(floor(wv.x) * 0.5 + floor(wv.y) * 0.5 + 0.25))), fade);
float mott = lerp(0.5, VN(uv * Weave * 0.07 + seed), saturate(1.0 - fw * Weave * 0.07));
if (st == 1)
{
  // stripes across the width (market cloth, awnings)
  float s = floor(uv.x * Stripes);
  col = lerp(C1, C2, fmod(abs(s), 2.0));
}
else if (st == 2)
{
  // bunting flag: triangle, hem line and a stitched seam
  float edge = min(uv.x, min(1.0 - uv.x, uv.y));
  col = lerp(C1, C2, 0.25 * H1(seed));
  col *= lerp(0.8, 1.0, smoothstep(0.0, 0.06, uv.y));
}
else if (st == 3)
{
  // poster: paper, border, big painted shapes and fake text lines (never real text)
  float2 q = uv;
  float3 paper = lerp(C2, float3(1,1,1), 0.55) * (0.9 + 0.1 * mott);
  col = paper;
  float bd = min(min(q.x, 1.0 - q.x), min(q.y, 1.0 - q.y));
  float pick = floor(H1(seed) * 3.0);
  float2 cc = float2(0.5, 0.64);
  float shape;
  if (pick < 1.0) shape = length((q - cc) * float2(1.0, 0.8)) - 0.24;
  else if (pick < 2.0) shape = max(abs(q.x - cc.x) - 0.2, abs(q.y - cc.y) - 0.2);
  else shape = max(abs(q.x - cc.x) * 0.866 + (q.y - cc.y) * 0.5, -(q.y - cc.y) - 0.18) - 0.2;
  float inside = 1.0 - smoothstep(-0.008, 0.008, shape);
  col = lerp(col, C1, inside * step(0.3, q.y));
  float lineM = step(0.5, frac(q.y * 20.0)) * step(abs(q.y - 0.18), 0.1) * step(0.12, q.x) * step(q.x, 0.88 - 0.4 * H1(floor(q.y * 20.0) + seed));
  col = lerp(col, C1 * 0.4, lineM * 0.9);
  col = lerp(col, C1 * 0.6, 1.0 - smoothstep(0.02, 0.035, bd));
  // torn corner + sun fade
  float tear = smoothstep(0.1, 0.0, length(q - float2(1.0, 0.0)) - 0.07 * H1(seed + 4.0));
  col = lerp(col, paper * 0.8, tear * 0.5);
}
else if (st == 4)
{
  // rope / solid colour
  col = C1 * (0.92 + 0.16 * thread);
}
else
{
  // plain: sheets, towels, shirts; seams and a faint colour band for variety
  float band = smoothstep(0.02, 0.0, abs(uv.y - 0.9) - 0.01) * Bands;
  col = lerp(C1, C2, band);
  col *= 1.0 + 0.04 * (H1(seed + 2.0) - 0.5);
}
col *= (0.93 + 0.1 * thread) * (0.94 + 0.1 * mott);
// folds shading from the mesh (vertex colour A = fold occlusion)
col *= lerp(0.55, 1.05, saturate(VC.a));
col *= float3(0.72, 0.70, 0.90);
return max(col, 0.0);
"""

def make_cloth(fn_amb):
    mat, full = get_mat("M_Cloth")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    mat.set_editor_property("max_world_position_offset_displacement", 40.0)
    N = Net(mat)
    vc = N.node(unreal.MaterialExpressionVertexColor)
    uv = N.node(unreal.MaterialExpressionTextureCoordinate)
    ir = N.node(unreal.MaterialExpressionPerInstanceRandom)
    tm = N.node(unreal.MaterialExpressionTime)
    wp = N.node(unreal.MaterialExpressionWorldPosition)
    w = custom(mat, CLOTH_WIND, ("Time", "WP", "VC", "IR", "WindSpeed", "Sway", "Flut", "Cam"), unreal.CustomMaterialOutputType.CMOT_FLOAT3, -500, -400, "clothwind")
    link(tm, "", w, "Time"); link(wp, "", w, "WP"); link(vc, "", w, "VC"); link(ir, "", w, "IR"); link(N.node(unreal.MaterialExpressionCameraPositionWS), "", w, "Cam")
    link(N.sp("WindSpeed", 1.0), "", w, "WindSpeed"); link(N.sp("Sway", 9.0), "", w, "Sway"); link(N.sp("Flut", 2.2), "", w, "Flut")
    lib.connect_material_property(w, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    c = custom(mat, CLOTH, ("UV", "VC", "IR", "Style", "Weave", "Stripes", "Bands", "C1", "C2"), unreal.CustomMaterialOutputType.CMOT_FLOAT3, -500, 0, "cloth")
    link(uv, "", c, "UV"); link(vc, "", c, "VC"); link(ir, "", c, "IR")
    for k, v in dict(Style=0.0, Weave=60.0, Stripes=8.0, Bands=0.0).items(): link(N.sp(k, v), "", c, k)
    link(N.vp("C1", (0.9, 0.88, 0.8, 1)), "", c, "C1"); link(N.vp("C2", (0.5, 0.6, 0.7, 1)), "", c, "C2")
    lib.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    sub = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -150, 300)
    link(c, "", sub, "A"); link(N.sp("TransAmt", 0.9), "", sub, "B")
    lib.connect_material_property(sub, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    vn = lib.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -700, 600)
    amb = mat_light.mood_color(mat, c, vn, wp, 0.82, x=-3000, y=1500)
    # lit glow for string-light bulbs etc.: Emis * C1
    em = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -150, 450)
    link(c, "", em, "A"); link(N.sp("Emis", 0.0), "", em, "B")
    add = lib.create_material_expression(mat, unreal.MaterialExpressionAdd, 100, 650)
    link(amb, "", add, "A"); link(em, "", add, "B")
    lib.connect_material_property(add, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    r = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -150, 500); r.set_editor_property("r", 0.9)
    lib.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    EAL.save_asset(full)
    print("OK: " + full)
    return mat

# ---------------------------------------------------------------- M_Far (skyline, unlit, haze, no shadows)
FAR = r"""
#define H1(x) frac(sin((x) * 12.9898 + 4.1414) * 43758.5453)
#define H2(p) frac(sin(dot((p), float2(127.1, 311.7))) * 43758.5453)
#define VN(p) lerp(lerp(H2(floor((p))), H2(floor((p)) + float2(1,0)), smoothstep(0,1,frac((p)).x)), lerp(H2(floor((p)) + float2(0,1)), H2(floor((p)) + float2(1,1)), smoothstep(0,1,frac((p)).y)), smoothstep(0,1,frac((p)).y))
float3 Nn = normalize(N);
float3 L = normalize(SunDir);
float ndl = dot(Nn, L);
float litf = smoothstep(-0.25, 0.55, ndl);
int st = (int)(Style + 0.5);
float3 col = C1;
float lit = 0.0; float litHue = 0.5;   // night: how much of this pixel is a lit window (facades only)
float seed = IR * 23.0 + VC.b * 31.0;
float2 uvm = UV;                       // facade: metres (u along the wall, v height)
float fw = max(length(ddx(uvm)), length(ddy(uvm)));
float dist = length(WP - CamPos);
if (st == 0)
{
  // old-town house: plaster wall, floors of windows (3 patterns), shutters, balcony, cornice, laundry; VC.r = wall(1)/roof(0), VC.g*40 = height in m, VC.b = house id
  float isWall = step(0.5, VC.r);
  float Hm = max(VC.g * 40.0, 4.0);
  float id = floor(VC.b * 255.0 + 0.5) / 255.0;   // vertex colour is not bit-exact across a face: a raw id makes the hashes below random per pixel
  float hid = H1(id * 91.7 + 3.0);
  float det = saturate(1.0 - fw * 0.5);
  float3 wall = lerp(C1, C2, 0.5 * H1(id * 17.3));
  wall *= 0.94 + 0.10 * lerp(0.5, VN(uvm * 0.7 + id * 50.0), det);
  float bayW = lerp(2.7, 3.7, H1(id * 7.1));
  float floorH = 3.1;
  float2 cell = float2(bayW, floorH);
  float2 cid = floor(uvm / cell);
  float2 cf = frac(uvm / cell) * cell;
  int pat = (int)(hid * 2.999);
  float ww = (pat == 1) ? 0.85 : ((pat == 2) ? 1.5 : 1.0);
  float wh = (pat == 1) ? 1.75 : ((pat == 2) ? 1.1 : 1.4);
  float2 wc = float2(bayW * 0.5, floorH * 0.55);
  float hasWin = step(0.12, H2(cid + id * 40.0)) * step(0.6, uvm.y) * step(uvm.y, Hm - 0.9);
  float ground = step(cid.y, 0.5);
  float2 wd = abs(cf - wc) - float2(ww * 0.5, wh * 0.5);
  float sdw = max(wd.x, wd.y);
  if (pat == 1 && cf.y > wc.y + wh * 0.5 - ww * 0.5) sdw = length(float2(cf.x - wc.x, cf.y - (wc.y + wh * 0.5 - ww * 0.5))) - ww * 0.5;
  float aaw = 0.05 + fw * 1.0;
  float win = (1.0 - smoothstep(-aaw, aaw, sdw)) * hasWin * (1.0 - ground * 0.7);
  float3 glass = lerp(float3(0.08, 0.12, 0.19), float3(0.38, 0.55, 0.68), saturate((cf.y - (wc.y - wh * 0.5)) / wh)) * (0.8 + 0.4 * H2(cid + id * 9.0));
  float frame = (1.0 - smoothstep(-aaw, aaw, sdw - 0.07)) * hasWin * (1.0 - win) ;
  // shutters on both sides of the window (open), or one closed shutter
  float openSh = step(0.3, H1(id * 5.7));
  float shGate = step(0.15, H1(id * 3.1 + 7.0));
  float2 sl = abs(float2(abs(cf.x - wc.x) - (ww * 0.5 + 0.28), cf.y - wc.y)) - float2(0.26, wh * 0.5);
  float shut = (1.0 - smoothstep(-aaw, aaw, max(sl.x, sl.y))) * hasWin * openSh * shGate * (1.0 - win);
  float closedSh = win * 0.0 + (1.0 - smoothstep(-aaw, aaw, sdw + 0.02)) * hasWin * (1.0 - openSh) * shGate * step(0.5, H2(cid + 3.0 + id * 40.0));
  float3 shutCol = lerp(C3, lerp(C3, float3(0.28, 0.42, 0.30), 0.6), step(0.5, H1(id * 9.9)));
  shutCol *= 0.85 + 0.25 * H1(cid.x * 3.0 + id * 11.0);
  float3 col0 = wall;
  float slat = 0.88 + 0.12 * step(0.5, frac(cf.y * 7.0)) * saturate(1.0 - (fw - 0.02) / 0.04);
  col0 = lerp(col0, shutCol * slat, saturate(shut) * det);
  col0 = lerp(col0, glass, win);
  col0 = lerp(col0, wall * 1.08, frame * 0.6 * det);
  col0 = lerp(col0, shutCol * slat * 0.9, closedSh * det);
  // ground floor: doors with lintel (every other bay)
  float door = step(0.5, H2(float2(cid.x, 3.0) + id * 13.0)) * ground * step(1.0, uvm.y + 1.0);
  float2 dd = abs(cf - float2(bayW * 0.5, 1.15)) - float2(0.65, 1.15);
  float dsd = max(dd.x, dd.y);
  float doorM = (1.0 - smoothstep(-aaw, aaw, dsd)) * door * step(0.0, uvm.y);
  col0 = lerp(col0, lerp(float3(0.20, 0.13, 0.09), shutCol * 0.55, step(0.5, H1(id * 2.2))), doorM * det);
  // balcony on the 2nd floor: slab + railing + a plant speck
  float balc = step(0.55, H1(id * 4.3)) * step(1.0, cid.y) * step(cid.y, 1.5);
  float2 bd = abs(cf - float2(bayW * 0.5, wc.y - wh * 0.5 - 0.05)) - float2(ww * 0.5 + 0.55, 0.09);
  float slab = (1.0 - smoothstep(-aaw, aaw, max(bd.x, bd.y))) * balc * hasWin;
  float rail = balc * hasWin * step(abs(cf.x - bayW * 0.5), ww * 0.5 + 0.5) * step(wc.y - wh * 0.5 + 0.05, cf.y) * step(cf.y, wc.y - wh * 0.5 + 0.55) * step(0.5, frac(cf.x * 5.0)) * saturate(1.0 - (fw - 0.025) / 0.04);
  col0 = lerp(col0, wall * 0.55, slab * det);
  col0 = lerp(col0, float3(0.12, 0.12, 0.12), rail * 0.55);
  float plant = balc * hasWin * step(abs(cf.x - bayW * 0.5 - 0.35), 0.25) * step(wc.y - wh * 0.5 + 0.05, cf.y) * step(cf.y, wc.y - wh * 0.5 + 0.40) * det;
  col0 = lerp(col0, float3(0.20, 0.40, 0.18), plant * 0.8);
  // laundry line on some houses
  float laun = step(0.72, H1(id * 3.3)) * step(abs(uvm.y - (floorH * 1.55 + 0.3)), 0.3) * step(frac(uvm.x * 1.3), 0.5) * step(1.2, uvm.y) * det;
  float3 lc = float3(0.9, 0.9, 0.85);
  float lh = H2(floor(uvm.x * 1.3) + id * 60.0);
  lc = (lh < 0.3) ? float3(0.92, 0.92, 0.9) : ((lh < 0.55) ? float3(0.25, 0.5, 0.65) : ((lh < 0.8) ? float3(0.95, 0.78, 0.3) : float3(0.9, 0.9, 0.92)));
  col0 = lerp(col0, lc, laun * 0.9);
  // lit windows: only the window shape itself on a wall, one hash per window (about one in five), a closed shutter stays dark.
  // Near: the clean opening with a mullion and a transom. Further: a soft round glow. Very far: the mean light of the facade.
  {
    float h1 = H2(cid + id * 57.0 + 11.0);
    float on = step(0.80, h1) * hasWin * (1.0 - ground) * isWall * (1.0 - saturate(closedSh));
    litHue = frac(h1 * 31.7);
    float bar = max(1.0 - smoothstep(0.04, 0.04 + aaw, abs(cf.x - wc.x)), 1.0 - smoothstep(0.035, 0.035 + aaw, abs(cf.y - wc.y - wh * 0.12)));
    float sharp = win * (1.0 - 0.55 * bar);
    float2 g = (cf - wc) / float2(ww * 0.75, wh * 0.75);
    float soft = exp(-dot(g, g) * 1.6) * 0.75;
    lit = on * lerp(sharp, soft, saturate((fw - 0.10) / 0.25));
    lit = lerp(lit, 0.028 * isWall * step(0.6, uvm.y) * step(uvm.y, Hm - 0.9), saturate((fw - 0.8) / 0.9));
  }
  // far away the single windows would shimmer: blend to the mean facade tone by pixel footprint
  col0 = lerp(col0, wall * 0.86, saturate(fw * 1.1 - 0.08));
  // cornice under the roof and a plinth at the bottom
  float topd = Hm - uvm.y;
  col0 = lerp(col0, wall * 1.12, smoothstep(0.55, 0.45, topd) * step(0.0, topd));
  col0 *= lerp(1.0, 0.72, smoothstep(0.55, 0.42, topd - 0.35) * step(0.0, topd - 0.35) * step(topd - 0.35, 0.3));
  col0 *= lerp(0.74, 1.0, smoothstep(0.0, 1.5, uvm.y));
  // roof faces: tile rows, ridge, some slate roofs
  float3 roofc = lerp(C4, C4 * float3(0.85, 0.92, 1.0), H1(id * 6.1));
  roofc = lerp(roofc, float3(0.46, 0.47, 0.52), step(0.9, H1(id * 5.5)));
  float2 rt = uvm * float2(2.2, 3.4);
  float rowl = smoothstep(0.1, 0.9, frac(rt.y));
  float3 roof = roofc * (0.80 + 0.2 * lerp(0.6, rowl, det)) * (0.9 + 0.2 * H2(floor(rt) + id * 40.0));
  col = lerp(roof, col0, isWall);
}
else if (st == 1)
{
  // solid painted colour with soft vertical gradient (domes, towers, walls)
  col = C1 * (0.85 + 0.2 * saturate(WP.z / 3000.0));
  col = lerp(col, C2, VC.r);
  col *= 0.92 + 0.1 * lerp(0.5, VN(uvm * 0.8 + seed), saturate(1.0 - fw * 0.5));
}
else if (st == 2)
{
  // hills: vertex colour carries terraces and tree masses (RGB), shading from the normal
  col = VC.rgb;
}
else if (st == 3)
{
  // sea: horizon gradient with sun glitter, calm
  float3 V = normalize(WP - CamPos);
  float fres = pow(1.0 - saturate(abs(V.z)), 3.0);
  col = lerp(C1, C2, saturate(dist / 60000.0));
  float2 q = WP.xy * 0.0009 + float2(Time * 0.02, Time * 0.012);
  float wv = VN(q * 9.0) * 0.5 + VN(q * 23.0 + 5.0) * 0.5;
  col *= 0.94 + 0.12 * wv;
  float3 R = reflect(V, float3(0, 0, 1) + float3(wv - 0.5, wv - 0.5, 0) * 0.04);
  float g = pow(saturate(dot(R, L)), 90.0) * 2.2;
  col += float3(1.0, 0.85, 0.55) * g * smoothstep(0.35, 0.6, wv);
  col = lerp(col, HazeCol, fres * 0.35);
  litf = 1.0;
}
else
{
  col = C1;
}
// painted sun/shadow: warm lit side, cool shaded side (no shadows needed)
float3 shadeCol = float3(0.60, 0.70, 0.90);
float3 sunCol = float3(1.05, 0.95, 0.80);
col *= lerp(shadeCol, sunCol, litf) * (st == 3 ? 1.0 : 1.0);
// aerial perspective: distance haze toward the horizon colour (fog in the scene adds on top, kept light)
float h = 1.0 - exp(-max(dist - 6000.0, 0.0) * HazeDens * 1.7);   // the nearest row (<60 m) stays crisp
h = saturate(h * (0.6 + 0.8 * saturate(1.0 - WP.z / 24000.0)));
col = lerp(col, HazeCol, h * HazeAmt);
{ // night: the town is a quiet dark silhouette with a few amber windows
  float3 n_ = col * float3(0.050, 0.060, 0.17) + float3(0.004, 0.006, 0.022);
  float farK = saturate((dist - 6000.0) / 36000.0);
  // moon from +X: roofs and moonward walls get a silver edge, so every row of houses stands off the one behind it
  float3 moonL = float3(0.858, 0.121, 0.500);
  float nm = saturate(dot(Nn, moonL));
  float roofF = st == 0 ? 1.0 - step(0.5, VC.r) : 0.35;
  n_ += float3(0.060, 0.076, 0.150) * nm * nm * lerp(0.35, 1.0, roofF);
  col = lerp(n_, float3(0.035, 0.040, 0.13), farK * 0.72);
  // streets between the rows: lamp glow at the feet of the houses near by, blue mist further up the hill
  float foot = st == 0 ? exp(-max(UV.y, 0.0) * 0.30) * step(0.5, VC.r) : (st == 2 ? 0.55 : 0.0);
  float patch_ = VN(WP.xy * 0.00035 + 3.0);
  float3 lampG = float3(0.105, 0.048, 0.014) * smoothstep(0.35, 0.75, patch_) * (1.0 - farK * 0.7);
  col += foot * lampG;
  col = lerp(col, float3(0.052, 0.062, 0.158), foot * 0.75 * smoothstep(7000.0, 17000.0, dist) * (0.55 + 0.45 * VN(WP.xy * 0.00018 + Time * 0.004)));
  float3 amber = lerp(float3(0.74, 0.34, 0.07), float3(0.78, 0.50, 0.18), litHue) * lerp(1.0, 0.45, farK);
  col = lerp(col, amber, saturate(lit));
}
return max(col, 0.0);
"""

def make_far():
    mat, full = get_mat("M_Far")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    N = Net(mat)
    vc = N.node(unreal.MaterialExpressionVertexColor)
    uv = N.node(unreal.MaterialExpressionTextureCoordinate)
    ir = N.node(unreal.MaterialExpressionPerInstanceRandom)
    tm = N.node(unreal.MaterialExpressionTime)
    wp = N.node(unreal.MaterialExpressionWorldPosition)
    cp = N.node(unreal.MaterialExpressionCameraPositionWS)
    vn = N.node(unreal.MaterialExpressionVertexNormalWS)
    names = ("UV", "VC", "IR", "Time", "WP", "CamPos", "N", "Style", "SunDir", "HazeDens", "HazeAmt", "HazeCol", "C1", "C2", "C3", "C4")
    c = custom(mat, FAR, names, unreal.CustomMaterialOutputType.CMOT_FLOAT3, -500, 0, "far")
    link(uv, "", c, "UV"); link(vc, "", c, "VC"); link(ir, "", c, "IR"); link(tm, "", c, "Time"); link(wp, "", c, "WP"); link(cp, "", c, "CamPos"); link(vn, "", c, "N")
    link(N.sp("Style", 0.0), "", c, "Style")
    link(N.vp("SunDir", (0.4, -0.3, 0.8, 0), ), "", c, "SunDir")
    link(N.sp("HazeDens", 0.000030), "", c, "HazeDens"); link(N.sp("HazeAmt", 0.85), "", c, "HazeAmt")
    link(N.vp("HazeCol", (0.66, 0.79, 0.94, 1)), "", c, "HazeCol")
    link(N.vp("C1", (0.9, 0.8, 0.65, 1)), "", c, "C1"); link(N.vp("C2", (0.9, 0.7, 0.55, 1)), "", c, "C2")
    link(N.vp("C3", (0.2, 0.5, 0.55, 1)), "", c, "C3"); link(N.vp("C4", (0.7, 0.4, 0.3, 1)), "", c, "C4")
    lib.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    EAL.save_asset(full)
    print("OK: " + full)

# ---------------------------------------------------------------- M_Mote: translucent unlit (dust motes in sun, chimney smoke)
MOTE = r"""
float2 q = UV - 0.5;
float r = length(q) * 2.0;
int st = (int)(Style + 0.5);
float a;
float3 col = C1;
float lifeP = frac(VCb + Time * 0.04);
if (st == 0) { a = pow(saturate(1.0 - r), 1.6); }        // dust glint
else
{
  // smoke puff: soft blob with wobbling edge
  float ang = atan2(q.y, q.x);
  float edge = 0.8 + 0.12 * sin(ang * 3.0 + IR * 9.0) + 0.08 * sin(ang * 5.0 + IR * 4.0);
  a = smoothstep(edge, edge * 0.25, r);
  a *= Fade * smoothstep(0.0, 0.12, lifeP) * (1.0 - smoothstep(0.55, 1.0, lifeP));
  col = lerp(C2, C1, saturate(0.5 + q.y));
}
return float4(col, a * Alpha);
"""
MOTE_WIND = r"""
// st0: motes wander inside a box (wrap around), slow and tiny; st1: smoke puff rises, grows and fades by VC.b phase (0..1)
float t = Time;
int st = (int)(Style + 0.5);
float3 off = float3(0, 0, 0);
if (st == 0)
{
  float ph = VC.b * 6.283;
  float3 drift = float3(sin(t * 0.13 + ph) * 22.0 + t * 1.5, cos(t * 0.11 + ph * 1.7) * 22.0, sin(t * 0.17 + ph * 0.7) * 14.0 + t * 1.2);
  float3 box = Box;
  float3 rel = Pos0 - Obj;
  float3 r2 = rel + drift;
  float3 w = r2 - box * floor((r2 + box * 0.5) / box);
  off = w - rel;
}
else
{
  float life = frac(VC.b + t * 0.04);
  float sc = 0.35 + 1.35 * life;
  float3 loc = Pos0 - Obj;
  float3 c = float3(sin(life * 5.0 + VC.b * 20.0) * 80.0 * life + 500.0 * life * life, cos(life * 4.0 + VC.b * 11.0) * 60.0 * life, life * Rise);
  off = c + loc * (sc - 1.0);
}
return off;
"""

def make_mote():
    mat, full = get_mat("M_Mote")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    mat.set_editor_property("max_world_position_offset_displacement", 20000.0)
    N = Net(mat)
    vc = N.node(unreal.MaterialExpressionVertexColor)
    uv = N.node(unreal.MaterialExpressionTextureCoordinate)
    ir = N.node(unreal.MaterialExpressionPerInstanceRandom)
    tm = N.node(unreal.MaterialExpressionTime)
    w = custom(mat, MOTE_WIND, ("Time", "VC", "Style", "Box", "Obj", "Pos0", "Rise"), unreal.CustomMaterialOutputType.CMOT_FLOAT3, -500, -400, "motewind")
    link(tm, "", w, "Time"); link(vc, "", w, "VC"); link(N.sp("Style", 0.0), "", w, "Style")
    link(N.vp("Box", (600, 600, 400, 0)), "", w, "Box"); link(N.node(unreal.MaterialExpressionObjectPositionWS), "", w, "Obj")
    wpn = N.node(unreal.MaterialExpressionWorldPosition)
    link(wpn, "", w, "Pos0")
    link(N.sp("Rise", 4500.0), "", w, "Rise")
    lib.connect_material_property(w, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    c = custom(mat, MOTE, ("UV", "IR", "VC", "Time", "Style", "Alpha", "Fade", "C1", "C2"), unreal.CustomMaterialOutputType.CMOT_FLOAT4, -500, 0, "mote")
    link(uv, "", c, "UV"); link(ir, "", c, "IR"); link(N.sp("Style", 0.0), "", c, "Style"); link(vc, "", c, "VC"); link(tm, "", c, "Time")
    link(N.sp("Alpha", 0.9), "", c, "Alpha"); link(N.sp("Fade", 0.5), "", c, "Fade")
    link(N.vp("C1", (1.0, 0.9, 0.6, 1)), "", c, "C1"); link(N.vp("C2", (0.7, 0.7, 0.72, 1)), "", c, "C2")
    rgb = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -150, 0)
    for k in "rgb": rgb.set_editor_property(k, True)
    rgb.set_editor_property("a", False)
    link(c, "", rgb, "")
    a = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -150, 150)
    for k in "rgb": a.set_editor_property(k, False)
    a.set_editor_property("a", True)
    link(c, "", a, "")
    lib.connect_material_property(rgb, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.connect_material_property(a, "", unreal.MaterialProperty.MP_OPACITY)
    EAL.save_asset(full)
    print("OK: " + full)

# ---------------------------------------------------------------- M_Bird (far silhouettes circling in the sky, all motion in the vertex shader)
BIRD_WIND = r"""
// each flock mesh holds birds around its origin; VC.b = bird phase, VC.g = wing weight (0 body .. 1 wing tip), VC.r = radius id
float t = Time * Speed;
float ph = VC.b * 6.283;
if (Style > 0.5)
{
  // drifting leaf: slow fall + sway, wraps inside the box; tumbles around its own centre
  float3 centre = float3(UV1.x, UV1.y, UV2.x);
  float3 off = (WP - Obj) - centre;
  float3 box = Box;
  float3 drift = float3(sin(t * 0.21 + ph) * 55.0 + t * 7.0, cos(t * 0.17 + ph * 1.3) * 45.0, -t * 11.0 + sin(t * 0.33 + ph) * 18.0);
  float3 c2 = centre + drift;
  float3 w = c2 - box * floor((c2 + box * 0.5) / box);
  float a = t * (0.8 + 0.6 * VC.b) + ph * 3.0;
  float3 ax = normalize(float3(sin(ph * 5.0), cos(ph * 3.0), 0.6));
  float3 ro = off * cos(a) + cross(ax, off) * sin(a) + ax * dot(ax, off) * (1.0 - cos(a));
  return (w - centre) + (ro - off);
}
float ang = t * (0.35 + 0.12 * VC.r) + ph * 0.3;
float R = RadiusA + VC.r * RadiusB;
float3 c = float3(cos(ang) * R, sin(ang) * R, sin(t * 0.4 + ph) * 400.0 + VC.r * 900.0);
// rotate the bird mesh vertex (local offset in WP-ObjPos) so its nose follows the tangent
float3 loc = float3(UV1.x, UV1.y, UV2.x);
float ca = cos(ang + 1.5708), sa = sin(ang + 1.5708);
float3 rl = float3(loc.x * ca - loc.y * sa, loc.x * sa + loc.y * ca, loc.z);
float flap = sin(t * 7.0 + ph * 2.0) * VC.g * 14.0;
return c + rl - loc + float3(0, 0, flap);
"""
def make_bird():
    mat, full = get_mat("M_Bird")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    mat.set_editor_property("max_world_position_offset_displacement", 60000.0)
    N = Net(mat)
    vc = N.node(unreal.MaterialExpressionVertexColor)
    tm = N.node(unreal.MaterialExpressionTime)
    uv1 = N.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=1)
    w = custom(mat, BIRD_WIND, ("Time", "VC", "UV1", "UV2", "Speed", "RadiusA", "RadiusB", "Style", "Box", "Obj", "WP"), unreal.CustomMaterialOutputType.CMOT_FLOAT3, -500, -300, "birdwind")
    link(tm, "", w, "Time"); link(vc, "", w, "VC")
    # the generator stores the vertex offset from the bird centre in UV1 (xy) and UV2 (z); every bird is built around the pivot
    uv2 = N.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=2)
    link(uv1, "", w, "UV1"); link(uv2, "", w, "UV2")
    link(N.sp("Speed", 1.0), "", w, "Speed"); link(N.sp("RadiusA", 9000.0), "", w, "RadiusA"); link(N.sp("RadiusB", 3000.0), "", w, "RadiusB")
    link(N.sp("Style", 0.0), "", w, "Style"); link(N.vp("Box", (600, 600, 400, 0)), "", w, "Box")
    link(N.node(unreal.MaterialExpressionObjectPositionWS), "", w, "Obj"); link(N.node(unreal.MaterialExpressionWorldPosition), "", w, "WP")
    lib.connect_material_property(w, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    col = N.vp("C1", (0.12, 0.13, 0.16, 1))
    tint = custom(mat, "float4 VC = float4(VCr, VCg, VCb, 1); return C * (0.72 + 0.5 * frac(VCb * 13.7)) * lerp(1.0, 1.0, 0.0);", ("C", "VCr", "VCg", "VCb"), unreal.CustomMaterialOutputType.CMOT_FLOAT3, -300, 200, "tint")
    link(col, "", tint, "C")
    for o, nme in (("R", "VCr"), ("G", "VCg"), ("B", "VCb")): lib.connect_material_expressions(vc, o, tint, nme)
    lib.connect_material_property(tint, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    EAL.save_asset(full)
    print("OK: " + full)

# ---------------------------------------------------------------- instances
def mi(name, parent_name, scalars=None, vectors=None, parent_path=None):
    full = PATH + "/" + name
    if EAL.does_asset_exist(full):
        inst = EAL.load_asset(full)
    else:
        inst = tools.create_asset(name, PATH, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    parent = EAL.load_asset(parent_path or (PATH + "/" + parent_name))
    lib.set_material_instance_parent(inst, parent)
    for k, v in (scalars or {}).items():
        lib.set_material_instance_scalar_parameter_value(inst, k, float(v))
    for k, v in (vectors or {}).items():
        lib.set_material_instance_vector_parameter_value(inst, k, lin(v))
    EAL.save_asset(full)

def make_instances():
    L = "M_Leaf"
    # ---- trees and bushes
    mi("MI_Olive", L, dict(Mode=5, Aspect=1.0, Nb=15, Ll=1.5, Ww=0.20, Ang=62, Sp=0.30, Skew=0.8, StemW=0.0, TransAmt=1.6, FarFill=0.75),
       dict(CTop=(0.40, 0.50, 0.33), CTop2=(0.56, 0.66, 0.46), CBack=(0.84, 0.89, 0.82), CStem=(0.30, 0.25, 0.18), CTrans=(0.6, 0.75, 0.25)))
    mi("MI_OliveClump", L, dict(Mode=3, Aspect=1.0, TransAmt=1.4),
       dict(CTop=(0.30, 0.40, 0.27), CTop2=(0.52, 0.62, 0.44), CBack=(0.62, 0.72, 0.58), CTrans=(0.55, 0.7, 0.25)))
    mi("MI_LemonClump", L, dict(Mode=3, Aspect=1.0, TransAmt=1.8),
       dict(CTop=(0.14, 0.34, 0.15), CTop2=(0.30, 0.52, 0.20), CBack=(0.30, 0.52, 0.24), CTrans=(0.6, 0.8, 0.15)))
    mi("MI_OleanderClump", L, dict(Mode=3, Aspect=1.0, TransAmt=1.8),
       dict(CTop=(0.16, 0.34, 0.18), CTop2=(0.30, 0.48, 0.24), CBack=(0.34, 0.5, 0.28), CTrans=(0.5, 0.75, 0.2)))
    mi("MI_Lemon", L, dict(Mode=5, Aspect=1.0, Nb=13, Ll=1.15, Ww=0.40, Ang=80, Sp=0.22, Skew=0.7, StemW=0.0, TransAmt=2.0, FarFill=0.8),
       dict(CTop=(0.18, 0.43, 0.18), CTop2=(0.32, 0.58, 0.20), CBack=(0.40, 0.62, 0.28), CStem=(0.28, 0.22, 0.12), CTrans=(0.6, 0.8, 0.15)))
    mi("MI_Oleander", L, dict(Mode=5, Aspect=1.0, Nb=13, Ll=1.25, Ww=0.24, Ang=80, Sp=0.25, Skew=0.8, AccAmt=0.12, StemW=0.0, TransAmt=1.8, FarFill=0.8),
       dict(CTop=(0.20, 0.42, 0.22), CTop2=(0.30, 0.52, 0.26), CBack=(0.42, 0.62, 0.38), CStem=(0.28, 0.24, 0.16), CAccent=(0.98, 0.86, 0.80), CTrans=(0.5, 0.75, 0.2)))
    mi("MI_Cypress", L, dict(Mode=4, Aspect=4.8, Ww=0.92, Nb=16, TransAmt=1.0, FarFill=0.85, SwayAmp=1.6, FlutterAmp=0.3, KeepBent=1.0),
       dict(CTop=(0.07, 0.20, 0.14), CTop2=(0.17, 0.36, 0.22), CBack=(0.12, 0.28, 0.19), CTrans=(0.25, 0.45, 0.2)))
    mi("MI_Ivy", L, dict(Mode=5, Aspect=1.0, Nb=5, Ll=1.15, Ww=0.52, Ang=95, Sp=0.18, Skew=0.55, StemW=0.012, TransAmt=1.8, FarFill=0.8, BackAmt=0.0),
       dict(CTop=(0.13, 0.30, 0.18), CTop2=(0.23, 0.40, 0.23), CBack=(0.29, 0.43, 0.29), CStem=(0.30, 0.22, 0.14), CTrans=(0.40, 0.55, 0.22)))
    for nm, acc in (("Orange", (1.0, 0.58, 0.16)), ("Yellow", (0.98, 0.80, 0.24)), ("White", (0.98, 0.95, 0.88))):
        mi("MI_Bougain" + nm, L, dict(Mode=5, Aspect=1.0, Nb=9, Ll=1.0, Ww=0.40, Ang=85, Sp=0.22, Skew=0.7, AccAmt=0.95, StemW=0.010, TransAmt=1.6, FarFill=0.8, BackAmt=0.0),
           dict(CTop=(0.20, 0.45, 0.20), CTop2=(0.34, 0.58, 0.22), CBack=(0.36, 0.58, 0.28), CStem=(0.34, 0.24, 0.14), CAccent=acc, CTrans=(0.6, 0.8, 0.2)))
    mi("MI_Agave", L, dict(Mode=1, Aspect=0.42, Nb=1, Ww=0.27, AccAmt=1.0, TransAmt=1.0, FarFill=0.9),
       dict(CTop=(0.30, 0.52, 0.48), CTop2=(0.38, 0.60, 0.52), CBack=(0.40, 0.58, 0.52), CAccent=(0.85, 0.80, 0.42), CTrans=(0.4, 0.7, 0.4)))
    mi("MI_Grass", L, dict(Mode=1, Aspect=1.0, Nb=5, Spread=0.5, Ww=0.045, AccAmt=0.0, TransAmt=1.8, FarFill=0.6),
       dict(CTop=(0.42, 0.60, 0.24), CTop2=(0.60, 0.68, 0.28), CBack=(0.52, 0.64, 0.28), CTrans=(0.7, 0.85, 0.2)))
    mi("MI_GrassDry", L, dict(Mode=1, Aspect=1.0, Nb=5, Spread=0.5, Ww=0.045, AccAmt=0.0, TransAmt=1.8, FarFill=0.6),
       dict(CTop=(0.72, 0.64, 0.34), CTop2=(0.60, 0.52, 0.26), CBack=(0.66, 0.58, 0.30), CTrans=(0.9, 0.8, 0.3)))
    for nm, petal, cen in (("White", (0.97, 0.96, 0.92), (0.98, 0.78, 0.2)), ("Yellow", (0.98, 0.82, 0.22), (0.7, 0.4, 0.1)), ("Orange", (0.96, 0.58, 0.22), (0.5, 0.25, 0.08)), ("Cream", (0.96, 0.92, 0.78), (0.98, 0.8, 0.3))):
        mi("MI_Flower" + nm, L, dict(Mode=2, Aspect=1.0, Nb=7, TransAmt=1.4, FarFill=0.9),
           dict(CTop=petal, CTop2=tuple(min(1, v * 0.9) for v in petal), CBack=tuple(v * 0.85 for v in petal), CAccent=cen, CTrans=petal))
    mi("MI_DryLeaf", L, dict(Mode=0, Aspect=1.0, Sp=0.6, Ll=0.8, Ww=0.20, Ang=3, Skew=0.8, StemW=0.012, TransAmt=1.2, SwayAmp=0.0, FlutterAmp=0.0),
       dict(CTop=(0.70, 0.52, 0.24), CTop2=(0.52, 0.40, 0.18), CBack=(0.60, 0.48, 0.24), CStem=(0.38, 0.28, 0.14), CTrans=(0.8, 0.6, 0.2)))
    mi("MI_PotLeaf", L, dict(Mode=5, Aspect=1.0, Nb=6, Ll=1.3, Ww=0.38, Ang=70, Sp=0.2, Skew=0.7, StemW=0.0, TransAmt=1.8, FarFill=0.8, BackAmt=0.25),
       dict(CTop=(0.16, 0.44, 0.22), CTop2=(0.28, 0.58, 0.28), CBack=(0.34, 0.58, 0.32), CStem=(0.28, 0.22, 0.14), CTrans=(0.5, 0.8, 0.2)))
    # ---- cloth
    C = "M_Cloth"
    def cloth(name, st, c1, c2, **sc):
        d = dict(Style=st); d.update(sc)
        mi(name, C, d, dict(C1=c1, C2=c2))
    cloth("MI_ClothCream", 0, (0.93, 0.90, 0.82), (0.75, 0.62, 0.35), Bands=0.6, Weave=70)
    cloth("MI_ClothWhite", 0, (0.95, 0.95, 0.92), (0.45, 0.62, 0.68), Bands=0.4, Weave=80)
    cloth("MI_ClothTeal", 0, (0.28, 0.62, 0.62), (0.9, 0.88, 0.8), Bands=0.5)
    cloth("MI_ClothOchre", 0, (0.88, 0.66, 0.26), (0.95, 0.9, 0.8), Bands=0.4)
    cloth("MI_ClothSand", 0, (0.80, 0.70, 0.54), (0.55, 0.45, 0.3), Bands=0.3, Weave=50)
    cloth("MI_ClothSky", 0, (0.62, 0.78, 0.88), (0.95, 0.95, 0.95), Bands=0.5)
    cloth("MI_ClothGreen", 0, (0.48, 0.66, 0.40), (0.92, 0.9, 0.8), Bands=0.3)
    cloth("MI_StripeTeal", 1, (0.94, 0.90, 0.80), (0.20, 0.55, 0.55), Stripes=10)
    cloth("MI_StripeOchre", 1, (0.95, 0.92, 0.84), (0.90, 0.62, 0.22), Stripes=10)
    cloth("MI_StripeGreen", 1, (0.95, 0.92, 0.84), (0.40, 0.62, 0.36), Stripes=8)
    cloth("MI_StripeOrange", 1, (0.97, 0.94, 0.86), (0.93, 0.50, 0.20), Stripes=8)
    for nm, col in (("Ochre", (0.92, 0.70, 0.24)), ("Teal", (0.20, 0.58, 0.58)), ("Cream", (0.96, 0.92, 0.82)), ("Orange", (0.94, 0.52, 0.22)), ("Green", (0.42, 0.66, 0.36)), ("Sand", (0.86, 0.78, 0.58))):
        cloth("MI_Flag" + nm, 2, col, (1.0, 1.0, 1.0), Weave=40)
    for i, (a, b) in enumerate((((0.20, 0.55, 0.55), (0.96, 0.92, 0.82)), ((0.92, 0.66, 0.22), (0.99, 0.95, 0.84)), ((0.40, 0.58, 0.82), (0.97, 0.94, 0.86)), ((0.30, 0.55, 0.35), (0.98, 0.95, 0.84)))):
        cloth("MI_Poster%d" % i, 3, a, b, Weave=30)
    cloth("MI_Rope", 4, (0.62, 0.50, 0.34), (0.5, 0.4, 0.3), Weave=30)
    cloth("MI_Bulb", 4, (1.0, 0.86, 0.5), (1.0, 1.0, 1.0), Emis=3.2)
    cloth("MI_BulbCool", 4, (1.0, 0.95, 0.8), (1.0, 1.0, 1.0), Emis=3.2)
    # ---- painted solids (M_Paint): pots, boxes, trunks, stone
    # the generic M_Paint no longer exists (one master per style: M_Paint_S0..S8, the style is a constant there): this was the cause of the black pots and boxes
    def paint(name, style, c1, c2, **sc):
        d = dict(EdgeAmt=0.0, Wear=0.6); d.update(sc)
        mi(name, "", d, dict(C1=c1, C2=c2), parent_path="/Game/Materials/M_Paint_S%d" % style)
    paint("MI_Terracotta", 0, (0.82, 0.46, 0.28), (0.66, 0.34, 0.22), Seed=3)
    paint("MI_TerracottaOld", 0, (0.76, 0.52, 0.36), (0.58, 0.40, 0.30), Seed=5, Wear=1.0)
    paint("MI_GlazeTeal", 4, (0.16, 0.50, 0.52), (0.1, 0.35, 0.38))
    paint("MI_GlazeBlue", 4, (0.24, 0.40, 0.66), (0.15, 0.28, 0.5))
    paint("MI_WoodBox", 3, (0.62, 0.42, 0.26), (0.46, 0.30, 0.18), Seed=2)
    paint("MI_WoodDark", 3, (0.40, 0.28, 0.20), (0.28, 0.2, 0.14), Seed=4)
    paint("MI_Bark", 0, (0.44, 0.36, 0.29), (0.28, 0.22, 0.17), Seed=6, Wear=1.0)
    paint("MI_BarkLight", 3, (0.58, 0.52, 0.44), (0.42, 0.36, 0.30), Seed=8, Alt=1.0)
    paint("MI_StoneWarm", 1, (0.84, 0.76, 0.62), (0.66, 0.58, 0.46), Seed=1)
    paint("MI_StemGreen", 0, (0.34, 0.56, 0.26), (0.26, 0.44, 0.2), Seed=11)
    paint("MI_Soil", 0, (0.30, 0.22, 0.16), (0.22, 0.16, 0.12), Seed=9)
    paint("MI_Fruit", 7, (0.98, 0.84, 0.22), (0.9, 0.7, 0.1))
    # ---- skyline
    F = "M_Far"
    def far(name, st, c1, c2=(0.9, 0.8, 0.7), c3=(0.2, 0.5, 0.55), c4=(0.7, 0.4, 0.3), **sc):
        d = dict(Style=st); d.update(sc)
        mi(name, F, d, dict(C1=c1, C2=c2, C3=c3, C4=c4))
    pal = [((0.95, 0.86, 0.70), (0.92, 0.78, 0.62), (0.18, 0.50, 0.54)), ((0.93, 0.78, 0.60), (0.88, 0.68, 0.52), (0.30, 0.40, 0.30)),
           ((0.97, 0.94, 0.86), (0.92, 0.87, 0.77), (0.32, 0.52, 0.42)), ((0.92, 0.80, 0.62), (0.86, 0.66, 0.50), (0.22, 0.42, 0.52))]
    for i, (a, b, s_) in enumerate(pal):
        far("MI_FarHouse%d" % i, 0, a, b, s_, (0.78, 0.55, 0.38))
    far("MI_FarStone", 1, (0.86, 0.80, 0.68), (0.80, 0.74, 0.62))
    far("MI_FarDome", 1, (0.20, 0.55, 0.58), (0.20, 0.55, 0.58))
    far("MI_FarRoofRed", 1, (0.72, 0.40, 0.28), (0.72, 0.40, 0.28))
    far("MI_FarHill", 2, (1, 1, 1))
    far("MI_FarSea", 3, (0.16, 0.52, 0.72), (0.52, 0.76, 0.88), HazeAmt=0.5)
    far("MI_FarGlass", 1, (0.14, 0.20, 0.30), (0.14, 0.20, 0.30))
    far("MI_FarSail", 1, (0.97, 0.95, 0.9), (0.97, 0.95, 0.9))
    far("MI_FarSailTeal", 1, (0.9, 0.7, 0.4), (0.9, 0.7, 0.4))
    far("MI_FarWall", 1, (0.88, 0.80, 0.66), (0.88, 0.80, 0.66))
    far("MI_FarGround", 1, (0.78, 0.70, 0.56), (0.7, 0.6, 0.48))
    # ---- life
    mi("MI_Mote", "M_Mote", dict(Style=0, Alpha=0.85), dict(C1=(1.0, 0.62, 0.20)))
    mi("MI_Smoke", "M_Mote", dict(Style=1, Alpha=0.45, Fade=1.0, Rise=2500.0), dict(C1=(0.16, 0.18, 0.28), C2=(0.09, 0.10, 0.18)))
    mi("MI_Bird", "M_Bird", dict(Style=0), dict(C1=(0.02, 0.02, 0.05)))
    mi("MI_LeafDrift", "M_Bird", dict(Style=1), dict(C1=(0.78, 0.60, 0.26)))
    print("OK: instances")

fn = make_ambient_function()
for f in (lambda: make_leaf(fn), lambda: make_cloth(fn), make_far, make_mote, make_bird):
    try:
        f()
    except Exception as e:
        import traceback
        print("PY: ERROR material: " + str(e)); traceback.print_exc()
try:
    make_instances()
except Exception as e:
    import traceback
    print("PY: ERROR instances: " + str(e)); traceback.print_exc()
for n in ("M_Leaf", "M_Cloth", "M_Far", "M_Mote", "M_Bird"):
    try:
        m = unreal.load_asset(PATH + "/" + n)
        lib.recompile_material(m)
        print("PY: ERREXPR " + n + " " + str(lib.get_material_error_expressions(m)))
    except Exception as e:
        print("PY: recompile failed " + n + " " + str(e))
