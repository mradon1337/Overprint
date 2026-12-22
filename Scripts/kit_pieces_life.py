"""Life pieces: laundry, bunting, string lights, awnings, pennants, posters (all hang above 2.7 m or lie flat on walls), plus
shader-animated volumes (birds, dust motes, drifting leaves, chimney smoke) that cost no CPU. Units cm, Z up.
Span pieces: origin = left anchor (on the wall surface), +Y towards the right anchor, they hang below z = 0 and are meant to be anchored at AnchorZ (>= 3.6 m)."""
import math, random
from nature_geo import *
import nature_geo as G
from kit_registry import piece
from kit_pieces_nature import wood_tube, bez

def rope_pts(S, sag, n=14, y0=-2.0, y1=None):
    y1 = S + 2.0 if y1 is None else y1
    pts = []
    for i in range(n + 1):
        t = i / n
        pts.append((0.0, lerp(y0, y1, t), -4.0 * sag * t * (1 - t)))
    return pts

def rope_z(S, sag, y):
    t = clamp(y / S)
    return -4.0 * sag * t * (1 - t)

def cloth_strip(m, slot, y_left, y_right, S, sag, drop, rows, cols, rng, fold_amp, profile=None, phase=0.0, droop_x=0.0, y_curve=True):
    """hanging cloth: top edge follows the rope between y_left..y_right, `drop` cm long. profile(v) -> (u0, u1) fraction of the width used at row v.
    Folds are x-offsets that grow with v. Vertex colours: R wind (0 at the rope), G v, B phase, A fold occlusion."""
    fr = rng.uniform(0.18, 0.3); fp = rng.uniform(0, 6.28)
    grid = []
    for r in range(rows + 1):
        v = r / rows
        u0, u1 = profile(v) if profile else (0.0, 1.0)
        row = []
        for c in range(cols + 1):
            u = lerp(u0, u1, c / cols)
            y = lerp(y_left, y_right, u)
            zr = rope_z(S, sag, y)
            fold = math.sin(y * fr + fp) * fold_amp * (0.15 + v)
            sway = droop_x * v * v
            row.append((fold + sway, y, zr - v * drop, u, v))
        grid.append(row)
    # normals from the grid
    ids = []
    for r in range(rows + 1):
        rowi = []
        for c in range(cols + 1):
            p = grid[r][c][:3]
            pl = grid[r][max(c - 1, 0)][:3]; pr = grid[r][min(c + 1, cols)][:3]
            pu = grid[max(r - 1, 0)][c][:3]; pd = grid[min(r + 1, rows)][c][:3]
            n = cross(sub(pr, pl), sub(pd, pu))
            n = norm(n, (1, 0, 0))
            if n[0] < 0: n = mul(n, -1)
            slope = (grid[r][min(c + 1, cols)][0] - grid[r][max(c - 1, 0)][0])
            ao = 0.82 + 0.18 * math.cos(math.atan2(slope, 8.0) * 3.0) - 0.06 * (1 - r / rows) * 0
            u, v = grid[r][c][3], grid[r][c][4]
            rowi.append(m.vert(p, n, (u, 1.0 - v), (v ** 1.3, v, phase, clamp(ao))))
        ids.append(rowi)
    for r in range(rows):
        for c in range(cols):
            m.quad(slot, ids[r][c], ids[r + 1][c], ids[r + 1][c + 1], ids[r][c + 1])

def peg(m, y, S, sag):
    z = rope_z(S, sag, y)
    box(m, "peg", (0.0, y, z - 2.0), (2.6, 1.6, 7.0), 0, (0, 0, 0.5, 1))

LAUNDRY_SLOTS = ["c0", "c1", "c2", "c3", "c4", "c5"]
def build_laundry(S, lod):
    m = Mesh(); rng = random.Random(int(S) + 3)
    sag = 0.035 * S
    pts = rope_pts(S, sag, 16 if lod == 0 else 6)
    tube(m, "rope", pts, [0.55] * len(pts), 4 if lod == 0 else 3, color_fn=lambda t: (0.0, 0, 0.5, 1.0))
    y = 28.0
    k = 0
    rows = (6, 3, 2)[lod]; cols = (6, 3, 2)[lod]
    while y < S - 26.0:
        kind = rng.choice(["sheet", "towel", "shirt", "trousers", "small", "sheet", "shirt"])
        w, h = dict(sheet=(rng.uniform(80, 105), 78), towel=(46, 72), shirt=(62, 66), trousers=(42, 80), small=(30, 44))[kind]
        if y + w > S - 20.0: break
        slot = LAUNDRY_SLOTS[(k + rng.randint(0, 2)) % 6]
        phase = rng.random()
        if kind == "shirt":
            def prof(v):
                if v < 0.05: return (0.0, 1.0)
                if v < 0.30: return (0.0 + (v - 0.05) * 0.0, 1.0)
                return (0.22, 0.78)
            # sleeves: use stepped profile via two layers
            cloth_strip(m, slot, y, y + w, S, sag, h, rows, cols, rng, 2.2, lambda v: (0.0, 1.0) if v < 0.3 else (0.2, 0.8), phase)
        elif kind == "trousers":
            cloth_strip(m, slot, y, y + w * 0.47, S, sag, h, rows, max(2, cols // 2), rng, 2.0, None, phase)
            cloth_strip(m, slot, y + w * 0.53, y + w, S, sag, h, rows, max(2, cols // 2), rng, 2.0, None, phase + 0.3)
        else:
            cloth_strip(m, slot, y, y + w, S, sag, h, rows, cols, rng, 2.4 if kind != "small" else 1.2, None, phase)
        if lod == 0:
            peg(m, y + 4, S, sag); peg(m, y + w - 4, S, sag)
        y += w + rng.uniform(6, 16)
        k += 1
    return m

LAUNDRY_MATS = {"rope": "MI_Rope", "peg": "MI_WoodBox", "c0": "MI_ClothCream", "c1": "MI_ClothWhite", "c2": "MI_ClothTeal", "c3": "MI_ClothOchre", "c4": "MI_ClothSand", "c5": "MI_ClothSky"}
for _S, _nm in ((300.0, "3"), (450.0, "45"), (600.0, "6")):
    def _mk(S=_S, nm=_nm):
        @piece("Laundry_" + nm, "Life", ["life", "span"], dict(LAUNDRY_MATS), span=(S, S), anchor_z=385.0, screen=(1.0, 0.15, 0.05), notes="Laundry on a rope, %.1f m; lowest point 1.06 m below the anchors (anchor at 3.85 m -> 2.8 m)." % (S / 100))
        def f(): return [build_laundry(S, i) for i in range(3)]
    _mk()

# ---------------------------------------------------------------- Bunting
FLAG_SLOTS = ["f0", "f1", "f2", "f3", "f4", "f5"]
def build_bunting(S, lod):
    m = Mesh(); rng = random.Random(int(S) + 8)
    sag = 0.05 * S
    pts = rope_pts(S, sag, 16 if lod == 0 else 6)
    tube(m, "rope", pts, [0.5] * len(pts), 4 if lod == 0 else 3, color_fn=lambda t: (0.0, 0, 0.5, 1.0))
    n = int((S - 40) / 30)
    for i in range(n):
        yc = 20 + (S - 40) * (i + 0.5) / n
        wd, ln = 22.0, 28.0
        slot = FLAG_SLOTS[i % 6]
        ph = rng.random()
        yl, yr = yc - wd / 2, yc + wd / 2
        zl, zc, zr = rope_z(S, sag, yl) - 0.5, rope_z(S, sag, yc) - 0.5, rope_z(S, sag, yr) - 0.5
        f0 = 1.5 * math.sin(i * 1.7)
        def vv(p, u, v, w): return m.vert(p, (1, 0, 0), (u, 1 - v), (v ** 1.2, v, ph, 0.95))
        a = vv((0.8, yl, zl), 0.0, 0.0, 0); b = vv((0.8, yc, zc), 0.5, 0.0, 0); c = vv((0.8, yr, zr), 1.0, 0.0, 0)
        d = vv((1.1, yl * 0.5 + yc * 0.5 + 1.0, (zl + zc) * 0.5 - ln * 0.5), 0.25, 0.5, 0); e = vv((1.1, yr * 0.5 + yc * 0.5 - 1.0, (zr + zc) * 0.5 - ln * 0.5), 0.75, 0.5, 0)
        t = vv((1.4 + f0 * 0.3, yc, zc - ln), 0.5, 1.0, 0)
        if lod == 0:
            m.tri(slot, a, d, b); m.tri(slot, b, d, e); m.tri(slot, b, e, c); m.tri(slot, d, t, e)
        else:
            m.tri(slot, a, t, c)
    return m

BUNTING_MATS = {"rope": "MI_Rope", "f0": "MI_FlagOchre", "f1": "MI_FlagTeal", "f2": "MI_FlagCream", "f3": "MI_FlagOrange", "f4": "MI_FlagGreen", "f5": "MI_FlagLilac"}
for _S, _nm in ((300.0, "3"), (450.0, "45"), (600.0, "6")):
    def _mk(S=_S, nm=_nm):
        @piece("Bunting_" + nm, "Life", ["life", "span"], dict(BUNTING_MATS), span=(S, S), anchor_z=375.0, screen=(1.0, 0.12, 0.04), notes="Bunting %.1f m; lowest point %.0f cm below the anchors." % (S / 100, 0.05 * S + 30))
        def f(): return [build_bunting(S, i) for i in range(3)]
    _mk()

# ---------------------------------------------------------------- String lights
def build_lights(S, lod):
    m = Mesh(); rng = random.Random(int(S) + 13)
    sag = 0.045 * S
    pts = rope_pts(S, sag, 16 if lod == 0 else 6)
    tube(m, "rope", pts, [0.45] * len(pts), 4 if lod == 0 else 3, color_fn=lambda t: (0.0, 0, 0.5, 1.0))
    n = int((S - 50) / 42)
    for i in range(n):
        y = 25 + (S - 50) * (i + 0.5) / n
        z = rope_z(S, sag, y)
        wire = [(0.0, y, z), (0.6, y + 0.4, z - 4.0), (0.8, y + 0.5, z - 7.0)]
        if lod == 0:
            tube(m, "rope", wire, [0.3, 0.3, 0.3], 3, color_fn=lambda t: (0, 0, 0.5, 1))
        lathe(m, "bulb", [(0.01, -5.5), (2.0, -4.4), (3.2, -1.8), (2.6, 0.8), (1.6, 2.2)] if lod == 0 else [(0.01, -5.0), (3.0, -1.5), (1.5, 1.8)], 8 if lod == 0 else 5, (0.8, y + 0.5, z - 9.0), (0.0, 0.0, 0.5, 1.0))
    return m

for _S, _nm in ((300.0, "3"), (450.0, "45"), (600.0, "6")):
    def _mk(S=_S, nm=_nm):
        @piece("Lights_" + nm, "Life", ["life", "span"], {"rope": "MI_Rope", "bulb": "MI_Bulb"}, span=(S, S), anchor_z=370.0, screen=(1.0, 0.12, 0.04), shadow=False, notes="String lights %.1f m, warm emissive bulbs; lowest point %.0f cm below the anchors." % (S / 100, 0.045 * S + 14))
        def f(): return [build_lights(S, i) for i in range(3)]
    _mk()

# ---------------------------------------------------------------- Market awning (wall mounted, origin = top edge at the wall, centre)
def build_awning(W, lod):
    m = Mesh(); rng = random.Random(int(W) + 5)
    depth = 135.0; drop = 32.0
    rows = (7, 4, 2)[lod]; cols = (30, 14, 6)[lod]
    ids = []
    for r in range(rows + 1):
        v = r / rows
        row = []
        for c in range(cols + 1):
            u = c / cols
            y = (u - 0.5) * W
            sag = -2.5 * math.sin(u * 3.14159 * (W / 50.0)) * math.sin(v * 3.14159) * (0.3 if lod == 0 else 0)
            x = 2.0 + v * depth
            z = -drop * v ** 1.2 + sag * 0.0 + 1.6 * math.sin(u * 18.0) * v * (1 if lod == 0 else 0)
            row.append((x, y, z, u, v))
        ids.append(row)
    vids = []
    for r in range(rows + 1):
        rr = []
        for c in range(cols + 1):
            p = ids[r][c]
            pl = ids[r][max(c - 1, 0)]; pr = ids[r][min(c + 1, cols)]; pu = ids[max(r - 1, 0)][c]; pd = ids[min(r + 1, rows)][c]
            n = norm(cross(sub(pd[:3], pu[:3]), sub(pr[:3], pl[:3])))
            if n[2] < 0: n = mul(n, -1)
            rr.append(m.vert(p[:3], n, (p[3], 1 - p[4]), (p[4] ** 1.4, p[4], 0.3, 0.95)))
        vids.append(rr)
    for r in range(rows):
        for c in range(cols):
            m.quad("cloth", vids[r][c], vids[r][c + 1], vids[r + 1][c + 1], vids[r + 1][c])
    # scalloped valance hanging from the front edge
    ns = int(W / 25)
    for s in range(ns):
        u0, u1 = s / ns, (s + 1) / ns
        y0, y1 = (u0 - 0.5) * W, (u1 - 0.5) * W
        xf = 2.0 + depth; zf = -drop
        steps = 5 if lod == 0 else 2
        top = []; bot = []
        for k in range(steps + 1):
            t = k / steps
            y = lerp(y0, y1, t); z = zf - 22.0 * (1 - (2 * t - 1) ** 2) ** 0.5 * 0.0 - (4 + 18 * math.sin(math.pi * t))
            top.append(m.vert((xf, y, zf), (1, 0, -0.1), (u0 + (u1 - u0) * t, 0.0), (0.7, 0.2, 0.4, 0.95)))
            bot.append(m.vert((xf + 0.6, y, z), (1, 0, 0.1), (u0 + (u1 - u0) * t, 0.12), (1.0, 1.0, 0.4, 0.95)))
        for k in range(steps):
            m.quad("cloth", top[k], bot[k], bot[k + 1], top[k + 1])
    for sd in (-1, 0, 1):
        pts = [(1.0, sd * W * 0.5 * 0.96, -2.0), (depth * 0.5, sd * W * 0.5 * 0.96, -drop * 0.35), (depth + 2.0, sd * W * 0.5 * 0.96, -drop)]
        tube(m, "rope", pts, [1.0, 1.0, 1.0], 4, color_fn=lambda t: (0, 0, 0.5, 1))
    return m

for _W, _nm in ((300.0, "3"), (200.0, "2")):
    def _mk(W=_W, nm=_nm):
        @piece("Awning_" + nm, "Life", ["life", "wall"], {"cloth": "MI_StripeTeal", "rope": "MI_Rope"}, variants="0:MI_StripeTeal|MI_StripeOchre|MI_StripeGreen|MI_StripeOrange", anchor_z=330.0, screen=(1.0, 0.18, 0.06),
               notes="Striped market awning %.1f m, 1.4 m deep, wall mounted; origin = top edge at the wall. Lowest point 54 cm below the origin (origin at 3.3 m -> 2.76 m)." % (W / 100))
        def f(): return [build_awning(W, i) for i in range(3)]
    _mk()

# ---------------------------------------------------------------- Pennant banner on a pole (wall mounted, origin = pole root)
def build_pennant(lod):
    m = Mesh(); rng = random.Random(7)
    pole = [(0.0, 0.0, 6.0), (60.0, 0.0, 10.0), (115.0, 0.0, 14.0)]
    tube(m, "wood", pole, [2.4, 1.9, 1.5], 6 if lod == 0 else 4, color_fn=lambda t: (0, 0, 0.5, 1))
    lathe(m, "wood", [(0.01, 0), (2.6, 1), (2.0, 3.5), (0.01, 4)], 6, (116.0, 0, 14.0), (0, 0, 0.5, 1))
    # banner hanging from the pole between x = 40..110, 75 cm tall, swallow-tail
    rows = (6, 3, 2)[lod]; cols = (6, 3, 2)[lod]
    ids = []
    for r in range(rows + 1):
        v = r / rows
        row = []
        for c in range(cols + 1):
            u = c / cols
            x = lerp(42.0, 108.0, u)
            tail = 0.0 if v < 0.85 else (v - 0.85) / 0.15
            z = 12.0 - v * 75.0 - (tail * 12.0 * abs(2 * u - 1) * 0 - tail * 14.0 * (1 - abs(2 * u - 1)) * 0)
            if v > 0.85 and abs(u - 0.5) < 0.5:
                z += 9.0 * (1 - abs(2 * u - 1)) * ((v - 0.85) / 0.15)
            y = 1.0 + 2.0 * math.sin(u * 7 + v * 3) * v
            row.append(m.vert((x, y, z), (0, 1, 0), (u, 1 - v), (v ** 1.2, v, 0.4, 0.95)))
        ids.append(row)
    for r in range(rows):
        for c in range(cols):
            m.quad("cloth", ids[r][c], ids[r][c + 1], ids[r + 1][c + 1], ids[r + 1][c])
    return m
@piece("PennantPole", "Life", ["life", "wall"], {"wood": "MI_WoodDark", "cloth": "MI_FlagTeal"}, variants="1:MI_FlagTeal|MI_FlagOchre|MI_FlagGreen|MI_FlagLilac", anchor_z=345.0, screen=(1.0, 0.15, 0.05),
       notes="Pole 1.15 m out of the wall with a hanging banner (75 cm); origin at the pole root -> banner bottom 63 cm below the origin (place at >= 3.4 m).")
def pennant(): return [build_pennant(i) for i in range(3)]

# ---------------------------------------------------------------- Posters (flat on the wall, 0.6 cm)
def build_poster(w, h, lod):
    m = Mesh(); rng = random.Random(int(w))
    rows = 4 if lod == 0 else 1; cols = 3 if lod == 0 else 1
    ids = []
    for r in range(rows + 1):
        v = r / rows
        row = []
        for c in range(cols + 1):
            u = c / cols
            curl = 1.6 * max(0.0, (u + (1 - v)) - 1.5) ** 2 * 6.0 if lod == 0 else 0.0
            row.append(m.vert((0.5 + curl, (u - 0.5) * w, v * h), (1, 0, 0), (u, v), (0.0, 0.0, 0.5, 1.0)))
        ids.append(row)
    for r in range(rows):
        for c in range(cols):
            m.quad("paper", ids[r][c], ids[r][c + 1], ids[r + 1][c + 1], ids[r + 1][c])
    return m
for _w, _h, _nm in ((46.0, 64.0, "A"), (64.0, 92.0, "B")):
    def _mk(w=_w, h=_h, nm=_nm):
        @piece("Poster_" + nm, "Life", ["life", "wall"], {"paper": "MI_Poster0"}, variants="0:MI_Poster0|MI_Poster1|MI_Poster2|MI_Poster3", screen=(1.0, 0.1), shadow=False, notes="Poster %.0fx%.0f cm, painted shapes and fake text lines, flat on the wall." % (w, h))
        def f(): return [build_poster(w, h, i) for i in range(2)]
    _mk()

# ---------------------------------------------------------------- Birds, far away (all motion in M_Bird)
@piece("Birds", "Life", ["life", "volume", "far"], {"bird": "MI_Bird"}, shadow=False, screen=(1.0,), notes="Seven birds circling at 90-120 m around the origin (place the instance 30 m above the map). Animated in the vertex shader.")
def birds():
    m = Mesh(); m.use_uv1 = True; rng = random.Random(3)
    for b in range(7):
        sc = rng.uniform(1.6, 2.2); ph = b / 7.0 + rng.uniform(-0.05, 0.05); rid = (b % 4) / 3.0
        def V(x, y, z, wing):
            return m.vert((x * sc, y * sc, z * sc), (0, 0, 1), (0, 0), (rid, wing, ph, 1.0), uv1=(x * sc, y * sc, z * sc))
        nose = V(12, 0, 0, 0); tail = V(-9, 0, 0, 0); ls = V(1, -3, 0, 0.1); rs = V(1, 3, 0, 0.1)
        lt = V(-5, -30, 3, 1.0); rt = V(-5, 30, 3, 1.0); lb = V(-7, -3, 0, 0.1); rb = V(-7, 3, 0, 0.1)
        m.tri("bird", nose, ls, rs); m.tri("bird", ls, tail, rs)
        m.tri("bird", ls, lt, lb); m.tri("bird", rs, rb, rt)
    return m

# ---------------------------------------------------------------- Dust motes in the sun (translucent, tiny)
@piece("Motes", "Life", ["life", "volume"], {"mote": "MI_Mote"}, shadow=False, screen=(1.0,), notes="140 dust glints (1-2 cm) wandering inside a 6 x 6 x 4 m box centred on the origin. Translucent, ~560 triangles.")
def motes():
    m = Mesh(); rng = random.Random(9)
    for i in range(140):
        c = (rng.uniform(-300, 300), rng.uniform(-300, 300), rng.uniform(-200, 200)); s = rng.uniform(0.5, 1.0); ph = rng.random()
        for ang in (0.0, 90.0):
            d = (math.cos(math.radians(ang)), math.sin(math.radians(ang)), 0)
            a = m.vert(add(c, add(mul(d, -s), (0, 0, -s))), (0, 0, 1), (0, 0), (0, 0, ph, 1)); b = m.vert(add(c, add(mul(d, s), (0, 0, -s))), (0, 0, 1), (1, 0), (0, 0, ph, 1))
            e = m.vert(add(c, add(mul(d, s), (0, 0, s))), (0, 0, 1), (1, 1), (0, 0, ph, 1)); f = m.vert(add(c, add(mul(d, -s), (0, 0, s))), (0, 0, 1), (0, 1), (0, 0, ph, 1))
            m.quad("mote", a, b, e, f)
    return m

# ---------------------------------------------------------------- Drifting leaves (unlit, opaque, slow)
@piece("LeafDrift", "Life", ["life", "volume"], {"leaf": "MI_LeafDrift"}, shadow=False, screen=(1.0,), notes="28 leaves (5 cm) tumbling slowly down inside a 6 x 6 x 4 m box (origin at the box centre -> place at 2 m height).")
def leafdrift():
    m = Mesh(); m.use_uv1 = True; rng = random.Random(15)
    for i in range(28):
        c = (rng.uniform(-300, 300), rng.uniform(-300, 300), rng.uniform(-200, 200)); ph = rng.random(); sz = rng.uniform(2.2, 3.4)
        d = rand = (math.cos(ph * 6.28), math.sin(ph * 6.28), 0)
        def V(x, y, z): return m.vert(add(c, (x, y, z)), (0, 0, 1), (0, 0), (0, 0, ph, 1), uv1=(c[0], c[1], c[2]))
        a = V(sz * 1.6, 0, 0); b = V(0, -sz * 0.8, 0); e = V(-sz * 1.2, 0, 0); f = V(0, sz * 0.8, 0)
        m.quad("leaf", a, b, e, f)
    return m

# ---------------------------------------------------------------- Chimney smoke far away
@piece("Smoke", "Life", ["life", "volume", "far", "skyline"], {"puff": "MI_Smoke"}, shadow=False, screen=(1.0,), notes="Thin chimney smoke: 8 soft puffs rising 25 m and fading (origin = chimney top). Place at skyline distance only. Tagged life, so OPKitBuildSkyline skips it.")
def smoke():
    m = Mesh()
    rng = random.Random(21)
    for i in range(8):
        ph = i / 8.0
        for ang in (0.0, 90.0):
            d = (math.cos(math.radians(ang)), math.sin(math.radians(ang)), 0)
            h = 200.0
            a = m.vert(add(mul(d, -h), (0, 0, -h)), (0, 0, 1), (0, 0), (0, 0, ph, 1)); b = m.vert(add(mul(d, h), (0, 0, -h)), (0, 0, 1), (1, 0), (0, 0, ph, 1))
            e = m.vert(add(mul(d, h), (0, 0, h)), (0, 0, 1), (1, 1), (0, 0, ph, 1)); f = m.vert(add(mul(d, -h), (0, 0, h)), (0, 0, 1), (0, 1), (0, 0, ph, 1))
            m.quad("puff", a, b, e, f)
    return m
