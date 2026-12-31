# make_cover_materials.py - (1) MI_Kit_Cv* instances for the cover pieces (parents: the existing M_Kit_S* masters, which are not rebuilt)
# and (2) M_Breakable, the material of the breakable walls and boxes. Run: bash Scripts/kitrun_py.sh Scripts/make_cover_materials.py
import os, sys, unreal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
# helpers (PRELUDE, custom, add_ambient_kit, noise_texture, ...) from the kit material script, without running its main block
_src = open(os.path.join(HERE, "make_kit_materials.py"), encoding="utf-8").read()
exec(compile(_src[:_src.index("\ntry:\n    unreal.EditorAssetLibrary.make_directory(PATH)")], "make_kit_materials.py", "exec"), globals())

# name: (style, C1, C2, C3, seed, wear, emissive); colours as seen on screen. Muted: cover must stay calmer than the players' glow. No pink, no cyan.
CV = {
    "CvRed":     (11, (0.55, 0.18, 0.14), (0.9, 0.9, 0.9), (0.80, 0.48, 0.28), 51.0, 0.7, 0.0),
    "CvTeal":    (11, (0.13, 0.36, 0.40), (0.9, 0.9, 0.9), (0.36, 0.58, 0.58), 52.0, 0.7, 0.0),
    "CvPlum":    (11, (0.37, 0.24, 0.37), (0.9, 0.9, 0.9), (0.54, 0.47, 0.64), 53.0, 0.7, 0.0),
    "CvBrass":   (11, (0.76, 0.56, 0.24), (0.9, 0.9, 0.9), (0.90, 0.73, 0.42), 54.0, 0.6, 0.0),
    "CvCanvas":  (5, (0.84, 0.77, 0.63), (0.79, 0.72, 0.59), (0.5, 0.5, 0.5), 55.0, 1.0, 0.0),
    "CvOchre":   (5, (0.74, 0.51, 0.23), (0.69, 0.47, 0.21), (0.5, 0.5, 0.5), 56.0, 1.0, 0.0),
    "CvIndigo":  (5, (0.47, 0.47, 0.56), (0.42, 0.42, 0.50), (0.5, 0.5, 0.5), 57.0, 1.0, 0.0),
    "CvBasket":  (5, (0.54, 0.42, 0.28), (0.49, 0.38, 0.25), (0.5, 0.5, 0.5), 58.0, 1.0, 0.0),
    "CvSkin":    (5, (0.78, 0.69, 0.52), (0.77, 0.68, 0.51), (0.5, 0.5, 0.5), 59.0, 0.5, 0.0),
    "CvPaper":   (12, (0.90, 0.74, 0.46), (0.96, 0.84, 0.58), (0.5, 0.5, 0.5), 60.0, 1.0, 0.22),
    "CvSlat":    (5, (0.66, 0.47, 0.34), (0.62, 0.44, 0.32), (0.5, 0.5, 0.5), 61.0, 1.0, 0.0),
    # "CvLeaf" has its own material: Scripts/make_air_materials.py
    "CvRope":    (5, (0.76, 0.65, 0.48), (0.66, 0.56, 0.42), (0.5, 0.5, 0.5), 62.0, 1.0, 0.0),
    "CvWood":    (3, (0.86, 0.62, 0.46), (0.82, 0.59, 0.44), (0.50, 0.46, 0.50), 8.0, 1.0, 0.0),
    "CvWoodDark":(3, (0.70, 0.51, 0.44), (0.66, 0.49, 0.42), (0.58, 0.54, 0.58), 10.0, 1.0, 0.0),
    "CvIron":    (4, (0.42, 0.41, 0.44), (0.64, 0.61, 0.62), (0.45, 0.30, 0.20), 16.0, 0.3, 0.0),
    "CvSteel":   (4, (0.56, 0.59, 0.66), (0.74, 0.76, 0.84), (0.45, 0.30, 0.20), 17.0, 0.5, 0.0),
}

BREAK = r"""
float3 D = P - Ctr.xyz;
float3 H = Half.xyz;
float nl = dot(N, N); N = (nl > 1e-6) ? N * rsqrt(nl) : float3(0, 0, 1);
float3 A = abs(N);
int ax = (A.x > A.y && A.x > A.z) ? 0 : ((A.y > A.z) ? 1 : 2);
float dn = (ax == 0) ? D.x : ((ax == 1) ? D.y : D.z);
float hn = (ax == 0) ? H.x : ((ax == 1) ? H.y : H.z);
bool outer = abs(dn) > hn - 0.8;
float u = (ax == 0) ? D.y : D.x;
float hu = (ax == 0) ? H.y : H.x;
float v = D.z + H.z, hv = 2.0 * H.z;
float2 q = (ax == 2) ? D.xy : float2(u, v);
float aa = max(0.05, max(length(ddx(P)), length(ddy(P))));
float sd = Var * 7.3 + Ctr.x * 0.013 + Ctr.y * 0.029;
float grain = NB4(float2(q.x / 1.6 + sd, q.y / 22.0)).g * 0.6 + NB4(q / 9.0 + sd * 3.0).g * 0.4;
float tone = NB4(q / 120.0 + sd).g;
float3 woodDark = float3(0.070, 0.040, 0.026) * (0.75 + 0.6 * grain);
float3 iron = float3(0.050, 0.056, 0.080) * (0.85 + 0.4 * tone);
float3 cream = float3(0.34, 0.27, 0.17);
float3 gold = float3(0.40, 0.22, 0.045);
int vi = (int)(Var + 0.5);
float3 paint = vi == 0 ? float3(0.040, 0.180, 0.185) : (vi == 1 ? float3(0.280, 0.092, 0.022) : float3(0.110, 0.100, 0.250));
float3 paint2 = vi == 0 ? float3(0.022, 0.100, 0.118) : (vi == 1 ? float3(0.165, 0.048, 0.016) : float3(0.062, 0.056, 0.152));
float3 col; float rough = 0.75; float hgt = 0.0;
#define AAS(e, x) smoothstep((e) - aa * 0.7, (e) + aa * 0.7, (x))
#define AAN(t, x) smoothstep((t) - e, (t) + e, (x))
if (!outer)
{
  // broken inside: pale splintered timber, clearly different from the painted skin
  float spl = NB4(float2(q.x / 5.0 + q.y / 40.0, q.y / 22.0) + sd).g * 1.6 - 0.3;
  float spl2 = NB4(q / 6.0 + sd + 9.0).g;
  col = lerp(float3(0.22, 0.120, 0.050), float3(0.50, 0.33, 0.150), saturate((spl - 0.35) * 1.8)) * (0.8 + 0.4 * spl2);
  rough = 0.92; hgt = spl * 1.2 * saturate(1.0 - aa / 3.0);
}
else if (ax == 2)
{
  float seam = 1.0 - AAS(0.6, abs(frac(D.x / 12.5 + 0.5) - 0.5) * 12.5);
  col = woodDark * 1.6 * (1.0 - 0.5 * seam);
}
else
{
  float du = hu - abs(u);
  float d = min(du, min(v, hv - v));
  float bays = max(1.0, floor(hu * 2.0 / 200.0 + 0.5));
  float bw = hu * 2.0 / bays;
  float bu = (u + hu) - floor(clamp((u + hu) / bw, 0.0, bays - 0.01)) * bw - bw * 0.5;   // across one bay, 0 in its middle
  float stile = bays > 1.5 ? abs(abs(bu) - bw * 0.5) : 1000.0;
  // painted boards, 20 cm, alternating shade; lower part darker
  float pl = floor(u / 20.0);
  float ptn = H2(float2(pl, vi + 3.0));
  float3 pc = lerp(paint, paint2, step(v, min(hv * 0.22, 88.0))) * (0.82 + 0.3 * ptn) * (0.85 + 0.3 * grain);
  float chip = AAS(0.72, NB4(q / 14.0 + sd).g * 0.7 + NB4(q / 3.5 + sd).r * 0.3);
  pc = lerp(pc, float3(0.14, 0.080, 0.042) * (0.7 + 0.6 * grain), chip * 0.8);
  float seam = 1.0 - AAS(0.55, abs(frac(u / 20.0 + 0.5) - 0.5) * 20.0);
  col = pc * (1.0 - 0.45 * seam * saturate(1.0 - aa / 8.0));
  hgt = -0.6 * seam;
  // a painted gold line inside the frame and nail heads on the boards: something to see from an arm's length
  float inl = 1.0 - AAS(1.1, abs(min(d, stile - 5.0 + 10.0) - 19.0));
  col = lerp(col, gold * 0.9, inl * (1.0 - chip));
  float2 nl2 = float2((frac(u / 20.0) - 0.5) * 20.0, (frac(v / 56.0 + 0.3) - 0.5) * 56.0);
  float nail = 1.0 - AAS(1.3, length(nl2));
  col = lerp(col, iron * 2.2, nail); hgt += 0.5 * nail;
    // stencil frieze at about 1 m (walls only): diamonds between two thin lines, for whoever stands close
    if (hv > 200.0)
    {
      float fz = v - 103.0;
      float dia = 1.0 - AAS(1.0, abs((frac(u / 18.0) - 0.5) * 18.0) + abs(fz) - 5.5);
      float dot2 = 1.0 - AAS(1.6, length(float2((frac(u / 18.0 + 0.5) - 0.5) * 18.0, fz)));
      float ln = 1.0 - AAS(0.8, abs(abs(fz) - 8.5));
      col = lerp(col, cream * 0.85, max(dia, dot2) * (1.0 - chip));
      col = lerp(col, gold * 0.9, ln * (1.0 - chip));
    }
  // medallion: the festival sign, the same ring everywhere, one motif per colour
  float R = min(min(46.0, bw * 0.5 - 18.0), hv * 0.27);
  float2 m = float2(bu, v - (hv > 200.0 ? 151.0 : hv * 0.51));
  float r = length(m);
  if (R > 8.0 && hu > 30.0)
  {
    float2 mn = m / R;
    float rr = length(mn);
    float e = aa * 0.7 / R;
    float disc = 1.0 - AAN(1.0, rr);
    float3 fill = cream;
    float motif = 0.0;
    if (vi == 0)
    {
      // waves
      float w = frac((mn.y + 0.16 * sin(mn.x * 7.0)) * 2.6 + 0.3);
      motif = AAN(0.5, w) * (1.0 - AAN(0.62, rr)) * step(mn.y, 0.28);
      motif = max(motif, 1.0 - smoothstep(0.2 - e, 0.2 + e, length(mn - float2(0.0, 0.42))));
      fill = lerp(cream, paint * 1.1, motif);
    }
    else if (vi == 1)
    {
      // lantern
      float body = 1.0 - smoothstep(1.0 - e * 2.0, 1.0 + e * 2.0, length(mn / float2(0.40, 0.46)));
      float caps = (1.0 - AAN(0.22, abs(mn.x))) * (1.0 - AAN(0.07, abs(abs(mn.y) - 0.50)));
      float ribs = 1.0 - AAN(0.035, abs(frac(mn.y * 4.0 + 0.5) - 0.5) * 0.25);
      float tail = (1.0 - AAN(0.035, abs(mn.x))) * step(mn.y, -0.5) * step(-0.68, mn.y);
      fill = lerp(cream, float3(0.30, 0.060, 0.016), saturate(body + caps + tail));
      fill = lerp(fill, cream * 0.9, ribs * body * 0.8);
    }
    else
    {
      // eight-petal sun
      float a = atan2(mn.y, mn.x);
      float pet = 0.34 + 0.30 * pow(abs(cos(a * 4.0)), 0.6);
      float star = 1.0 - smoothstep(pet - e, pet + e, rr);
      fill = lerp(cream, gold, star);
      fill = lerp(fill, paint, 1.0 - AAN(0.16, rr));
    }
    fill = lerp(fill, paint2, AAN(0.66, rr) * (1.0 - AAN(0.74, rr)));
    fill = lerp(fill, gold, AAN(0.82, rr));
    fill *= 0.86 + 0.28 * tone;
    fill = lerp(fill, col, chip * 0.55);
    col = lerp(col, fill, disc);
    float out1 = AAN(1.0, rr) * (1.0 - AAN(1.14, rr));
    col = lerp(col, woodDark, out1);
    hgt += 1.2 * disc + 0.8 * out1;
  }
  // two iron bands with rivets, then the dark timber frame and the stiles between bays, iron corner plates
  float b0 = hv > 200.0 ? 86.0 : hv * 0.2, b1 = hv > 200.0 ? 330.0 : hv * 0.8;
  float bd = min(abs(v - b0), abs(v - b1));
  float band = 1.0 - AAS(5.0, bd);
  col = lerp(col, iron, band); hgt += 1.4 * band;
  float rx = abs(frac(u / 25.0) - 0.5) * 25.0;
  float riv = 1.0 - AAS(2.2, length(float2(rx, bd)));
  col = lerp(col, float3(0.20, 0.19, 0.22), riv); hgt += 0.8 * riv;
  float frame = max(1.0 - AAS(10.0, d), 1.0 - AAS(5.0, stile));
  col = lerp(col, woodDark, frame); hgt += 2.2 * frame;
  float lip = AAS(10.0, d) * (1.0 - AAS(13.0, d));
  col = lerp(col, col * 0.45, lip);
  float cx = du, cz = min(v, hv - v);
  float corner = (1.0 - AAS(26.0, cx + cz)) * step(0.0, cx);
  col = lerp(col, iron * 1.2, corner); hgt += 0.8 * corner;
  float cr = 1.0 - AAS(2.4, length(float2(cx - 7.0, cz - 7.0)));
  col = lerp(col, float3(0.22, 0.20, 0.22), cr);
  col *= lerp(0.80, 1.0, smoothstep(0.0, 110.0, v));
  rough = lerp(0.72, 0.45, max(band, corner));
}
return float4(max(col, 0.0), rough);
"""

BUMP = r"""
float nl = dot(N, N); N = (nl > 1e-6) ? N * rsqrt(nl) : float3(0, 0, 1);
float3 dpx = ddx(P), dpy = ddy(P);
float h = H.r;
float dhx = ddx(h), dhy = ddy(h);
float3 r1 = cross(dpy, N), r2 = cross(N, dpx);
float det = dot(dpx, r1);
float3 grad = sign(det) * (dhx * r1 + dhy * r2);
float3 nn = normalize(N - grad / max(abs(det), 1e-8) * 0.6);
return (det == 0.0 || !all(isfinite(nn))) ? N : nn;
"""


# the modelled shell (Scripts/make_break_kit.py): the part comes from the vertex colour, the grain from the UV; same colours as BREAK
SHELL = r"""
float3 D = P - Ctr.xyz; float3 H = Half.xyz;
float3 A = abs(N);
int ax = (A.x > A.y && A.x > A.z) ? 0 : ((A.y > A.z) ? 1 : 2);
float along = H.x >= H.y ? D.x : D.y;
float u = (H.z > 100.0) ? along : ((ax == 0) ? D.y : D.x), v = D.z + H.z, hv = 2.0 * H.z;
float2 q = (ax == 2) ? D.xy : float2((ax == 0) ? D.y : D.x, v);
float aa = max(0.05, max(length(ddx(P)), length(ddy(P))));
float sd = Var * 7.3 + Ctr.x * 0.013 + Ctr.y * 0.029;
int code = (int)(VC.b * 255.0 + 0.5); int id = code / 32; float vr = (code % 32) / 29.0;
float2 g2 = UV * 100.0;
float grain = NB4(float2(g2.x / 1.6 + sd + vr * 17.0, g2.y / 22.0 + vr * 5.0)).g * 0.6 + NB4(g2 / 9.0 + sd * 3.0 + vr * 31.0).g * 0.4;
float tone = NB4(q / 120.0 + sd).g;
float patch = NB4(q / 14.0 + sd).g * 0.7 + NB4(q / 3.5 + sd).r * 0.3;
float edge = saturate((1.0 - VC.r) * 1.5);
float worn = smoothstep(0.62, 0.86, edge * 0.62 + patch * 0.62);
float3 woodDark = float3(0.096, 0.056, 0.036) * (0.70 + 0.6 * grain) * (0.86 + 0.3 * vr);
float3 raw = float3(0.27, 0.165, 0.085) * (0.6 + 0.7 * grain);
float3 iron = float3(0.056, 0.057, 0.066) * (0.85 + 0.4 * tone);
float3 cream = float3(0.34, 0.27, 0.17);
float3 gold = float3(0.40, 0.22, 0.045);
int vi = (int)(Var + 0.5);
float3 paint = vi == 0 ? float3(0.040, 0.180, 0.185) : (vi == 1 ? float3(0.280, 0.092, 0.022) : float3(0.110, 0.100, 0.250));
float3 paint2 = vi == 0 ? float3(0.022, 0.100, 0.118) : (vi == 1 ? float3(0.165, 0.048, 0.016) : float3(0.062, 0.056, 0.152));
float3 col; float rough = 0.75;
#define AAS(e, x) smoothstep((e) - aa * 0.7, (e) + aa * 0.7, (x))
#define AAN(t, x) smoothstep((t) - e, (t) + e, (x))
if (id == 0)
{
  col = lerp(paint, paint2, step(v, min(hv * 0.22, 86.0))) * (0.80 + 0.34 * vr) * (0.80 + 0.4 * grain);
  float chip = saturate(max(AAS(0.72, patch) * 0.8, worn));
  if (hv > 200.0 && ax != 2)
  {
    float fz = v - 103.0;
    float dia = 1.0 - AAS(1.0, abs((frac(u / 18.0) - 0.5) * 18.0) + abs(fz) - 5.5);
    float dot2 = 1.0 - AAS(1.6, length(float2((frac(u / 18.0 + 0.5) - 0.5) * 18.0, fz)));
    float ln = 1.0 - AAS(0.8, abs(abs(fz) - 8.5));
    col = lerp(col, cream * 0.85, max(dia, dot2)); col = lerp(col, gold * 0.9, ln);
  }
  col = lerp(col, raw * 0.62, chip);
}
else if (id == 3) { col = lerp(iron, float3(0.24, 0.235, 0.25), worn * 0.8); rough = 0.45; }
else if (id == 5) { col = lerp(gold * (0.75 + 0.5 * tone), float3(0.52, 0.36, 0.12), worn * 0.7); rough = 0.5; }
else if (id == 4)
{
  float2 mn = UV; float R = 40.0;
    float rr = length(mn);
    float e = max(length(ddx(mn)), length(ddy(mn))) * 0.7 + 1e-4;
        float3 fill = cream;
    float motif = 0.0;
    if (vi == 0)
    {
      // waves
      float w = frac((mn.y + 0.16 * sin(mn.x * 7.0)) * 2.6 + 0.3);
      motif = AAN(0.5, w) * (1.0 - AAN(0.62, rr)) * step(mn.y, 0.28);
      motif = max(motif, 1.0 - smoothstep(0.2 - e, 0.2 + e, length(mn - float2(0.0, 0.42))));
      fill = lerp(cream, paint * 1.1, motif);
    }
    else if (vi == 1)
    {
      // lantern
      float body = 1.0 - smoothstep(1.0 - e * 2.0, 1.0 + e * 2.0, length(mn / float2(0.40, 0.46)));
      float caps = (1.0 - AAN(0.22, abs(mn.x))) * (1.0 - AAN(0.07, abs(abs(mn.y) - 0.50)));
      float ribs = 1.0 - AAN(0.035, abs(frac(mn.y * 4.0 + 0.5) - 0.5) * 0.25);
      float tail = (1.0 - AAN(0.035, abs(mn.x))) * step(mn.y, -0.5) * step(-0.68, mn.y);
      fill = lerp(cream, float3(0.30, 0.060, 0.016), saturate(body + caps + tail));
      fill = lerp(fill, cream * 0.9, ribs * body * 0.8);
    }
    else
    {
      // eight-petal sun
      float a = atan2(mn.y, mn.x);
      float pet = 0.34 + 0.30 * pow(abs(cos(a * 4.0)), 0.6);
      float star = 1.0 - smoothstep(pet - e, pet + e, rr);
      fill = lerp(cream, gold, star);
      fill = lerp(fill, paint, 1.0 - AAN(0.16, rr));
    }
    fill = lerp(fill, paint2, AAN(0.66, rr) * (1.0 - AAN(0.74, rr)));
    fill = lerp(fill, gold, AAN(0.82, rr));
    fill *= 0.86 + 0.28 * tone;
    fill = lerp(fill, raw * 0.7, AAS(0.74, patch) * 0.55);

  col = fill;
}
else if (id == 7) col = raw * 0.35;
else { col = lerp(woodDark, raw * 0.7, worn * 0.75); }
col *= lerp(0.45, 1.0, VC.g) * lerp(0.80, 1.0, smoothstep(0.0, 110.0, v));
return float4(max(col, 0.0), rough);
"""
# opacity of a damaged wall: Occ holds one texel per block (x + Nx * y, z), 1 = solid; the look-up is shaken a little, so the edge is splintered
CUT = r"""
float3 D = P - Ctr.xyz + Half.xyz;
float3 j = float3(NB4(D.yz / 7.0).g, NB4(D.xz / 7.0).g, NB4(D.xy / 7.0).g) - 0.5;
int3 b = clamp((int3)floor((D + j * 6.0) / 25.0), int3(0, 0, 0), (int3)(Grid.xyz + 0.5) - 1);
return Occ.Load(int3(b.x + (int)(Grid.x + 0.5) * b.y, b.z, 0)).r > 0.5 ? 1.0 : 0.0;
"""

def make_breakable(name="M_Breakable", kind="core"):
    """kind: core = plain boxes with the drawn pattern (Inset > 0: raw core inside the shell), shell = modelled whole wall, cut = the same with the removed blocks cut out"""
    full = PATH + "/" + name
    global BREAK
    code = BREAK if kind == "core" else SHELL
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        mat = unreal.EditorAssetLibrary.load_asset(full); lib.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, PATH, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED if kind == "cut" else unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("tangent_space_normal", False)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    wpos = lib.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1400, 0)
    vn = lib.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -1400, 100)
    ctr = vparam(mat, "Center", (0, 0, 200, 0), -1400, 200)
    half = vparam(mat, "Half", (200, 12.5, 200, 0), -1400, 300)
    var = sparam(mat, "Variant", 0.0, -1400, 400)
    nbk = lib.create_material_expression(mat, unreal.MaterialExpressionTextureObject, -1400, 500)
    nbk.set_editor_property("texture", noise_texture())
    pre = "#define H2(p) frac(sin(dot((p), float2(127.1, 311.7))) * 43758.5453)\n#define NB4(p) Texture2DSampleBias(NBank, NBankSampler, (p) * (1.0 / 64.0), -1.0)\n"
    ins = ("P", "N", "Ctr", "Half", "Var", "NBank")
    src = {"P": wpos, "N": vn, "Ctr": ctr, "Half": half, "Var": var, "NBank": nbk}
    if kind != "core":
        ins = ins + ("UV", "VC"); src["UV"] = lib.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1400, 900); src["VC"] = lib.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -1400, 1000)
    col = custom(mat, pre + code, ins, unreal.CustomMaterialOutputType.CMOT_FLOAT4, -500, 200)
    for k in ins: lib.connect_material_expressions(src[k], "", col, k)
    if kind == "core":
        hg = custom(mat, pre + BREAK.replace("return float4(max(col, 0.0), rough);", "return float3(hgt * saturate(1.3 - aa), 0.0, 0.0);"), ins, unreal.CustomMaterialOutputType.CMOT_FLOAT3, -500, 800)
        for k in ins: lib.connect_material_expressions(src[k], "", hg, k)
        bump = custom(mat, BUMP, ("P", "N", "H"), unreal.CustomMaterialOutputType.CMOT_FLOAT3, -200, 800)
        lib.connect_material_expressions(wpos, "", bump, "P"); lib.connect_material_expressions(vn, "", bump, "N"); lib.connect_material_expressions(hg, "", bump, "H")
        off = custom(mat, "float3 D = P - Ctr.xyz; float3 L = max(Half.xyz - I, 1.0); return I > 0.01 ? clamp(D, -L, L) - D : 0.0;", ("P", "Ctr", "Half", "I"), unreal.CustomMaterialOutputType.CMOT_FLOAT3, -500, 1100)
        pre_w = lib.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1400, 1100)
        for k, e in (("P", pre_w), ("Ctr", ctr), ("Half", half), ("I", sparam(mat, "Inset", 0.0, -1400, 1200))): lib.connect_material_expressions(e, "", off, k)
        lib.connect_material_property(off, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    else: bump = custom(mat, "return normalize(N);", ("N",), unreal.CustomMaterialOutputType.CMOT_FLOAT3, -200, 800); lib.connect_material_expressions(vn, "", bump, "N")
    if kind == "cut":
        occ = lib.create_material_expression(mat, unreal.MaterialExpressionTextureObjectParameter, -1400, 1300); occ.set_editor_property("parameter_name", "Occ"); occ.set_editor_property("texture", noise_texture()); occ.set_editor_property("sampler_type", nbk.get_editor_property("sampler_type"))
        cut = custom(mat, pre + CUT, ("P", "Ctr", "Half", "Grid", "NBank", "Occ"), unreal.CustomMaterialOutputType.CMOT_FLOAT1, -500, 1300)
        for k, e in (("P", wpos), ("Ctr", ctr), ("Half", half), ("Grid", vparam(mat, "Grid", (4, 4, 4, 0), -1400, 1400)), ("NBank", nbk), ("Occ", occ)): lib.connect_material_expressions(e, "", cut, k)
        lib.connect_material_property(cut, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    mrgb = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -100, 250)
    mrgb.set_editor_property("r", True); mrgb.set_editor_property("g", True); mrgb.set_editor_property("b", True); mrgb.set_editor_property("a", False)
    lib.connect_material_expressions(col, "", mrgb, "")
    ma = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -100, 400)
    ma.set_editor_property("r", False); ma.set_editor_property("g", False); ma.set_editor_property("b", False); ma.set_editor_property("a", True)
    lib.connect_material_expressions(col, "", ma, "")
    lib.connect_material_property(ma, "", unreal.MaterialProperty.MP_ROUGHNESS)
    lib.connect_material_property(bump, "", unreal.MaterialProperty.MP_NORMAL)
    cam = lib.create_material_expression(mat, unreal.MaterialExpressionCameraPositionWS, -1400, 600)
    amb, ao = add_ambient_kit(mat, mrgb, bump, wpos, 3, cam, nbk, vn, ma, sparam(mat, "Metal", 0.0, -1400, 700), timber=False, bounce_default=0.40)
    base = custom(mat, "return C * lerp(1.0, A, 0.55);", ["C", "A"], unreal.CustomMaterialOutputType.CMOT_FLOAT3, -100, 100)
    lib.connect_material_expressions(mrgb, "", base, "C"); lib.connect_material_expressions(ao, "", base, "A")
    lib.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(amb, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    spec = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -100, 700); spec.set_editor_property("r", 0.25)
    lib.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    lib.recompile_material(mat)
    unreal.EditorAssetLibrary.save_asset(full)
    try:
        st = lib.get_statistics(mat); print("OK: " + full + " compiled; instr ps=%d samplers=%d" % (st.num_pixel_shader_instructions, st.num_samplers))
    except Exception as ex:
        print("ERROR: " + name + ": " + str(ex)[:1500])

# cloth stripe width = 22 cm x Scale: huge = plain surface, small = a soft weave
SCALE = {"CvSkin": 100.0, "CvBasket": 100.0, "CvSlat": 100.0, "CvCanvas": 100.0, "CvLeaf": 100.0, "CvOchre": 100.0, "CvIndigo": 100.0, "CvRope": 0.08}
def make_cv():
    f = unreal.MaterialInstanceConstantFactoryNew()
    for nm, (style, c1, c2, c3, seed, wear, emis) in CV.items():
        full = PATH + "/MI_Kit_" + nm
        if unreal.EditorAssetLibrary.does_asset_exist(full): mi = unreal.EditorAssetLibrary.load_asset(full)
        else: mi = tools.create_asset("MI_Kit_" + nm, PATH, unreal.MaterialInstanceConstant, f)
        mi.set_editor_property("parent", unreal.load_asset(PATH + "/M_Kit_S%d" % style))
        for pn, v in (("C1", c1), ("C2", c2), ("C3", c3)):
            l = lin(v); lib.set_material_instance_vector_parameter_value(mi, pn, unreal.LinearColor(l[0], l[1], l[2], 1))
        for pn, v in (("Style", style), ("Seed", seed), ("Alt", 0.0), ("Wear", wear), ("Scale", SCALE.get(nm, 1.0)), ("Emis", emis), ("Metal", 0.85 if nm == "CvBrass" else 0.0), ("Cube", 0.0), ("Bounce", 0.40)):
            lib.set_material_instance_scalar_parameter_value(mi, pn, float(v))
        unreal.EditorAssetLibrary.save_asset(full)
    print("OK: cover instances " + str(len(CV)))

try:
    make_cv()
    make_breakable(); make_breakable("M_BreakShell", "shell"); make_breakable("M_BreakShellCut", "cut")
except Exception as e:
    unreal.log_error("ERROR: make_cover_materials: " + str(e)); print("ERROR: " + str(e))
