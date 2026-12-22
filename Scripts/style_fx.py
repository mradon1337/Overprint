# style_fx - the shader code that makes the three art-direction prototypes (branch styl) differ. Imported by the material scripts.
# They run once per style with the environment variable OP_STYLE=1|2|3 and then write into /Game/Style/S<n> (same asset names),
# the game swaps materials by name (OPStyle.cpp). Without OP_STYLE every script behaves exactly as before.
#   1 porcelain   2 lantern night   3 drawn album
import os
import unreal

STYLE = int(os.environ.get("OP_STYLE", "0") or 0)
DIR = "/Game/Style/S%d" % STYLE

def V(c):
    """colour as seen on screen -> HLSL float3 literal in linear space"""
    return "float3(%.4f, %.4f, %.4f)" % tuple(max(v, 0.0) ** 2.2 for v in c)

# ------------------------------------------------------------------------------------------------ kit meshes and walls (M_Kit)
# Variables of the surrounding code: col, rough, st, q (world coords of the face, cm), P, N, lz (height), Tint, C1, vert, bTop, aa,
# wearM (1 on arrises), VC, sd, Cube, Detail. Noise: NB4(p) (rgba value noise), FB3(p,w).
KIT = {}

KIT[1] = r"""
{
  float3 ivory = %(ivory)s, celadon = %(celadon)s, powder = %(powder)s, cobalt = %(cobalt)s, deep = %(deep)s, gold = %(gold)s;
  float pool = FB3(q / 190.0 + 3.0, aa / 190.0);
  float fine = saturate(1.0 - aa / 2.5);
  float craz = (1.0 - smoothstep(0.0, 0.004 + aa * 0.002, abs(NB4(q / 46.0).g - 0.5))) * fine;
  float goldE = smoothstep(0.10, 0.45, wearM);
  if (st == 0) {
    float3 src = pow(max(Tint.rgb, 0.0), 0.4545) * float3(0.97, 0.80, 0.46);   // the colour the dresser asked for (OPDress ToPlaster)
    float warm = src.r - src.b;
    float3 glaze = warm > 0.07 ? ivory : (warm < -0.07 ? powder : (src.g > src.r + 0.025 ? celadon : ivory));
    col = glaze * (0.93 + 0.14 * pool) * (1.0 - 0.10 * craz);
    if (Cube > 0.5 && vert > 0.5) {
      float hz = max(lz - 20.0, 0.0);
      float ink = 0.0, gl = 0.0;
      float tone = 0.75 + 0.5 * NB4(q / 23.0 + 7.0).r;          // brush pigment pooling
      // dado: solid cobalt wash with a brushed wave on top, gold fillets
      float wave = 56.0 + 6.0 * sin(q.x * 0.11) + 3.0 * (NB4(q / 31.0).b - 0.5) * 2.0;
      ink = max(ink, 1.0 - smoothstep(wave - aa, wave + aa, hz));
      float scal = length(float2(frac(q.x / 28.0) * 28.0 - 14.0, hz - 40.0));
      float inside = step(hz, 56.0);
      ink *= 1.0 - inside * (1.0 - smoothstep(1.0, 1.6 + aa, abs(scal - 11.0))) * step(40.0, hz) * 0.9;
      ink *= 1.0 - inside * (1.0 - smoothstep(1.0, 1.6 + aa, abs(scal - 6.0))) * step(40.0, hz) * 0.9;
      gl = max(gl, 1.0 - smoothstep(1.3, 1.3 + aa, abs(hz - 68.0)));
      // frieze: brush scrolls, mirrored cell by cell, well above eye level
      if (hz > 248.0 && hz < 334.0) {
        float cw = 62.0, cid = floor(q.x / cw);
        float2 p = float2(frac(q.x / cw) * cw - cw * 0.5, hz - 291.0);
        p.x *= (fmod(abs(cid), 2.0) < 0.5) ? 1.0 : -1.0;
        float r = length(p), an = atan2(p.y, p.x);
        float turn = frac((r - an * 1.75) / 11.0);
        float w = 0.17 + 0.13 * saturate(r / 28.0);
        float spiral = (1.0 - smoothstep(w - aa / 11.0, w + aa / 11.0, abs(turn - 0.5))) * (1.0 - smoothstep(25.0, 27.0, r));
        float leaf = 1.0 - smoothstep(0.9, 1.1, length((float2(abs(p.x), abs(p.y)) - float2(27.0, 20.0)) * float2(1.0 / 8.0, 1.0 / 5.0)));
        ink = max(ink, max(spiral, leaf) * tone);
        gl = max(gl, 1.0 - smoothstep(1.4, 1.4 + aa, min(abs(hz - 254.0), abs(hz - 328.0))));
      }
      // high waves: overlapping arcs on some stretches
      if (hz > 372.0 && H2(float2(floor(q.x / 420.0), 3.0)) > 0.45) {
        float2 g = float2(q.x / 44.0, (hz - 372.0) / 22.0);
        float row = floor(g.y); g.x += fmod(row, 2.0) * 0.5;
        float2 f = float2(frac(g.x) - 0.5, frac(g.y));
        float rr = length(f * float2(44.0, 22.0));
        float arcs = max(1.0 - smoothstep(1.3, 1.3 + aa, abs(rr - 20.0)), max(1.0 - smoothstep(1.3, 1.3 + aa, abs(rr - 13.0)), 1.0 - smoothstep(1.3, 1.3 + aa, abs(rr - 6.0))));
        ink = max(ink, arcs * (1.0 - smoothstep(460.0, 520.0, hz)) * tone);
      }
      col = lerp(col, lerp(cobalt, deep, saturate(tone - 0.6)), saturate(ink));
      col = lerp(col, gold, saturate(gl));
    }
    rough = 0.17;
  }
  else if (st == 1) {
    float blk = frac(sin(VC.b * 91.7 + sd) * 437.5);
    col = lerp(ivory * 1.02, celadon, step(0.72, blk) * 0.8) * (0.90 + 0.16 * pool) * (1.0 - 0.08 * craz);
    col = lerp(col, gold, goldE * 0.85);
    rough = lerp(0.20, 0.30, goldE);
  }
  else if (st == 2) {
    float blk = frac(sin(VC.b * 53.1 + sd) * 123.7);
    col = lerp(cobalt, deep, blk) * (0.85 + 0.3 * pool);
    col = lerp(col, powder, step(0.93, blk) * 0.6);
    col = lerp(col, gold, smoothstep(0.35, 0.8, wearM) * 0.5);
    rough = 0.12;
  }
  else if (st == 3) { col = lerp(col, col * 1.04, 0.5); col = lerp(col, gold * 0.8, smoothstep(0.3, 0.7, wearM) * 0.35); rough = 0.45; }
  else if (st == 7) { col = C1 * Tint * (0.90 + 0.20 * pool) * (1.0 - 0.10 * craz); col = lerp(col, gold, goldE * 0.7); rough = 0.16; }
  else if (st == 4) { col = gold * (0.75 + 0.45 * NB4(q / 3.0).g); rough = 0.26; spec = 0.6; }
  else if (st == 5) { rough = 0.55; }
  else if (st == 8) {
    // matte bisque flags laid on the diagonal, small cobalt lozenges where four meet
    float2 dq = float2(q.x + q.y, q.x - q.y) * 0.7071;
    float ts = 84.0; float2 id = floor(dq / ts); float2 f = frac(dq / ts);
    float d = min(min(f.x, 1.0 - f.x), min(f.y, 1.0 - f.y)) * ts;
    col = lerp(%(bisque)s, %(bisque2)s, H2(id + 4.0)) * (0.84 + 0.32 * FB3(q / 260.0 + 1.0, aa / 260.0));
    col *= 1.0 - 0.28 * (1.0 - smoothstep(0.5, 0.9 + aa, d)) * saturate(1.0 - aa / 9.0 + 0.3);
    float2 c = min(f, 1.0 - f) * ts;
    float loz = 1.0 - smoothstep(9.0 - aa, 9.0 + aa, c.x + c.y);
    col = lerp(col, cobalt, loz * step(0.55, H2(floor(dq / ts + 0.5))));
    rough = 0.55; spec = 0.35;
  }
  else if (st == 6) { col = lerp(deep, powder, saturate((lz - 60.0) / 220.0) * 0.5); col += 0.10 * smoothstep(0.7, 1.0, 1.0 - abs(frac((q.x + q.y) / 55.0) - 0.5) * 2.0); rough = 0.07; }
  else if (st == 9) { col = lerp(col, col * float3(1.12, 1.0, 0.95), 0.6); }
  else if (st == 10) { col = col * 1.9 + float3(0.04, 0.03, 0.015); }
  else if (st == 11) { col = lerp(col, gold, goldE * 0.6); rough = 0.14; }
}
""" % dict(ivory=V((0.93, 0.91, 0.85)), celadon=V((0.67, 0.81, 0.74)), powder=V((0.70, 0.79, 0.90)), cobalt=V((0.10, 0.24, 0.62)),
           deep=V((0.05, 0.11, 0.36)), gold=V((0.90, 0.68, 0.24)), bisque=V((0.60, 0.57, 0.51)), bisque2=V((0.51, 0.52, 0.52)))

KIT[2] = r"""
{
  float pool = FB3(q / 210.0 + 3.0, aa / 210.0);
  float lum = dot(col, float3(0.30, 0.59, 0.11));
  if (st == 0) {
    float3 src = pow(max(Tint.rgb, 0.0), 0.4545) * float3(0.97, 0.80, 0.46);   // the colour the dresser asked for (OPDress ToPlaster)
    float warm = src.r - src.b;
    float3 base = warm > 0.20 ? %(plum)s : (warm > 0.07 ? %(moon)s : (warm < -0.07 ? %(slate)s : (src.g > src.r + 0.025 ? %(teal)s : %(moon)s)));
    float strokes = FB3(float2(q.x / 9.0, q.y / 80.0) + 5.0, aa / 9.0);
    float big = NB4(q * float2(1.0 / 420.0, 1.0 / 260.0) + 11.0).g;
    float hz = max(lz - 20.0, 0.0);
    col = base * (0.80 + 0.44 * big) * (0.93 + 0.14 * strokes);
    col *= lerp(float3(1, 1, 1), float3(0.72, 0.72, 0.82), vert * Cube * (1.0 - smoothstep(58.0, 61.0 + aa, hz)));
    // painted stripe over the dado and a few loose bricks high up
    col = lerp(col, %(amberd)s, vert * Cube * (1.0 - smoothstep(1.4, 1.4 + aa, abs(hz - 66.0))) * 0.8);
    rough = 0.82;
  }
  else if (st == 1) { col = %(stone)s * (0.55 + 1.0 * lum) * (0.90 + 0.2 * pool); rough = 0.62; }
  else if (st == 2) { col = lerp(%(roof)s, %(roof2)s, frac(sin(VC.b * 53.1 + sd) * 123.7)) * (0.85 + 0.3 * pool); rough = 0.30; spec = 0.5; }
  else if (st == 3) { col *= float3(0.78, 0.74, 0.80); rough = 0.6; }
  else if (st == 7) { col = C1 * Tint * (0.80 + 0.4 * pool); rough = 0.45; }
  else if (st == 8) {
    // wet cobbles: rounded setts, mirror-like puddles
    float2 g = q / float2(34.0, 24.0); g.x += fmod(floor(g.y), 2.0) * 0.5;
    float2 id = floor(g); float2 f = frac(g) - 0.5;
    float d = length(max(abs(f) * float2(34.0, 24.0) - float2(11.0, 6.0), 0.0)) - 5.0;
    float joint = smoothstep(-0.8 - aa, 0.8 + aa, d) * saturate(1.0 - aa / 12.0 + 0.25);
    col = %(cobble)s * (0.72 + 0.56 * H2(id + 7.0));
    float pud = smoothstep(0.60, 0.66, NB4(q / 420.0 + 2.0).g);
    col *= (1.0 - 0.55 * joint) * lerp(float3(1.0, 1.0, 1.0), float3(0.66, 0.70, 0.90), pud);
    rough = lerp(0.38, 0.06, pud); spec = 0.5;
  }
  else if (st == 6) {
    // windows: a good part of them is lit from inside (emissive through Emis)
    float2 cell = floor(float2(q.x + 7.0, lz) / float2(130.0, 190.0)) + floor(P.xy / 900.0);
    float lit = step(0.42, H2(cell + 0.5));
    float warm = H2(cell + 9.0);
    float curtain = 0.75 + 0.25 * sin(q.x * 0.22 + warm * 30.0);
    col = lerp(%(dark)s, lerp(%(amber)s, %(peach)s, warm) * curtain * (0.55 + 0.45 * saturate(1.0 - (lz - 60.0) / 400.0)), lit);
    rough = 0.15;
  }
  else if (st == 9 || st == 10) { col *= float3(0.80, 0.76, 0.86); }
  else if (st == 4) { col *= 0.6; rough = 0.4; }
  else if (st == 11) { col *= float3(0.55, 0.60, 0.85); }
}
""" % dict(slate=V((0.43, 0.50, 0.70)), plum=V((0.56, 0.44, 0.63)), teal=V((0.34, 0.55, 0.63)), moon=V((0.66, 0.63, 0.72)),
           amberd=V((0.86, 0.58, 0.28)), stone=V((0.66, 0.65, 0.76)), roof=V((0.13, 0.33, 0.42)), roof2=V((0.20, 0.22, 0.40)),
           cobble=V((0.46, 0.47, 0.62)), water=V((0.20, 0.24, 0.48)), dark=V((0.08, 0.10, 0.22)), amber=V((1.0, 0.68, 0.26)), peach=V((1.0, 0.82, 0.52)))

# shared helper of the drawn style: pigment wash with darker tide lines
_WASH = r"""
  float washA = FB3(q / 170.0 + 9.0, aa / 170.0), washB = NB4(q / 57.0 + 3.0).a;
  float wash = 0.88 + 0.24 * washA + 0.08 * (washB - 0.5);
  float tide = (1.0 - smoothstep(0.004, 0.018 + aa / 200.0, abs(NB4(q / 260.0 + 21.0).b - 0.52))) * saturate(1.0 - aa / 14.0);
  float grainP = (NB4(q / 1.6).r - 0.5) * saturate(1.0 - aa / 1.2);
  float wob = (NB4(q / 37.0).g - 0.5) * 3.2;
  float lw = 0.55 + aa * 0.55;                 // ink line half width: about one pixel at any distance
"""

KIT[3] = r"""
{
""" + _WASH + r"""
  float3 ink = %(ink)s;
  float lum = dot(col, float3(0.30, 0.59, 0.11));
  float inkE = smoothstep(0.16, 0.42, wearM);
  if (st == 0) {
    float3 src = pow(max(Tint.rgb, 0.0), 0.4545) * float3(0.97, 0.80, 0.46);   // the colour the dresser asked for (OPDress ToPlaster)
    float warm = src.r - src.b;
    float3 base = warm > 0.20 ? %(shell)s : (warm < -0.07 ? %(mist)s : (src.g > src.r + 0.025 ? %(sage)s : %(paper)s));
    base = lerp(dot(base, float3(0.3, 0.59, 0.11)).xxx, base, 1.25);
    col = base * wash;
    if (vert > 0.5 && Cube > 0.5) {
      float hz = max(lz - 20.0, 0.0);
      float top = 54.0 + wob * 0.35;
      col *= lerp(float3(1, 1, 1), float3(0.70, 0.66, 0.78), 1.0 - smoothstep(top - aa, top + aa, hz));
      float l = 1.0 - smoothstep(lw, lw + aa, abs(hz - top));
      l = max(l, (1.0 - smoothstep(lw * 0.6, lw * 0.6 + aa, abs(hz - top - 6.0 - wob * 0.3))) * step(0.45, NB4(float2(q.x / 90.0, 0.3)).r));
      // drawn brick patches: outlines only, low or high, never at eye level
      float cid = floor(q.x / 270.0);
      float hi = step(0.5, H2(float2(cid, 4.0)));
      float2 pc = float2((cid + 0.3 + 0.4 * H2(float2(cid, 1.0))) * 270.0, lerp(28.0, 300.0 + 60.0 * H2(float2(cid, 2.0)), hi));
      float2 b = float2(q.x + wob, hz + wob) / float2(19.0, 9.0); b.x += fmod(floor(b.y), 2.0) * 0.5;
      float2 bid = floor(b); float2 bf = frac(b);
      float2 bc = float2((bid.x + 0.5 - fmod(floor((hz + wob) / 9.0), 2.0) * 0.5) * 19.0, (bid.y + 0.5) * 9.0);
      float inPatch = step(length((bc - pc) / float2(46.0, 22.0)), 1.0) * step(0.30, H2(float2(cid, 8.0)));
      float bd = min(min(bf.x, 1.0 - bf.x) * 19.0, min(bf.y, 1.0 - bf.y) * 9.0);
      float brick = inPatch * step(0.28, H2(bid + 2.0));
      col = lerp(col, %(brick)s * wash, brick * 0.75);
      l = max(l, brick * (1.0 - smoothstep(lw, lw + aa, bd)));
      col = lerp(col, ink, saturate(l) * saturate(1.3 - aa / 6.0));
    }
  }
  else if (st == 1) { col = %(stone)s * wash * (0.80 + 0.45 * lum); }
  else if (st == 2) { col = lerp(%(roof)s, %(roof2)s, frac(sin(VC.b * 53.1 + sd) * 123.7)) * wash; }
  else if (st == 3 || st == 9 || st == 10) {
    float3 wood = lerp(%(wood)s, %(wood2)s, step(0.55, H2(float2(floor((q.x + q.y * (bTop ? 1.0 : 0.0)) / 13.0), 5.0)))) * wash;
    if (st == 9) wood = %(brick)s * wash * (0.9 + 0.2 * H2(floor(q / float2(25.0, 12.5))));
    float2 g = (st == 3) ? float2((Alt < 0.5) ? LP.x + LP.y : LP.y + LP.z, (Alt < 0.5) ? LP.z : LP.x) : q;
    float seam;
    if (st == 9) { float2 b = g / float2(25.0, 12.5); b.x += fmod(floor(b.y), 2.0) * 0.5; float2 f = frac(b); seam = min(min(f.x, 1.0 - f.x) * 25.0, min(f.y, 1.0 - f.y) * 12.5); }
    else seam = min(frac((g.x + wob * 0.3) / 24.0), 1.0 - frac((g.x + wob * 0.3) / 24.0)) * 24.0;
    float grain = (1.0 - smoothstep(0.012, 0.03 + aa * 0.02, abs(NB4(float2(g.x / 9.0, g.y / 130.0) + 7.0).g - 0.5))) * saturate(1.0 - aa / 1.6);
    float l = max(1.0 - smoothstep(lw, lw + aa, seam), grain * 0.3);
    col = lerp(wood, ink, saturate(l) * saturate(1.3 - aa / 8.0));
  }
  else if (st == 7) { col = C1 * Tint * wash; }
  else if (st == 4) { col = ink * 1.6; }
  else if (st == 8) {
    // hand-laid flagstones drawn with an ink line (cellular)
    float2 g = (q + wob * 1.4) / 66.0; float2 ig = floor(g), fg = frac(g);
    float d1 = 9.0, d2 = 9.0, pick = 0.0;
    [unroll] for (int j = -1; j <= 1; j++) [unroll] for (int i = -1; i <= 1; i++) {
      float2 o = float2(i, j), id = ig + o;
      float2 r = o + 0.15 + 0.7 * float2(H2(id), H2(id + 31.7)) - fg;
      float d = dot(r, r);
      if (d < d1) { d2 = d1; d1 = d; pick = H2(id + 5.0); } else if (d < d2) d2 = d;
    }
    float edge = (sqrt(d2) - sqrt(d1)) * 33.0;
    col = (pick < 0.6 ? %(pave)s : (pick < 0.82 ? %(pave2)s : %(pave3)s)) * wash;
    col = lerp(col, ink, (1.0 - smoothstep(lw * 0.7, lw * 0.7 + aa, edge)) * saturate(1.15 - aa / 6.0) * 0.62);
  }
  else if (st == 6) { col = lerp(%(glass)s, %(mist)s, smoothstep(0.82, 0.9, 1.0 - abs(frac((q.x + q.y) / 48.0) - 0.5) * 2.0)); }
  else if (st == 11) { col *= wash; }
  if (st != 8) col = lerp(col, ink, inkE * 0.92);
  col = lerp(col, col * 0.80, tide * 0.8) * (1.0 + 0.06 * grainP);
  rough = 0.95; spec = 0.05;
}
""" % dict(ink=V((0.13, 0.11, 0.20)), paper=V((0.92, 0.87, 0.74)), mist=V((0.62, 0.76, 0.81)), sage=V((0.71, 0.78, 0.60)),
           shell=V((0.89, 0.69, 0.62)), brick=V((0.77, 0.47, 0.37)), stone=V((0.86, 0.82, 0.73)), roof=V((0.30, 0.50, 0.57)),
           roof2=V((0.38, 0.42, 0.58)), wood=V((0.90, 0.66, 0.38)), wood2=V((0.83, 0.56, 0.33)), pave=V((0.78, 0.72, 0.59)),
           pave2=V((0.73, 0.70, 0.62)), pave3=V((0.80, 0.68, 0.55)), glass=V((0.20, 0.30, 0.48)))

# per style: brightness cap (linear luminance) and bump strength
KIT_CAP = {1: 0.70, 2: 0.95, 3: 0.68}
KIT_BUMP = {1: 0.12, 2: 0.8, 3: 0.0}

# slot colour overrides (C1, C2, C3 as seen on screen)
KIT_SLOTS = {
    1: {"Wood": ((0.84, 0.68, 0.48), (0.80, 0.63, 0.43), (0.6, 0.55, 0.45)), "WoodH": ((0.84, 0.68, 0.48), (0.80, 0.63, 0.43), (0.6, 0.55, 0.45)),
        "WoodDark": ((0.74, 0.56, 0.38), (0.69, 0.52, 0.35), (0.62, 0.58, 0.54)),
        "PaintTeal": ((0.35, 0.66, 0.60), (0.7, 0.48, 0.28), (0.5, 0.5, 0.5)), "PaintTealH": ((0.35, 0.66, 0.60), (0.7, 0.48, 0.28), (0.5, 0.5, 0.5)),
        "PaintGreen": ((0.48, 0.70, 0.55), (0.7, 0.48, 0.28), (0.5, 0.5, 0.5)), "PaintBlue": ((0.12, 0.27, 0.66), (0.7, 0.48, 0.28), (0.5, 0.5, 0.5)),
        "PaintCream": ((0.93, 0.91, 0.84), (0.7, 0.48, 0.28), (0.5, 0.5, 0.5)),
        "Fabric": ((0.93, 0.91, 0.85), (0.12, 0.27, 0.66), (0.5, 0.5, 0.5)), "FabricSand": ((0.93, 0.91, 0.85), (0.33, 0.62, 0.55), (0.5, 0.5, 0.5))},
    2: {"PaintTeal": ((0.12, 0.50, 0.55), (0.5, 0.35, 0.22), (0.3, 0.3, 0.3)), "PaintTealH": ((0.12, 0.50, 0.55), (0.5, 0.35, 0.22), (0.3, 0.3, 0.3)),
        "PaintGreen": ((0.16, 0.44, 0.40), (0.5, 0.35, 0.22), (0.3, 0.3, 0.3)), "PaintCream": ((0.70, 0.66, 0.66), (0.5, 0.35, 0.22), (0.3, 0.3, 0.3)),
        "Wood": ((0.70, 0.48, 0.34), (0.66, 0.45, 0.32), (0.5, 0.45, 0.45)), "WoodH": ((0.70, 0.48, 0.34), (0.66, 0.45, 0.32), (0.5, 0.45, 0.45)), "WoodDark": ((0.54, 0.36, 0.28), (0.50, 0.34, 0.27), (0.6, 0.55, 0.55)),
        "Fabric": ((0.98, 0.72, 0.32), (0.22, 0.20, 0.46), (0.5, 0.5, 0.5)), "FabricSand": ((0.20, 0.52, 0.55), (0.92, 0.84, 0.66), (0.5, 0.5, 0.5))},
    3: {"PaintTeal": ((0.36, 0.62, 0.64), (0.5, 0.35, 0.22), (0.3, 0.3, 0.3)), "PaintTealH": ((0.36, 0.62, 0.64), (0.5, 0.35, 0.22), (0.3, 0.3, 0.3)),
        "PaintGreen": ((0.50, 0.64, 0.50), (0.5, 0.35, 0.22), (0.3, 0.3, 0.3)), "PaintBlue": ((0.36, 0.44, 0.66), (0.5, 0.35, 0.22), (0.3, 0.3, 0.3)),
        "PaintCream": ((0.92, 0.87, 0.74), (0.5, 0.35, 0.22), (0.3, 0.3, 0.3)),
        "Fabric": ((0.92, 0.87, 0.74), (0.42, 0.62, 0.66), (0.5, 0.5, 0.5)), "FabricSand": ((0.92, 0.87, 0.74), (0.80, 0.50, 0.40), (0.5, 0.5, 0.5))},
}
KIT_EMIS = {2: {"Glass": 1.5, "Lamp": 3.0}}

# ------------------------------------------------------------------------------------------------ extra ambient term (both wall materials)
# inputs: P (world), N, Cam (camera position), E (irradiance / pi), Base. returns the emissive colour.
AMB = {}
AMB[1] = r"""
float3 V = normalize(Cam - P);
float f = pow(1.0 - saturate(dot(N, V)), 4.0);
float3 R = reflect(-V, N);
// glaze: a cheap painted reflection of the sky, stronger at grazing angles; the floor stays matte
float3 sky = lerp(float3(0.75, 0.72, 0.64), float3(0.28, 0.46, 0.72), saturate(R.z));
float gloss = (abs(N.z) > 0.7) ? 0.05 : 0.22;
return Base * E * 1.05 + sky * f * gloss * saturate(dot(E, float3(1.0, 1.0, 1.0)) * 0.9);
"""
AMB[2] = r"""
float3 V = normalize(Cam - P);
float3 amb = Base * (max(E, float3(0.18, 0.19, 0.40)) * 1.15 + float3(0.04, 0.043, 0.10));
if (N.z > 0.9) {
  // wet ground: puddles mirror the light above them
  float pud = smoothstep(0.60, 0.66, Texture2DSample(NBank, NBankSampler, (P.xy / 420.0 + 2.0) / 64.0).g);
  float f = 0.05 + 0.95 * pow(1.0 - saturate(V.z), 3.0);
  float streak = Texture2DSample(NBank, NBankSampler, float2(P.x / 23.0, P.y / 23.0) / 64.0).r;
  amb += (E * 0.5 + float3(0.05, 0.035, 0.10)) * (f + 0.06) * pud * (0.75 + 0.5 * streak);
}
return amb;
"""
AMB[3] = r"""
// shade is drawn: fine diagonal pen hatching in the ambient term (in sunlight it all but disappears), faded out with distance
float u = (abs(N.z) > 0.7) ? (P.x + P.y) : (P.x + P.y + P.z * 1.35);
u += 5.0 * (Texture2DSample(NBank, NBankSampler, P.xy / 3000.0).g - 0.5);
float t = u / 8.5;
float w = fwidth(t);
float line_ = 1.0 - smoothstep(0.16 - w, 0.16 + w, abs(frac(t) - 0.5));
float k = saturate(1.0 - w * 2.6);
float occ = saturate((0.42 - dot(E, float3(0.33, 0.33, 0.33))) * 5.0);
float h = lerp(1.0, 0.62, line_ * k * occ);
return Base * max(E * float3(0.96, 0.94, 1.08), float3(0.22, 0.19, 0.38)) * 1.25 * h;
"""

def ambient_mod(mat, lib, base_expr, normal_expr, wpos_expr, nbank_expr, x=-700, y=1900):
    """replaces Base * E by the style's version"""
    import mat_light
    E = mat_light.irradiance(mat, wpos_expr, normal_expr, x - 1500, y)
    cam = lib.create_material_expression(mat, unreal.MaterialExpressionCameraPositionWS, x - 200, y + 200)
    c = lib.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
    code = AMB[STYLE]
    c.set_editor_property("code", code)
    c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ins = []
    for n in ("P", "N", "Cam", "E", "Base", "NBank"):
        i = unreal.CustomInput(); i.set_editor_property("input_name", n); ins.append(i)
    c.set_editor_property("inputs", ins)
    for n, e in (("P", wpos_expr), ("N", normal_expr), ("Cam", cam), ("E", E), ("Base", base_expr), ("NBank", nbank_expr)):
        lib.connect_material_expressions(e, "", c, n)
    return c

# ------------------------------------------------------------------------------------------------ map bodies, floors, breakables (M_Paint)
# variables: col, st (0 plaster 1 stone 2 tiles 3 wood 4 metal 5 fabric 6 breakable 7 sign 8 glass), q, P, zz, vert, bTop, aa, ao, C1, C2, rough
PAINT = {}
PAINT[1] = r"""
{
  float pool = NB(q / 190.0).g;
  if (st == 0) { col = %(ivory)s * (0.94 + 0.12 * pool); col = lerp(col, %(cobalt)s, vert * (1.0 - smoothstep(58.0 - aa, 58.0 + aa, zz))); rough = 0.2; }
  else if (st == 1) { col = %(ivory)s * (0.90 + 0.2 * pool); rough = 0.25; }
  else if (st == 2) {
    float2 dq = float2(q.x + q.y, q.x - q.y) * 0.7071;
    float ts = 84.0; float2 id = floor(dq / ts); float2 f = frac(dq / ts);
    float d = min(min(f.x, 1.0 - f.x), min(f.y, 1.0 - f.y)) * ts;
    col = lerp(%(bisque)s, %(bisque2)s, H2(id + 4.0)) * (0.84 + 0.32 * NB(q / 260.0 + 1.0).g);
    col *= 1.0 - 0.28 * (1.0 - smoothstep(0.5, 0.9 + aa, d));
    float2 c = min(f, 1.0 - f) * ts;
    col = lerp(col, %(cobalt)s, (1.0 - smoothstep(9.0 - aa, 9.0 + aa, c.x + c.y)) * step(0.55, H2(floor(dq / ts + 0.5))));
    rough = 0.55;
  }
  else if (st == 3 || st == 6) { col = col * 2.1 + float3(0.05, 0.035, 0.018); }
}
""" % dict(ivory=V((0.91, 0.89, 0.83)), cobalt=V((0.10, 0.24, 0.62)), bisque=V((0.60, 0.57, 0.51)), bisque2=V((0.51, 0.52, 0.52)))

PAINT[2] = r"""
{
  float pool = NB(q / 190.0).g;
  if (st == 0) { col = %(slate)s * (0.82 + 0.36 * pool); rough = 0.85; }
  else if (st == 1) { col = %(stone)s * (0.85 + 0.3 * pool); }
  else if (st == 2) {
    float2 g = q / float2(34.0, 24.0); g.x += fmod(floor(g.y), 2.0) * 0.5;
    float2 id = floor(g); float2 f = frac(g) - 0.5;
    float d = length(max(abs(f) * float2(34.0, 24.0) - float2(11.0, 6.0), 0.0)) - 5.0;
    float pud = smoothstep(0.60, 0.66, NB(q / 420.0 + 2.0).g);
    col = %(cobble)s * (0.72 + 0.56 * H2(id + 7.0));
    col *= (1.0 - 0.55 * smoothstep(-0.8 - aa, 0.8 + aa, d)) * lerp(float3(1.0, 1.0, 1.0), float3(0.66, 0.70, 0.90), pud) * lerp(0.55, 1.0, ao);
    rough = lerp(0.38, 0.06, pud);
  }
  else if (st == 6 || st == 3) { col = col * 1.7 + float3(0.02, 0.01, 0.005); }
}
""" % dict(slate=V((0.43, 0.49, 0.68)), stone=V((0.56, 0.55, 0.66)), cobble=V((0.46, 0.47, 0.62)), water=V((0.20, 0.24, 0.48)))

PAINT[3] = r"""
{
""" + _WASH.replace("FB3(q / 170.0 + 9.0, aa / 170.0)", "NB(q / 170.0 + 9.0).g").replace("NB4(", "NB(") + r"""
  float3 ink = %(ink)s;
  if (st == 0) col = %(paper)s * wash;
  else if (st == 1) col = %(stone)s * wash;
  else if (st == 2) {
    float2 g = (q + wob * 1.4) / 66.0; float2 ig = floor(g), fg = frac(g);
    float d1 = 9.0, d2 = 9.0, pick = 0.0;
    [unroll] for (int j = -1; j <= 1; j++) [unroll] for (int i = -1; i <= 1; i++) {
      float2 o = float2(i, j), id = ig + o;
      float2 r = o + 0.15 + 0.7 * float2(H2(id), H2(id + 31.7)) - fg;
      float d = dot(r, r);
      if (d < d1) { d2 = d1; d1 = d; pick = H2(id + 5.0); } else if (d < d2) d2 = d;
    }
    col = (pick < 0.6 ? %(pave)s : (pick < 0.82 ? %(pave2)s : %(pave3)s)) * wash;
    col = lerp(col, ink, (1.0 - smoothstep(lw * 0.7, lw * 0.7 + aa, (sqrt(d2) - sqrt(d1)) * 33.0)) * saturate(1.15 - aa / 6.0) * 0.62);
    col *= lerp(0.62, 1.0, ao);
  }
  else if (st == 3 || st == 6) {
    float u = bTop ? P.x : q.x;
    float seam = min(frac((u + wob * 0.3) / 25.0), 1.0 - frac((u + wob * 0.3) / 25.0)) * 25.0;
    col = lerp(%(wood)s, %(wood2)s, step(0.55, H2(float2(floor(u / 25.0), 5.0)))) * wash;
    col = lerp(col, ink, (1.0 - smoothstep(lw * 1.4, lw * 1.4 + aa, seam)) * saturate(1.3 - aa / 8.0));
    col = lerp(col, ink, edgeHL * 0.9);
  }
  col = lerp(col, col * 0.80, tide * 0.8) * (1.0 + 0.06 * grainP);
  rough = 0.95;
}
""" % dict(ink=V((0.13, 0.11, 0.20)), paper=V((0.90, 0.85, 0.72)), stone=V((0.84, 0.80, 0.71)), pave=V((0.78, 0.72, 0.59)),
           pave2=V((0.73, 0.70, 0.62)), pave3=V((0.80, 0.68, 0.55)), wood=V((0.90, 0.66, 0.38)), wood2=V((0.83, 0.56, 0.33)))

# ------------------------------------------------------------------------------------------------ sky (full replacement; inputs V, SunDir)
_VN = r"""
#define H2(p) frac(sin(dot((p), float2(127.1, 311.7))) * 43758.5453)
#define VN(p) lerp(lerp(H2(floor((p))), H2(floor((p)) + float2(1,0)), smoothstep(0,1,frac((p)).x)), lerp(H2(floor((p)) + float2(0,1)), H2(floor((p)) + float2(1,1)), smoothstep(0,1,frac((p)).x)), smoothstep(0,1,frac((p)).y))
#define FBM(p) (VN(p) * 0.55 + VN((p) * 2.1 + 7.0) * 0.30 + VN((p) * 4.3 + 3.0) * 0.15)
float3 d = normalize(-V);
float h = d.z;
"""
SKY = {}
SKY[1] = _VN + r"""
// the inside of a painted bowl: ivory to celadon blue, clouds brushed in cobalt with contour lines
float3 col = lerp(%(ivory)s, %(celadon)s, smoothstep(0.0, 0.22, h));
col = lerp(col, %(blue)s, smoothstep(0.2, 0.9, h));
if (h > -0.02) {
  float2 cp = d.xy / (abs(h) + 0.22) * 1.35 + float2(3.0, 1.0);
  float2 warp = float2(VN(cp * 1.7 + 11.0), VN(cp * 1.7 + 27.0)) - 0.5;
  float f = FBM(cp + warp * 1.1);
  float fw = max(fwidth(f), 0.0015);
  float body = smoothstep(0.55 - fw, 0.55 + fw, f) * smoothstep(0.03, 0.12, h);
  float iso = frac((f - 0.55) * 17.0);
  float lines = 1.0 - smoothstep(0.17 - fw * 17.0, 0.17 + fw * 17.0, abs(iso - 0.5));
  float edge = 1.0 - smoothstep(0.010, 0.012 + fw, abs(f - 0.556));
  float3 wash = lerp(%(ivory2)s, %(powder)s, saturate((f - 0.55) * 7.0));
  col = lerp(col, wash, body);
  col = lerp(col, lerp(%(cobalt)s, %(deep)s, VN(cp * 5.0)), saturate(lines * step(0.56, f) * step(f, 0.71) * 0.85 + edge) * smoothstep(0.03, 0.12, h));
}
float sa = dot(d, normalize(SunDir));
col = lerp(col, %(gold)s * 1.7, smoothstep(0.9981, 0.9984, sa));
col = lerp(col, %(gold)s * 1.2, (1.0 - smoothstep(0.0004, 0.0007, abs(sa - 0.9962))));
col += float3(0.5, 0.35, 0.1) * pow(saturate(sa), 30.0) * 0.18;
if (h < 0.0) col = lerp(col, %(ivory)s * 0.85, saturate(-h * 6.0));
if (!all(isfinite(col))) col = float3(0.6, 0.7, 0.8);
return max(col, 0.0);
""" % dict(ivory=V((0.93, 0.90, 0.82)), ivory2=V((0.96, 0.95, 0.91)), celadon=V((0.70, 0.83, 0.80)), blue=V((0.43, 0.60, 0.80)),
           powder=V((0.72, 0.81, 0.92)), cobalt=V((0.11, 0.26, 0.64)), deep=V((0.06, 0.13, 0.42)), gold=V((0.95, 0.74, 0.30)))

SKY[2] = _VN + r"""
float3 col = lerp(%(glow)s, %(mid)s, smoothstep(0.0, 0.20, h));
col = lerp(col, %(zen)s, smoothstep(0.16, 0.75, h));
float2 az = normalize(d.xy + 1e-5);
col += %(ember)s * pow(saturate(dot(az, float2(0.82, 0.57))), 3.0) * (1.0 - smoothstep(0.0, 0.16, abs(h)));
// stars
float3 sp = d * 260.0; float3 ic = floor(sp);
float hh = frac(sin(dot(ic, float3(12.9898, 78.233, 37.719))) * 43758.5453);
float st = step(0.992, hh) * (1.0 - smoothstep(0.15, 0.45, length(frac(sp) - 0.5)));
col += st * smoothstep(0.08, 0.3, h) * (0.4 + 0.6 * frac(hh * 91.0)) * float3(0.9, 0.95, 1.1);
// thin clouds lit from below by the town
float2 cp = d.xy / (abs(h) + 0.25) * 1.2;
float f = FBM(cp * float2(0.8, 2.2) + 5.0);
col = lerp(col, lerp(%(cloudl)s, %(cloudd)s, smoothstep(0.0, 0.45, h)), smoothstep(0.52, 0.72, f) * smoothstep(0.02, 0.15, h) * 0.75);
// the great moon
float3 md = normalize(float3(0.80, 0.50, 0.33));
float m = dot(d, md);
float ang = acos(clamp(m, -1.0, 1.0));
float aaa = max(fwidth(ang), 1e-4);
float disc = 1.0 - smoothstep(0.075 - aaa, 0.075 + aaa, ang);
float3 t1 = normalize(cross(md, float3(0, 0, 1))), t2 = cross(t1, md);
float2 mp = float2(dot(d, t1), dot(d, t2)) / 0.075;
float crat = FBM(mp * 2.3 + 4.0);
col = lerp(col, %(moon)s * (0.82 + 0.36 * smoothstep(0.35, 0.65, crat)) * 1.35, disc);
col += float3(0.30, 0.26, 0.40) * exp(-max(ang - 0.075, 0.0) * 14.0) * (1.0 - disc) * 0.5;
if (h < 0.0) col = lerp(col, %(mid)s, saturate(-h * 4.0));
if (!all(isfinite(col))) col = float3(0.02, 0.03, 0.09);
return max(col, 0.0);
""" % dict(glow=V((0.66, 0.36, 0.52)), mid=V((0.24, 0.21, 0.47)), zen=V((0.055, 0.075, 0.21)), ember=V((0.72, 0.34, 0.22)),
           cloudl=V((0.55, 0.30, 0.52)), cloudd=V((0.13, 0.15, 0.34)), moon=V((0.99, 0.93, 0.82)))

SKY[3] = _VN + r"""
float3 ink = %(ink)s;
float3 col = lerp(%(cream)s, %(teal)s, smoothstep(0.02, 0.34, h));
col = lerp(col, %(deep)s, smoothstep(0.35, 0.95, h));
col *= 0.95 + 0.10 * FBM(d.xy / (abs(h) + 0.3) * 2.0);
// ringed planet
float3 pd = normalize(float3(0.78, -0.45, 0.52));
float3 t1 = normalize(cross(pd, float3(0, 0, 1))), t2 = cross(t1, pd);
float2 pp = float2(dot(d, t1), dot(d, t2));
float2 rp = float2(pp.x * 0.93 + pp.y * 0.36, -pp.x * 0.36 + pp.y * 0.93);
float front = step(0.0, dot(d, pd));
float R = 0.195, rad = length(rp);
float a1 = max(fwidth(rad), 1e-4);
float er = length(rp * float2(1.0, 3.6));
float a2 = max(fwidth(er), 1e-4);
float ring = smoothstep(0.265 - a2, 0.265 + a2, er) * (1.0 - smoothstep(0.40 - a2, 0.40 + a2, er)) * front;
float ringBack = ring * step(0.0, rp.y);
col = lerp(col, lerp(%(ringc)s, %(cream)s, step(0.5, frac(er * 38.0))), ringBack * 0.9);
float body = (1.0 - smoothstep(R - a1, R + a1, rad)) * front;
float band = sin(rp.y * 75.0 + 2.5 * FBM(rp * 14.0));
float3 pc = lerp(%(planet)s, %(planet2)s, smoothstep(-0.1, 0.1, band));
float term = smoothstep(-0.01, 0.01, rp.x * 0.8 - rp.y * 0.5 - 0.03 + 0.012 * sin(rp.y * 160.0));
pc = lerp(pc, pc * float3(0.62, 0.55, 0.80), term);
col = lerp(col, pc, body);
col = lerp(col, ink, (1.0 - smoothstep(a1 * 1.2, a1 * 2.2, abs(rad - R))) * front);
float ringF = ring * step(rp.y, 0.0);
col = lerp(col, lerp(%(ringc)s, %(cream)s, step(0.5, frac(er * 38.0))), ringF);
col = lerp(col, ink, (1.0 - smoothstep(a2 * 1.0, a2 * 2.0, min(abs(er - 0.265), abs(er - 0.40)))) * front * max(step(rp.y, 0.0), 1.0 - body));
// towering cumulus: flat paper white with one violet shade tone and a pen contour
if (h > -0.01) {
  float2 q = float2(atan2(d.y, d.x) * 2.4, h * 5.2);
  float2 w = float2(VN(q * 2.4 + 3.0), VN(q * 2.4 + 17.0)) - 0.5;
  float puff = FBM(q * float2(1.25, 1.5) + w * 0.9 + float2(VN(q * 7.0), VN(q * 7.0 + 9.0)) * 0.22);
  float dens = puff + 0.34 * (1.0 - smoothstep(0.0, 1.35, q.y)) - 0.10 * smoothstep(1.2, 3.0, q.y);
  float fw = max(fwidth(dens), 0.001);
  float c = smoothstep(0.66 - fw, 0.66 + fw, dens);
  float2 q2 = q + float2(-0.10, 0.16);
  float puff2 = FBM(q2 * float2(1.25, 1.5) + w * 0.9 + float2(VN(q2 * 7.0), VN(q2 * 7.0 + 9.0)) * 0.22);
  float lit = smoothstep(-0.008, 0.008, dens - (puff2 + 0.34 * (1.0 - smoothstep(0.0, 1.35, q2.y)) - 0.10 * smoothstep(1.2, 3.0, q2.y)) - 0.0);
  col = lerp(col, lerp(%(cshade)s, %(cwhite)s, lit), c);
  col = lerp(col, ink, (1.0 - smoothstep(fw * 1.0, fw * 2.2, abs(dens - 0.66))) * 0.9);
}
float sa = dot(d, normalize(SunDir));
col = lerp(col, float3(1.4, 1.2, 0.8), smoothstep(0.9989, 0.9991, sa));
if (h < 0.0) col = lerp(col, %(cream)s * 0.9, saturate(-h * 6.0));
if (!all(isfinite(col))) col = float3(0.7, 0.75, 0.7);
return max(col, 0.0);
""" % dict(ink=V((0.15, 0.13, 0.24)), cream=V((0.94, 0.87, 0.71)), teal=V((0.51, 0.75, 0.76)), deep=V((0.27, 0.46, 0.64)),
           planet=V((0.93, 0.71, 0.58)), planet2=V((0.84, 0.52, 0.46)), ringc=V((0.80, 0.66, 0.66)), cshade=V((0.66, 0.63, 0.80)), cwhite=V((0.97, 0.94, 0.85)))

# ------------------------------------------------------------------------------------------------ characters (M_Suit): base colour and emissive
SUIT_BASE = {}
SUIT_BASE[1] = r"""
float h = WorldPos.z - ObjPos + Drop + AllTeam * 1000.0;
float3 N = normalize(Normal);
float drip = 5.0 * sin(WorldPos.x * 0.21) + 4.0 * sin(WorldPos.y * 0.33 + 1.7);
float dip = smoothstep(12.0, 13.0, h + drip) * (1.0 - smoothstep(157.0, 158.0, h) * (1.0 - AllTeam));
float3 glaze = float3(0.70, 0.67, 0.58);
float3 c = lerp(glaze, Team, dip);
c = lerp(c, float3(0.68, 0.42, 0.05), (1.0 - smoothstep(0.8, 1.6, abs(h + drip - 84.5))) * (1.0 - AllTeam));
c = lerp(c, float3(0.68, 0.42, 0.05), (1.0 - smoothstep(0.8, 1.6, abs(h - 46.0))) * (1.0 - AllTeam));
// painted white sprig on the dipped part
float2 g = float2(WorldPos.x + WorldPos.y, h) / 17.0;
float fl = 1.0 - smoothstep(0.10, 0.16, abs(length(frac(g) - 0.5) - 0.24));
c = lerp(c, glaze, fl * dip * 0.35 * (1.0 - smoothstep(130.0, 140.0, h)));
return c * lerp(0.80, 1.05, saturate(N.z * 0.5 + 0.5));
"""
SUIT_BASE[2] = r"""
float h = WorldPos.z - ObjPos + Drop + AllTeam * 1000.0;
float3 N = normalize(Normal);
float torso = smoothstep(86.0, 90.0, h) * (1.0 - smoothstep(156.0, 158.0, h) * (1.0 - AllTeam));
float3 c = lerp(float3(0.014, 0.016, 0.040), Team * 0.55, torso);
return c * lerp(0.75, 1.05, saturate(N.z * 0.5 + 0.5));
"""
SUIT_BASE[3] = r"""
float h = WorldPos.z - ObjPos + Drop + AllTeam * 1000.0;
float3 N = normalize(Normal);
float torso = smoothstep(88.0, 89.0, h) * (1.0 - smoothstep(157.0, 158.0, h) * (1.0 - AllTeam));
float3 c = lerp(Team * 0.55 + float3(0.004, 0.002, 0.012), Team * 1.25, torso);
float boots = (1.0 - smoothstep(40.0, 41.0, h)) * (1.0 - AllTeam);
c = lerp(c, float3(0.07, 0.045, 0.045), boots);
c = lerp(c, float3(0.010, 0.008, 0.022), (1.0 - smoothstep(0.7, 1.4, abs(h - 88.5))) + (1.0 - smoothstep(0.7, 1.4, abs(h - 40.5))) * (1.0 - AllTeam));
return c;
"""
# inputs: Normal, CamVec, Base, Lift, Rim, RimStrength, E
SUIT_EMIS = {}
SUIT_EMIS[1] = r"""
float3 N = normalize(Normal);
float3 V = normalize(CamVec);
float f = pow(1.0 - saturate(dot(N, V)), 3.0);
float3 amb = max(E, float3(0.20, 0.22, 0.26));
float3 R = reflect(-V, N);
float spot = pow(saturate(dot(R, normalize(float3(-0.55, -0.40, 0.74)))), 24.0);
return Base * (amb * 1.15 + 0.14) + Rim * RimStrength * f * 0.8 + spot * 0.35;
"""
SUIT_EMIS[2] = r"""
float3 N = normalize(Normal);
float3 V = normalize(CamVec);
float f = pow(1.0 - saturate(dot(N, V)), 2.4);
float3 amb = max(E, float3(0.10, 0.11, 0.22));
// team light: the torso glows softly, every silhouette carries a bright rim of its team
return Base * (amb * 1.3 + 0.75) + Rim * f * (0.45 + RimStrength * 1.3) * 1.5;
"""
SUIT_EMIS[3] = r"""
float3 N = normalize(Normal);
float lit = smoothstep(-0.04, 0.04, dot(N, normalize(float3(-0.55, -0.40, 0.74))));
float3 amb = max(E, float3(0.22, 0.20, 0.34));
return Base * (amb * 0.9 + lerp(float3(0.30, 0.24, 0.42), float3(0.55, 0.52, 0.46), lit));
"""

# ------------------------------------------------------------------------------------------------ weapons and gear (M_Prop): colour remap, inputs C
PROP = {
    1: r"""
float3 c = C.rgb; float mx = max(c.r, max(c.g, c.b)), mn = min(c.r, min(c.g, c.b));
float sat = (mx - mn) / max(mx, 1e-4);
if (sat < 0.45 && mx < 0.12) c = float3(0.012, 0.050, 0.33);
else if (sat < 0.45 && mx < 0.36) c = float3(0.74, 0.72, 0.62);
return c;
""",
    2: r"""
float3 c = C.rgb; float mx = max(c.r, max(c.g, c.b)), mn = min(c.r, min(c.g, c.b));
float sat = (mx - mn) / max(mx, 1e-4);
if (sat < 0.45) c = lerp(c, float3(0.030, 0.034, 0.085), 0.65);
return c;
""",
    3: r"""
float3 c = C.rgb; float mx = max(c.r, max(c.g, c.b)), mn = min(c.r, min(c.g, c.b));
float sat = (mx - mn) / max(mx, 1e-4);
if (sat < 0.45 && mx < 0.45) c = lerp(float3(0.20, 0.13, 0.17), float3(0.62, 0.50, 0.33), saturate(mx * 2.6));
return c;
"""}
PROP_GLOSS = {1: (0.12, 0.45), 2: (0.45, 0.55), 3: (0.95, 0.90)}   # roughness, self light (share of the colour)

# ------------------------------------------------------------------------------------------------ post process of the drawn style (ink contours)
INK_POST = r"""
// pen contours from depth: 1/z is linear across a flat surface, so its second difference is zero on planes and spikes on creases and silhouettes
float zc = max(Dc.r, 1.0);
float ic = 1.0 / zc;
float ex = abs(1.0 / max(Dl.r, 1.0) + 1.0 / max(Dr.r, 1.0) - 2.0 * ic) * zc;
float ey = abs(1.0 / max(Du.r, 1.0) + 1.0 / max(Dd.r, 1.0) - 2.0 * ic) * zc;
float e = smoothstep(0.0022, 0.0075, max(ex, ey));
// lines thin out and fade with distance, none on the sky
e *= lerp(0.95, 0.40, saturate((zc - 1500.0) / 7000.0)) * step(zc, 60000.0);
float3 ink = float3(0.020, 0.014, 0.046);
return lerp(Scene.rgb, ink, e);
"""

# ------------------------------------------------------------------------------------------------ plants, cloth, far town (make_materials_nature.py)
# each snippet rewrites `col` just before the return
LEAF = {
    1: "{ float l_ = dot(col, float3(0.3, 0.59, 0.11)); col = (col.r > col.g * 1.15) ? float3(0.010, 0.045, 0.34) * (0.6 + 2.0 * l_) : float3(0.16, 0.40, 0.30) * (0.45 + 2.6 * l_); }\n",
    2: "col *= float3(0.42, 0.62, 0.78);\n",
    3: "{ float l_ = dot(col, float3(0.3, 0.59, 0.11)); float t_ = l_ > 0.16 ? 1.25 : (l_ > 0.07 ? 0.95 : 0.62); col = lerp(float3(l_, l_, l_), col, 0.75) * (t_ * 0.17 / max(l_, 0.02)) + float3(0.02, 0.02, 0.01); }\n",
}
CLOTH = {
    1: "{ float l_ = dot(col, float3(0.3, 0.59, 0.11)); col = (col.r > col.b * 1.5 && col.g < col.r * 0.75) ? float3(0.012, 0.050, 0.36) : ((l_ > 0.35) ? float3(0.80, 0.77, 0.66) : ((col.g > col.r) ? float3(0.09, 0.36, 0.30) : float3(0.012, 0.050, 0.36))); }\n",
    2: "col *= float3(0.75, 0.68, 0.90);\n",
    3: "col = lerp(col, float3(0.78, 0.70, 0.52), 0.22);\n",
}
FAR = {
    1: """{ float l_ = dot(col, float3(0.3, 0.59, 0.11));
  float3 p_ = (col.r > col.b * 1.6) ? float3(0.030, 0.085, 0.40) * (0.6 + 1.4 * l_) : ((col.g > col.r * 1.08) ? float3(0.22, 0.46, 0.38) * (0.5 + l_) : lerp(float3(0.10, 0.20, 0.45), float3(0.82, 0.79, 0.68), smoothstep(0.08, 0.45, l_)));
  col = lerp(p_, float3(0.62, 0.70, 0.71), 0.42 + 0.45 * saturate((dist - 6000.0) / 30000.0)); }
""",
    2: """{ float l_ = dot(col, float3(0.3, 0.59, 0.11));
  float3 c_ = floor(WP / float3(170.0, 170.0, 210.0)); float r_ = frac(sin(dot(c_, float3(12.9898, 78.233, 37.719))) * 43758.5453);
  float3 n_ = col * float3(0.10, 0.11, 0.26) + float3(0.006, 0.008, 0.028);
  float win_ = (st == 0) ? step(0.74, r_) * step(l_, 0.30) : 0.0;
  n_ = lerp(n_, float3(1.3, 0.62, 0.18), win_);
  col = lerp(n_, float3(0.060, 0.040, 0.14), saturate((dist - 6000.0) / 36000.0) * 0.85); }
""",
    3: """{ float l_ = dot(col, float3(0.3, 0.59, 0.11));
  float t_ = l_ > 0.45 ? 0.72 : (l_ > 0.20 ? 0.50 : 0.26);
  float3 p_ = lerp(float3(l_, l_, l_), col, 0.55) * (t_ / max(l_, 0.02));
  col = lerp(p_, float3(0.44, 0.60, 0.62), 0.48 + 0.42 * saturate((dist - 5000.0) / 25000.0)); }
""",
}

def nature(kind, code, tail):
    """insert the style snippet before the last occurrence of `tail` (the return statement)"""
    if not STYLE:
        return code
    i = code.rindex(tail)
    return code[:i] + {"leaf": LEAF, "cloth": CLOTH, "far": FAR}[kind][STYLE] + code[i:]
