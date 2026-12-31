# make_kit_materials.py - master material M_Kit (stylised painted layers for the kit meshes and for plain wall cubes) + instances.
# Run through Scripts/kit.sh. Independent of make_materials.py (the lighting agent edits the ambient part there; here the ambient
# lives in add_ambient_kit() - replace it by the shared function when branches are merged).
# Look: "Noc lampionow" (lantern night). Layers (Style): 12 lit paper / flame, 0 plaster  1 stone  2 glazed clay / terracotta  3 raw wood  4 iron  5 fabric  6 glass  7 painted wood
# Vertex colour: R = 1 - edge wear, G = ambient occlusion/dirt, B = variation id (see kit_lib.py). Per-instance custom data 0..2 = tint.
import unreal, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
PATH = "/Game/Kit/Materials"
lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

PRELUDE = r"""
#define H2(p) frac(sin(dot((p), float2(127.1, 311.7))) * 43758.5453)
#define NB4(p) Texture2DSampleBias(NBank, NBankSampler, (p) * (1.0 / 64.0), -1.0)
#define VN(p) (NB4(p).r)
#define CTR(x) (saturate(((x) - 0.5) * 2.6 + 0.5))   // fBm values sit in ~0.3-0.7: stretch to the full range
#define FB3(p,w) (NB4(p).g)
// baked analytic gradient of the fBm channel G (d/dp per noise cell; decoded from 0..1 -> -3..3): smooth normals, no ddx blocks
#define NBD(p) ((Texture2DSampleBias(NBankD, NBankDSampler, (p) * (1.0 / 64.0), -1.0).rg - 0.5) * 6.0)
float nl = dot(N, N);
N = (nl > 1e-6) ? N * rsqrt(nl) : float3(0.0, 0.0, 1.0);
float3 A = abs(N);
bool bTop = A.z > 0.7;
float sd = Seed * 13.7;
//DAMPN
float2 q = (bTop ? P.xy : ((A.x > A.y) ? float2(P.y, P.z) : float2(P.x, P.z))) + float2(sd * 3.1, sd * 1.7);
float aa = max(0.03, max(length(ddx(P)), length(ddy(P))));
int st = (int)(Style + 0.5);
float wearM = saturate(1.0 - VC.r) * Wear;
float vr = VC.b;
float lz = (Cube > 0.5) ? (LP.z + 50.0) * SZ : LP.z;
float bdA = 0.0, bdI = 0.0;   // 1 = modelled board (cover_lib.py, vertex alpha 0.5): grain from the UV, no drawn seams
float ga = LP.z, gc = LP.x;   // timber: along / across the grain; the across axis follows the face, so boards never run diagonally
if (st == 3 || st == 7) {
  float3 an = abs(cross(ddx(LP), ddy(LP))); an /= max(max(an.x, max(an.y, an.z)), 1e-9);
  bool fz = an.z > 0.99, fx = !fz && an.x > an.y;
  if (Alt < 0.5) { ga = fz ? LP.x : LP.z; gc = fz ? LP.y : (fx ? LP.y : LP.x); }
  else if (Alt < 1.5) { ga = fx ? LP.z : LP.x; gc = fx ? LP.y : (fz ? LP.y : LP.z); }
  else { ga = (!fx && !fz) ? LP.z : LP.y; gc = (!fx && !fz) ? LP.x : (fz ? LP.x : LP.z); }
  bdA = step(VA, 0.75);
  bdI = floor(vr * 61.0 + 0.5);
  if (bdA > 0.5) { gc = UV.x * 100.0 + bdI * 14.0 + 7.0; ga = UV.y * 100.0 + bdI * 37.0; }
}
"""

COLOR = r"""
float3 col = C1 * Tint;
float rough = 0.85;
float spec = 0.3;
float vert = bTop ? 0.0 : 1.0;
float low = vert * (1.0 - smoothstep(10.0, 150.0, lz));
float chip = lerp(0.5, VN(q / 2.6 + sd), saturate(1.0 - aa / 1.2)) * 0.6 + lerp(0.5, VN(q / 9.0 + sd + 4.0), saturate(1.0 - aa / 4.0)) * 0.4;
float expo = smoothstep(0.32, 0.46, wearM * 1.5 - 0.10 + (chip - 0.5) * 0.8) * saturate(wearM * 3.0);
float edgeLight = wearM * 0.12 * saturate(1.0 - aa / 2.0);
float tone = FB3(q / 140.0 + sd, aa / 140.0);
if (st == 0) {
  // plaster: roller strokes, trowel marks, speckle, damp at the foot, hairline cracks, exposed stone under chips
  float strokes = FB3(float2(q.x / 7.0, q.y / 70.0) + sd * 2.0, aa / 7.0);
  float trowel = FB3(float2(q.x / 26.0 + q.y / 90.0, q.y / 11.0) + sd, aa / 11.0);
  float speck = lerp(0.5, VN(q / 0.45 + sd * 5.0), saturate(1.0 - aa / 0.25));
  float big = FB3(q / 520.0 + sd * 0.3, aa / 520.0);
  col *= lerp(0.86, 1.0, smoothstep(0.0, 140.0, lz)) * (0.92 + 0.16 * big) * lerp(1.0, 1.06, smoothstep(250.0, 400.0, lz));
  col *= (0.90 + 0.20 * tone) * (0.95 + 0.10 * strokes) * (0.97 + 0.06 * trowel) * (0.97 + 0.06 * speck);
  col *= 1.0 + (vr - 0.5) * 0.06;
  float damp = low * smoothstep(0.30, 0.75, FB3(q / 34.0 + sd + 8.0, aa / 34.0) + low * 0.35);
  col = lerp(col, C3 * 1.0, damp * 0.55 * Wear);
  float crk = abs(FB3(q / 60.0 + sd + 2.0, aa / 60.0) - 0.5);
  float crkM = smoothstep(0.60, 0.78, FB3(q / 210.0 + sd + 11.0, aa / 210.0));
  col *= 1.0 - 0.20 * crkM * (1.0 - smoothstep(0.0, 0.006 + aa / 260.0, crk)) * saturate(1.0 - aa / 2.0) * saturate(Wear);
  {
    // ---- wall richness (world space; plaster slabs of the map, Cube = 1): painted brush variation, bleached top, dark greenish base band,
    //      then (Detail > 0): rain streaks, bare-brick patches, repaired areas, trowel marks, edge chips
    float hz = max(lz - 20.0, 0.0);
    float hs = H2(floor(Tint.rg * 23.0) + floor(Tint.b * 31.0));
    float4 nL = NB4(q * float2(1.0 / 420.0, 1.0 / 170.0) + 17.0);
    float f1 = saturate(1.0 - aa * 2.5 / 260.0);
    float n1 = lerp(0.5, CTR(nL.g), f1), nh = lerp(0.5, CTR(nL.b), f1);
    col *= (0.78 + 0.44 * n1) * (0.90 + 0.20 * CTR(NB4(q * float2(1.0 / 95.0, 1.0 / 70.0) + 13.0).g)) * (0.965 + 0.07 * NB4(q * (1.0 / 38.0) + 31.0).b) * lerp(float3(1.04, 1.0, 0.94), float3(0.97, 1.0, 1.0), nh) * (0.975 + 0.05 * hs);
    col = lerp(col, col * float3(1.05, 1.05, 1.03) + 0.025, vert * smoothstep(250.0, 520.0, hz) * (0.6 + 0.4 * n1));
    float edgeW = NB4(float2(q.x / 55.0, 0.37) + 5.0).g;
    float edgeZ = 55.0 + 70.0 * CTR(nL.a) + (edgeW - 0.5) * 34.0;
    float bandM = vert * (1.0 - smoothstep(edgeZ - 2.0 - aa * 0.5, edgeZ + 2.0 + aa * 0.5, hz)) * saturate(Cube + 0.0);
    col *= lerp(float3(1, 1, 1), float3(0.87, 0.84, 0.78), bandM * (0.75 + 0.25 * n1));
    col *= 1.0 + 0.07 * vert * smoothstep(edgeZ, edgeZ + 1.5, hz) * (1.0 - smoothstep(edgeZ + 1.5, edgeZ + 5.0, hz)) * saturate(1.0 - aa / 8.0) * Cube;
    if (Detail > 0.5 && Cube > 0.5) {
      float g = saturate(1.0 - aa / 22.0);
      float sN = NB4(float2(q.x / 13.0, hz / 300.0) + 3.0).g * 0.6 + NB4(float2(q.x / 5.5, hz / 110.0) + 7.0).a * 0.4;
      col *= lerp(float3(1, 1, 1), float3(0.88, 0.86, 0.82), smoothstep(0.50, 0.62, sN) * smoothstep(180.0, 330.0, hz) * vert * g * 0.8);
      float2 hq = float2(q.x, hz);
    float2 cid = float2(floor(q.x / 300.0 + 0.0), 0.0);
    float h1 = H2(cid + 3.7), h2 = H2(cid + 11.3), h3 = H2(cid + 19.9), h4 = H2(cid + 27.1);
    float wallClean = step(0.30, H2(float2(floor(cid.x / 3.0) + 41.3, floor(hs * 7.0) + 5.1)));   // about a third of the stretches (9 m) stay clean, by place and not by house colour
    float has = step(0.28, h1) * wallClean;
    float2 pc = float2((cid.x + 0.25 + 0.5 * h2) * 300.0, (h4 < 0.5) ? 20.0 + 25.0 * h3 : 270.0 + 40.0 * h3);   // near the ground or high up, never at eye level
    float2 pr = (h4 < 0.5) ? float2(80.0 + 40.0 * h3, 35.0 + 25.0 * h2) : float2(60.0 + 40.0 * h3, 40.0 + 30.0 * h2);
    float2 pw = float2(NB4(hq * (1.0 / 31.0) + 5.0).a, NB4(hq * (1.0 / 13.0) + 9.0).g);
    float vv = 1.0 - length((hq - pc) / pr) + 0.50 * (pw.x - 0.5) + 0.20 * (pw.y - 0.5);
    float2 hqU = hq + float2(0.0, 4.0);
    float vvU = 1.0 - length((hqU - pc) / pr) + 0.50 * (NB4(hqU * (1.0 / 31.0) + 5.0).a - 0.5) + 0.20 * (pw.y - 0.5);
    float gate = vert * has;
    float hole = smoothstep(0.02, 0.06, vv) * gate;
    float holeUp = smoothstep(0.02, 0.06, vvU) * gate;
    float rim = smoothstep(-0.03, 0.02, vv) * (1.0 - smoothstep(0.02, 0.06, vv)) * gate;
    float chipsN = smoothstep(0.58, 0.70, NB4(hq * (1.0 / 5.5) + 2.0).r) * smoothstep(-0.55, -0.05, vv) * (1.0 - hole) * gate;   // small chips only around the big areas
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
      float rp = NB4(float2(q.x, hz) * float2(1.0 / 130.0, 1.0 / 90.0) + 12.0).a;
      float rg = smoothstep(0.50, 0.60, NB4(float2(q.x, hz) * (1.0 / 330.0) + 20.0).g);
      float rep = smoothstep(0.47, 0.56, rp) * rg * vert * (1.0 - hole);
      float rh = H2(floor(float2(q.x, hz) / 130.0) + 3.0);
      col = lerp(col, col * lerp(float3(0.90, 0.94, 0.92), float3(1.08, 1.07, 1.0), step(0.5, rh)), rep * 0.85);
      float gcl = saturate(1.0 - aa / 3.0);
      float u1 = q.x * 0.819 + q.y * 0.574, v1 = -q.x * 0.574 + q.y * 0.819;
      col *= 1.0 + 0.07 * (NB4(float2(u1 / 14.0, v1 / 2.2) + 9.0).g - 0.5) * gcl;
      float chipE = smoothstep(0.74, 0.82, NB4(q / 3.0 + 6.0).r) * saturate(wearM * 4.0) * gcl * (1.0 - hole);
      col = lerp(col, float3(0.80, 0.76, 0.68), chipE * 0.6);
    }
  }
  {
    // lime plaster seen from arm's length: sand grain, small pits and lumps
    float g1 = saturate(1.0 - aa / 1.4);
    float grain = lerp(0.5, VN(q / 1.7 + sd * 7.0), g1), pit = smoothstep(0.74, 0.86, lerp(0.5, VN(q / 2.9 + sd + 31.0), saturate(1.0 - aa / 2.0)));
    col *= (0.90 + 0.20 * grain) * (1.0 - 0.14 * pit * g1);
  }
  col = lerp(col, C2 * (0.9 + 0.2 * speck), expo);
  rough = 0.90 - 0.10 * expo;
}
else if (st == 1) {
  // stone: tinted by block, mottled, chisel scratches, polished arrises
  float mot = FB3(q / 24.0 + sd, aa / 24.0);
  float blk = frac(sin(vr * 91.7 + sd) * 437.5);
  col = lerp(C1, C2, blk * 0.7) * Tint * (0.88 + 0.24 * mot);
  float scr = lerp(0.5, VN(float2(q.x / 1.8, q.y / 0.18) + sd), saturate(1.0 - aa / 0.4));
  col *= 0.94 + 0.12 * scr;
  float pits = smoothstep(0.80, 0.86, lerp(0.5, VN(q / 1.3 + sd * 3.0), saturate(1.0 - aa / 0.7)));
  col *= 1.0 - 0.06 * pits * saturate(1.0 - aa / 0.5);
  col = lerp(col, C3, low * 0.4 * smoothstep(0.4, 0.8, mot) * Wear);
  {
    // stone keeps its own colour: soft 2-4 m mottling, damp greenish foot, bleached top, rain streaks (Detail)
    float hz = max(lz - 20.0, 0.0);
    float4 nS = NB4(q * float2(1.0 / 380.0, 1.0 / 200.0) + 30.0);
    col *= 0.84 + 0.32 * lerp(0.5, CTR(nS.g), saturate(1.0 - aa * 2.5 / 240.0));
    float damp2 = vert * (1.0 - smoothstep(20.0, 40.0 + 70.0 * nS.a, hz));
    col *= lerp(float3(1, 1, 1), float3(0.86, 0.84, 0.79), damp2 * 0.6);
    col = lerp(col, col * float3(1.05, 1.05, 1.02) + 0.02, vert * smoothstep(250.0, 520.0, hz) * 0.5);
    if (Detail > 0.5) {
      float sN = NB4(float2(q.x / 15.0, hz / 260.0) + 2.0).g;
      col *= lerp(1.0, 0.88, smoothstep(0.52, 0.66, sN) * smoothstep(200.0, 320.0, hz) * vert * saturate(1.0 - aa / 22.0));
    }
  }
  col += edgeLight * 0.7;
  rough = 0.88 - 0.20 * wearM;
}
else if (st == 2) {
  // glazed clay / terracotta: mottled firing, soft glaze streaks, light on arrises
  float mot = FB3(q / 18.0 + sd, aa / 18.0);
  float blk = (Cube > 1.5) ? frac(sin(vr * 53.1 + sd) * 123.7) : vr;
  col = lerp(C1, C2, blk * 0.9) * Tint * (0.90 + 0.20 * mot);
  col = lerp(col, float3(0.30, 0.42, 0.16) * (0.8 + 0.4 * mot), saturate((1.0 - VA) * 1.4 * smoothstep(0.25, 0.6, FB3(q / 5.0 + sd, aa / 5.0) + (1.0 - VA) * 0.3)));
  float streak = lerp(0.5, VN(float2(q.x / 6.0, q.y / 38.0) + sd), saturate(1.0 - aa / 5.0));
  col *= 0.94 + 0.12 * streak;
  col = lerp(col, C3, low * 0.45 * Wear * smoothstep(0.45, 0.8, mot));
  col += edgeLight * 0.9;
  rough = 0.60 - 0.15 * wearM + 0.1 * mot;
  spec = 0.4;
}
else if (st == 3 || st == 7) {
  // wood: grain along the local axis chosen by Alt (0 = Z, 1 = X, 2 = Y); st 7 is painted with chipped edges
  float2 g = float2(gc, ga);
  float pl = bdA > 0.5 ? bdI + floor(sd) : floor(gc / 14.0 + sd);
  float ptone = frac(sin(pl * 12.9 + sd) * 43.7);
  float grain = FB3(float2(gc * 0.9 + pl * 7.0, ga / 28.0) + sd, aa / 1.1) * 0.6 + lerp(0.5, VN(float2(gc * 3.2 + pl * 3.0, ga / 6.0)), saturate(1.0 - aa / 0.35)) * 0.4;
  float broad = FB3(float2(gc / 5.0 + pl * 3.0, ga / 60.0) + sd, aa / 5.0);
  float3 wood = lerp(C2, C2 * 0.74, ptone * 0.7) * (0.80 + 0.24 * broad + 0.16 * grain);
  float knot = smoothstep(0.82, 0.9, lerp(0.5, VN(float2(gc / 3.4 + pl * 5.0, ga / 11.0) + sd), saturate(1.0 - aa / 1.6)));
  wood *= 1.0 - 0.18 * knot;
  float seam = 1.0 - smoothstep(0.25, 0.25 + aa * 0.7 + 0.25, min(frac(gc / 14.0), 1.0 - frac(gc / 14.0)) * 14.0) * (1.0 - bdA);
  if (bdA > 0.5) wood *= 0.90 + 0.22 * frac(bdI * 0.618);   // every board its own tone
  if (st == 3) {
    col = wood * Tint * (1.0 - 0.36 * seam * saturate(1.0 - aa / 6.0));
    rough = 0.72; col += edgeLight * 0.4; col = lerp(col, col * C3, low * 0.4 * Wear);
  } else {
    float3 paint = C1 * Tint * (0.95 + 0.05 * grain) * (0.90 + 0.20 * tone);
    float peel = smoothstep(0.86, 0.98, chip * 0.7 + wearM * 0.8 - 0.05 + 0.2 * (grain - 0.5)) * Wear;
    col = lerp(paint, wood * 0.9, saturate(peel + expo * 0.35));   // joinery is modelled: no drawn board seams in the paint
    rough = 0.62 + 0.18 * peel;
    col += edgeLight * 0.5;
  }
}
else if (st == 4) {
  // iron: dark painted or wrought, hammered facets, rust blooms in recesses, bright arrises
  float ham = FB3(q / 2.2 + sd, aa / 2.2);
  col = C1 * Tint * (0.86 + 0.28 * ham);
  float rust = smoothstep(0.55, 0.8, FB3(q / 15.0 + sd + 6.0, aa / 15.0) + (1.0 - VC.g) * 0.5 + low * 0.2) * Wear;
  col = lerp(col, C3, rust * 0.7);
  col = lerp(col, C2, expo);
  rough = lerp(0.42, 0.8, rust) - 0.12 * wearM; spec = 0.5;
}
else if (st == 5) {
  // fabric: stripes along local X (width = Scale cm), woven threads, folds darker in AO
  float sw = 22.0 * Scale;
  float su = LP.x / sw + sd, sp = frac(su * 0.5) * 2.0, sf = max(fwidth(su), 1e-4);
  float t = saturate((sp < 1.0 ? -min(sp, 1.0 - sp) : min(sp - 1.0, 2.0 - sp)) / sf + 0.5);   // edges one pixel soft
  t = lerp(t, 0.5, saturate(sf - 0.7));   // stripes thinner than a pixel melt together instead of sparkling
  float3 base = lerp(C1, C2, t) * Tint;
  float warp = lerp(0.5, VN(float2(LP.x / 0.35, LP.z / 0.35) + sd), saturate(1.0 - aa / 0.2));
  float weave = lerp(0.5, VN(float2(q.x / 0.9, q.y / 0.9)), saturate(1.0 - aa / 0.5));
  col = base * (0.94 + 0.08 * warp) * (0.95 + 0.1 * tone) * (0.96 + 0.08 * weave);
  float edgeS = min(frac(LP.x / sw + sd), 1.0 - frac(LP.x / sw + sd)) * sw;
  col *= 1.0 - 0.10 * (1.0 - smoothstep(0.0, 1.2 + aa, edgeS)) * saturate(1.0 - aa / 4.0);
  rough = 0.95; spec = 0.12;
  if (K.z > 0.5) {
    float th = saturate(1.0 - aa / 0.22);   // threads over and under, 5 mm, only within about 2 m
    float2 tw = q / 0.5; float ck = fmod(abs(floor(tw.x) + floor(tw.y)), 2.0);
    float2 tf = abs(frac(tw) - 0.5) * 2.0;
    col *= 1.0 - 0.16 * th * (ck > 0.5 ? tf.x * tf.x : tf.y * tf.y);
    float fold = NB4(float2(q.x / 15.0, q.y / 95.0) + sd + 3.0).g - 0.5;
    col *= 1.0 + 0.55 * fold;
    float fz_ = 1.0 - saturate(dot(N, normalize(Cam - P)));
    col += col * 0.55 * fz_ * fz_ * fz_;
  }
}
else if (st == 11) {
  // glazed enamel tile: smooth, soft highlight, per-tile colour variation from vertex colour B, thin darker joints from edge wear
  float3 en = C1 * Tint * (0.93 + 0.14 * vr);
  en *= 1.0 + 0.05 * (1.0 - smoothstep(0.0, 1.0, saturate(abs(N.z)))) ;
  float joint = saturate(wearM * 1.6);
  float3 Vl = normalize(Cam - P); float fl = 1.0 - saturate(dot(N, Vl));
  en *= (0.72 + 0.36 * CTR(FB3(q / 46.0 + sd, aa / 46.0))) * lerp(0.74, 1.0, saturate(lz / 70.0 + (1.0 - vert)));
  en *= 1.0 - 0.45 * smoothstep(0.02, 0.45, wearM) * saturate(1.0 - aa / 5.0);
  col = lerp(en, C3, smoothstep(0.55, 0.95, joint) * 0.40 * saturate(1.0 - aa / 3.0));
  col *= 1.0 - 0.25 * fl * fl;
  rough = 0.20; spec = 0.7;
}
else if (st == 9) {
  // brick wall fitting 25 cm blocks: 25 x 12.5 bricks in running bond, mortar joints, per-brick tone, soot at the foot
  float2 bq = float2(q.x / 25.0, q.y / 12.5);
  float row = floor(bq.y); float offs = fmod(abs(row), 2.0) * 0.5;
  float2 bid = float2(floor(bq.x + offs), row); float2 bf = float2(frac(bq.x + offs), frac(bq.y));
  float bd = min(min(bf.x, 1.0 - bf.x) * 25.0, min(bf.y, 1.0 - bf.y) * 12.5);
  float mortar = 1.0 - smoothstep(0.45, 0.45 + aa + 0.45, bd);
  float3 brick = lerp(C1, C2, H2(bid + sd) * 0.85) * Tint * (0.90 + 0.20 * H2(bid * 1.7 + 3.0));
  brick *= 0.93 + 0.14 * lerp(0.5, FB3(q / 5.0 + bid * 0.3, aa / 5.0), saturate(1.0 - aa / 1.5));
  col = lerp(brick, C3 * (0.95 + 0.1 * tone), mortar * saturate(1.0 - aa / 7.0 + 0.45));
  col *= 1.0 + (1.0 - smoothstep(0.0, 2.2 + aa, bd)) * 0.07 * saturate(1.0 - aa / 3.0) * (1.0 - mortar);
  col *= lerp(0.84, 1.0, smoothstep(0.0, 120.0, lz));
  rough = 0.92;
}
else if (st == 10) {
  // plank wall fitting 25 cm blocks: vertical planks 12.5 wide, seams, grain, nail heads on a 25 cm grid
  float pid = floor(q.x / 12.5);
  float pf = frac(q.x / 12.5); float pdist = min(pf, 1.0 - pf) * 12.5;
  float ptn = H2(float2(pid, sd));
  float pgr = FB3(float2(q.x * 1.3 + pid * 9.0, q.y / 26.0) + sd, aa / 1.2) * 0.6 + lerp(0.5, VN(float2(q.x * 2.6 + pid * 3.0, q.y / 5.0)), saturate(1.0 - aa / 0.5)) * 0.4;
  float3 wd = lerp(C1, C2, ptn * 0.8) * Tint * (0.82 + 0.34 * pgr);
  float sm = 1.0 - smoothstep(0.2, 0.2 + aa * 0.7 + 0.3, pdist);
  float2 nc = float2((pid + 0.5) * 12.5, floor(q.y / 25.0) * 25.0 + 12.5);
  float nd = length(float2(q.x - nc.x, q.y - nc.y)); float nail = (1.0 - smoothstep(0.35, 0.35 + aa + 0.2, nd)) * step(0.5, H2(float2(pid, floor(q.y / 25.0))));
  wd *= 1.0 - 0.5 * sm * saturate(1.0 - aa / 6.0);
  col = lerp(wd, C3, nail * 0.9);
  col *= lerp(0.84, 1.0, smoothstep(0.0, 120.0, lz));
  rough = 0.78;
}
else if (st == 8) {
  // wet cobbles: irregular setts in running rows, gritty joints, thin sheets of water in worn spots (the stones stay visible through them)
  float2 g = q / float2(21.0, 16.0);
  g += (float2(NB4(q / 41.0 + 3.0).g, NB4(q / 41.0 + 41.0).g) - 0.5) * 0.42;
  float row = floor(g.y); g.x += H2(float2(row, 7.0)) + NB4(float2(g.x * 2.3, row * 3.7)).g * 0.35;
  float2 id = floor(g); float2 f = (frac(g) - 0.5) * float2(21.0, 16.0);
  float h1 = H2(id + 7.0), h2 = H2(id + 19.0), h3 = H2(id + 3.0);
  float2 wob = (float2(NB4(q / 6.0 + 13.0).g, NB4(q / 6.0 + 57.0).g) - 0.5) * 2.6 * saturate(1.0 - aa / 5.0);
  float2 hsz = float2(10.0, 7.6) - float2(2.0 * h2 * h2, 1.4 * h3 * h3);
  float d = length(max(abs(f + wob) - (hsz - 4.6), 0.0)) - 4.6;
  float joint = lerp(0.16, smoothstep(-0.7 - aa * 0.5, 0.5 + aa * 0.5, d), saturate(1.0 - aa / 7.0));
  float dome = saturate(-d / 5.0);
  float far = saturate(1.0 - aa / 14.0);
  col = lerp(C1, C2, lerp(0.5, h1, far)) * Tint * (0.82 + 0.36 * lerp(0.5, h2, far));
  float3 hue = h3 < 0.16 ? float3(1.07, 1.00, 0.90) : (h3 < 0.34 ? float3(0.95, 1.00, 1.03) : float3(1.0, 1.0, 1.0));
  col *= lerp(float3(1, 1, 1), hue, far);
  float g2 = saturate(1.0 - aa / 1.1);
  col *= (0.86 + 0.28 * lerp(0.5, VN(q / 1.3 + id), g2)) * (0.76 + 0.48 * FB3(q / 8.0 + id * 3.0, aa / 8.0));
  col *= 0.82 + 0.18 * smoothstep(0.0, 0.6, dome);
  col *= 1.0 + 0.20 * (1.0 - dome) * (1.0 - joint) * saturate(-f.y / 6.0) * saturate(1.0 - aa / 4.0);
  float trail = 1.0 - smoothstep(0.0, 0.09, abs(NB4(q * float2(1.0 / 300.0, 1.0 / 220.0) + 8.0).r - 0.5));
  col *= 1.0 + 0.14 * trail * (1.0 - joint);
  col *= 0.80 + 0.40 * CTR(NB4(q / 330.0 + 3.0).g);
  col = lerp(col, C3 * float3(0.50, 0.50, 0.52) * (0.8 + 0.4 * lerp(0.5, VN(q / 0.9), g2)), joint);
  float low2 = NB4(q / 420.0 + 2.0).g + (NB4(q / 47.0 + 9.0).g - 0.5) * 0.10;
  float pudA = smoothstep(0.515, 0.60, low2);
  float water = smoothstep(0.25, 0.65, pudA * 1.35 - dome * 0.35 + joint * 0.25);
  col *= lerp(float3(1.0, 1.0, 1.0), float3(0.56, 0.62, 0.78), water) * lerp(1.0, 0.85, pudA);
  rough = lerp(lerp(0.52 + 0.20 * h2, 0.72, joint), 0.46, water);
  //DAMP
}
else if (st == 12) {
  // lit paper (lanterns) and flames: hot core facing the eye, paper ribs, darker rim
  float3 V = normalize(Cam - P);
  float ndv = saturate(dot(N, V));
  float rib = 1.0 - 0.38 * (1.0 - smoothstep(0.08, 0.20 + aa / 5.0, abs(frac(LP.z / 4.6) - 0.5))) * saturate(1.0 - aa / 3.0);
  float fibre = 0.88 + 0.24 * lerp(0.5, VN(float2(q.x / 1.4, q.y / 3.5)), saturate(1.0 - aa / 0.9));
  col = lerp(C1 * 0.55, C1, smoothstep(0.1, 0.75, ndv)) * Tint;
  col = lerp(col, C2 * Tint, pow(ndv, 3.0) * 0.55) * rib * fibre;
  rough = 0.9;
}
else {
  // window: a room behind the glass (interior mapping) when lit, dark glass with a sky sheen when not
  float3 V = normalize(P - Cam);
  float3 T = float3(N.y, -N.x, 0.0);
  float2 slide = float2(dot(V, T), V.z) / max(-dot(V, N), 0.25);   // parallax in cm per cm of depth
  float2 w = float2(LP.x, LP.z - 80.0);
  float2 cid = floor(float2(dot(P, T) - LP.x, P.z - LP.z) / 40.0 + 0.6825) + floor(dot(P, N) / 40.0 + 0.6825) * float2(3.0, 7.0);   // not + 0.5: windows stand on a 20 cm raster, and on the border every pixel picked its own room
  float r1 = H2(cid + 1.3), r2 = H2(cid + 7.7), r3 = H2(cid + 13.1);
  float lit = step(0.34, r1);
  float2 b = w + slide * 70.0;   // back wall of the room
  float3 room = lerp(float3(0.36, 0.13, 0.035), float3(0.92, 0.45, 0.13), smoothstep(-75.0, 55.0, b.y));
  room = lerp(room, float3(0.22, 0.07, 0.03), step(b.y, -46.0 + 8.0 * r2));   // floor / furniture line
  float2 lampP = float2((r2 - 0.5) * 60.0, 18.0 + 30.0 * r3);
  room += float3(0.9, 0.55, 0.2) * exp(-dot(b - lampP, b - lampP) / 420.0);
  float2 sh = b - float2((r3 - 0.5) * 70.0, -22.0);
  room *= 1.0 - 0.55 * (1.0 - smoothstep(0.0, 2.0, max(abs(sh.x) - 16.0 - 10.0 * r2, abs(sh.y) - 22.0)));   // cupboard silhouette
  float2 cu = w + slide * 9.0;   // curtains, close behind the pane
  float side = smoothstep(-1.0, 1.0, abs(cu.x + (r2 - 0.5) * 12.0) - (20.0 + 14.0 * r3 - 0.10 * cu.y));
  float val = smoothstep(-1.0, 1.0, cu.y - 46.0 - 3.0 * sin(cu.x * 0.30 + r3 * 9.0));
  float fold = 0.62 + 0.38 * sin(cu.x * 0.85 + 2.0 * sin(cu.x * 0.23 + r2 * 11.0));
  float3 cloth = lerp(float3(0.62, 0.20, 0.06), float3(0.95, 0.62, 0.28), step(0.5, r3)) * fold;
  room = lerp(room, cloth * 0.80, max(side, val));
  float reveal = smoothstep(0.0, 14.0, 66.0 - w.y - slide.y * 12.0);   // shadow of the lintel on the pane
  room *= 0.45 + 0.55 * reveal;
  float sheen = smoothstep(0.0, 0.3, 1.0 - abs(frac((q.x + q.y) / 70.0) - 0.5) * 2.0);
  float3 dark = lerp(C1, C2, saturate((w.y + 60.0) / 150.0) * (0.4 + 0.6 * r2)) * (1.0 + 0.5 * sheen);
  // unlit: drawn curtains in the shadow of the room and the dim roofs across the street mirrored in the pane
  dark = lerp(dark, float3(0.055, 0.070, 0.130) * fold, max(side, val) * 0.8);
  float3 R_ = reflect(V, N);
  float roofs = 0.10 + 0.10 * step(0.5, frac(sin(floor(atan2(R_.y, R_.x) * 9.0)) * 57.3)) + R_.z * 0.0;
  dark = lerp(dark, float3(0.012, 0.014, 0.035), (1.0 - step(roofs, R_.z + w.y * 0.0012)) * 0.7);
  dark *= 0.45 + 0.55 * reveal;
  col = lerp(dark, room * (0.70 + 0.55 * r2), lit);
  rough = 0.10; spec = 0.6;
}
col *= 1.0 + edgeLight * (st == 0 ? 0.4 : 0.0);
if (K.z > 0.5 && st != 6 && st != 12) {
  // High: painted highlight on the edges the mesh marks as worn (vertex colour), and a surface that is not equally matt everywhere
  float edge = wearM * saturate(1.0 - aa / 3.5);
  float eg = st == 11 ? 0.55 : (st == 4 ? 0.30 : (st == 2 ? 0.12 : (st == 5 ? 0.0 : (st == 0 ? 0.20 : 0.34))));
  col = col * (1.0 + eg * edge) + edge * eg * 0.018;
  float blot = NB4(q / 57.0 + sd + 21.0).g - 0.5, smudge = lerp(0.5, VN(q / 7.0 + sd + 3.0), saturate(1.0 - aa / 3.0)) - 0.5;
  if (st == 3) rough = 0.52; else if (st == 7) rough = min(rough, 0.46); else if (st == 11) rough = 0.27; else if (st == 4) rough = min(rough, 0.40);
  else if (st == 1) rough = 0.72; else if (st == 2) rough = 0.74;   // roofs: matt fired clay, or the moon turns every ridge white
  if (st == 5) col *= 0.97 + 0.22 * blot;
  if (st != 0 && st != 5 && st != 8 && st != 9 && st != 10) rough += blot * 0.45 + smudge * 0.16 - edge * 0.22;
  if (st == 8) rough = lerp(rough - 0.12 + blot * 0.3, 0.40, saturate((0.56 - rough) * 10.0));   // wet patches glint softly, without an edge and never as a white sheet that hides a player
}
if (K.w > 0.5) {
  // colour hierarchy: walls, ground and timber step back, cloth, enamel and lamps keep their colour
  float sat = st == 0 ? 0.90 : (st == 1 ? 0.88 : (st == 8 ? 0.72 : (st == 3 ? 0.84 : (st == 2 ? 0.85 : ((st == 7 || st == 10 || st == 9) ? 0.78 : 1.0)))));
  float val = st == 0 ? 1.04 : (st == 8 ? 0.90 : (st == 1 ? 0.93 : (st == 2 ? 0.78 : 1.0)));
  col = lerp(dot(col, float3(0.30, 0.59, 0.11)).xxx, col, sat) * val;
}
col *= lerp(1.0, VC.g, 0.9);
col *= 1.0 + EdgeAmt * 0.0;
col = max(col, 0.0);
if (st != 6 && st != 12) { float lumc = dot(col, float3(0.30, 0.59, 0.11)); float cap = (st == 11) ? 0.72 : ((st == 8) ? 0.36 : 0.60); col *= min(1.0, cap / max(lumc, 1e-4)); }
if (!all(isfinite(col))) col = C1;
return float4(col, clamp(rough, 0.05, 1.0));
"""

# height in cm used for the screen-space bump; cheap versions of the same noises
HEIGHT = r"""
float h = 0.0;
float2 gq = float2(0.0, 0.0);   // baked-gradient part of dh/dq (q = the two world axes of the face)
float fd = saturate(1.0 - aa / 6.0);
if (st == 0) {
  float2 d1 = NBD(float2(q.x / 7.0, q.y / 70.0) + sd * 2.0);
  float2 d2 = NBD(float2(q.x / 26.0 + q.y / 90.0, q.y / 11.0) + sd);
  gq = 0.35 * d1 * float2(1.0 / 7.0, 1.0 / 70.0) + 0.5 * float2(d2.x / 26.0, d2.x / 90.0 + d2.y / 11.0);
  h = 0.06 * lerp(0.5, VN(q / 0.45 + sd * 5.0), saturate(1.0 - aa / 0.25)) + 0.16 * lerp(0.5, VN(q / 1.7 + sd * 7.0), saturate(1.0 - aa / 1.2));
}
else if (st == 1) {
  gq = 0.6 * NBD(q / 3.0 + sd) / 3.0;   // scratches and pits stay colour-only (their slopes broke into 2x2 blocks in grazing light)
}
else if (st == 2) { gq = 0.5 * NBD(q / 5.0 + sd) / 5.0; }
else if (st == 3 || st == 7) {
  float pl = bdA > 0.5 ? bdI + floor(sd) : floor(gc / 14.0 + sd);
  h = (st == 7 ? 0.08 : 0.15) * FB3(float2(gc * 0.9 + pl * 7.0, ga / 28.0) + sd, aa / 1.1)
    - (st == 7 ? 0.0 : 0.16 * (1.0 - bdA)) * (1.0 - smoothstep(0.25, 0.25 + aa * 0.7 + 0.55, min(frac(gc / 14.0), 1.0 - frac(gc / 14.0)) * 14.0));
}
else if (st == 4) { gq = 0.35 * NBD(q / 2.2 + sd) / 2.2; }
else if (st == 8) {
  float2 g = q / float2(21.0, 16.0);
  g += (float2(NB4(q / 41.0 + 3.0).g, NB4(q / 41.0 + 41.0).g) - 0.5) * 0.42;
  float row = floor(g.y); g.x += H2(float2(row, 7.0)) + NB4(float2(g.x * 2.3, row * 3.7)).g * 0.35;
  float2 id = floor(g); float2 f = (frac(g) - 0.5) * float2(21.0, 16.0);
  float h2 = H2(id + 19.0), h3 = H2(id + 3.0);
  float2 wob = (float2(NB4(q / 6.0 + 13.0).g, NB4(q / 6.0 + 57.0).g) - 0.5) * 2.6;
  float2 hsz = float2(10.0, 7.6) - float2(2.0 * h2 * h2, 1.4 * h3 * h3);
  float2 pm = f + wob, m = max(abs(pm) - (hsz - 4.6), 0.0);
  float L = length(m), d = L - 4.6;
  float dome = sqrt(saturate(-d / 5.5));
  float pudA = smoothstep(0.515, 0.60, NB4(q / 420.0 + 2.0).g + (NB4(q / 47.0 + 9.0).g - 0.5) * 0.10);
  float calm = 1.0 - smoothstep(0.25, 0.65, pudA * 1.35 - saturate(-d / 5.0) * 0.35);
  // the slope of the round edge is written out, not taken with ddx / ddy: those are one value per 2x2 pixels and the square root is vertical at the rim,
  // so every stone had a dotted, stepped outline that MSAA cannot smooth. The slope is limited and spread over at least a pixel.
  float w = max(aa * 0.8, 0.6);
  float sl = 0.127 / sqrt(max(-d / 5.5, max(0.08, aa * 0.18))) * (1.0 - smoothstep(-w, w, d)) * smoothstep(0.0, 1.5, L);
  gq = (0.30 * NBD(q / 3.0 + sd) / 3.0 - sl * sign(pm) * m / max(L, 1e-3) + 0.8 * (h2 - 0.5) * float2(0.09, 0.05) * dome) * calm;
}
else if (st == 5) { gq = 2.2 * NBD(float2(q.x / 15.0, q.y / 95.0) + sd + 3.0) * float2(1.0 / 15.0, 1.0 / 95.0); }
if (K.z > 0.5) {
  float2 fine = NBD(q / 1.3 + sd + 5.0) * saturate(1.0 - aa / 0.9);
  float2 mid = NBD(q / 11.0 + sd + 9.0) * saturate(1.0 - aa / 8.0);
  if (st == 0) gq += 0.16 * fine / 1.3 + 0.55 * mid / 11.0;            // sand grain and trowel dents
  else if (st == 1) gq += 0.22 * fine / 1.3 + 1.6 * mid / 11.0;        // tooled stone
  else if (st == 2 || st == 11) gq += 0.45 * mid / 11.0;               // uneven glaze: the highlight breaks up
  else if (st == 4) gq += 0.20 * fine / 1.3;
  else if (st == 3 || st == 7) h += 0.03 * lerp(0.5, VN(float2(gc * 2.4, ga / 9.0) + sd), saturate(1.0 - aa / 0.6));
  else if (st == 8) gq += 0.10 * fine / 1.3;
}
h *= fd * BumpAmt; gq *= fd * BumpAmt;
float3 tqx = bTop ? float3(1, 0, 0) : ((A.x > A.y) ? float3(0, 1, 0) : float3(1, 0, 0));
float3 tqy = bTop ? float3(0, 1, 0) : float3(0, 0, 1);
float3 gw = gq.x * tqx + gq.y * tqy;
gw -= dot(gw, N) * N;
float3 dpx = ddx(P), dpy = ddy(P);
float dhx = ddx(h), dhy = ddy(h);
float3 r1 = cross(dpy, N), r2 = cross(N, dpx);
float det = dot(dpx, r1);
float3 grad = sign(det) * (dhx * r1 + dhy * r2);
float3 nn = normalize(N - grad / max(abs(det), 1e-8) - gw);
return (det == 0.0 || !all(isfinite(nn))) ? normalize(N - gw) : nn;
"""

def vparam(mat, name, default, x, y):
    e = lib.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, x, y)
    e.set_editor_property("parameter_name", name); e.set_editor_property("default_value", unreal.LinearColor(*default)); return e

def sparam(mat, name, default, x, y):
    e = lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", name); e.set_editor_property("default_value", default); return e

def custom(mat, code, names, out_type, x, y):
    c = lib.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property("code", code); c.set_editor_property("output_type", out_type)
    ins = []
    for n in names:
        i = unreal.CustomInput(); i.set_editor_property("input_name", n); ins.append(i)
    c.set_editor_property("inputs", ins)
    return c

# soft knee: walls right next to a lantern stay coloured, never white
# light thrown back by the lit paving onto upright sides of cover that face away from every lamp (parameter Bounce of the cover materials; players never use this)
BNC = """if (Bnc > 0.0) {
  float3 L0 = max(float3(TR.x, TG.x, TB.x), 0.0); float e0 = dot(E, float3(0.30, 0.59, 0.11));
  E += Bnc * L0 * float3(1.08, 0.94, 0.78) * saturate(1.0 - N.z) * (1.0 - smoothstep(0.10, 0.42, e0));
}"""
KNEE = """
float3 md = Muz.xyz - P;   // short warm glow around the last muzzle flash: 70 ms, 4.5 m, no real light
float mf = saturate(1.0 - (T - Muz.w) / 0.07) * pow(saturate(1.0 - dot(md, md) / 202500.0), 2.0);
E += float3(1.00, 0.60, 0.24) * 0.6 * mf * saturate(dot(N, md) / max(length(md), 1.0) * 0.6 + 0.4);
if (K.w > 0.5) {
  // night mood: where lantern light runs out the surface turns blue-violet, inside a pool it stays amber; same luminance, so nobody gets darker or brighter
  float el = dot(E, float3(0.30, 0.59, 0.11));
  float dim = 1.0 - smoothstep(0.05, 0.60, el);
  float wm = saturate((E.r - E.b) / max(E.r, 0.02) * 2.0);   // how amber the light is: a pool fades out amber, not olive
  E = lerp(E, el * float3(0.90, 0.92, 1.70), COOLK * dim * (1.0 - 0.2 * wm));
  E *= lerp(float3(1.0, 1.0, 1.0), WARMK, wm * (1.0 - 0.85 * dim));   // paper light stays amber on grey stone
  // navy lettering and cloth: amber light has no blue, so they went black. Strongly blue paint keeps a neutral share of the light (same brightness)
  float navy = smoothstep(0.50, 0.75, (Base.b - max(Base.r, Base.g)) / max(Base.b, 1e-3));
  E = lerp(E, el * float3(0.85, 0.97, 1.45), 0.7 * navy);
  E = max(E, 0.0);
  E *= lerp(POOLLO, POOLHI, smoothstep(0.12, 0.95, el));   // a pool of light has a core and an edge
}
BNCCODE
E.r = min(E.r, E.g * 1.5 + 0.02);   // red bounce off roofs and awnings must not paint walls rose
float l = dot(E, float3(0.30, 0.59, 0.11));
float3 r = Base * E / (1.0 + max(l - 0.40, 0.0) * 1.6);
// pink belongs to the enemy: amber lamp light plus deep blue night mixes to rose on pale surfaces, so green is never left behind
float low = min(r.r, r.b);   // only where red AND blue both lead green (rose, magenta); oranges and blues are untouched
if (r.g < low) r.g = low;   // plum under amber lamps turns rose: green never trails, so plum walls read slate-violet at most
return r;
"""
# wet ground: the light volume sampled along the mirrored view ray (warm smears towards the lanterns), only where water stands or the stones are smooth
WET = """
if (Prm.z < 0.5 || N.z < 0.5) return float3(0.0, 0.0, 0.0);
float3 V = normalize(P - Cam);
float3 R = reflect(V, N); R.z = abs(R.z);
float3 q = P + R * 220.0;
float2 uv = (q.xy - Org.xy) * Inv.xy;
float fh = Texture3DSampleLevel(VF, VFSampler, float3(uv, 0.5), 0).r;
float3 uvw = float3(uv, clamp((q.z - fh) * Inv.z, 0.0625, 0.9375));   // half a layer in (8 layers)
float4 TR = Texture3DSampleLevel(VR, VRSampler, uvw, 0);
float4 TG = Texture3DSampleLevel(VG, VGSampler, uvw, 0);
float4 TB = Texture3DSampleLevel(VB, VBSampler, uvw, 0);
float3 E = max(float3(dot(TR.yzw, R) + TR.x, dot(TG.yzw, R) + TG.x, dot(TB.yzw, R) + TB.x), 0.0);
float warm = saturate((E.r - E.b * 0.7) * 2.5);
float low2 = Texture2DSample(NBank, NBankSampler, (P.xy / 420.0 + 2.0) / 64.0).g + (Texture2DSample(NBank, NBankSampler, (P.xy / 47.0 + 9.0) / 64.0).g - 0.5) * 0.10;
float pud = smoothstep(0.515, 0.60, low2);
float stone = Texture2DSample(NBank, NBankSampler, P.xy / float2(1500.0, 260.0)).a;
float fres = 0.05 + 0.95 * pow(1.0 - saturate(-V.z), 4.0);
float3 refl = E * (0.25 + 1.6 * warm) + float3(0.020, 0.028, 0.075);
float3 w = refl * fres * lerp(0.10 + 0.15 * stone, 1.2, pud);
return w / (1.0 + 3.0 * dot(w, float3(0.30, 0.59, 0.11)));   // never a white sheet
"""

# lantern highlights and gloss reflections without any light or capture: the SH L1 of the volume gives the strongest direction and its colour
# (GGX lobe), and the same SH read along the mirrored view ray gives what a glossy surface reflects. High / Ultra (Look.y).
SPEC = """
if (K.y <= 0.0) return float3(0.0, 0.0, 0.0);
float3 lw = float3(0.30, 0.59, 0.11);
float3 V = normalize(Cam - P);
float nl2 = dot(N, N); N = nl2 > 1e-6 ? N * rsqrt(nl2) : float3(0, 0, 1);
float3 d = lw.r * TR.yzw + lw.g * TG.yzw + lw.b * TB.yzw;
float dl = length(d);
float3 L = d / max(dl, 1e-5);
float dirness = saturate(dl / (dot(lw, float3(TR.x, TG.x, TB.x)) * 1.6 + 1e-4));
float3 Lc = float3(length(TR.yzw), length(TG.yzw), length(TB.yzw));
float r = clamp(Rough, 0.14, 1.0), a = r * r, a2 = a * a;
float3 Hv = normalize(L + V);
float NoH = saturate(dot(N, Hv)), NoL = saturate(dot(N, L)), NoV = saturate(abs(dot(N, V)) + 1e-4), VoH = saturate(dot(V, Hv));
float3 F0 = lerp(F.xxx, saturate(Base * 1.6), Metal);
float3 Fr = F0 + (1.0 - F0) * pow(1.0 - VoH, 5.0);
float D = a2 / max(3.14159 * pow(NoH * NoH * (a2 - 1.0) + 1.0, 2.0), 1e-5);
float Vis = 0.25 / max(lerp(2.0 * NoL * NoV, NoL + NoV, a), 1e-3);
float3 s = D * Vis * Fr * NoL * Lc * dirness * 3.6;
float3 R = reflect(-V, N);
float gloss = 1.0 - r;
float3 Er = Lc * dirness * 1.7 * pow(saturate(dot(R, L)), lerp(2.0, 22.0, gloss * gloss)) + max(float3(TR.x, TG.x, TB.x), 0.0) * 0.10 + float3(0.016, 0.026, 0.070) * saturate(R.z + 0.2);
float3 env = Er * (F0 + (max(gloss.xxx, F0) - F0) * pow(1.0 - NoV, 5.0) * GRAZE) * gloss * gloss * 2.0;
float3 o = s + env;
return o / (1.0 + 1.6 * dot(o, lw)) * AO * K.y;
"""
F0_BY_STYLE = {4: 0.22, 11: 0.08, 6: 0.08, 8: 0.035, 2: 0.05, 7: 0.05, 3: 0.04, 1: 0.035}

def add_ambient_kit(mat, base_rgb, normal_expr, wpos_expr, style, cam_expr, nbank_expr, vnormal_expr=None, rough_expr=None, metal_expr=None, timber=True, bounce_default=0.0):
    """returns (emissive expression, contact expression or None)."""
    """irradiance from the baked volume (Scripts/mat_light.py) times Base with a knee; the paving also mirrors the lantern light."""
    import mat_light
    mat_light.ensure_assets()
    E = mat_light.irradiance(mat, wpos_expr, normal_expr, -2700, 1500)
    samples = mat_light.irradiance.samples
    bounce = style not in (0, 1, 8, 9)
    names = ("E", "Base", "P", "N", "Muz", "T", "K") + (("TR", "TG", "TB", "Bnc") if bounce else ())
    k = custom(mat, (KNEE.replace("0.40, 0.0) * 1.6", "0.42, 0.0) * 0.95").replace("min(r.r, r.b)", "min(r.r, r.b * 1.07)").replace("E.g * 1.5 + 0.02", "E.g * (1.42 + 0.43 * smoothstep(0.12, 0.45, E.g)) + 0.02") if style == 8 else KNEE).replace("BNCCODE", BNC if bounce else "").replace("WARMK", "float3(1.33, 0.82, 0.58)" if style == 8 else "float3(1.27, 0.835, 0.70)").replace("COOLK", "0.05" if not timber else "0.20" if style in (3, 7, 10) else "0.58").replace("POOLLO", {8: "0.92", 0: "0.96", 1: "0.96"}.get(style, "1.0")).replace("POOLHI", {8: "1.25", 0: "1.10", 1: "1.10"}.get(style, "1.0"))\
        .replace("return r;", "r.b = min(r.b, r.g * 0.82);   // bare timber stays brown in blue light, never rose\nreturn r;" if timber and style in (3, 10) else "r.b = min(r.b, max(r.r, r.g) * 2.1 + 0.004);   // deep blue houses stay slate, not ink\nreturn r;"), names, unreal.CustomMaterialOutputType.CMOT_FLOAT3, -900, 1500)
    if bounce:
        for nm, t in zip(("TR", "TG", "TB"), samples): lib.connect_material_expressions(t, "RGBA", k, nm)
        lib.connect_material_expressions(sparam(mat, "Bounce", bounce_default, -1200, 1980), "", k, "Bnc")
    lib.connect_material_expressions(E, "", k, "E"); lib.connect_material_expressions(base_rgb, "", k, "Base")
    lib.connect_material_expressions(mat_light._mpc(mat, "Look", -1200, 1900), "", k, "K")
    muz = mat_light._mpc(mat, "Muzzle", -1200, 1750); tm = lib.create_material_expression(mat, unreal.MaterialExpressionTime, -1200, 1830)
    lib.connect_material_expressions(wpos_expr, "", k, "P"); lib.connect_material_expressions(normal_expr, "", k, "N"); lib.connect_material_expressions(muz, "", k, "Muz"); lib.connect_material_expressions(tm, "", k, "T")
    ao = None
    out = k
    if vnormal_expr is not None and style not in (6, 12):
        ao = mat_light.contact(mat, wpos_expr, vnormal_expr, -2700, 3300)
        kao = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -700, 1500)
        lib.connect_material_expressions(k, "", kao, "A"); lib.connect_material_expressions(ao, "", kao, "B")
        if style in (0, 5, 9, 10): return kao, ao   # plaster, cloth, brick, planks: far too matt for a visible highlight, so it is not paid for on every wall
        sp = custom(mat, (SPEC if style not in (3, 7) else SPEC.replace("* dirness * 3.6", "* dirness * 1.2").replace("saturate(abs(dot(N, V)) + 1e-4)", "max(saturate(abs(dot(N, V))), 0.2)")).replace("GRAZE", "0.3" if style in (3, 7, 11) else "1.0"), (   # enamel signs seen edge-on must keep their letters; slats of painted shutters seen edge-on went white
            "TR", "TG", "TB", "N", "P", "Cam", "Rough", "Base", "Metal", "F", "K", "AO"), unreal.CustomMaterialOutputType.CMOT_FLOAT3, -900, 3000)
        fk = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -1200, 3000); fk.set_editor_property("r", F0_BY_STYLE.get(style, 0.03))
        for nm, t in zip(("TR", "TG", "TB"), samples):
            lib.connect_material_expressions(t, "RGBA", sp, nm)
        for nm, e in (("N", normal_expr), ("P", wpos_expr), ("Cam", cam_expr), ("Rough", rough_expr), ("Base", base_rgb), ("Metal", metal_expr), ("F", fk), ("K", mat_light._mpc(mat, "Look", -1200, 3100)), ("AO", ao)):
            lib.connect_material_expressions(e, "", sp, nm)
        out = lib.create_material_expression(mat, unreal.MaterialExpressionAdd, -600, 1500)
        lib.connect_material_expressions(kao, "", out, "A"); lib.connect_material_expressions(sp, "", out, "B")
    if style != 8: return out, ao
    names = ("P", "N", "Cam", "NBank", "VR", "VG", "VB", "VF", "Org", "Inv", "Prm")
    wet = custom(mat, WET, names, unreal.CustomMaterialOutputType.CMOT_FLOAT3, -900, 2300)
    src = {"P": wpos_expr, "N": normal_expr, "Cam": cam_expr, "NBank": nbank_expr}
    for i, ch in enumerate("RGBF"):
        t = lib.create_material_expression(mat, unreal.MaterialExpressionTextureObject, -1400, 2300 + i * 90)
        t.set_editor_property("texture", unreal.load_asset(mat_light.TEX[ch])); src["V" + ch] = t
    src["Org"] = mat_light._mpc(mat, "LightOrigin", -1400, 2700); src["Inv"] = mat_light._mpc(mat, "LightInvExt", -1400, 2760); src["Prm"] = mat_light._mpc(mat, "LightParams", -1400, 2820)
    for n in names: lib.connect_material_expressions(src[n], "", wet, n)
    add = lib.create_material_expression(mat, unreal.MaterialExpressionAdd, -600, 1900)
    lib.connect_material_expressions(out, "", add, "A"); lib.connect_material_expressions(wet, "", add, "B")
    return add, ao

def noise_texture(name="T_KitNoiseBank"):
    """Tileable noise bank (Scripts/gen_noise_bank.py -> Saved/gen/T_KitNoiseBank.png), imported once as /Game/Kit/Textures/T_KitNoiseBank (16-bit linear uncompressed, mips, wrap)."""
    tp = "/Game/Kit/Textures/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(tp):
        return unreal.EditorAssetLibrary.load_asset(tp)
    import os
    png = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Saved", "gen", name + ".png"))
    t = unreal.AssetImportTask(); t.set_editor_property("filename", png); t.set_editor_property("destination_path", "/Game/Kit/Textures")
    t.set_editor_property("destination_name", name); t.set_editor_property("replace_existing", True); t.set_editor_property("automated", True); t.set_editor_property("save", False)
    tools.import_asset_tasks([t])
    tex = unreal.EditorAssetLibrary.load_asset(tp)
    tex.set_editor_property("srgb", False)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_HDR)
    tex.set_editor_property("address_x", unreal.TextureAddress.TA_WRAP); tex.set_editor_property("address_y", unreal.TextureAddress.TA_WRAP)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_FROM_TEXTURE_GROUP)
    tex.set_editor_property("never_stream", True)
    unreal.EditorAssetLibrary.save_asset(tp)
    return tex

# damp ground round wells and fountains: a flat disc that repeats the paving under it and darkens towards the middle with a soft, ragged edge;
# its rim has exactly the colour of the paving, so the outline of the disc cannot be seen. An own master, the plain paving pays nothing for it.
DAMP = """float rr = length(LP.xy) / 50.0;
  float dk = smoothstep(0.26, 0.78, rr + (NB4(q / 62.0 + 27.0).g - 0.5) * 1.1 + (NB4(q / 17.0 + 5.0).g - 0.5) * 0.45);
  dk = max(dk, smoothstep(0.80, 0.96, rr));
  col *= lerp(float3(0.56, 0.58, 0.64), float3(1.0, 1.0, 1.0), dk); rough -= 0.10 * (1.0 - dk);"""

def make_master(style):
    damp = style == 13
    if damp: style = 8
    name = "M_Kit_S8D" if damp else "M_Kit_S%d" % style; full = PATH + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        mat = unreal.EditorAssetLibrary.load_asset(full); lib.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, PATH, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("two_sided", False)
    mat.set_editor_property("tangent_space_normal", False)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    wpos = lib.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1400, 0)
    vn = lib.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -1400, 100)
    lp = lib.create_material_expression(mat, unreal.MaterialExpressionTransformPosition, -1400, 200)
    lp.set_editor_property("transform_source_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    lp.set_editor_property("transform_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_INSTANCE)
    lib.connect_material_expressions(wpos, "", lp, "")
    vc = lib.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -1400, 300)
    # per-instance tint (custom data 0..2, default 1) and random
    cd = []
    for i in range(3):
        e = lib.create_material_expression(mat, unreal.MaterialExpressionPerInstanceCustomData, -1600, 400 + i * 80)
        e.set_editor_property("data_index", i); e.set_editor_property("const_default_value", 1.0); cd.append(e)
    tint = lib.create_material_expression(mat, unreal.MaterialExpressionAppendVector, -1500, 520)
    t01 = lib.create_material_expression(mat, unreal.MaterialExpressionAppendVector, -1500, 440)
    lib.connect_material_expressions(cd[0], "", t01, "A"); lib.connect_material_expressions(cd[1], "", t01, "B")
    lib.connect_material_expressions(t01, "", tint, "A"); lib.connect_material_expressions(cd[2], "", tint, "B")
    c1 = vparam(mat, "C1", (0.9, 0.85, 0.72, 1), -1400, 700); c2 = vparam(mat, "C2", (0.6, 0.55, 0.45, 1), -1400, 760)
    c3 = vparam(mat, "C3", (0.45, 0.38, 0.30, 1), -1400, 820)
    names = {}
    for nm, dv, y in (("Style", 0.0, 900), ("Seed", 0.0, 950), ("Wear", 1.0, 1000), ("Scale", 1.0, 1050), ("Alt", 0.0, 1100), ("EdgeAmt", 0.0, 1150), ("Emis", 0.0, 1200), ("BumpAmt", 1.0, 1250), ("Cube", 0.0, 1300), ("Detail", 1.0, 1350)):
        names[nm] = sparam(mat, nm, dv, -1400, y)
    ins = ["P", "N", "LP", "VC", "Tint", "C1", "C2", "C3", "Seed", "Wear", "Scale", "Alt", "EdgeAmt", "Cube", "Detail", "SZ", "VA", "NBank", "Cam", "K", "UV"]
    PRE = PRELUDE.replace("int st = (int)(Style + 0.5);", "int st = %d;" % style)   # constant style: the compiler drops every other branch
    if damp: PRE = PRE.replace("//DAMPN", "N = float3(0.0, 0.0, 1.0); bTop = true;")
    code = COLOR.replace("//DAMP", DAMP) if damp else COLOR
    col = custom(mat, PRE + code, ins, unreal.CustomMaterialOutputType.CMOT_FLOAT4, -300, 300)
    srcs = {"P": wpos, "N": vn, "LP": lp, "VC": vc, "Tint": tint, "C1": c1, "C2": c2, "C3": c3}
    szk = lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -1600, 1400)
    szk.set_editor_property("constant", unreal.LinearColor(0, 0, 1, 0))
    szt = lib.create_material_expression(mat, unreal.MaterialExpressionTransform, -1450, 1400)
    szt.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_INSTANCE)
    szt.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    lib.connect_material_expressions(szk, "", szt, "")
    szd = lib.create_material_expression(mat, unreal.MaterialExpressionDotProduct, -1300, 1400)
    lib.connect_material_expressions(szt, "", szd, "A"); lib.connect_material_expressions(szt, "", szd, "B")
    szr = lib.create_material_expression(mat, unreal.MaterialExpressionSquareRoot, -1150, 1400)
    lib.connect_material_expressions(szd, "", szr, "")
    srcs.update({k: names[k] for k in ("Seed", "Wear", "Scale", "Alt", "EdgeAmt", "Cube", "Detail")}); srcs["SZ"] = szr
    nbk = lib.create_material_expression(mat, unreal.MaterialExpressionTextureObject, -1600, 1500)
    nbk.set_editor_property("texture", noise_texture()); srcs["NBank"] = nbk
    nbd = lib.create_material_expression(mat, unreal.MaterialExpressionTextureObject, -1600, 1580)
    nbd.set_editor_property("texture", noise_texture("T_KitNoiseBankD")); srcs["NBankD"] = nbd
    cam = lib.create_material_expression(mat, unreal.MaterialExpressionCameraPositionWS, -1600, 1650); srcs["Cam"] = cam
    import mat_light
    mat_light.ensure_assets()
    look = mat_light._mpc(mat, "Look", -1600, 1720); srcs["K"] = look
    srcs["UV"] = lib.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1600, 1790)
    for k in ins:
        if k == "VA": lib.connect_material_expressions(vc, "A", col, "VA")
        else: lib.connect_material_expressions(srcs[k], "", col, k)
    bump = custom(mat, PRE + HEIGHT, ["P", "N", "LP", "VC", "Seed", "Wear", "Scale", "Alt", "BumpAmt", "Cube", "SZ", "NBank", "NBankD", "K", "UV", "VA"], unreal.CustomMaterialOutputType.CMOT_FLOAT3, -300, 800)
    srcs["BumpAmt"] = names["BumpAmt"]
    for k in ("P", "N", "LP", "VC", "Seed", "Wear", "Scale", "Alt", "BumpAmt", "Cube", "SZ", "NBank", "NBankD", "K", "UV"): lib.connect_material_expressions(srcs[k], "", bump, k)
    lib.connect_material_expressions(vc, "A", bump, "VA")
    mrgb = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -100, 250)
    mrgb.set_editor_property("r", True); mrgb.set_editor_property("g", True); mrgb.set_editor_property("b", True); mrgb.set_editor_property("a", False)
    lib.connect_material_expressions(col, "", mrgb, "")
    ma = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -100, 400)
    ma.set_editor_property("r", False); ma.set_editor_property("g", False); ma.set_editor_property("b", False); ma.set_editor_property("a", True)
    lib.connect_material_expressions(col, "", ma, "")
    lib.connect_material_property(ma, "", unreal.MaterialProperty.MP_ROUGHNESS)
    lib.connect_material_property(bump, "", unreal.MaterialProperty.MP_NORMAL)
    amb, ao = add_ambient_kit(mat, mrgb, bump, wpos, style, cam, nbk, vn, ma, sparam(mat, "Metal", 0.0, -1400, 1400))
    base = mrgb
    if ao is not None:   # contact also dims the moon a little, or a crate would still float in moonlight
        cc = custom(mat, "return C * lerp(1.0, A, 0.6);", ["C", "A"], unreal.CustomMaterialOutputType.CMOT_FLOAT3, -100, 100)
        lib.connect_material_expressions(mrgb, "", cc, "C"); lib.connect_material_expressions(ao, "", cc, "A"); base = cc
    lib.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    em = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -100, 600)
    lib.connect_material_expressions(mrgb, "", em, "A"); emis = names["Emis"]
    if style == 12:   # burning paper light: a slow breath of a few percent, bare flames (Emis > 3) flicker; every lantern on its own
        emis = custom(mat, "float a = T * (E > 3.0 ? 9.0 : 2.3) + R * 37.0; return E * (1.0 + (E > 3.0 ? 0.16 : 0.045) * (sin(a) * 0.6 + sin(a * 2.37 + R * 11.0) * 0.4));", ["E", "T", "R"], unreal.CustomMaterialOutputType.CMOT_FLOAT1, -300, 650)
        lib.connect_material_expressions(names["Emis"], "", emis, "E")
        lib.connect_material_expressions(lib.create_material_expression(mat, unreal.MaterialExpressionTime, -500, 700), "", emis, "T")
        lib.connect_material_expressions(lib.create_material_expression(mat, unreal.MaterialExpressionPerInstanceRandom, -500, 740), "", emis, "R")
    lib.connect_material_expressions(emis, "", em, "B")
    tot = lib.create_material_expression(mat, unreal.MaterialExpressionAdd, -500, 600)
    lib.connect_material_expressions(amb, "", tot, "A"); lib.connect_material_expressions(em, "", tot, "B")
    lib.connect_material_property(tot, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    spec = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -100, 700); spec.set_editor_property("r", 0.3)
    lib.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    spec.set_editor_property("r", 0.5 if style == 6 else {8: 0.10, 7: 0.12}.get(style, 0.25))
    lib.recompile_material(mat)
    unreal.EditorAssetLibrary.save_asset(full)
    try:
        st = lib.get_statistics(mat); print("OK: " + full + " compiled; instr ps=%d vs=%d samplers=%d" % (st.num_pixel_shader_instructions, st.num_vertex_shader_instructions, st.num_samplers))
    except Exception as ex:
        print("ERROR: M_Kit shader: " + " | ".join(l.strip()[:200] for l in str(ex).split("\n") if "error" in l.lower())[:1500])
    return mat

# name: (style, C1, C2, C3, seed, alt, wear, scale)   colours as seen on screen (sRGB); converted to linear below.
# Night palette: slate, blue-violet, sea green, ochre; warm light from amber paper and windows. No pink or magenta (enemy only), no cyan (ally only).
SLOTS = {
    "Plaster":    (0, (0.97, 0.80, 0.46), (0.54, 0.50, 0.60), (0.30, 0.30, 0.44), 1.0, 0, 1.0, 1),
    "PlasterTerra": (0, (0.70, 0.52, 0.34), (0.54, 0.50, 0.60), (0.30, 0.30, 0.44), 2.0, 0, 1.0, 1),
    "PlasterSea": (0, (0.34, 0.54, 0.54), (0.54, 0.52, 0.60), (0.24, 0.34, 0.44), 3.0, 0, 1.0, 1),
    "PlasterRose": (0, (0.36, 0.50, 0.68), (0.54, 0.50, 0.60), (0.30, 0.30, 0.44), 26.0, 0, 1.0, 1),
    "Trim":       (0, (0.68, 0.64, 0.74), (0.56, 0.53, 0.64), (0.36, 0.36, 0.50), 27.0, 0, 0.8, 1),
    "Stone":      (1, (0.58, 0.57, 0.68), (0.50, 0.49, 0.61), (0.34, 0.38, 0.48), 4.0, 0, 1.0, 1),
    "StoneDark":  (1, (0.43, 0.41, 0.53), (0.35, 0.33, 0.45), (0.24, 0.28, 0.38), 5.0, 0, 1.0, 1),
    "Terracotta": (2, (0.42, 0.30, 0.38), (0.33, 0.27, 0.40), (0.20, 0.30, 0.30), 6.0, 0, 1.0, 1),
    "Clay":       (2, (0.50, 0.37, 0.38), (0.42, 0.31, 0.37), (0.30, 0.26, 0.30), 7.0, 0, 1.0, 1),
    "Wood":       (3, (0.73, 0.52, 0.39), (0.68, 0.49, 0.37), (0.50, 0.46, 0.50), 8.0, 0, 1.0, 1),
    "WoodH":      (3, (0.73, 0.52, 0.39), (0.68, 0.49, 0.37), (0.50, 0.46, 0.50), 9.0, 1, 1.0, 1),
    "WoodDark":   (3, (0.59, 0.43, 0.37), (0.56, 0.41, 0.35), (0.58, 0.54, 0.58), 10.0, 0, 1.0, 1),
    "PaintTeal":  (7, (0.14, 0.44, 0.48), (0.55, 0.38, 0.26), (0.4, 0.4, 0.4), 11.0, 0, 1.0, 1),
    "PaintTealH": (7, (0.14, 0.44, 0.48), (0.55, 0.38, 0.26), (0.4, 0.4, 0.4), 12.0, 1, 1.0, 1),
    "PaintGreen": (7, (0.18, 0.40, 0.38), (0.55, 0.38, 0.26), (0.4, 0.4, 0.4), 13.0, 0, 1.0, 1),
    "PaintBlue":  (7, (0.22, 0.28, 0.56), (0.55, 0.38, 0.26), (0.4, 0.4, 0.4), 14.0, 0, 1.0, 1),
    "PaintCream": (7, (0.68, 0.64, 0.70), (0.55, 0.38, 0.26), (0.4, 0.4, 0.4), 15.0, 0, 1.0, 1),
    "Iron":       (4, (0.33, 0.35, 0.43), (0.50, 0.52, 0.62), (0.40, 0.26, 0.18), 16.0, 0, 1.0, 1),
    "Fabric":     (5, (0.94, 0.62, 0.26), (0.24, 0.22, 0.46), (0.5, 0.5, 0.5), 17.0, 0, 1.0, 1),
    "FabricSand": (5, (0.22, 0.46, 0.50), (0.82, 0.74, 0.62), (0.5, 0.5, 0.5), 18.0, 0, 1.0, 1),
    "Banner":     (5, (0.22, 0.21, 0.48), (0.22, 0.21, 0.48), (0.5, 0.5, 0.5), 35.0, 0, 1.0, 1.6),
    "BannerWarm": (5, (0.62, 0.32, 0.17), (0.62, 0.32, 0.17), (0.5, 0.5, 0.5), 36.0, 0, 1.0, 1.6),
    "Sack":       (5, (0.62, 0.52, 0.44), (0.56, 0.47, 0.40), (0.5, 0.5, 0.5), 19.0, 0, 1.0, 0.18),
    "Lemon":      (2, (0.96, 0.74, 0.20), (0.90, 0.52, 0.12), (0.6, 0.4, 0.2), 22.0, 0, 0.3, 1),
    "Soil":       (1, (0.24, 0.19, 0.18), (0.20, 0.15, 0.15), (0.16, 0.16, 0.16), 23.0, 0, 0.3, 1),
    # "Water" has its own material: Scripts/make_air_materials.py
    "WallBrick":  (9, (0.58, 0.40, 0.40), (0.46, 0.32, 0.38), (0.62, 0.60, 0.68), 28.0, 0, 1.0, 1),
    "WallPlank":  (10, (0.54, 0.38, 0.30), (0.42, 0.30, 0.26), (0.18, 0.16, 0.18), 29.0, 0, 1.0, 1),
    "EnamelCream": (11, (0.74, 0.70, 0.74), (0.9, 0.9, 0.9), (0.42, 0.38, 0.46), 30.0, 0, 1.0, 1),
    "EnamelCreamB": (11, (0.74, 0.62, 0.48), (0.9, 0.9, 0.9), (0.44, 0.36, 0.34), 31.0, 0, 1.0, 1),
    "EnamelTeal": (11, (0.14, 0.42, 0.50), (0.9, 0.9, 0.9), (0.04, 0.20, 0.28), 32.0, 0, 1.0, 1),
    "EnamelBlue": (11, (0.18, 0.28, 0.56), (0.9, 0.9, 0.9), (0.06, 0.12, 0.30), 33.0, 0, 1.0, 1),
    "EnamelGold": (11, (0.94, 0.68, 0.26), (0.9, 0.9, 0.9), (0.55, 0.34, 0.10), 34.0, 0, 1.0, 1),
    "Paving":     (8, (0.50, 0.50, 0.57), (0.40, 0.41, 0.50), (0.48, 0.45, 0.52), 25.0, 0, 1.0, 1),
    "PavingDamp": (13, (0.50, 0.50, 0.57), (0.40, 0.41, 0.50), (0.48, 0.45, 0.52), 25.0, 0, 1.0, 1),
    "Glass":      (6, (0.08, 0.10, 0.22), (0.22, 0.30, 0.52), (0.5, 0.5, 0.5), 20.0, 0, 1.0, 1),
    "Lamp":       (12, (1.0, 0.62, 0.20), (1.0, 0.90, 0.60), (0.5, 0.5, 0.5), 21.0, 0, 1.0, 1),
    "PaperAmber": (12, (1.0, 0.64, 0.20), (1.0, 0.88, 0.55), (0.5, 0.5, 0.5), 37.0, 0, 1.0, 1),
    "PaperOrange": (12, (0.98, 0.42, 0.12), (1.0, 0.72, 0.32), (0.5, 0.5, 0.5), 38.0, 0, 1.0, 1),
    "PaperCream": (12, (0.96, 0.80, 0.52), (1.0, 0.95, 0.76), (0.5, 0.5, 0.5), 39.0, 0, 1.0, 1),
    "Flame":      (12, (1.0, 0.68, 0.26), (1.0, 0.95, 0.75), (0.5, 0.5, 0.5), 40.0, 0, 1.0, 1),
}
EMIS = {"Glass": 1.9, "Lamp": 2.2, "PaperAmber": 1.9, "PaperOrange": 2.0, "PaperCream": 1.5, "Flame": 4.0}

def lin(c): return tuple(max(0.0, v) ** 2.2 for v in c)

def make_instances(masters):
    f = unreal.MaterialInstanceConstantFactoryNew()
    for nm, (style, c1, c2, c3, seed, alt, wear, scale) in SLOTS.items():
        full = PATH + "/MI_Kit_" + nm
        if unreal.EditorAssetLibrary.does_asset_exist(full):
            mi = unreal.EditorAssetLibrary.load_asset(full)
        else:
            mi = tools.create_asset("MI_Kit_" + nm, PATH, unreal.MaterialInstanceConstant, f)
        mi.set_editor_property("parent", masters[style])
        for pn, v in (("C1", c1), ("C2", c2), ("C3", c3)):
            l = lin(v); lib.set_material_instance_vector_parameter_value(mi, pn, unreal.LinearColor(l[0], l[1], l[2], 1))
        emis = EMIS.get(nm, 0.0)
        for pn, v in (("Style", style), ("Seed", seed), ("Alt", alt), ("Wear", wear), ("Scale", scale), ("Emis", emis)):
            lib.set_material_instance_scalar_parameter_value(mi, pn, float(v))
        lib.set_material_instance_scalar_parameter_value(mi, "Metal", 0.85 if nm == "EnamelGold" else 0.0)
        lib.set_material_instance_scalar_parameter_value(mi, "Bounce", 0.40 if nm in ("Wood", "WoodDark", "WoodH", "Iron", "PaintTeal", "PaintBlue") else 0.0)
        lib.set_material_instance_scalar_parameter_value(mi, "Cube", 1.0 if nm.startswith(("Plaster", "Wall")) else 0.0)
        unreal.EditorAssetLibrary.save_asset(full)
    print("OK: kit instances " + str(len(SLOTS)))

try:
    unreal.EditorAssetLibrary.make_directory(PATH)
    masters = {}
    for stl in sorted(set(v[0] for v in SLOTS.values())):
        masters[stl] = make_master(stl)
    make_instances(masters)
    if unreal.EditorAssetLibrary.does_asset_exist(PATH + "/M_Kit"): unreal.EditorAssetLibrary.delete_asset(PATH + "/M_Kit")
except Exception as e:
    unreal.log_error("ERROR: make_kit_materials: " + str(e)); print("ERROR: " + str(e))
