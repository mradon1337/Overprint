# make_kit_detail.py - detail pieces for the dressing layer OPDressDetail (branch `detale`): torn-plaster patches, oriel bay, gallery, flue, blind arcade,
# window / door variants, wall furniture, floor gutters, contact-zone stones, strapped crates, tarp. Own tables: OPKitTable_detail.inc, Docs/stan/detale_tabela.md.
# Run: bash Scripts/kitrun_py.sh Scripts/make_kit_detail.py   (needs the materials of make_kit_detail_mats.py once)
# Local frames as in make_kit.py: wall pieces X along the wall (centred), Y = 0 on the wall surface, +Y out, Z up; props: origin bottom centre. Units cm.
import os, sys, math
os.environ["KIT_ONLY"] = "__none__"           # make_kit.py defines everything but generates nothing
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
exec(compile(open(os.path.join(HERE, "make_kit.py"), encoding="utf-8").read(), "make_kit.py", "exec"), globals())
DETAIL = []
_n0 = len(PIECES)

# ------------------------------------------------------------------ helpers
def cvx(m, p, n, var=0.5, ao=1.0, wear=1.0):
    return m.v(p, n, (p[0] * 0.01, p[2] * 0.01), (wear, ao, var, 1.0))

def blob(w, h, seed, n=28, expo=3.0, jag=0.13):
    pts = []
    for i in range(n):
        t = 2 * math.pi * i / n; c, s = math.cos(t), math.sin(t)
        r = 1.0 / ((abs(c) ** expo + abs(s) ** expo) ** (1.0 / expo))
        j = 1.0 + jag * (hash01(seed, i, 1) - 0.5) * 2 + 0.07 * math.sin(3 * t + seed) + 0.05 * math.sin(5 * t + 2 * seed)
        pts.append((c * r * j * w / 2, s * r * j * h / 2))
    return pts

def shrink(pts, d):
    out = []
    for x, z in pts:
        l = math.hypot(x, z); k = max(0.2, (l - d) / l) if l > 1e-6 else 0.0
        out.append((x * k, z * k))
    return out

def band(m, O, I, y1, y_in, mat, closed=True, var=0.5, ao_in=0.7, y0=0.0, skirt=True):
    """relief band between outer polygon O (at y0) and inner polygon I (top at y1), inner wall down to y_in. Points are (x,z), y out of the wall."""
    n = len(O); cnt = n if closed else n - 1
    cx = sum(p[0] for p in O) / n; cz = sum(p[1] for p in O) / n
    for i in range(cnt):
        j = (i + 1) % n
        o0, o1, i0, i1 = O[i], O[j], I[i], I[j]
        if skirt:
            nx, nz = (o0[0] + o1[0]) * 0.5 - cx, (o0[1] + o1[1]) * 0.5 - cz; nl = math.hypot(nx, nz) or 1.0; nrm = (nx / nl, 0.3, nz / nl)
            a = cvx(m, (o0[0], y0, o0[1]), nrm, var, 1.0, 0.6); b = cvx(m, (o1[0], y0, o1[1]), nrm, var, 1.0, 0.6)
            c = cvx(m, (o1[0], y1, o1[1]), nrm, var, 1.0, 0.0); d = cvx(m, (o0[0], y1, o0[1]), nrm, var, 1.0, 0.0)
            m.quad(a, b, c, d, mat)
        a = cvx(m, (o0[0], y1, o0[1]), (0, 1, 0), var, 1.0, 0.0); b = cvx(m, (o1[0], y1, o1[1]), (0, 1, 0), var, 1.0, 0.0)
        c = cvx(m, (i1[0], y1, i1[1]), (0, 1, 0), var, 1.0, 0.5); d = cvx(m, (i0[0], y1, i0[1]), (0, 1, 0), var, 1.0, 0.5)
        m.quad(a, b, c, d, mat)
        if y_in < y1 - 0.01:
            nx, nz = cx - (i0[0] + i1[0]) * 0.5, cz - (i0[1] + i1[1]) * 0.5; nl = math.hypot(nx, nz) or 1.0; nrm = (nx / nl, 0.3, nz / nl)
            a = cvx(m, (i0[0], y1, i0[1]), nrm, var, 0.8, 0.3); b = cvx(m, (i1[0], y1, i1[1]), nrm, var, 0.8, 0.3)
            c = cvx(m, (i1[0], y_in, i1[1]), nrm, var, 0.5, 0.0); d = cvx(m, (i0[0], y_in, i0[1]), nrm, var, 0.5, 0.0)
            m.quad(a, b, c, d, mat)

def fan(m, P, y, mat, var=0.5, ao_edge=0.55, ao_mid=1.0, ctr=(0.0, 0.0)):
    c = cvx(m, (ctr[0], y, ctr[1]), (0, 1, 0), var, ao_mid, 0.0)
    vs = [cvx(m, (p[0], y, p[1]), (0, 1, 0), hash01(var, i), ao_edge, 0.0) for i, p in enumerate(P)]
    for i in range(len(P)): m.tri(c, vs[i], vs[(i + 1) % len(P)], mat)

def prism(m, plan, z0, z1, mat, var=0.5, scale1=1.0, ao0=1.0, ao1=1.0, cap_top=True, cap_bot=True, cx1=0.0, cy1=0.0):
    """closed plan (x,y) CCW from +z; bottom at z0 with plan, top at z1 with plan scaled about (cx1,cy1) by scale1"""
    n = len(plan); top = [(cx1 + (p[0] - cx1) * scale1, cy1 + (p[1] - cy1) * scale1) for p in plan]
    gx = sum(p[0] for p in plan) / n; gy = sum(p[1] for p in plan) / n
    for i in range(n):
        j = (i + 1) % n
        a, b, c, d = (plan[i][0], plan[i][1], z0), (plan[j][0], plan[j][1], z0), (top[j][0], top[j][1], z1), (top[i][0], top[i][1], z1)
        nn = norm(cross(sub(b, a), sub(d, a)))
        if dot(nn, ((a[0] + b[0]) / 2 - gx, (a[1] + b[1]) / 2 - gy, 0)) < 0: nn = mul(nn, -1)
        va = m.v(a, nn, (0, 0), (1, ao0, var, 1)); vb = m.v(b, nn, (0, 0), (1, ao0, var, 1)); vc = m.v(c, nn, (0, 0), (1, ao1, var, 1)); vd = m.v(d, nn, (0, 0), (1, ao1, var, 1))
        m.quad(va, vb, vc, vd, mat)
    if cap_top:
        c0 = m.v((gx, gy, z1), (0, 0, 1), (0, 0), (1, 1, var, 1)); vs = [m.v((p[0], p[1], z1), (0, 0, 1), (0, 0), (1, 1, var, 1)) for p in top]
        for i in range(n): m.tri(c0, vs[i], vs[(i + 1) % n], mat)
    if cap_bot:
        c0 = m.v((gx, gy, z0), (0, 0, -1), (0, 0), (1, 1, var, 1)); vs = [m.v((p[0], p[1], z0), (0, 0, -1), (0, 0), (1, 1, var, 1)) for p in plan]
        for i in range(n): m.tri(c0, vs[i], vs[(i + 1) % n], mat)

def archpts(cx, z_spring, r, n=10, x0=None, x1=None):
    return [(cx + r * math.cos(math.pi - math.pi * k / n), z_spring + r * math.sin(math.pi - math.pi * k / n)) for k in range(n + 1)]

def dpiece(name, group, tags, slots, coll=None, note=""):
    def deco(fn):
        PIECES.append(dict(name=name, group="detail", tags=tags, slots=slots, coll=coll or [], fn=fn, lods=(1.0, 0.4, 0.15), note=note))
        DETAIL.append(name); return fn
    return deco

# ================================================================== plaster patches: rim (house colour, tinted) + body (brick / stone), same outline
def patch_pair(key, w, h, seed, body_mat_is_stone=False):
    O = blob(w, h, seed); I = shrink(O, 2.6)
    def rim():
        m = Mesh(); band(m, O, I, 1.9, 0.5, 0, var=hash01(seed, 3)); return m
    def body():
        m = Mesh(); fan(m, I, 0.5, 0, var=hash01(seed, 4));
        if body_mat_is_stone:      # a few cut stones peeking out
            for k in range(3):
                bx = (hash01(seed, k, 5) - 0.5) * w * 0.4; bz = (hash01(seed, k, 6) - 0.5) * h * 0.4
                m.box((bx, 1.0, bz), (hash01(seed, k, 7) * 14 + 16, 1.6, hash01(seed, k, 8) * 6 + 9), r=0.5, mat=1, faces="Yy", var=hash01(seed, k, 9), jit=0.2, seed=k)
        return m
    return rim, body

for key, (w, h, sd, st) in {"a": (130, 95, 11, False), "b": (70, 150, 23, False), "c": (58, 62, 37, True)}.items():
    rimf, bodyf = patch_pair(key, w, h, sd, st)
    dpiece("patchr_" + key, "detail", ["wall", "trim"], ["Plaster"], note="torn plaster patch rim, tinted with the house colour (%dx%d, 2 cm proud)" % (w, h))(rimf)
    dpiece("patchb_" + key, "detail", ["wall", "trim"], ["WallBrick", "Stone"] if st else ["WallBrick"], note="exposed masonry under a torn plaster patch (%dx%d)" % (w, h))(bodyf)

# repaired (smoother, lighter) rectangle with a thin edge line - one material, tinted
@dpiece("patch_fix_a", "detail", ["wall", "trim"], ["Plaster"], note="repaired plaster square 90 x 70, 1.4 cm proud, ragged outline")
def p_fix():
    m = Mesh(); O = blob(92, 72, 5, n=24, expo=6.0, jag=0.05); I = shrink(O, 2.0)
    band(m, O, I, 1.5, 1.2, 0, var=0.4); fan(m, I, 1.2, 0, var=0.45, ao_edge=0.9); return m


# rain stains: drip below a sill / blotch under the cornice, one material (tinted darker than the house colour), 0.8 cm proud
@dpiece("stain_a", "detail", ["wall", "trim"], ["Plaster"], note="rain drip stain 24 x 110, tapering upwards, 0.8 cm proud, tint darker than the house colour")
def p_stain_a():
    m = Mesh(); pts = []; n = 9
    for i in range(n + 1):   # left edge top -> bottom
        t = i / n; w = 5.0 + 11.0 * (t ** 0.8) + 2.2 * (hash01(3, i) - 0.5); pts.append((-w, 55 - 110 * t))
    for i in range(n, -1, -1):
        t = i / n; w = 5.0 + 11.0 * (t ** 0.8) + 2.2 * (hash01(4, i) - 0.5); pts.append((w, 55 - 110 * t))
    I = shrink(pts, 0.9)
    band(m, pts, I, 0.8, 0.6, 0, var=0.3); fan(m, I, 0.6, 0, var=0.3, ao_edge=0.95, ctr=(0.0, -5.0)); return m

@dpiece("stain_b", "detail", ["wall", "trim"], ["Plaster"], note="damp blotch 80 x 46, 0.8 cm proud (under cornice, corners), tint darker")
def p_stain_b():
    m = Mesh(); O = blob(80, 46, 71, n=26, expo=2.2, jag=0.22); I = shrink(O, 1.0)
    band(m, O, I, 0.8, 0.6, 0, var=0.35); fan(m, I, 0.6, 0, var=0.35, ao_edge=0.95); return m

# ================================================================== oriel bay (stone), corbelled, 3 windows, tiled hood: place with its underside at z >= 3.3 m
@dpiece("bay_oriel_a", "detail", ["wall", "balcony"], ["Trim", "Stone", "Glass", "PaintCream", "Terracotta"],
        note="projecting oriel bay 220 wide, 62 deep, z -70..300: corbel cone, three windows, cornice and clay hood; only above 3 m")
def p_bay():
    m = Mesh(); plan = [(-110, 0), (110, 0), (70, 62), (-70, 62)]
    prism(m, plan, -75, 0, 1, var=0.3, scale1=1.0, ao0=0.6, cap_bot=False)      # placeholder replaced below
    m = Mesh()
    # corbel cone (inverted frustum): from a small foot to the full plan
    foot = [(-30, 0), (30, 0), (16, 20), (-16, 20)]
    for i in range(4):
        j = (i + 1) % 4
        a, b = (foot[i][0], foot[i][1], -75), (foot[j][0], foot[j][1], -75); c, d = (plan[j][0], plan[j][1], 0), (plan[i][0], plan[i][1], 0)
        nn = norm(cross(sub(b, a), sub(d, a)))
        if dot(nn, ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2 - 20, -0.2)) < 0: nn = mul(nn, -1)
        va, vb, vc, vd = [m.v(p, nn, (0, 0), (1, q, 0.4, 1)) for p, q in ((a, 0.5), (b, 0.5), (c, 0.8), (d, 0.8))]
        m.quad(va, vb, vc, vd, 1)
    for k, zz in enumerate((0.0, -10.0, -20.0)):     # three mouldings under the floor of the bay
        pl = [(x * (1.0 - 0.025 * k), y * (1.0 - 0.02 * k) + 0.0) for x, y in plan]
    prism(m, [(x * 1.04, y * 1.04 + 0.0) for x, y in plan], 0, 12, 1, var=0.5, cap_bot=False)
    prism(m, plan, 12, 232, 0, var=0.2, ao0=0.75, cap_bot=False, cap_top=False)
    prism(m, [(x * 1.07, y * 1.07) for x, y in plan], 232, 250, 1, var=0.6, cap_bot=False)
    prism(m, [(x * 1.03, y * 1.03) for x, y in plan], 250, 258, 1, var=0.4, cap_bot=False, cap_top=False)
    # clay hood: pyramid
    prism(m, [(x * 1.1, y * 1.1) for x, y in plan], 250, 300, 4, var=0.5, scale1=0.12, cap_bot=False, cx1=0.0, cy1=24.0)
    # windows: front (90x140) and two narrow sides
    def win(cx, cy, ang, w, zc, h, nrm):
        ca, sa = math.cos(math.radians(ang)), math.sin(math.radians(ang)); nx, ny = nrm
        m.box((cx + nx * 0.4, cy + ny * 0.4, zc), (w - 4, 1.2, h - 4), mat=2, faces="Yy", rotz=ang)
        for sx in (-1, 1): m.box((cx + nx * 2.4 + ca * sx * (w / 2 - 1), cy + ny * 2.4 + sa * sx * (w / 2 - 1), zc), (7, 5, h + 12), r=1.0, mat=1, faces="YZzxX", rotz=ang, var=hash01(ang, sx))
        for sz in (-1, 1): m.box((cx + nx * 2.4, cy + ny * 2.4, zc + sz * (h / 2 + 1)), (w + 14, 5, 8), r=1.0, mat=1, faces="YZzxX", rotz=ang, var=hash01(ang, sz, 2))
        m.box((cx + nx * 1.6, cy + ny * 1.6, zc + 10), (w - 6, 3, 3), r=0.5, mat=3, faces="YZzxX", rotz=ang)
        m.box((cx + nx * 1.6, cy + ny * 1.6, zc), (3, 3, h - 6), r=0.5, mat=3, faces="YxX", rotz=ang)
    win(0, 62.0, 0, 90, 122, 140, (0, 1))
    s = math.hypot(40, 62); nx, ny = 62 / s, 40 / s
    win(90 * 1.0, 31.0 + 1.0, -57.2, 40, 122, 140, (nx, ny))
    win(-90 * 1.0, 31.0 + 1.0, 57.2, 40, 122, 140, (-nx, ny))
    return m

# ================================================================== blind arcade (three arches), relief outline only: for upper levels
@dpiece("arcade_blind_a", "detail", ["wall", "trim", "arch"], ["Trim"], note="three blind arches, 300 x 190, relief outline 3.2 cm proud; place at z >= 2.4 m")
def p_arcade():
    m = Mesh(); w = 78.0; r = w / 2; spring = 120.0
    for k in (-1, 0, 1):
        cx = k * 100.0
        inner = [(cx - r, 0.0)] + archpts(cx, spring, r, 10) + [(cx + r, 0.0)]
        outer = [(cx - r - 7, 0.0)] + archpts(cx, spring, r + 7, 10) + [(cx + r + 7, 0.0)]
        inner = [(inner[0][0], 0.0)] + inner[1:-1] + [(inner[-1][0], 0.0)]
        # the arc points of outer and inner must pair up: both lists have the same length by construction
        band(m, outer, inner, 3.2, 0.0, 0, closed=False, var=hash01(k, 8))
        m.box((cx, 1.6, spring + r + 3.5), (13, 3.6, 12), r=1.0, mat=0, faces="YZxXz", var=0.7)    # keystone
        for sx in (-1, 1): m.box((cx + sx * (r + 3.5), 1.8, spring), (11, 3.8, 7), r=0.8, mat=0, faces="YZzxX", var=0.3)   # impost
    return m

# ================================================================== blind arcade of two tall arches (ground level, doors and posters go inside)
@dpiece("arcade2_a", "detail", ["wall", "trim", "arch"], ["Trim"], note="two tall blind arches 190 wide x 290 high (centres +-110), relief outline 3.2 cm proud, keystones, imposts; ground level")
def p_arcade2():
    m = Mesh(); r = 95.0; spring = 190.0
    for k in (-1, 1):
        cx = k * 110.0
        inner = [(cx - r, 0.0)] + archpts(cx, spring, r, 14) + [(cx + r, 0.0)]
        outer = [(cx - r - 9, 0.0)] + archpts(cx, spring, r + 9, 14) + [(cx + r + 9, 0.0)]
        inner = [(inner[0][0], 0.0)] + inner[1:-1] + [(inner[-1][0], 0.0)]
        band(m, outer, inner, 3.2, 0.0, 0, closed=False, var=hash01(k, 9))
        m.box((cx, 1.8, spring + r + 5.0), (18, 3.8, 15), r=1.2, mat=0, faces="YZxXz", var=0.7)    # keystone
        for sx in (-1, 1): m.box((cx + sx * (r + 4.5), 2.0, spring), (14, 4.0, 9), r=0.9, mat=0, faces="YZzxX", var=0.3)   # impost
    m.box((0, 1.6, 4.0), (450, 3.2, 8), r=1.0, mat=0, faces="xXYZz", var=0.4)   # plinth strip
    return m

# ================================================================== paper poster, 60 x 90, glued to a wall (abstract: cream paper, teal title band, green picture block)
@dpiece("poster_b", "detail", ["wall", "trim"], ["PaintCream", "PaintTeal", "PaintGreen"], note="paper poster 60 x 90, 1.2 cm proud, abstract (no text): cream paper, teal band, green picture block; origin bottom centre")
def p_poster():
    m = Mesh()
    m.box((0, 0.6, 45), (60, 1.2, 90), r=0.3, mat=0, faces="xXYZz", var=0.3)
    m.box((0, 1.4, 78), (50, 0.6, 14), r=0.1, mat=1, faces="xXYZz", var=0.2)
    m.box((0, 1.4, 42), (50, 0.6, 44), r=0.1, mat=2, faces="xXYZz", var=0.5)
    m.box((0, 1.4, 12), (36, 0.6, 5), r=0.1, mat=1, faces="xXYZz", var=0.4)
    return m

# ================================================================== gallery (loggia) on columns above head height
@dpiece("gallery_a", "detail", ["wall", "balcony", "column"], ["Stone", "WoodDark", "Iron", "Clay"],
        note="timber-roofed gallery 300 x 100 on corbels with four stone columns and iron rail, z 0..300; underside at >= 3.3 m")
def p_gallery():
    m = Mesh(); ao = gao(0.6, 120)
    m.box((0, 50, 8), (300, 100, 16), r=1.6, mat=0, faces="xXyYZz", var=0.4)
    for x in (-110, 0, 110): m.box((x, 22, -17), (26, 44, 36), r=2.0, seg=1, mat=0, faces="xXyYz", var=hash01(x, 1))       # corbels
    for i, x in enumerate((-132, -44, 44, 132)):
        c = Mesh(); c.revolve([(0, 0), (11, 0), (11, 7), (8.5, 9), (8.2, 200), (9.5, 204), (11, 206), (12.5, 216), (0, 216)], seg=12, closed=True, mat=0, crease=50)
        m.add(c, t=(x, 90, 16))
        m.box((x, 90, 233), (30, 30, 34 - 16), r=1.2, mat=0, faces="xXyYZ", var=0.5)   # capital block
    m.box((0, 90, 240), (300, 20, 18), r=1.5, mat=1, faces="xXyYZz", var=0.5)       # timber architrave
    for k in range(7): m.box((-132 + k * 44, 90, 252), (12, 24, 6), r=0.6, mat=1, faces="xXyYZ")   # rafter ends
    # iron rail between the columns
    for a in range(4):
        for k in range(-3, 4):
            if abs(k) > 2: continue
    for seg in (-88, 0, 88):
        m.box((seg, 94, 70), (76, 3, 3), r=0.5, mat=2, faces="xXyYZz")
        m.box((seg, 94, 16), (76, 3, 3), r=0.5, mat=2, faces="xXyYZz")
        for k in range(-4, 5): m.box((seg + k * 8.5, 94, 43), (1.6, 1.6, 54), r=0.3, mat=2, faces="xXyYz")
    rf = Mesh()
    pts = [(-155, 3, 292), (155, 3, 292), (155, 110, 254), (-155, 110, 254)]
    a_, b_, c_, d_ = [rf.v(p, (0, 0.35, 0.94), (0, 0), (1, 1, 0.5, 1)) for p in pts]; rf.quad(a_, b_, c_, d_, 3)
    m.add(rf)
    m.box((0, 98, 253), (310, 22, 4), r=0.8, mat=3, faces="xXyYZz", var=0.4)
    # back wall of the loggia: stone frieze under the roof (hides the rear gap)
    m.box((0, 5, 272), (306, 10, 40), r=0.5, mat=1, faces="xXyYz", var=0.2)
    return m

@dpiece("buttress_a", "detail", ["wall", "trim"], ["Stone"], note="tapering stone buttress 64 wide, 24 deep at the foot to 9 at the top, 330 high, stepped weathering")
def p_buttress():
    m = Mesh(); z = 0.0; i = 0
    steps = [(0, 70, 66, 24), (70, 130, 64, 21), (130, 200, 62, 18), (200, 270, 60, 14), (270, 318, 58, 11)]
    for k, (z0, z1, w, d) in enumerate(steps):
        m.box((0, d / 2 + 2, (z0 + z1) / 2), (w, d, z1 - z0 - 0.8), r=1.6, mat=0, faces="xXyYzZ", var=hash01(k, 9), jit=0.5, seed=k, ao=gao(0.6, 150))
    cap = Mesh()
    pts = [(-30, 2, 318), (30, 2, 318), (30, 12, 330), (-30, 12, 330)]
    m.box((0, 7.5, 326), (62, 16, 10), r=1.4, mat=0, faces="xXyYZz", var=0.5)
    return m

# ================================================================== chimney flue: corbel+shaft, shaft module, cap with pots
def _flue(kind):
    m = Mesh()
    if kind == "base":
        for k, (w, d, z0, z1) in enumerate(((50, 42, 0, 12), (44, 36, 12, 24), (38, 30, 24, 36))):
            m.box((0, d / 2, (z0 + z1) / 2), (w, d, z1 - z0), r=1.2, mat=0, faces="xXyYzZ", var=hash01(k, 3))
        m.box((0, 14, 130), (34, 28, 200), r=1.0, mat=0, faces="xXyYz", var=0.3, ao=gao(0.7, 120))
    elif kind == "mid":
        m.box((0, 14, 100), (34, 28, 200), r=1.0, mat=0, faces="xXyYzZ", var=0.35)
        for z in (40, 160): m.box((0, 14, z), (37, 31, 6), r=1.0, mat=0, faces="xXyYZz", var=0.6)
    else:
        m.box((0, 14, 40), (34, 28, 80), r=1.0, mat=0, faces="xXyYz", var=0.4)
        m.box((0, 14, 86), (44, 36, 12), r=1.5, mat=0, faces="xXyYzZ", var=0.5)
        for sx in (-1, 1):
            p = Mesh(); p.revolve([(0, 0), (7, 0), (8, 14), (6, 24), (7.5, 28), (0, 28)], seg=10, closed=True, mat=1, crease=50); m.add(p, t=(sx * 8.5, 14, 92))
    return m
dpiece("flue_base", "detail", ["wall", "chimney"], ["Stone", "Terracotta"], note="chimney flue on the facade: three corbel steps and 200 cm of shaft, 42 deep; from z >= 2.6 m")(lambda: _flue("base"))
dpiece("flue_mid", "detail", ["wall", "chimney"], ["Stone", "Terracotta"], note="flue shaft module 200 cm, 31 deep")(lambda: _flue("mid"))
dpiece("flue_top", "detail", ["wall", "chimney"], ["Stone", "Terracotta"], note="flue cap 120 cm with two clay pots")(lambda: _flue("top"))

# ================================================================== windows and door variants
@dpiece("window_e", "detail", ["wall", "window"], ["Stone", "PaintCream", "Glass", "Iron"], note="round window (oculus) D 70 in a stone ring with iron cross, 100 x 100, 8 proud")
def p_oculus():
    m = Mesh()
    ring = Mesh(); ring.revolve([(30, 0), (44, 0), (44, 5.4), (42.6, 7.2), (40, 8), (36, 8), (34.4, 7.4), (33.4, 5.6), (30.6, 4.6), (30, 3.8)], seg=48, closed=True, mat=0, crease=50)
    ring.xform(rot(-90, 0, 0)); m.add(ring, t=(0, 0, 50))
    g = Mesh(); g.revolve([(0, 0), (31, 0), (31, 1.2), (0, 1.2)], seg=48, closed=True, mat=2); g.xform(rot(-90, 0, 0)); m.add(g, t=(0, 3.2, 50))
    m.box((0, 4.5, 50), (62, 3, 3.4), r=0.6, mat=3, faces="YZzxX"); m.box((0, 4.5, 50), (3.4, 3, 62), r=0.6, mat=3, faces="YxX")
    for k in range(4): m.box((math.cos(k * 1.5708 + .78) * 40, 3.5, 50 + math.sin(k * 1.5708 + .78) * 40), (9, 6.4, 9), r=1.0, mat=0, faces="YxXZz", rotz=0, var=hash01(k, 4))
    return m

@dpiece("window_f", "detail", ["wall", "window"], ["Stone", "PaintCream", "Glass", "Iron"], note="twin lancet windows 2 x 36 x 130 with stone mullion, 12 proud")
def p_twin():
    m = Mesh(); z0 = 8
    for sx in (-1, 1):
        cx = sx * 28
        m.box((cx, 3.8, z0 + 56), (36, 1.4, 112), mat=2, faces="Y")
        g = Mesh(); g.revolve([(0, 0), (18, 0), (18, 1.4), (0, 1.4)], seg=22, a0=180, a1=360, closed=True, mat=2); g.xform(rot(-90, 0, 0)); m.add(g, t=(cx, 3.2, z0 + 112))
        for k in range(8):
            a0 = math.radians(180 * k / 8); a1 = math.radians(180 * (k + 1) / 8); am = (a0 + a1) / 2
            m.box((cx + math.cos(am) * 25, 4.0, z0 + 112 + math.sin(am) * 25), (13, 7, 12), r=0.8, mat=0, faces="YZzxX", rotz=0, var=hash01(k, sx)) if False else None
        o = Mesh(); o.revolve([(18, 0), (26, 0), (26, 6), (18, 6)], seg=22, a0=180, a1=360, closed=True, mat=0, crease=50, var=0.4); o.xform(rot(-90, 0, 0)); m.add(o, t=(cx, 0, z0 + 112))
        m.box((cx - 22, 3.2, z0 + 56), (9, 6.4, 112), r=1.0, mat=0, faces="YZxX"); m.box((cx + 22, 3.2, z0 + 56), (9, 6.4, 112), r=1.0, mat=0, faces="YZxX")
        m.box((cx, 4.6, z0 + 62), (36, 3, 3), r=0.5, mat=1, faces="YZzxX"); m.box((cx, 4.6, z0 + 50), (3, 3, 100), r=0.5, mat=1, faces="YxX")
    m.box((0, 5.6, z0 + 56), (14, 11, 128), r=1.4, mat=0, faces="YZxX", var=0.55)
    m.box((0, 7.0, 4), (116, 14, 8), r=1.4, mat=0, faces="YZzxX", var=0.45)      # sill
    return m

@dpiece("bars_a", "detail", ["wall", "window"], ["Iron"], note="iron grille over a 90 x 140 window: 7 bars, two rails, 8.5 proud; put on window_a")
def p_bars():
    m = Mesh()
    for k in range(-3, 4): m.box((k * 13.5, 8.0, 77), (1.9, 1.9, 150), r=0.5, seg=1, mat=0, faces="YxXZz", var=hash01(k, 2))
    for z in (28, 72, 126): m.box((0, 7.2, z), (96, 2.4, 2.6), r=0.6, mat=0, faces="YZzxX", var=0.5)
    for sx in (-1, 1):
        for z in (28, 126): m.box((sx * 47, 4.5, z), (6, 7, 6), r=1.2, mat=0, faces="YxXZz", var=0.6)
    return m

@dpiece("curtain_a", "detail", ["wall", "window", "life"], ["Fabric"], note="two tied-back curtains in a 90 x 140 window, folds 1.6 cm, put inside the frame at y 3.0")
def p_curtain():
    m = Mesh(); nx, nz = 12, 7
    for side in (-1, 1):
        grid = []
        for j in range(nz + 1):
            tz = j / nz; z = 128 - 114 * tz
            row = []
            for i in range(nx + 1):
                tx = i / nx; wd = 37.0 * (1.0 - 0.45 * math.exp(-((tz - 0.55) ** 2) * 18))   # narrower at the tie-back
                x = side * (6 + tx * wd + (0 if side > 0 else 0)) if side > 0 else -(6 + tx * wd)
                y = 3.0 + 1.1 * math.sin(tx * 6.0 * math.pi + side) * (0.6 + 0.4 * tz) + 0.5 * tz
                dy = 1.1 * math.cos(tx * 6.0 * math.pi + side) * 6.0 * math.pi / nx / 37.0
                row.append(m.v((x, y, z), (side * -dy * 0.3, 1.0, 0.1), (x * 0.01, z * 0.01), (1.0, 0.7 + 0.3 * (0.5 + 0.5 * math.sin(tx * 6.0 * math.pi + side)), hash01(side, 1), 1.0)))
            grid.append(row)
        for j in range(nz):
            for i in range(nx): m.quad(grid[j][i], grid[j][i + 1], grid[j + 1][i + 1], grid[j + 1][i], 0)
    m.box((0, 2.9, 132), (92, 1.6, 2.2), r=0.5, mat=0, faces="YZzxX")
    return m

@dpiece("shutters_half_a", "detail", ["wall", "window"], ["PaintTeal", "Iron"], note="one louvred leaf open flat on the left, one closed over the right half of a 90 x 140 window")
def p_sh_half():
    m = Mesh(); W, H = 90, 140; lw = W / 2 + 0.6
    m.add(shutter_leaf(lw - 0.5, H), t=(lw / 2, 6.0, 7))
    m.add(shutter_leaf(lw - 0.5, H), t=(-(W / 2 + 14 + lw / 2), 0.2, 7))
    for zz in (0.18, 0.82): m.box((-(W / 2 + 12), 3.0, 7 + H * zz), (4.0, 3.2, 3.2), r=0.6, mat=1, faces="YZzxX", var=0.5)
    m.box((lw / 2, 11.2, 7 + H / 2), (W * 0.3, 1.4, 2.4), r=0.5, mat=1, faces="YZzxX", var=0.5)
    return m

@dpiece("door_plank_b", "detail", ["wall", "door"], ["Stone", "PaintGreen", "Iron", "WoodDark"], note="plank door 100 x 215 with round stone head, keystone and iron straps, 180 wide, 14 proud")
def p_door_b():
    m = Mesh(); W = 100; r = W / 2; spring = 165
    for sx in (-1, 1):
        z = 0.0; i = 0
        while z < spring - 1:
            sh = min(38 if i % 2 == 0 else 26, spring - z)
            if spring - (z + sh) < 14: sh = spring - z
            m.box((sx * (r + 11), 5.0, z + sh / 2), (22 + (6 if i % 2 == 0 else 0), 10, sh - 0.8), r=1.3, mat=0, faces="YZxXz", var=hash01(i, sx), jit=0.4, seed=i + sx * 7); z += sh; i += 1
    for k in range(9):
        a0 = math.radians(180 * k / 9); a1 = math.radians(180 * (k + 1) / 9); am = (a0 + a1) / 2; rr = r + 11
        m.box((math.cos(am) * rr, 5.0, spring + math.sin(am) * rr), (24 + (6 if k == 4 else 0), 10 + (3 if k == 4 else 0), 21), r=1.3, mat=0, faces="YZzxXz", rotz=0, var=hash01(k, 7)) if False else None
    ring = Mesh()
    for k in range(9):
        t0 = math.radians(180 - 180 * k / 9 - 0.6); t1 = math.radians(180 - 180 * (k + 1) / 9 + 0.6)
        prof = [(r, 0), (r + 22, 0), (r + 22, 10 + (3 if k == 4 else 0)), (r, 10 + (3 if k == 4 else 0))]
        ring.loft(prof, [((0, 0, 0), (math.cos(t0), 0, math.sin(t0)), (0, 1, 0)), ((0, 0, 0), (math.cos(t1), 0, math.sin(t1)), (0, 1, 0))], mat=0, var=hash01(k, 3), jit=0.3, seed=k)
    m.add(ring, t=(0, 0, spring))
    n = 8; pw = W / n
    for i in range(n):
        x = -W / 2 + pw * (i + 0.5)
        arch_plank(m, x - pw / 2 + 0.25, x + pw / 2 - 0.25, 2.0, 5.6, spring, r + 0.6, mat=1, var=hash01(i, 5), ao=gao(0.6, 90))
    arch_plank(m, -r - 0.3, r + 0.3, 1.0, 4.6, spring, r + 0.6, mat=1, var=0.05, ao=lambda p: 0.3, n=20)
    for z in (45, 110):
        m.box((0, 6.2, z), (W - 2, 1.2, 8), r=0.4, mat=2, faces="YZzxX", var=0.5)
        for sx in (-1, 1): m.box((sx * 40, 6.8, z), (7, 2.4, 11), r=0.8, mat=2, faces="YZzxX")
    m.box((26, 6.5, 100), (4, 3, 4), r=0.8, mat=2, faces="YxXZz"); m.box((0, 5.0, 1.5), (W, 8, 3), r=0.5, mat=3, faces="YZ")
    return m

@dpiece("door_canopy_a", "detail", ["wall", "door", "awning"], ["Clay", "Stone", "Iron"], note="pent canopy over a door: clay tiles on two iron stays and stone corbels, 170 x 70 x 40; lower edge >= 2.5 m")
def p_canopy():
    m = Mesh()
    rf = Mesh(); pts = [(-85, 70, 6), (85, 70, 6), (85, 2, 40), (-85, 2, 40)]
    a, b, c, d = [rf.v(p, (0, -0.5, 0.85), (0, 0), (1, 1, 0.5, 1)) for p in pts]; rf.quad(a, b, c, d, 0); m.add(rf)
    for k in range(7): m.box((-72 + k * 24, 70.5, 4), (21, 3, 5), r=1.0, mat=0, faces="xXyYZz", var=hash01(k, 12))
    m.box((0, 70.5, 1.8), (172, 3.2, 3.6), r=0.8, mat=0, faces="xXyYz", var=0.4)
    for sx in (-1, 1):
        m.box((sx * 72, 8, -4), (18, 16, 14), r=1.5, mat=1, faces="xXyYz", var=hash01(sx, 3))
        m.box((sx * 72, 36, 3), (2.4, 66, 2.4), r=0.4, mat=2, faces="xXyYZz")
        d = Mesh(); d.box((0, 0, 0), (2.4, 2.4, 52), r=0.4, mat=2, faces="xXyYzZ"); d.xform(R=rot(-52, 0, 0)); m.add(d, t=(sx * 72, 26, -22))
    return m

# ================================================================== wall furniture
@dpiece("tie_rod_a", "detail", ["wall", "trim"], ["Iron"], note="horizontal iron tie rod 170 long with two star anchor plates, 7 proud; upper walls")
def p_tie():
    m = Mesh()
    m.box((0, 3.4, 0), (150, 2.6, 2.6), r=0.8, mat=0, faces="xXyYZz", var=0.4)
    for sx in (-1, 1):
        for k in range(2):
            m.box((sx * 78, 2.6, 0), (22, 3.0, 5.0), r=0.8, mat=0, faces="xXyYZz", rotz=0, var=0.5) if k == 0 else m.box((sx * 78, 2.6, 0), (5.0, 3.0, 22), r=0.8, mat=0, faces="xXyYZz", var=0.5)
        m.box((sx * 78, 4.4, 0), (7, 3, 7), r=1.2, mat=0, faces="xXyYZz", var=0.6)
    return m

@dpiece("wall_anchor_a", "detail", ["wall", "trim"], ["Iron"], note="single star anchor plate with a short rod, 24 x 24, 6 proud")
def p_anchor():
    m = Mesh()
    m.box((0, 2.0, 0), (24, 3.0, 4.6), r=0.8, mat=0, faces="xXyYZz", var=0.4); m.box((0, 2.0, 0), (4.6, 3.0, 24), r=0.8, mat=0, faces="xXyYZz", var=0.5)
    m.box((0, 3.6, 0), (8, 3.0, 8), r=1.4, mat=0, faces="xXyYZz", var=0.6); m.box((0, 5.0, 0), (3, 3.0, 3), r=0.5, mat=0, faces="xXyYZz")
    return m

def _tile(kind):
    m = Mesh()
    m.box((0, 1.1, 0), (32, 2.2, 32), r=0.6, mat=0, faces="xXyYZz", var=0.4)
    m.box((0, 2.3, 0), (27, 0.8, 27), r=0.3, mat=1, faces="Y", var=0.5)
    if kind == 0:
        for k in range(8):
            a = k * math.pi / 4
            m.box((math.cos(a) * 8.6, 2.9, math.sin(a) * 8.6), (2.2, 0.8, 7.0), r=0.2, mat=3, faces="Y", rotz=0, var=0.5) if False else None
        m.box((0, 2.9, 0), (10, 0.8, 10), r=0.3, mat=3, faces="Y"); m.box((0, 2.9, 0), (24, 0.8, 2.4), r=0.2, mat=2, faces="Y"); m.box((0, 2.9, 0), (2.4, 0.8, 24), r=0.2, mat=2, faces="Y")
    elif kind == 1:
        for k in range(4): m.box((-9 + k * 6, 2.9, 4 - 3 * (k % 2)), (5.4, 0.8, 5.4), r=0.2, mat=2 if k % 2 else 3, faces="Y"); m.box((-9 + k * 6, 2.9, -6 + 3 * (k % 2)), (5.4, 0.8, 5.4), r=0.2, mat=3 if k % 2 else 2, faces="Y")
    else:
        m.box((0, 2.9, 0), (14, 0.8, 14), r=0.2, mat=3, faces="Y", rotz=45); m.box((0, 3.0, 0), (6, 0.8, 6), r=0.2, mat=2, faces="Y", rotz=45)
    return m
for k in range(3):
    dpiece("tile_pic_" + "abc"[k], "detail", ["wall", "trim"], ["EnamelCream", "EnamelCreamB", "EnamelBlue", "EnamelGold"], note="32 cm enamel tile picture %d (abstract motif, no text)" % k)(lambda k=k: _tile(k))

@dpiece("plaque_a", "detail", ["wall", "trim"], ["EnamelCream", "EnamelBlue", "Iron"], note="house number plate 26 x 16 with abstract bars (no digits), 3 proud")
def p_plaque():
    m = Mesh()
    m.box((0, 1.2, 0), (27, 2.4, 17), r=0.8, mat=0, faces="xXyYZz", var=0.5)
    m.box((0, 2.5, 0), (23, 0.6, 13), r=0.3, mat=1, faces="Y")
    for k in range(3): m.box((-6 + k * 6, 3.0, 0), (2.6, 0.6, 8 + (k % 2) * 2), r=0.2, mat=0, faces="Y")
    for sx in (-1, 1): m.box((sx * 11, 2.6, 6), (1.6, 1.0, 1.6), r=0.4, mat=2, faces="Y")
    return m

@dpiece("cable_run_a", "detail", ["wall", "pipe"], ["Iron", "StoneDark"], note="cable conduit 200 long with clips every 40 cm and a sagging loop, 5 proud; z >= 2.3 m")
def p_cable():
    m = Mesh()
    pts = [(-100 + 200 * k / 12, 2.4, 0.0 + 0.0) for k in range(13)]
    m.box((0, 2.2, 0), (200, 2.2, 2.2), r=0.7, mat=1, faces="xXyYZz", var=0.4)
    for k in range(6): m.box((-100 + 20 + k * 32, 2.0, 0), (4.6, 3.4, 5.0), r=0.8, mat=0, faces="xXyYZz", var=0.5)
    sag = [(-100 + 200 * k / 10, 1.8 + 1.6 * math.sin(k / 10 * math.pi), -(26 * math.sin(k / 10 * math.pi))) for k in range(11)]
    for i in range(10):
        a, b = sag[i], sag[i + 1]; ln = math.hypot(b[0] - a[0], b[2] - a[2]); ang = math.degrees(math.atan2(b[2] - a[2], b[0] - a[0]))
        m.box(((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2), (ln + 0.8, 1.3, 1.3), r=0.3, mat=0, faces="XxYyZz", rotz=0) if False else None
    return m

@dpiece("pipe_h_a", "detail", ["wall", "pipe"], ["Iron"], note="gas pipe with a valve wheel, 200 long, 7 proud, brackets every 50; z >= 2.3 m")
def p_pipe():
    m = Mesh()
    m.box((0, 4.2, 0), (200, 4.4, 4.4), r=1.8, seg=2, mat=0, faces="xXyYZz", var=0.4)
    for k in range(5): m.box((-90 + k * 45, 2.4, 0), (4.0, 5.0, 8.0), r=0.8, mat=0, faces="xXyYZz", var=0.5)
    m.box((30, 7.0, 0), (9, 5.0, 9), r=2.0, seg=2, mat=0, faces="xXyYZz", var=0.6)
    m.box((30, 9.6, 0), (14, 1.2, 14), r=0.5, mat=0, faces="xXyYZz", var=0.5)
    return m

@dpiece("bracket_pot_a", "detail", ["wall", "trim"], ["Iron", "Terracotta"], note="wrought bracket with a terracotta pot, 30 proud; z >= 2.6 m")
def p_bpot():
    m = Mesh()
    m.box((0, 14, 0), (3, 28, 3), r=0.6, mat=0, faces="xXyYZz"); m.box((0, 2.0, -14), (3, 3, 28), r=0.6, mat=0, faces="xXyYZz")
    m.box((0, 14, -5), (2.4, 2.4, 36), r=0.4, mat=0, faces="xXyYZz", rotz=0) if False else None
    p = Mesh(); p.revolve([(0, 0), (7, 0), (10, 4), (11, 18), (10, 18), (0, 16)], seg=12, closed=True, mat=1, crease=50); m.add(p, t=(0, 22, 1.5))
    return m

# ================================================================== floor and contact zone
@dpiece("gutter_a", "detail", ["floor", "trim"], ["StoneDark", "Stone"], note="gutter 100 x 20 x 1.6: two worn kerb strips and a dark groove with a drain stone every second module")
def p_gutter():
    m = Mesh()
    for sy in (-1, 1): m.box((0, sy * 8, 0.8), (99.4, 4.2, 1.6), r=0.6, mat=1, faces="xXyYZz", var=hash01(sy, 4), jit=0.2, seed=3 + sy)
    m.box((0, 0, 0.25), (99.4, 12, 0.5), r=0, mat=0, faces="Z", var=0.2)
    return m

@dpiece("drain_stone_a", "detail", ["floor", "trim"], ["Stone", "Iron", "StoneDark"], note="gutter drain stone 100 x 26 x 1.6 with slotted iron plate in the middle")
def p_dstone():
    m = Mesh()
    m.box((0, 0, 0.8), (99, 26, 1.6), r=0.6, mat=0, faces="xXyYZz", var=0.5)
    m.box((0, 0, 1.7), (32, 14, 0.5), r=0.1, mat=1, faces="Z")
    for k in range(5): m.box((-12 + k * 6, 0, 1.9), (2.0, 12, 0.4), r=0, mat=2, faces="Z")
    return m

def _skirt(seed, n):
    m = Mesh(); x = -49.0
    for i in range(n):
        wd = 9 + hash01(seed, i, 1) * 13; hh = 5 + hash01(seed, i, 2) * 9; dd = 9 + hash01(seed, i, 3) * 6
        if x + wd > 50: wd = 50 - x
        if wd < 5: break
        sink = hash01(seed, i, 4) * 2.5
        m.box((x + wd / 2, 3.0 + dd / 2 + hash01(seed, i, 5) * 1.5, hh / 2 - sink), (wd - 1.0, dd, hh), r=min(3.0, hh * 0.35), seg=2, mat=int(hash01(seed, i, 6) * 2), faces="xXyYZz", var=hash01(seed, i, 7), jit=0.8, seed=seed + i, ao=gao(0.55, 12))
        x += wd + hash01(seed, i, 8) * 2.5
    return m
dpiece("skirt_stones_a", "detail", ["floor", "trim"], ["Stone", "StoneDark"], note="row of uneven foot stones along a wall, 100 long, <= 14 cm from the wall")(lambda: _skirt(2, 8))
dpiece("skirt_stones_b", "detail", ["floor", "trim"], ["Stone", "StoneDark"], note="foot stones variant with larger blocks")(lambda: _skirt(5, 5))

@dpiece("rubble_a", "detail", ["floor", "prop"], ["Stone", "StoneDark", "Soil"], note="loose stones and a dirt crumb, 45 x 24 x 7, at a wall foot")
def p_rubble():
    m = Mesh()
    for i in range(9):
        wd = 4 + hash01(1, i) * 8; hh = 2.5 + hash01(2, i) * 4
        m.box((-18 + hash01(3, i) * 36, 3 + hash01(4, i) * 16, hh / 2 - 0.5), (wd, wd * (0.6 + hash01(5, i) * 0.5), hh), r=min(1.6, hh * 0.4), mat=i % 2, faces="xXyYZz", rotz=hash01(6, i) * 90, var=hash01(7, i), jit=0.5, seed=i)
    m.box((0, 11, 0.2), (44, 20, 0.4), r=0, mat=2, faces="Z", var=0.5)
    return m

@dpiece("bucket_a", "detail", ["prop", "life"], ["Iron", "WoodDark", "FabricSand"], note="galvanised bucket 30 x 30 x 28 with a rope handle, tipped slightly: 12 cm from the wall")
def p_bucket():
    m = Mesh(); b = Mesh(); b.revolve([(0, 0), (11, 0), (14.5, 26), (15.5, 26), (15.5, 27.5), (0, 27.5)], seg=14, closed=True, mat=0, crease=50)
    m.add(b); m.box((0, 0, 28), (30, 1.6, 1.6), r=0.4, mat=2, faces="xXyYZz") if False else None
    for a in range(8):
        t0 = math.pi * a / 8; m.box((math.cos(t0) * 14.5, 0, 27 + math.sin(t0) * 9), (2.2, 2.2, 2.2), r=0.5, mat=2, faces="xXyYZz", var=0.5)
    return m

@dpiece("rope_coil_a", "detail", ["prop", "life"], ["FabricSand"], note="coil of rope 36 x 36 x 12")
def p_rope():
    m = Mesh()
    for k in range(3):
        r = Mesh(); pts = [(math.cos(t) * (15 - 3.2 * k), math.sin(t) * (15 - 3.2 * k), 2.2 + 3.6 * k) for t in [2 * math.pi * i / 14 for i in range(14)]]
        r.sweep(circle(2.0, 6), pts, up=(0, 0, 1), closed_path=True, mat=0, crease=60); m.add(r)
    return m

@dpiece("tiles_stack_a", "detail", ["prop"], ["Terracotta", "Clay"], note="stack of roof tiles 40 x 24 x 26 (leaned at a wall foot, 24 from the wall)")
def p_tiles():
    m = Mesh()
    for k in range(7): m.box((0, 12, 2 + k * 3.6), (40 - (k % 2), 23, 3.4), r=1.2, seg=1, mat=k % 2, faces="xXyYZz", var=hash01(k, 6), jit=0.4, seed=k)
    for k in range(4): m.box((0, 12 + (k % 2), 28 + k * 0.0), (30, 20, 1.0), r=0.3, mat=0, faces="Z", var=0.5) if False else None
    return m

# ================================================================== cover variants: same 100 x 100 x 100 volume and collision as crate_a
@dpiece("crate_e", "detail", ["cover", "prop"], ["Wood", "Iron", "WoodDark"], coll=[(0, 0, 50, 50, 50, 50)], note="100 cm crate with iron straps and corner irons (same box as crate_a)")
def p_crate_e():
    m = Mesh(); m.box((0, 0, 48), (88, 88, 94), r=0, mat=0, var=0.1, faces="xXyY")
    def face(f, i):
        for k in range(5): slab(f, -38.6 + k * 19.3, 49, 95.5, 18.5, 42.5, 46.6 + 1.4 * hash01(k, i, 9), 0, k * 3 + i, ang=90, ch=1.2, ragged=0.8, n=4, crown=0.05)
        for z_ in (22, 74):                                                                       # iron straps, nailed board by board
            slab(f, 0, z_, 99.4, 6.4, 45, 49.3, 1, 2, ch=0.6, wood=False, n=2)
            for k in range(5): stud(f, -38.6 + k * 19.3, z_, 49.2, 1.4, 0.7, 1, seg=7)
        for s_ in (-1, 1):
            for z_, d in ((0.6, 1), (97.0, -1)): relief(f, [(s_ * x, z_ + d * h) for x, h in fillet([(33, 0), (49.2, 0), (49.2, 18), (42.5, 18), (42, 9), (33, 7)], [2, 0, 0, 2, 3, 2], 3)], 48.6, 0.8, 1, bev=0.4)
        if i % 2 == 0: ribbon(f, circ(0, 48, 7.0, 24), 2.2, 47.9, 1.5, 1, closed=True); slab(f, 0, 55.5, 9, 4, 45, 49.6, 1, 1, ch=0.8, wood=False)   # lifting ring
    crate_faces(m, face)
    for k in range(5): timber(m, (0, -39.2 + k * 19.6, 97.4), (98.8 - 1.2 * hash01(k, 13), 18.9, 4.6 - 0.8 * hash01(k, 8)), 2, 70 + k, r=1.1, faces="xXyYZ", n=3)
    for x in (-28, 28): m.box((x, 0, 97.6), (6.4, 99.6, 4.8), r=0.9, mat=1, faces="xXyYZ", var=0.5)
    return bake_ao(m)

@dpiece("crate_f", "detail", ["cover", "prop"], ["WoodDark", "PaintCream", "PaintTeal", "Iron"], coll=[(0, 0, 50, 50, 50, 50)], note="100 cm crate, dark boards with stencilled shipping marks (circle / triangle / bars) on all four sides")
def p_crate_f():
    m = Mesh(); ao = gao(0.55, 90)
    m.box((0, 0, 50), (99.4, 99.4, 99.4), r=2.2, seg=1, mat=0, faces="xXyYzZ", var=0.3, ao=ao, cuts={2: [-30, 0, 30]})
    for sx in (-1, 1):
        for sy in (-1, 1): m.box((sx * 46, sy * 46, 50), (8, 8, 100), r=1.0, mat=3, faces="xXyYZz", var=0.5)
    for z in (8, 92):
        m.box((0, 0, z), (100, 100, 5), r=0.5, mat=3, faces="xXyYZz", var=0.4)
    for side in range(4):
        ang = side * 90; ca, sa = math.cos(math.radians(ang)), math.sin(math.radians(ang))
        def at(u, w, z, sz, mat, rz=0.0):
            cx, cy = (ca * 49.9 - sa * u), (sa * 49.9 + ca * u)
            m.box((cx, cy, z), (sz[0], 0.8, sz[2]), mat=mat, faces="Yy", rotz=ang + 90, var=0.5)
        k = side % 3
        if k == 0:
            for t in range(14): a = t * math.pi / 7; at(math.cos(a) * 11, 0, 56 + math.sin(a) * 11, (4.6, 0, 4.6), 1)
            at(0, 0, 56, (20, 0, 3), 2); at(0, 0, 56, (3, 0, 20), 2)
        elif k == 1:
            for t in range(3): at(-14 + t * 14, 0, 56, (6, 0, 28 - t * 6), 1)
            at(0, 0, 36, (40, 0, 4), 2)
        else:
            for t in range(3): at(0, 0, 70 - t * 9 + 0, (30 - t * 9, 0, 4.4), 1)
            at(0, 0, 38, (5, 0, 14), 2)
    return m

@dpiece("tarp_a", "detail", ["cover", "prop"], ["Sack", "FabricSand", "Iron"], coll=[(0, 0, 50, 50, 50, 50)], note="100 x 100 x 100 stack under a tarpaulin tied with rope (same box as crate_a)")
def p_tarp():
    m = Mesh()
    m.box((0, 0, 48.5), (98.4, 98.4, 97.0), r=13.0, seg=4, mat=0, faces="xXyYzZ", var=0.4, ao=gao(0.55, 80), cuts={0: [-18, 20], 1: [-22, 16], 2: [-26, 22]}, jit=3.4, seed=5)
    for z in (30, 68):
        m.box((0, 0, z), (100, 100, 3.4), r=1.4, mat=1, faces="xXyY", var=0.4, rotz=0)
    for sx in (-1, 1): m.box((sx * 50, -12, 30), (3, 4, 6), r=0.6, mat=2, faces="xXyYZz")
    return m


# ================================================================== round 2: big shapes, overhead, clusters, roof
def qd2(m, p0, p1, p2, p3, mat, var=0.5, ao=1.0):
    """double sided quad p0..p3 (counter clockwise seen from the front)"""
    n = norm(cross(sub(p1, p0), sub(p3, p0)))
    for sg in (1, -1):
        nn = mul(n, sg); vs = [cvx(m, p, nn, var, ao, 0.0) for p in (p0, p1, p2, p3)]
        if sg == 1: m.quad(vs[0], vs[1], vs[2], vs[3], mat)
        else: m.quad(vs[3], vs[2], vs[1], vs[0], mat)

@dpiece("laundry_a", "detail", ["wall", "life"], ["Fabric", "FabricSand"], note="clothes line 400 long along X (scale X to the lane width), sag 14, six hanging cloths alternating in two fabrics; origin at the line, cloths hang 75 down; z >= 3.1 m")
def p_laundry():
    m = Mesh(); N = 16
    def sag(x): return -14.0 * (1.0 - (x / 200.0) ** 2)
    for i in range(N):
        x0, x1 = -200 + 400.0 * i / N, -200 + 400.0 * (i + 1) / N
        m.box(((x0 + x1) / 2, 0, (sag(x0) + sag(x1)) / 2), (400.0 / N + 0.6, 0.9, 0.9), r=0.2, mat=0, faces="xXyYZz", var=0.4)
    for k in range(6):
        cx = -150 + k * 60 + 12 * (hash01(k, 3) - 0.5); w = 34 + 18 * hash01(k, 4); h = 48 + 30 * hash01(k, 5); z = sag(cx)
        sw = 4 * (hash01(k, 6) - 0.5); mat = k & 1
        qd2(m, (cx - w / 2, 0, z - 1), (cx + w / 2, 0, z - 1), (cx + w / 2 + sw, 2.5, z - h), (cx - w / 2 + sw, 2.5, z - h), mat, hash01(k, 7))
        qd2(m, (cx - w / 2, 0, z - 1), (cx - w / 2 + sw, 2.5, z - h), (cx + w / 2 + sw, 2.5, z - h), (cx + w / 2, 0, z - 1), mat, hash01(k, 8)) if False else None
    return m

@dpiece("sail_a", "detail", ["wall", "awning"], ["Fabric", "FabricSand"], note="fabric sail 300 x 300 stretched on four ropes, centre sags 30; origin centre, corners at z 0, centre at -30; hung at z >= 3.3 m")
def p_sail():
    m = Mesh(); G = 6; pts = []
    for i in range(G + 1):
        row = []
        for j in range(G + 1):
            u, v = -150 + 300.0 * i / G, -150 + 300.0 * j / G
            z = -30.0 * (1 - (u / 150) ** 2) * (1 - (v / 150) ** 2) + 6.0 * u / 150.0
            row.append((u, v, z))
        pts.append(row)
    for i in range(G):
        for j in range(G):
            qd2(m, pts[i][j], pts[i + 1][j], pts[i + 1][j + 1], pts[i][j + 1], (i + j) & 1, hash01(i, j, 2))
    for cx, cy, cz in ((-150, -150, 0), (150, -150, 6), (150, 150, 6), (-150, 150, 0)):
        m.box((cx, cy, cz + 3), (1.4, 1.4, 6), r=0.3, mat=0, faces="xXyYZz")
    return m

@dpiece("awning_b", "detail", ["wall", "awning"], ["Fabric", "FabricSand"], note="striped awning 220 wide, 90 deep; attached at z 0 on the wall, front edge 45 lower, 12 cm valance; lower edge >= 2.3 m above the floor")
def p_awning():
    m = Mesh(); N = 8; W = 220.0; D = 90.0; Zd = -45.0
    for i in range(N):
        x0, x1 = -W / 2 + W * i / N, -W / 2 + W * (i + 1) / N; mat = i & 1
        qd2(m, (x0, 2, 0), (x1, 2, 0), (x1, D, Zd), (x0, D, Zd), mat, hash01(i, 1))
        qd2(m, (x0, D, Zd), (x1, D, Zd), (x1, D + 1.5, Zd - 12), (x0, D + 1.5, Zd - 12), mat, hash01(i, 2))
    for sx in (-1, 1):
        qd2(m, (sx * W / 2, 2, 0), (sx * W / 2, D, Zd), (sx * W / 2, D, Zd - 2), (sx * W / 2, 2, -2), 0, 0.4)
    return m

@dpiece("trellis_a", "detail", ["wall", "life"], ["WoodH"], note="wooden lattice 200 x 360, 3 x 3 cm slats 14 cm apart, 6 cm off the wall on four posts; stack for taller walls")
def p_trellis():
    m = Mesh()
    for k in range(5):
        m.box((-90 + k * 45, 6.0, 180), (3.0, 3.0, 360), r=0.5, mat=0, faces="xXyYZz", var=hash01(k, 1))
    for k in range(13):
        m.box((0, 7.5, 12 + k * 28), (200, 2.4, 3.0), r=0.5, mat=0, faces="xXyYZz", var=hash01(k, 2))
    for sx in (-1, 1):
        for z in (30, 180, 330): m.box((sx * 98, 3.0, z), (4, 6, 4), r=0.5, mat=0, faces="xXyYZz")
    return m

@dpiece("lamp_span_a", "detail", ["wall", "lamp"], ["Iron", "Lamp"], note="cable 400 long along X (scale X to the lane width), sag 20, lantern hanging at the middle; origin at the cable ends, lantern hangs 60 down; z >= 3.2 m")
def p_lamp_span():
    m = Mesh(); N = 16
    def sag(x): return -20.0 * (1.0 - (x / 200.0) ** 2)
    for i in range(N):
        x0, x1 = -200 + 400.0 * i / N, -200 + 400.0 * (i + 1) / N
        m.box(((x0 + x1) / 2, 0, (sag(x0) + sag(x1)) / 2), (400.0 / N + 0.6, 0.8, 0.8), r=0.2, mat=0, faces="xXyYZz", var=0.4)
    m.box((0, 0, -20 - 14), (0.8, 0.8, 28), r=0.2, mat=0, faces="xXyYZz")
    m.box((0, 0, -20 - 34), (16, 16, 4), r=0.8, mat=0, faces="xXyYZz")
    m.box((0, 0, -20 - 48), (12, 12, 22), r=1.2, mat=1, faces="xXyYZz")
    m.box((0, 0, -20 - 61), (16, 16, 3), r=0.8, mat=0, faces="xXyYZz")
    return m

@dpiece("dormer_a", "detail", ["roof"], ["Trim", "Clay", "Glass"], note="roof dormer: 130 wide, 100 deep, front wall 95 high with a window, gable roof; origin bottom centre of the front wall, extends to -Y (up the slope); embed the base 6 cm")
def p_dormer():
    m = Mesh()
    for sx in (-1, 1): m.box((sx * 61, -50, 47), (8, 100, 94), r=0.8, mat=0, faces="xXyYZz", var=hash01(sx, 1))
    m.box((0, -4, 14), (114, 8, 28), r=0.8, mat=0, faces="xXyYZz"); m.box((0, -4, 80), (114, 8, 28), r=0.8, mat=0, faces="xXyYZz")
    m.box((-46, -4, 47), (22, 8, 40), r=0.8, mat=0, faces="xXyYZz"); m.box((46, -4, 47), (22, 8, 40), r=0.8, mat=0, faces="xXyYZz")
    qd2(m, (-34, -2, 29), (34, -2, 29), (34, -2, 66), (-34, -2, 66), 2, 0.5)
    m.box((0, -50, 40), (118, 96, 6), r=0.5, mat=0, faces="xXyYZz")
    rf = Mesh()
    for sx in (-1, 1):
        a = (sx * 72, 8, 92); b = (sx * 72, -104, 92); c = (0, -104, 140); d = (0, 8, 140)
        n = norm(cross(sub(b, a), sub(d, a))) if sx == -1 else norm(cross(sub(d, a), sub(b, a)))
        vs = [cvx(rf, p, n, 0.5, 1.0, 0.0) for p in (a, b, c, d)]
        rf.quad(vs[0], vs[1], vs[2], vs[3], 1) if sx == -1 else rf.quad(vs[0], vs[3], vs[2], vs[1], 1)
    m.add(rf)
    gp = [cvx(m, p, (0, 1, 0), 0.5, 1.0, 0.0) for p in ((-62, 3, 94), (62, 3, 94), (0, 3, 138))]; m.tri(gp[0], gp[1], gp[2], 0)
    m.box((0, 4.5, 136), (10, 3, 6), r=0.5, mat=0, faces="xXyYZz")
    return m

@dpiece("aerial_a", "detail", ["roof"], ["Iron"], note="TV aerial on the ridge: 130 mast, five crossbars, 70 cm; origin at the foot")
def p_aerial():
    m = Mesh()
    m.box((0, 0, 65), (2.2, 2.2, 130), r=0.5, mat=0, faces="xXyYZz")
    for k in range(5):
        w = 70 - k * 9; m.box((0, 0, 70 + k * 12), (2.0, w, 1.6), r=0.4, mat=0, faces="xXyYZz")
    m.box((0, 0, 4), (14, 14, 8), r=1.0, mat=0, faces="xXyYZz")
    return m

@dpiece("cluster_a", "detail", ["prop", "life"], ["WoodH", "Terracotta", "Sack"], note="corner heap 90 x 90 x 80, one merged mesh, no collision: two barrels, a small crate, two pots and two sacks; origin bottom centre")
def p_cluster_a():
    m = Mesh()
    for (x, y) in ((-22, -22), (22, -26)):
        m.cyl((x, y, 0), 19, 62, seg=14, r=2.0, mat=0, var=hash01(x, y))
        m.cyl((x, y, 20), 19.6, 3, seg=14, r=0.5, mat=0, var=0.3); m.cyl((x, y, 44), 19.6, 3, seg=14, r=0.5, mat=0, var=0.3)
    m.box((-18, 22, 18), (42, 42, 36), r=2.0, mat=0, faces="xXyYzZ", var=0.6, rotz=14)
    m.box((-18, 22, 40), (30, 30, 8), r=1.0, mat=0, faces="xXyYzZ", var=0.4, rotz=14)
    for (x, y, h, r_) in ((30, 20, 30, 14), (36, -2, 22, 11)):
        p = Mesh(); p.revolve([(0, 0), (r_ * 0.6, 0), (r_, h * 0.3), (r_ * 0.9, h * 0.85), (r_ * 0.7, h), (0, h)], seg=12, closed=True, mat=1, crease=50); m.add(p, t=(x, y, 0))
    for (x, y, rz) in ((6, 34, 20), (-36, -2, -30)):
        m.box((x, y, 10), (34, 22, 20), r=7.0, mat=2, faces="xXyYzZ", var=hash01(x, y), rotz=rz)
    return m

@dpiece("cluster_b", "detail", ["prop", "life"], ["WoodH", "Sack", "Iron"], note="dead-end heap 90 x 90 x 78, one merged mesh, no collision: hand cart with two wheels, stacked chairs and a draped fishing net; origin bottom centre")
def p_cluster_b():
    m = Mesh()
    m.box((0, 0, 30), (74, 38, 6), r=1.0, mat=0, faces="xXyYzZ", var=0.5, rotz=8)
    for sy in (-1, 1): m.box((0, sy * 18, 40), (74, 3, 22), r=0.6, mat=0, faces="xXyYzZ", var=0.4, rotz=8)
    for sy in (-1, 1): m.cyl((0, sy * 24, 0), 15, 4, seg=12, r=1.0, mat=2)
    m.box((-52, 0, 30), (34, 3, 3), r=0.5, mat=0, faces="xXyYZz")
    for k in range(3):
        z = k * 14
        for (x, y) in ((24, 30), (36, 30), (24, 42), (36, 42)): m.box((x, y, z + 18), (3, 3, 36), r=0.5, mat=0, faces="xXyYzZ")
        m.box((30, 36, z + 36), (16, 16, 3), r=0.5, mat=0, faces="xXyYzZ")
    for i in range(7):
        a = -34 + i * 11; qd2(m, (a, -20, 56), (a + 9, -20, 56), (a + 12, -14, 30), (a - 3, -14, 30), 1, hash01(i, 1))
    return m


# ------------------------------------------------------------------ run
def emit_detail(rows):
    L = ["// generated by Scripts/make_kit_detail.py - do not edit. Same row format as OPKitTable_arch.inc"]
    md = ["# Detale: elementy warstwy OPDressDetail (generowane przez Scripts/make_kit_detail.py)", "", "| Nazwa | Rozmiar X×Y×Z (cm) | Trójkąty LOD0 | Sloty | Uwagi |", "|---|---|---|---|---|"]
    for r in rows:
        tags = "|".join("EOPKitTag::" + t.capitalize() for t in r["tags"])
        slots = ", ".join('TEXT("%s")' % s for s in r["slots"])
        coll = ", ".join("FBox(FVector(%.1f,%.1f,%.1f),FVector(%.1f,%.1f,%.1f))" % (c[0] - c[3], c[1] - c[4], c[2] - c[5], c[0] + c[3], c[1] + c[4], c[2] + c[5]) for c in r["coll"])
        L.append('{ TEXT("%s"), TEXT("/Game/Kit/Meshes/SM_%s.SM_%s"), FVector(%.1f,%.1f,%.1f), FVector(%.1f,%.1f,%.1f), (uint32)(%s), { %s }, { %s }, %d, TEXT("%s") },' % (
            r["name"], r["name"], r["name"], *r["bmin"], *r["bmax"], tags, slots, coll, r["tris"][0], r["note"].replace('"', "'")))
        sz = tuple(b - a for a, b in zip(r["bmin"], r["bmax"]))
        md.append("| %s | %.0f×%.0f×%.0f | %d | %s | %s |" % (r["name"], sz[0], sz[1], sz[2], r["tris"][0], ",".join(r["slots"]), r["note"]))
    open(os.path.join(ROOT, "Source", "Overprint", "OPKitTable_detail.inc"), "w", encoding="utf-8").write("\n".join(L) + "\n")
    open(os.path.join(ROOT, "Docs", "stan", "detale_tabela.md"), "w", encoding="utf-8").write("\n".join(md) + "\n")

try:
    only = os.environ.get("DET_ONLY")
    names = set(only.split(",")) if only else set(DETAIL)
    rows = run(names)
    if not only: emit_detail(rows)
    print("OK: detail pieces " + str(len(rows)))
except Exception as e:
    import traceback
    print("ERROR: detail: " + str(e) + " " + traceback.format_exc().replace("\n", " | ")[:800])
