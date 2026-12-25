# Run: UnrealEditor-Cmd.exe Overprint.uproject -run=pythonscript -script=Scripts/make_materials.py -AllowCommandletRendering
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

def vparam(mat, name, default, x, y):
    e = lib.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", unreal.LinearColor(*default))
    return e

def sparam(mat, name, default, x, y):
    e = lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", default)
    return e


# ---------------------------------------------------------------- shared: irradiance from the OPLight volume -> Scripts/mat_light.py
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mat_light
mat_light.ensure_assets()

# ---------------------------------------------------------------- M_Flat (unlit, used by grenades, bomb, tracers, UI props)
FLAT = """
float3 N = normalize(Normal);
float3 A = abs(N);
float shade = 1.0;
if (A.z >= A.x && A.z >= A.y) { shade = (N.z > 0.0) ? 1.0 : 0.6; }
else if (A.x >= A.y) { shade = 0.86; }
else { shade = 0.72; }
float2 uv = ((A.z > 0.7) ? WorldPos.xy : ((A.x > A.y) ? WorldPos.yz : WorldPos.xz)) / 20.0;
float aa = max(length(ddx(uv)), length(ddy(uv)));
float d = length(frac(uv) - 0.5);
float dots = lerp(0.93, 1.0, smoothstep(0.22 - aa, 0.22 + aa, d));
dots = lerp(dots, 0.99, saturate(aa * 3.0));
if (Detail < 0.25) return Color;
return Color * shade * ((Detail > 0.75) ? dots : 1.0);
"""

def make_flat():
    mat, full = get_mat("M_Flat")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    color = vparam(mat, "Color", (0.8, 0.8, 0.8, 1.0), -800, 0)
    normal = lib.create_material_expression(mat, unreal.MaterialExpressionPixelNormalWS, -800, 200)
    wpos = lib.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -800, 400)
    c = custom(mat, FLAT, ("Normal", "WorldPos", "Color", "Detail"), unreal.CustomMaterialOutputType.CMOT_FLOAT3, -400, 150)
    lib.connect_material_expressions(normal, "", c, "Normal")
    lib.connect_material_expressions(wpos, "", c, "WorldPos")
    lib.connect_material_expressions(color, "", c, "Color")
    lib.connect_material_expressions(color, "A", c, "Detail")
    lib.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    unreal.EditorAssetLibrary.save_asset(full)
    print("OK: " + full)

# ---------------------------------------------------------------- M_Paint (stylised lit master)
PAINT = r"""
#define H2(p) frac(sin(dot((p), float2(127.1, 311.7))) * 43758.5453)
#define NB(p) Texture2DSampleBias(NBank, NBankSampler, (p) * (1.0 / 64.0), -1.0)
#define VN(p) (NB(p).r)
#define CTR(x) (saturate(((x) - 0.5) * 2.6 + 0.5))
float nl = dot(N, N);
N = (nl > 1e-6) ? N * rsqrt(nl) : float3(0.0, 0.0, 1.0);
float3 A = abs(N);
bool bTop = A.z > 0.7;
float2 q = bTop ? P.xy : ((A.x > A.y) ? float2(P.y, P.z) : float2(P.x, P.z));
float aa = max(0.05, max(length(ddx(P)), length(ddy(P))));
float zz = P.z;
float vert = bTop ? 0.0 : 1.0;
float sd = Seed * 13.7;
float3 q3 = (50.0 - abs(LP)) * S;
float edgeD = max(min(q3.x, min(q3.y, q3.z)), max(min(q3.x, q3.y), min(max(q3.x, q3.y), q3.z)));
float edgeHL = (1.0 - smoothstep(0.0, 5.0 + aa, edgeD)) * EdgeAmt;
float3 col = C1;
float rough = 0.88;
float ao = 1.0;
int st = (int)(Style + 0.5);

if (st == 0) {
  // plaster, all in world space: soft brush variation (2-6 m), sun-bleached top, dark greenish painted base band,
  // then (Detail > 0): rain streaks, patches with bare brick, hairline cracks, repaired areas, trowel marks, edge chips
  float3 cen = P - LP * S;
  float hs = H2(floor(cen.xy / 25.0) + floor(cen.z / 25.0) * 0.37);
  float f1 = saturate(1.0 - aa * 2.5 / 260.0), f2 = saturate(1.0 - aa * 2.5 / 60.0), f3 = saturate(1.0 - aa * 2.5 / 18.0);
  float4 nL = NB(q * float2(1.0 / 420.0, 1.0 / 170.0) + sd);
  float n1 = lerp(0.5, CTR(nL.g), f1);
  float nh = lerp(0.5, CTR(nL.b), f1);
  float n2 = lerp(0.5, NB(q * float2(1.0 / 64.0, 1.0 / 16.0) + sd + 9.0).r, f2);
  float n3 = lerp(0.5, NB(q * float2(1.0 / 18.0, 1.0 / 5.0) + sd + 3.0).r, f3);
  col = C1 * (0.78 + 0.44 * n1) * (0.90 + 0.20 * CTR(NB(q * float2(1.0 / 95.0, 1.0 / 70.0) + sd + 13.0).g)) * (0.965 + 0.07 * NB(q * (1.0 / 38.0) + sd + 31.0).b) * (0.95 + 0.07 * n2) * (0.97 + 0.05 * n3);
  col *= lerp(float3(1.04, 1.0, 0.94), float3(0.97, 1.0, 1.0), nh);      // warm <-> green drift, never violet
  col *= lerp(float3(1.02, 1.0, 0.96), float3(0.97, 1.01, 0.98), hs) * (0.97 + 0.06 * frac(hs * 7.3));
  float topB = vert * smoothstep(250.0, 520.0, zz);
  col = lerp(col, col * float3(1.05, 1.05, 1.03) + 0.025, topB * (0.6 + 0.4 * n1));
  float edgeW = NB(float2(q.x / 55.0, 0.37) + sd).g;
  float edgeZ = 55.0 + 70.0 * CTR(nL.a) + (edgeW - 0.5) * 34.0;
  float bandM = vert * (1.0 - smoothstep(edgeZ - 2.0 - aa * 0.5, edgeZ + 2.0 + aa * 0.5, zz));
  float lip = vert * smoothstep(edgeZ, edgeZ + 1.5, zz) * (1.0 - smoothstep(edgeZ + 1.5, edgeZ + 5.0, zz)) * 0.07;
  col *= lerp(float3(1, 1, 1), float3(0.87, 0.84, 0.78), bandM * (0.75 + 0.25 * n1));
  col *= 1.0 + lip * saturate(1.0 - aa / 8.0);
  float low = vert * (1.0 - smoothstep(30.0, 150.0, zz));
  if (Detail > 0.5) {
    float g = saturate(1.0 - aa / 22.0);
    float sN = NB(float2(q.x / 13.0, zz / 300.0) + sd).g * 0.6 + NB(float2(q.x / 5.5, zz / 110.0) + sd + 4.0).a * 0.4;
    float streak = smoothstep(0.50, 0.62, sN) * smoothstep(180.0, 330.0, zz) * vert * g;
    col *= lerp(float3(1, 1, 1), float3(0.88, 0.86, 0.82), streak * 0.8);
    float2 hq = float2(q.x, zz);
    float2 cid = float2(floor(q.x / 300.0 + 0.0), 0.0);
    float h1 = H2(cid + 3.7), h2 = H2(cid + 11.3), h3 = H2(cid + 19.9), h4 = H2(cid + 27.1);
    float wallClean = step(0.30, H2(float2(floor(cid.x / 3.0) + 41.3, floor(hs * 7.0) + 5.1)));   // about a third of the stretches (9 m) stay clean, by place and not by house colour
    float has = step(0.28, h1) * wallClean;
    float2 pc = float2((cid.x + 0.25 + 0.5 * h2) * 300.0, (h4 < 0.5) ? 20.0 + 25.0 * h3 : 270.0 + 40.0 * h3);   // near the ground or high up, never at eye level
    float2 pr = (h4 < 0.5) ? float2(80.0 + 40.0 * h3, 35.0 + 25.0 * h2) : float2(60.0 + 40.0 * h3, 40.0 + 30.0 * h2);
    float2 pw = float2(NB(hq * (1.0 / 31.0) + 5.0).a, NB(hq * (1.0 / 13.0) + 9.0).g);
    float vv = 1.0 - length((hq - pc) / pr) + 0.50 * (pw.x - 0.5) + 0.20 * (pw.y - 0.5);
    float2 hqU = hq + float2(0.0, 4.0);
    float vvU = 1.0 - length((hqU - pc) / pr) + 0.50 * (NB(hqU * (1.0 / 31.0) + 5.0).a - 0.5) + 0.20 * (pw.y - 0.5);
    float gate = vert * has;
    float hole = smoothstep(0.02, 0.06, vv) * gate;
    float holeUp = smoothstep(0.02, 0.06, vvU) * gate;
    float rim = smoothstep(-0.03, 0.02, vv) * (1.0 - smoothstep(0.02, 0.06, vv)) * gate;
    float chipsN = smoothstep(0.58, 0.70, NB(hq * (1.0 / 5.5) + 2.0).r) * smoothstep(-0.55, -0.05, vv) * (1.0 - hole) * gate;   // small chips only around the big areas
    float2 bq = hq / float2(12.0, 5.5); bq.x += floor(bq.y) * 0.5;
    float2 bid = floor(bq); float2 bf = frac(bq);
    float bmd = min(min(bf.x, 1.0 - bf.x) * 12.0, min(bf.y, 1.0 - bf.y) * 5.5);
    float mortar = 1.0 - smoothstep(0.45, 0.95 + aa * 0.7, bmd);
    float3 bc = lerp(float3(0.50, 0.29, 0.20), float3(0.56, 0.35, 0.25), hs);
    float3 inner = lerp(bc * (0.80 + 0.40 * H2(bid + sd)), float3(0.64, 0.57, 0.46), mortar * 0.85);
    inner = lerp(bc * 0.97, inner, g);
    inner *= (0.62 + 0.38 * smoothstep(0.06, 0.25, vv)) * (1.0 - 0.45 * (1.0 - holeUp));
    col = lerp(col, inner, hole);
    col = lerp(col, bc * 1.05, chipsN * 0.8 * g);
    col *= 1.0 + 0.10 * rim * g;
    float cw = NB(q * (1.0 / 70.0) + sd + 1.7).r;
    float cg = smoothstep(0.50, 0.60, NB(q * (1.0 / 230.0) + sd + 8.0).b);
    float crack = (1.0 - smoothstep(0.0, 0.003 + aa * 0.0008, abs(cw - 0.5))) * cg * vert * g * (1.0 - hole);
    col *= 1.0 - 0.35 * crack;
    float rp = NB(q * float2(1.0 / 130.0, 1.0 / 90.0) + sd + 12.0).a;
    float rg = smoothstep(0.50, 0.60, NB(q * (1.0 / 330.0) + sd + 20.0).g);
    float rep = smoothstep(0.47, 0.56, rp) * rg * vert * (1.0 - hole);
    float rh = H2(floor(q / 130.0) + sd);
    col = lerp(col, col * lerp(float3(0.90, 0.94, 0.92), float3(1.08, 1.07, 1.0), step(0.5, rh)), rep * 0.85);
    float gcl = saturate(1.0 - aa / 3.0);
    float u1 = q.x * 0.819 + q.y * 0.574, v1 = -q.x * 0.574 + q.y * 0.819;
    col *= 1.0 + 0.07 * (NB(float2(u1 / 14.0, v1 / 2.2) + sd).g - 0.5) * gcl;
    float chip = smoothstep(0.74, 0.82, NB(q / 3.0 + sd + 6.0).r) * (1.0 - smoothstep(0.0, 8.0 + aa, edgeD)) * gcl * (1.0 - hole);
    col = lerp(col, float3(0.80, 0.76, 0.68), chip * 0.6);
  }
  ao = lerp(1.0, lerp(0.55, 1.0, smoothstep(0.0, 160.0, zz)), vert);
  rough = 0.9;
}
else if (st == 1) {
  // painted stone bricks / blocks
  float2 b = float2(q.x / 50.0, q.y / 25.0);
  float row = floor(b.y);
  b.x += fmod(row, 2.0) * 0.5;
  float2 id = floor(b);
  float2 f = frac(b);
  float bt = H2(id + sd);
  col = lerp(C1, C2, bt * bt) * (0.86 + 0.28 * H2(id * 1.7 + 3.0));
  float d = min(min(f.x, 1.0 - f.x) * 50.0, min(f.y, 1.0 - f.y) * 25.0);
  float mw = 1.7;
  float mortar = 1.0 - smoothstep(mw - aa * 0.5, mw + aa + 0.6, d);
  float bevT = smoothstep(0.78, 0.97, f.y) * 0.16;
  float bevB = (1.0 - smoothstep(0.03, 0.22, f.y)) * 0.18;
  float fadeB = saturate(1.0 - aa / 10.0);
  col *= 1.0 + (bevT - bevB) * fadeB;
  float grain = lerp(0.5, VN(q / 6.0 + id * 3.0), saturate(1.0 - aa / 2.0));
  col *= 0.95 + 0.1 * grain;
  col = lerp(col, C1 * 0.35, mortar * lerp(0.9, 0.5, saturate(aa / 8.0)));
  {
    float4 nS = NB(q * float2(1.0 / 380.0, 1.0 / 200.0) + sd + 30.0);
    col *= 0.84 + 0.32 * lerp(0.5, CTR(nS.g), saturate(1.0 - aa * 2.5 / 240.0));
    float damp = vert * (1.0 - smoothstep(20.0, 40.0 + 70.0 * nS.a, zz));   // damp, slightly green base (stone keeps its own colour)
    col *= lerp(float3(1, 1, 1), float3(0.86, 0.84, 0.79), damp * 0.7);
    col = lerp(col, col * float3(1.05, 1.05, 1.02) + 0.02, vert * smoothstep(250.0, 520.0, zz) * 0.5);
    if (Detail > 0.5) {
      float sN = NB(float2(q.x / 15.0, zz / 260.0) + sd).g;
      col *= lerp(1.0, 0.88, smoothstep(0.52, 0.66, sN) * smoothstep(200.0, 320.0, zz) * vert * saturate(1.0 - aa / 22.0));
      float chip = smoothstep(0.72, 0.80, NB(q / 3.5 + id * 5.0).r) * (1.0 - smoothstep(0.0, 4.0 + aa, d)) * saturate(1.0 - aa / 3.0);
      col = lerp(col, C2 * 1.1, chip * 0.45);
    }
  }
  ao = lerp(1.0, lerp(0.7, 1.0, smoothstep(0.0, 120.0, zz)), vert);
  rough = 0.92;
}
else if (st == 2) {
  // floor tiles: per-tile value+hue, walking lines in lanes, dirt along walls, cracked / sunken tiles
  float ts = 50.0 * Scale;
  float2 id = floor(q / ts);
  float2 f = frac(q / ts);
  float chk = fmod(abs(id.x + id.y), 2.0);
  float h = H2(id + sd);
  float h2 = H2(id * 1.7 + sd + 4.0);
  col = lerp(C1, C2, chk * 0.85 + (h - 0.5) * 0.35) * (0.80 + 0.40 * H2(id * 2.3 + 5.0));
  col *= lerp(float3(1.05, 1.0, 0.92), float3(0.95, 1.01, 0.98), h2);
  float d = min(min(f.x, 1.0 - f.x), min(f.y, 1.0 - f.y)) * ts;
  float gw = 0.9;
  float groutM = 1.0 - smoothstep(gw - aa * 0.5, gw + aa + 0.5, d);
  float bev = (1.0 - smoothstep(0.0, 4.0 + aa, d)) * 0.07;
  col *= 1.0 + bev * saturate(1.0 - aa / 6.0);
  float dirt = lerp(0.5, VN(q / 90.0 + sd), saturate(1.0 - aa / 40.0)) * 0.6 + lerp(0.5, VN(q / 22.0 + sd), saturate(1.0 - aa / 9.0)) * 0.4;
  col *= 0.88 + 0.22 * dirt;
  {
    float fl = saturate(1.0 - aa * 2.5 / 300.0);
    float4 nF = NB(q * (1.0 / 330.0) + sd + 3.0);
    col *= 0.82 + 0.36 * lerp(0.5, CTR(nF.g), fl);
    col = lerp(col, col * float3(0.76, 0.73, 0.64), smoothstep(0.55, 0.80, lerp(0.0, CTR(nF.a), fl)) * 0.7);                  // dirty areas
    float trail = 1.0 - smoothstep(0.0, 0.07, abs(NB(q * float2(1.0 / 300.0, 1.0 / 220.0) + sd + 8.0).r - 0.5));              // worn lighter walking trails
    col = lerp(col, col * 1.16 + 0.03, trail * fl * 0.8);
  }
  float de = min(q3.x, q3.y);
  float lw = min(S.x, S.y) * 50.0;
  float lane = (lw < 450.0) ? smoothstep(0.30, 0.80, de / max(lw, 1.0)) : 0.0;
  col = lerp(col, col * 1.16 + 0.03, lane * (0.55 + 0.40 * lerp(0.5, NB(q * (1.0 / 60.0) + sd).g, saturate(1.0 - aa / 20.0))));
  float2 tuv = (P.xy + float2(5600.0, 5000.0)) / float2(11200.0, 10000.0);   // the whole 112 x 100 m map
  float wallAO = Texture2DSample(AOTex, AOTexSampler, tuv).r;
  col = lerp(col, col * float3(0.76, 0.73, 0.62), (1.0 - wallAO) * 0.85);
  if (Detail > 0.5) {
    float g = saturate(1.0 - aa / 14.0);
    float ch = H2(id * 3.1 + sd + 9.0);
    float sunk = step(0.91, ch);
    float crk = step(0.86, ch) * (1.0 - sunk);
    float cl = abs(dot(f - 0.5, float2(0.62, -0.78)) + (h2 - 0.5) * 0.4) * ts;
    col *= 1.0 - 0.60 * (1.0 - smoothstep(0.35, 0.95 + aa * 0.6, cl)) * crk * g;
    col *= 1.0 - sunk * (0.12 + 0.16 * (1.0 - smoothstep(0.0, 6.0 + aa, d))) * g;
    float chip = smoothstep(0.74, 0.82, NB(q / 3.0 + sd + 2.0).r) * (1.0 - smoothstep(0.0, 3.0 + aa, d)) * saturate(1.0 - aa / 3.0);
    col = lerp(col, col * 1.18 + 0.03, chip * 0.6);
  }
  col = lerp(col, col * 0.45, groutM * saturate(1.0 - aa / 14.0 + 0.35));
  ao = lerp(0.50, 1.0, wallAO);
  rough = 0.85;
}
else if (st == 3) {
  // wood planks
  float pw = 14.0;
  float u = (Alt > 0.5) ? q.y : q.x;
  float v = (Alt > 0.5) ? q.x : q.y;
  if (bTop) { u = P.y; v = P.x; }
  float pid = floor(u / pw);
  float pf = frac(u / pw);
  float tone = H2(float2(pid, sd));
  float grain = lerp(0.5, VN(float2(u * 0.7 + pid * 7.0, v * 0.04 + sd)), saturate(1.0 - aa / 6.0)) * 0.6
              + lerp(0.5, VN(float2(u * 2.6 + pid * 3.0, v * 0.16)), saturate(1.0 - aa / 2.0)) * 0.4;
  col = lerp(C1, C2, tone * 0.5) * (0.82 + 0.34 * grain);
  float gap = 1.0 - smoothstep(0.45 - aa * 0.3, 0.45 + aa + 0.3, min(pf, 1.0 - pf) * pw);
  col = lerp(col, C1 * 0.3, gap * saturate(1.0 - aa / 10.0 + 0.3));
  // butt joints
  float jv = floor(v / 90.0 + tone * 7.0);
  float jf = frac(v / 90.0 + tone * 7.0) * 90.0;
  col = lerp(col, C1 * 0.4, (1.0 - smoothstep(0.4, 0.6 + aa, jf)) * 0.6 * saturate(1.0 - aa / 8.0));
  ao = lerp(1.0, lerp(0.62, 1.0, smoothstep(0.0, 100.0, zz)), vert);
  rough = 0.8;
}
else if (st == 4) {
  // painted metal
  float s1 = lerp(0.5, VN(q * float2(0.5, 0.012) + sd), saturate(1.0 - aa / 4.0));
  col = C1 * (0.9 + 0.2 * s1);
  rough = 0.48;
  ao = lerp(1.0, lerp(0.7, 1.0, smoothstep(0.0, 100.0, zz)), vert);
}
else if (st == 5) {
  if (Alt < 0.5) {
    // awning / fabric stripes
    float sw = 24.0;
    float sid = floor(q.x / sw);
    float sf = frac(q.x / sw);
    float t = fmod(abs(sid), 2.0);
    col = lerp(C1, C2, t);
    float fold = 1.0 - 0.10 * smoothstep(0.0, 0.5, abs(sf - 0.5) * 2.0) * saturate(1.0 - aa / 6.0);
    col *= fold * (0.96 + 0.06 * lerp(0.5, VN(q / 3.0 + sd), saturate(1.0 - aa / 1.5)));
    rough = 0.95;
  } else {
    // roof tiles
    float rh = 14.0, rw = 16.0;
    float2 b = float2(q.x / rw + fmod(floor(q.y / rh), 2.0) * 0.5, q.y / rh);
    float2 id = floor(b); float2 f = frac(b);
    col = lerp(C1, C2, H2(id + sd) * 0.8) * (0.9 + 0.2 * H2(id * 1.3));
    col *= 1.0 - 0.22 * smoothstep(0.55, 1.0, 1.0 - f.y) * saturate(1.0 - aa / 6.0);
    col *= 1.0 - 0.25 * (1.0 - smoothstep(0.0, 0.1, min(f.x, 1.0 - f.x))) * saturate(1.0 - aa / 6.0);
    rough = 0.8;
  }
  ao = lerp(1.0, lerp(0.7, 1.0, smoothstep(0.0, 100.0, zz)), vert);
}
else if (st == 6) {
  // breakable: soft ochre painted planks (25 cm, matching the blocks) with a batten every metre; cut faces show raw wood
  float3 ext = 100.0 * S;
  float mn = min(ext.x, min(ext.y, ext.z));
  float md = max(min(ext.x, ext.y), min(max(ext.x, ext.y), ext.z));
  int fa = (q3.x <= q3.y && q3.x <= q3.z) ? 0 : ((q3.y <= q3.z) ? 1 : 2);
  float faceExt = (fa == 0) ? ext.x : ((fa == 1) ? ext.y : ext.z);
  bool thin = mn < 0.6 * md;
  bool raw = thin && (faceExt > mn * 1.5);
  float pu = bTop ? P.x : q.x;
  float pid = floor(pu / 25.0);
  float pf = frac(pu / 25.0);
  float h = H2(float2(pid, sd));
  float grain = lerp(0.5, VN(float2(q.x * 0.9 + pid * 5.0, q.y * 0.05 + sd)), saturate(1.0 - aa / 6.0));
  float gap = 1.0 - smoothstep(0.5, 0.5 + aa + 0.4, min(pf, 1.0 - pf) * 25.0);
  if (raw) {
    col = C2 * (0.88 + 0.22 * grain) * (0.95 + 0.08 * h);
  } else {
    col = C1 * (0.93 + 0.1 * h) * (0.96 + 0.08 * grain);
    float bd = abs(frac(q.y / 100.0 + 0.5) - 0.5) * 100.0;
    float batten = 1.0 - smoothstep(5.0, 5.0 + aa + 1.0, bd);
    col = lerp(col, C1 * 0.78, batten * 0.8);
    float chip = smoothstep(0.80, 0.84, lerp(0.5, VN(q / 9.0 + sd), saturate(1.0 - aa / 3.0)));
    col = lerp(col, C2, chip * 0.35);
  }
  col = lerp(col, col * 0.45, gap * saturate(1.0 - aa / 14.0 + 0.3));
  ao = lerp(1.0, lerp(0.75, 1.0, smoothstep(0.0, 100.0, zz)), vert);
  rough = 0.8;
}
else if (st == 7) {
  // flat painted sign
  col = C1 * (0.96 + 0.08 * lerp(0.5, VN(q / 25.0 + sd), saturate(1.0 - aa / 10.0)));
  rough = 0.7;
}
else {
  // glass / dark window: gradient with a sun streak
  float g = saturate((zz - 230.0) / 150.0);
  col = lerp(C1, C2, g);
  float st2 = smoothstep(0.0, 0.25, 1.0 - abs(frac((q.x + q.y) / 60.0) - 0.5) * 2.0) * 0.12;
  col += st2;
  rough = 0.2;
}
col *= 1.0 + 0.16 * edgeHL;
col *= ao;
col = max(col, 0.0);
if (!all(isfinite(col))) col = C1;
return float4(col, clamp(rough, 0.05, 1.0));
"""

def make_paint(name="M_Paint", hemi=False, style_n=None):
    mat, full = get_mat(name)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("two_sided", False)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    wpos = lib.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1400, 0)
    vn = lib.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -1400, 100)
    lp = lib.create_material_expression(mat, unreal.MaterialExpressionTransformPosition, -1400, 200)
    lp.set_editor_property("transform_source_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    lp.set_editor_property("transform_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_INSTANCE)
    lib.connect_material_expressions(wpos, "", lp, "")
    scl = []
    for i, v in enumerate(((1, 0, 0), (0, 1, 0), (0, 0, 1))):
        k = lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -1600, 300 + i * 100)
        k.set_editor_property("constant", unreal.LinearColor(v[0], v[1], v[2], 0))
        t = lib.create_material_expression(mat, unreal.MaterialExpressionTransform, -1400, 300 + i * 100)
        t.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_INSTANCE)
        t.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        lib.connect_material_expressions(k, "", t, "")
        scl.append((t, None))
    # build scale vector with Append
    sc_nodes = []
    for (t, l) in scl:
        sc_nodes.append(t)
    c1 = vparam(mat, "C1", (0.8, 0.7, 0.55, 1), -1400, 700)
    c2 = vparam(mat, "C2", (0.5, 0.35, 0.25, 1), -1400, 800)
    style = sparam(mat, "Style", 0.0, -1400, 900)
    seed = sparam(mat, "Seed", 0.0, -1400, 950)
    wear = sparam(mat, "Wear", 1.0, -1400, 1000)
    scale = sparam(mat, "Scale", 1.0, -1400, 1050)
    alt = sparam(mat, "Alt", 0.0, -1400, 1100)
    edge = sparam(mat, "EdgeAmt", 1.0, -1400, 1150)
    emis = sparam(mat, "Emis", 0.0, -1400, 1200)
    detail = sparam(mat, "Detail", 1.0, -1400, 1250)
    tex = lib.create_material_expression(mat, unreal.MaterialExpressionTextureObjectParameter, -1400, 1300)
    tex.set_editor_property("parameter_name", "AOTex")
    tex.set_editor_property("texture", unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture"))

    # scale: length of instance axes in world
    def length_of(t, y):
        # |v| via dot with itself and sqrt
        d = lib.create_material_expression(mat, unreal.MaterialExpressionDotProduct, -1100, y)
        lib.connect_material_expressions(t, "", d, "A"); lib.connect_material_expressions(t, "", d, "B")
        r = lib.create_material_expression(mat, unreal.MaterialExpressionSquareRoot, -950, y)
        lib.connect_material_expressions(d, "", r, "")
        return d, r
    names = ["P", "N", "LP", "SX", "SY", "SZ", "C1", "C2"] + ([] if style_n is not None else ["Style"]) + ["Seed", "Wear", "Scale", "Alt", "EdgeAmt", "Detail", "AOTex", "NBank"]
    code = "float3 S = float3(SX, SY, SZ);\n" + (PAINT if style_n is None else PAINT.replace("int st = (int)(Style + 0.5);", "int st = %d;" % style_n))
    c = custom(mat, code, names, unreal.CustomMaterialOutputType.CMOT_FLOAT4, -300, 300)
    lib.connect_material_expressions(wpos, "", c, "P")
    lib.connect_material_expressions(vn, "", c, "N")
    lib.connect_material_expressions(lp, "", c, "LP")
    for i, nm in enumerate(("SX", "SY", "SZ")):
        t = sc_nodes[i]
        d, r = length_of(t, 300 + i * 100)
        lib.connect_material_expressions(r, "", c, nm)
    nbk = lib.create_material_expression(mat, unreal.MaterialExpressionTextureObject, -1600, 1500)
    nbk.set_editor_property("texture", unreal.EditorAssetLibrary.load_asset("/Game/Kit/Textures/T_KitNoiseBank"))
    for nm, e in (("NBank", nbk),) + (("C1", c1), ("C2", c2)) + ((("Style", style),) if style_n is None else ()) + (("Seed", seed), ("Wear", wear), ("Scale", scale), ("Alt", alt), ("EdgeAmt", edge), ("Detail", detail), ("AOTex", tex)):
        lib.connect_material_expressions(e, "", c, nm)
    mrgb = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -100, 250)
    mrgb.set_editor_property("r", True); mrgb.set_editor_property("g", True); mrgb.set_editor_property("b", True); mrgb.set_editor_property("a", False)
    lib.connect_material_expressions(c, "", mrgb, "")
    ma = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -100, 400)
    ma.set_editor_property("r", False); ma.set_editor_property("g", False); ma.set_editor_property("b", False); ma.set_editor_property("a", True)
    lib.connect_material_expressions(c, "", ma, "")
    lib.connect_material_property(mrgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(ma, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mul = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -100, 600)
    lib.connect_material_expressions(c1, "", mul, "A"); lib.connect_material_expressions(emis, "", mul, "B")
    # cheap hemisphere ambient: base colour * (ground..sky by normal.z), so shadows stay readable and cool
    nz = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -1200, 100)
    nz.set_editor_property("r", False); nz.set_editor_property("g", False); nz.set_editor_property("b", True); nz.set_editor_property("a", False)
    lib.connect_material_expressions(vn, "", nz, "")
    half = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -1200, 160); half.set_editor_property("r", 0.5)
    m1 = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -1100, 120)
    lib.connect_material_expressions(nz, "", m1, "A"); lib.connect_material_expressions(half, "", m1, "B")
    a1 = lib.create_material_expression(mat, unreal.MaterialExpressionAdd, -1000, 120)
    lib.connect_material_expressions(m1, "", a1, "A"); lib.connect_material_expressions(half, "", a1, "B")
    gcol = lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -1000, 200); gcol.set_editor_property("constant", unreal.LinearColor(0.11, 0.08, 0.09, 0))
    scol = lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -1000, 260); scol.set_editor_property("constant", unreal.LinearColor(0.10, 0.13, 0.30, 0))
    lp2 = lib.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -850, 200)
    lib.connect_material_expressions(gcol, "", lp2, "A"); lib.connect_material_expressions(scol, "", lp2, "B"); lib.connect_material_expressions(a1, "", lp2, "Alpha")
    if hemi:
        # A/B baseline only (M_PaintHemi): the old constant hemisphere ambient
        gcol = lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -1000, 200); gcol.set_editor_property("constant", unreal.LinearColor(0.11, 0.08, 0.09, 0))
        scol = lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -1000, 260); scol.set_editor_property("constant", unreal.LinearColor(0.10, 0.13, 0.30, 0))
        lp2 = lib.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -850, 200)
        lib.connect_material_expressions(gcol, "", lp2, "A"); lib.connect_material_expressions(scol, "", lp2, "B"); lib.connect_material_expressions(a1, "", lp2, "Alpha")
        amb = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -700, 220)
        lib.connect_material_expressions(mrgb, "", amb, "A"); lib.connect_material_expressions(lp2, "", amb, "B")
    else:
        # the look of the kit (night mood, contact shade) for everything still painted with M_Paint: pots, bark, soil, boxes, wall shards
        moo = mat_light.mood_color(mat, mrgb, vn, wpos, 0.88, -2200, 1500)
        amb = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -640, 1500)
        lib.connect_material_expressions(moo, "", amb, "A"); lib.connect_material_expressions(mat_light.contact(mat, wpos, vn, -2200, 3000), "", amb, "B")
    tot = lib.create_material_expression(mat, unreal.MaterialExpressionAdd, -500, 600)
    lib.connect_material_expressions(amb, "", tot, "A"); lib.connect_material_expressions(mul, "", tot, "B")
    lib.connect_material_property(tot, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    spec = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -100, 700)
    spec.set_editor_property("r", 0.25)
    lib.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    unreal.EditorAssetLibrary.save_asset(full)
    print("OK: " + full)

# ---------------------------------------------------------------- M_Sky
SKY = r"""
#define H2(p) frac(sin(dot((p), float2(127.1, 311.7))) * 43758.5453)
#define VN(p) lerp(lerp(H2(floor((p))), H2(floor((p)) + float2(1,0)), smoothstep(0,1,frac((p)).x)), lerp(H2(floor((p)) + float2(0,1)), H2(floor((p)) + float2(1,1)), smoothstep(0,1,frac((p)).x)), smoothstep(0,1,frac((p)).y))
#define FBM(p) (VN(p) * 0.55 + VN((p) * 2.1 + 7.0) * 0.30 + VN((p) * 4.3 + 3.0) * 0.15)
float3 d = normalize(-V);
float h = d.z; float ew = fwidth(d.z);
// deep blue night: a faint warm haze of the town at the horizon, dark zenith
float3 col = lerp(float3(0.085, 0.085, 0.19), float3(0.034, 0.050, 0.155), smoothstep(0.0, 0.22, h));
col = lerp(col, float3(0.0060, 0.0110, 0.052), smoothstep(0.16, 0.80, h));
col += float3(0.10, 0.045, 0.012) * (1.0 - smoothstep(0.0, 0.10, abs(h)));
float3 md = normalize(SunDir);
float m = dot(d, md);
float ang = acos(clamp(m, -1.0, 1.0));
// stars
float3 sp = d * 280.0; float3 ic = floor(sp);
float hh = frac(sin(dot(ic, float3(12.9898, 78.233, 37.719))) * 43758.5453);
float st = step(0.993, hh) * (1.0 - smoothstep(0.12, 0.40, length(frac(sp) - 0.5)));
col += st * smoothstep(0.10, 0.35, h) * (0.15 + 0.55 * frac(hh * 91.0)) * float3(0.8, 0.9, 1.15) * smoothstep(0.12, 0.35, ang);
// the great moon
float aaa = max(fwidth(ang), 1e-4);
const float R = 0.062;
float disc = 1.0 - smoothstep(R - aaa, R + aaa, ang);
float3 t1 = normalize(cross(md, float3(0, 0, 1))), t2 = cross(t1, md);
float2 mp = float2(dot(d, t1), dot(d, t2)) / R;
float crat = FBM(mp * 2.3 + 4.0), fine = VN(mp * 9.0 + 2.0);
float3 moon = float3(0.78, 0.82, 0.90) * (0.62 + 0.55 * smoothstep(0.34, 0.66, crat)) * (0.92 + 0.16 * fine) * (1.0 - 0.35 * pow(saturate(length(mp)), 4.0));
col = lerp(col, moon * 1.25, disc);
col += (float3(0.16, 0.20, 0.36) * exp(-max(ang - R, 0.0) * 16.0) + float3(0.030, 0.044, 0.095) * exp(-max(ang - R, 0.0) * 3.0)) * (1.0 - disc);
// two or three painted cloud banks lying flat over the roofs: level foot, scalloped top, a silver edge on the moon's side, a second row of billows inside.
// Not on Low (LightParams.z)
if (Prm.z > 0.5 && h > 0.02 && h < 0.80) {
  struct FCl {
    float h1(float n, float N, float s) { n -= N * floor(n / N); return frac(sin(n * 12.9898 + s * 78.233) * 43758.5453); }
    float vn(float u, float N, float s) { float i = floor(u), f = u - i; f = f * f * (3.0 - 2.0 * f); return lerp(h1(i, N, s), h1(i + 1.0, N, s), f); }
    float puff(float u, float N, float s) {   // upper hull of a row of overlapping circles, 0..1
      float i = floor(u), b = 0.0;
      for (int k = -1; k <= 1; k++) { float r1 = h1(i + k, N, s), r = 0.42 + 0.58 * r1; float x = (u - (i + k + 0.5 + 0.35 * (h1(i + k, N, s + 3.0) - 0.5))) / (0.46 + 0.50 * h1(i + k, N, s + 11.0) * r1 + 0.10); b = max(b, r * sqrt(saturate(1.0 - x * x))); }
      return b;
    }
  };
  FCl cl;
  float az = atan2(d.y, d.x) / 6.2831853 + 0.5, px = max(ew * 1.5, 1e-4);
  float2 q2 = d.xy * d.xy; q2 *= q2; float el = h / sqrt(sqrt(sqrt(dot(q2, q2))));   // height measured on the sides of a rounded square: a level bank stays level on the screen, not bowed
  float azm = atan2(md.y, md.x) / 6.2831853 + 0.5, toM = azm - az; toM -= round(toM);
  const float4 BK[3] = { float4(0.170, 0.120, 10.0, 3.0), float4(0.350, 0.150, 8.0, 8.0), float4(0.640, 0.120, 6.0, 13.0) };   // foot, height (rad), islands round the sky, seed
  for (int b = 0; b < 3; b++) {
    float N = BK[b].z, sd = BK[b].w; float a = az + T * (0.000035 + 0.000015 * b); a += 0.010 * (cl.vn(a * 23.0, 23.0, sd + 2.0) - 0.5) + 0.004 * (cl.vn(a * 61.0, 61.0, sd + 4.0) - 0.5);   // one degree in about 80 s
    float env = smoothstep(0.44, 0.60, cl.vn(a * N, N, sd) * 0.8 + cl.vn(a * N * 3.0, N * 3.0, sd + 1.0) * 0.2);
    if (env < 0.004) continue;
    float hgt = BK[b].y * sqrt(env), foot = BK[b].x + 0.006 * sin(a * 50.0 + sd);
    float big = cl.puff(a * 34.0, 34.0, sd), sml = cl.puff(a * 96.0, 96.0, sd + 5.0);
    float top = foot + hgt * (0.12 + 0.62 * big + 0.26 * sml);
    float slope = (cl.puff((a + 0.004) * 34.0, 34.0, sd) - big) * (toM > 0.0 ? -1.0 : 1.0);   // which way this part of the billow looks: towards the moon it is crisp and silver, away from it it melts into the night
    float litS = smoothstep(-0.10, 0.10, slope + 0.05 * exp(-ang * 1.9)); float soft = lerp(0.11 * hgt, px, litS);
    float wisp = cl.vn(a * 260.0, 260.0, sd + 21.0) * 0.6 + cl.vn(a * 610.0, 610.0, sd + 23.0) * 0.4; top += hgt * 0.07 * (wisp - 0.5) * (1.0 - litS);
    float mid = foot + hgt * (0.02 + 0.40 * cl.puff(a * 47.0 + 0.4, 47.0, sd + 9.0) + 0.16 * cl.puff(a * 122.0, 122.0, sd + 11.0));
    float low = foot - 0.10 * hgt;
    float t = saturate((el - low) / max(top - low, 1e-4));
    float cov = (1.0 - smoothstep(-2.0 * soft, px, el - top)) * smoothstep(0.0, 0.34, t);
    if (cov <= 0.0) continue;
    float near_ = exp(-ang * 1.9);
    float3 body = lerp(float3(0.024, 0.032, 0.090), float3(0.050, 0.068, 0.165), t) + float3(0.10, 0.12, 0.19) * near_ * t;
    float edge = exp(-max(top - el, 0.0) / (0.0045 + 0.010 * near_)), inner = exp(-max(mid - el, 0.0) / 0.006) * step(el, mid);
    body = lerp(body, body * 0.80, smoothstep(-px, px, mid - el));
    body += float3(0.34, 0.40, 0.56) * (0.06 + 0.75 * near_) * (edge * lerp(0.25, 1.0, litS) + 0.30 * inner * litS);
    float keep = smoothstep(R * 1.05, R * 1.9, ang);                        // the moon itself stays free
    col = lerp(col, body, cov * 0.94 * keep * smoothstep(0.0, 0.25, env));
  }
}
if (h <= 0.0) col = lerp(col, float3(0.030, 0.035, 0.10), saturate(-h * 4.0));
if (!all(isfinite(col))) col = float3(0.02, 0.03, 0.09);
return max(col, 0.0);
"""

def make_sky():
    mat, full = get_mat("M_Sky")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    cv = lib.create_material_expression(mat, unreal.MaterialExpressionCameraVectorWS, -800, 0)
    sd = vparam(mat, "SunDir", (-0.4, -0.3, 0.8, 0), -800, 200)
    tm = lib.create_material_expression(mat, unreal.MaterialExpressionTime, -800, 300)
    c = custom(mat, SKY, ("V", "SunDir", "T", "Prm"), unreal.CustomMaterialOutputType.CMOT_FLOAT3, -400, 0)
    lib.connect_material_expressions(cv, "", c, "V")
    lib.connect_material_expressions(sd, "", c, "SunDir"); lib.connect_material_expressions(tm, "", c, "T")
    import mat_light
    lib.connect_material_expressions(mat_light._mpc(mat, "LightParams", -800, 400), "", c, "Prm")
    lib.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.recompile_material(mat); print("SKY ps=%d" % lib.get_statistics(mat).num_pixel_shader_instructions)
    unreal.EditorAssetLibrary.save_asset(full)
    print("OK: " + full)


# ---------------------------------------------------------------- M_Cloud (light function of the sun: slow soft cloud shadows)
CLOUD = r"""
#define H2(p) frac(sin(dot((p), float2(127.1, 311.7))) * 43758.5453)
#define VN(p) lerp(lerp(H2(floor((p))), H2(floor((p)) + float2(1,0)), smoothstep(0,1,frac((p)).x)), lerp(H2(floor((p)) + float2(0,1)), H2(floor((p)) + float2(1,1)), smoothstep(0,1,frac((p)).x)), smoothstep(0,1,frac((p)).y))
float2 uv = P.xy - float2(0.62, -0.46) * (P.z / 0.77);   // project along the sun onto the ground
uv = uv / 2800.0 + float2(T * 0.0007, T * 0.0003);       // ~28 m clouds, ~0.7 m/s drift
float n = VN(uv) * 0.6 + VN(uv * 2.3 + 5.0) * 0.3 + VN(uv * 5.1 + 2.0) * 0.1;
float m = smoothstep(0.40, 0.85, n);
return lerp(1.0, 0.84, m);
"""
def make_cloud():
    mat, full = get_mat("M_Cloud")
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_LIGHT_FUNCTION)
    wp = lib.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -800, 0)
    tm = lib.create_material_expression(mat, unreal.MaterialExpressionTime, -800, 200)
    c = custom(mat, CLOUD, ("P", "T"), unreal.CustomMaterialOutputType.CMOT_FLOAT1, -400, 0)
    lib.connect_material_expressions(wp, "", c, "P")
    lib.connect_material_expressions(tm, "", c, "T")
    lib.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    unreal.EditorAssetLibrary.save_asset(full)
    print("OK: " + full)

def make_paint_styles():
    # one master per style (constant style -> the compiler drops the other branches); the generic M_Paint and the dev-only M_PaintHemi are removed
    for n in range(9):
        make_paint("M_Paint_S%d" % n, False, n)
    for old in ("M_Paint", "M_PaintHemi"):
        if unreal.EditorAssetLibrary.does_asset_exist(PATH + "/" + old): unreal.EditorAssetLibrary.delete_asset(PATH + "/" + old)

def make_paint_hemi():
    pass

def check(name):
    m = unreal.load_asset(PATH + "/" + name)
    lib.recompile_material(m)
    print("ERREXPR " + name + " " + str(lib.get_material_error_expressions(m)))

import os
ONLY = [w for w in os.environ.get('OP_MAT_ONLY', '').split(',') if w]   # e.g. OP_MAT_ONLY=make_sky
for fn in (make_flat, make_paint_styles, make_sky, make_cloud):
    if ONLY and fn.__name__ not in ONLY: continue
    try:
        fn()
    except Exception as e:
        unreal.log_error("ERROR: make_materials " + fn.__name__ + ": " + str(e))
        print("ERROR: " + fn.__name__ + ": " + str(e))

import os
if os.environ.get('OP_CHECK'):
    for n in ['M_Paint_S%d' % i for i in range(9)] + ['M_Sky', 'M_Cloud']:
        check(n)
