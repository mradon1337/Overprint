# make_kit_noc_b.py - pieces of the south half of the night map (side B: garden of the well, night market, lanes, watch depot). Names start with nb_.
# Run: bash Scripts/kitrun_py.sh Scripts/make_kit_noc_b.py   -> meshes + Source/Overprint/OPKitTable_noc_b.inc
# Frames as in make_kit.py. Hanging pieces: origin = hang point. Wall pieces: X along the wall, Y = 0 on the wall surface, +Y out. Units cm.
import os, sys, math
os.environ["KIT_ONLY"] = "__none__"
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
exec(compile(open(os.path.join(HERE, "make_kit.py"), encoding="utf-8").read(), "make_kit.py", "exec"), globals())
NB = []

def npiece(name, slots, note="", tags=("life",)):
    def deco(fn):
        PIECES.append(dict(name=name, group="arch", tags=list(tags), slots=slots, coll=[], fn=fn, lods=(1.0, 0.4, 0.15), note=note)); NB.append(name); return fn
    return deco

def rod(m, a, b, r, mat, seg=5):
    d = sub(b, a); up = (0, 0, 1) if abs(d[2]) < 0.95 * length(d) else (0, 1, 0)
    m.sweep(circle(r, seg), [a, b], up=up, mat=mat, crease=60)

def lathe(m, prof, mat, seg=14, at=(0, 0, 0), closed=True, crease=55, var=0.5, R=None):
    o = Mesh(); o.revolve(prof, seg=seg, closed=closed, mat=mat, crease=crease, wear=0.0, var=var)
    if R is not None: o.xform(R=R)
    m.add(o, t=at)

def cbox(m, c, s, mat, r=0.5, faces="xXyYzZ", var=0.5, rotz=0.0):
    m.box(c, s, r=r, mat=mat, faces=faces, var=var, rotz=rotz)

def box_lantern(m, at, w, h, frame, paper):
    """square paper lantern with a frame: origin of 'at' = top centre"""
    x, y, z = at
    lathe(m, [(0, h * 0.22), (w * 0.18, h * 0.16), (w * 0.56, 0.05 * h), (w * 0.78, 0), (w * 0.78, -h * 0.05), (0, -h * 0.05)], frame, seg=4, at=(x, y, z - h * 0.22), crease=40, R=rot_z(45))
    zc = z - h * 0.27 - h * 0.34
    cbox(m, (x, y, zc), (w * 0.82, w * 0.82, h * 0.66), paper, r=0.6, faces="xXyY")
    for sx in (-1, 1):
        for sy in (-1, 1): cbox(m, (x + sx * w * 0.43, y + sy * w * 0.43, zc), (w * 0.09, w * 0.09, h * 0.72), frame, r=0.3, faces="xXyY")
    cbox(m, (x, y, zc - h * 0.35), (w * 0.96, w * 0.96, h * 0.07), frame, r=0.5)

@npiece("nb_box", ["PaintTeal", "PaperCream"], "cream box lantern with a teal frame 34 x 34 x 56, hangs from its origin (side B)")
def p_box():
    m = Mesh(); cbox(m, (0, 0, -5), (1.0, 1.0, 10), 0, r=0, faces="xXyY")
    box_lantern(m, (0, 0, -8), 36, 52, 0, 1)
    cbox(m, (0, 0, -64), (2.2, 2.2, 7), 0, r=0.4); cbox(m, (0, 0, -73), (4, 4, 11), 1, r=1.2)
    return m

@npiece("nb_mini", ["PaintTeal", "PaperCream"], "tiny paper lantern for trees 17 x 17 x 24, hangs 55 below its origin")
def p_mini():
    m = Mesh(); cbox(m, (0, 0, -16), (0.6, 0.6, 32), 0, r=0, faces="xXyY")
    lathe(m, [(3, 0), (9, 4), (11, 10), (9, 16), (3, 20)], 1, seg=8, at=(0, 0, -52), closed=False, crease=65)
    lathe(m, [(0, 0), (5, 0), (5, 3), (0, 3)], 0, seg=8, at=(0, 0, -33)); lathe(m, [(0, 0), (4, 0), (4, 3), (0, 3)], 0, seg=8, at=(0, 0, -55))
    return m

@npiece("nb_wheel", ["WoodDark", "PaperCream", "Iron", "PaintTeal", "EnamelGold"], "great lantern wheel d440: three chains from the origin, ring at z -270, sixteen lanterns and a big centre lantern (bottom -385)")
def p_wheel():
    m = Mesh(); R = 210.0; zr = -270.0
    ring = [(R * math.cos(2 * math.pi * i / 40), R * math.sin(2 * math.pi * i / 40), zr) for i in range(40)]
    m.sweep(circle(6.5, 8), ring, closed_path=True, mat=0, crease=60)
    ring2 = [(R * 0.52 * math.cos(2 * math.pi * i / 28), R * 0.52 * math.sin(2 * math.pi * i / 28), zr + 22) for i in range(28)]
    m.sweep(circle(4.0, 6), ring2, closed_path=True, mat=3, crease=60)
    for k in range(8):
        a = math.pi * k / 4
        rod(m, (0, 0, zr + 34), (R * math.cos(a), R * math.sin(a), zr), 3.0, 0, 6)
    for k in range(3):
        a = 2 * math.pi * k / 3 + 0.4
        rod(m, (0, 0, 0), (R * math.cos(a), R * math.sin(a), zr), 1.4, 2)
    rod(m, (0, 0, 0), (0, 0, zr), 2.0, 2)
    lathe(m, [(0, -10), (14, -6), (18, 0), (14, 10), (0, 16)], 4, seg=10, at=(0, 0, zr + 34))
    for k in range(16):
        a = 2 * math.pi * k / 16
        p = (R * math.cos(a), R * math.sin(a), zr)
        drop = 26 if k % 2 == 0 else 44
        rod(m, p, (p[0], p[1], zr - drop), 0.6, 2, 4)
        box_lantern(m, (p[0], p[1], zr - drop), 30, 44 if k % 2 == 0 else 38, 3, 1)
    lathe(m, [(14, 0), (38, 10), (52, 34), (52, 46), (40, 70), (14, 80)], 1, seg=20, at=(0, 0, zr - 100), closed=False, crease=65)
    for zz, rr in ((zr - 108, 18), (zr - 22, 18)): lathe(m, [(0, 0), (rr, 0), (rr, 9), (0, 9)], 3, seg=14, at=(0, 0, zz))
    rod(m, (0, 0, zr - 20), (0, 0, zr), 1.6, 2)
    cbox(m, (0, 0, zr - 124), (9, 9, 28), 4, r=3)
    return m

@npiece("nb_lotus", ["PaperCream", "Flame", "PaintTeal"], "floating lotus lantern d30 x 13, origin on the water")
def p_lotus():
    m = Mesh()
    lathe(m, [(0, 0), (14, 0), (15.5, 1.2), (0, 1.6)], 2, seg=10)
    for ring_, n, r0, h, off in ((0, 8, 9.5, 10, 0.0), (1, 6, 5.0, 12, 0.4)):
        for k in range(n):
            a = 2 * math.pi * k / n + off
            u = (math.cos(a), math.sin(a), 0); s = (-math.sin(a), math.cos(a), 0)
            base = mul(u, r0 * 0.5); tip = add(mul(u, r0 + 5.5), (0, 0, h)); mid = add(mul(u, r0), (0, 0, h * 0.4))
            for sgn in (1, -1):
                pts = [add(base, (0, 0, 1.5)), add(mid, mul(s, 5.0)), tip, add(mid, mul(s, -5.0))]
                nn = norm(mul(add(u, (0, 0, -0.6)), sgn))
                vs = [m.v(p, nn, (0, 0), (1, 1, 0.5, 1)) for p in pts]
                m.quad(vs[0], vs[1], vs[2], vs[3], 0)
    lathe(m, [(0, 0), (2.4, 2.4), (2.8, 5), (1.4, 8.5), (0, 12)], 1, seg=6, at=(0, 0, 2), crease=80)
    return m

@npiece("nb_basin", ["Stone", "Water"], "raised water basin rim 198 x 198 x 9 with a water sheet, origin at its bottom centre (sits on the 2 x 2 m well block)")
def p_basin():
    m = Mesh()
    for k in range(4):
        R = rot_z(90 * k); o = Mesh()
        o.box((0, 93, 5), (198, 12, 10), r=2.0, mat=0, faces="xXyYZ", var=0.3 + 0.15 * k)
        o.box((93, 93, 8), (16, 16, 14), r=3.0, mat=0, faces="xXyYZ", var=0.8)
        m.add(o, R=R)
    cbox(m, (0, 0, 2.5), (176, 176, 3), 1, r=0, faces="Z")
    return m

@npiece("nb_fish", ["PaperOrange", "PaperCream", "FabricSand", "Iron", "WoodDark"], "giant koi lantern 300 long, two cords from the origin, body centre at z -120")
def p_fish():
    m = Mesh(); zc = -130.0
    n = 16; xs = [-130 + 260 * i / n for i in range(n + 1)]
    def rad(x):
        t = (x + 130) / 260.0
        return max(6.0, 58.0 * math.sin(math.pi * (0.10 + 0.80 * t)) ** 1.3 * (0.55 + 0.45 * t))
    seg = 16
    for i in range(n):
        x0, x1 = xs[i], xs[i + 1]; r0, r1 = rad(x0), rad(x1)
        mat = 1 if i % 4 == 1 or i >= n - 2 else 0
        for k in range(seg):
            a0 = 2 * math.pi * k / seg; a1 = 2 * math.pi * (k + 1) / seg
            def P(x, r, a): return (x, r * 0.68 * math.cos(a), zc + r * math.sin(a))
            def N(a): return (0, math.cos(a), math.sin(a) * 0.68)
            vs = [m.v(P(x0, r0, a0), N(a0), (0, 0), (1, 1, 0.5, 1)), m.v(P(x1, r1, a0), N(a0), (0, 0), (1, 1, 0.5, 1)),
                  m.v(P(x1, r1, a1), N(a1), (0, 0), (1, 1, 0.5, 1)), m.v(P(x0, r0, a1), N(a1), (0, 0), (1, 1, 0.5, 1))]
            m.quad(vs[0], vs[1], vs[2], vs[3], mat)
        if i % 2 == 0:
            m.sweep(circle(1.0, 4), [(x0, r0 * 0.69 * math.cos(2 * math.pi * k / 20), zc + r0 * 1.01 * math.sin(2 * math.pi * k / 20)) for k in range(20)], closed_path=True, up=(1, 0, 0), mat=4, crease=60)
    def fin(pts, mat=2):
        for sgn in (1, -1):
            vs = [m.v(p, (0, sgn, 0), (p[0] * 0.01, p[2] * 0.01), (1, 1, 0.5, 1)) for p in pts]
            m.quad(vs[0], vs[1], vs[2], vs[3], mat)
    fin([(-126, 0, zc + 6), (-196, 0, zc + 70), (-170, 0, zc), (-196, 0, zc - 70)])
    fin([(-20, 0, zc + 52), (-70, 0, zc + 96), (-86, 0, zc + 82), (-60, 0, zc + 40)])
    for sy in (-1, 1):
        for sgn in (1, -1):
            pts = [(30, sy * 34, zc - 18), (-20, sy * 82, zc - 46), (-40, sy * 66, zc - 50), (0, sy * 30, zc - 30)]
            vs = [m.v(p, (0, 0, sgn), (0, 0), (1, 1, 0.5, 1)) for p in pts]
            m.quad(vs[0], vs[1], vs[2], vs[3], 2)
        lathe(m, [(0, -1), (9, -1), (9, 2), (0, 3)], 1, seg=10, at=(92, sy * 30, zc + 14), R=rot_x(-90 * sy))
        lathe(m, [(0, -1), (4.5, -1), (4.5, 4), (0, 5)], 3, seg=8, at=(93, sy * 30.5, zc + 14), R=rot_x(-90 * sy))
    lathe(m, [(5, 0), (9, 3), (5, 6)], 4, seg=10, at=(131, 0, zc), closed=False, R=rot_y(90))
    for x in (-60, 60):
        rod(m, (x, 0, zc + rad(x) - 3), (x * 0.25, 0, 0), 0.7, 3, 4)
    return m

@npiece("nb_umbrella", ["WoodDark", "FabricSand"], "open paper umbrella d150, origin = its tip, canopy down to -32, handle to -85")
def p_umbrella():
    m = Mesh(); n = 12; R = 75.0
    for k in range(n):
        a0 = 2 * math.pi * k / n; a1 = 2 * math.pi * (k + 1) / n
        pts = [(0, 0, 0), (R * math.cos(a0), R * math.sin(a0), -32), (R * math.cos(a1), R * math.sin(a1), -32)]
        am = (a0 + a1) / 2
        for sgn in (1, -1):
            nn = mul(norm((math.cos(am) * 0.4, math.sin(am) * 0.4, 1)), sgn)
            vs = [m.v(add(p, (0, 0, -0.6 if sgn < 0 else 0)), nn, (p[0] * 0.01 + k, p[1] * 0.01), (1, 1, hash01(k % 2, 3), 1)) for p in pts]
            m.tri(vs[0], vs[1], vs[2], 1)
        rod(m, (0, 0, -1.5), (R * 1.04 * math.cos(a0), R * 1.04 * math.sin(a0), -33), 0.9, 0, 4)
        rod(m, (0, 0, -50), (R * 0.55 * math.cos(a0), R * 0.55 * math.sin(a0), -19), 0.6, 0, 3)
    rod(m, (0, 0, 8), (0, 0, -85), 1.8, 0, 6)
    return m

def outline_prism(m, pts, y0, y1, mat, var=0.5):
    """2D outline (x,z) extruded along y."""
    p = list(pts)
    if area2(p) < 0: p.reverse()
    tr = ear_clip(p)
    for y, ny in ((y1, 1), (y0, -1)):
        vs = [m.v((x, y, z), (0, ny, 0), (x * 0.01, z * 0.01), (1, 1, var, 1)) for x, z in p]
        for a, b, c in tr: m.tri(vs[a], vs[b], vs[c], mat)
    for i in range(len(p)):
        a, b = p[i], p[(i + 1) % len(p)]; nn = norm((b[1] - a[1], 0, -(b[0] - a[0])))
        vs = [m.v((a[0], y0, a[1]), nn, (0, 0), (1, 1, var, 1)), m.v((b[0], y0, b[1]), nn, (0, 0), (1, 1, var, 1)),
              m.v((b[0], y1, b[1]), nn, (0, 0), (1, 1, var, 1)), m.v((a[0], y1, a[1]), nn, (0, 0), (1, 1, var, 1))]
        m.quad(vs[0], vs[1], vs[2], vs[3], mat)

BOOT = [(-20, 24), (-4, 24), (-3, 2), (6, -6), (20, -9), (24, -16), (22, -22), (-6, -22), (-8, -17), (-12, -22), (-22, -22), (-21, -4)]

@npiece("nb_sign_boot", ["Iron", "PaintTeal", "Clay", "EnamelGold"], "shoemaker's sign: iron bracket out of the wall, a big boot hanging 70 below; place at z >= 340", ("wall", "sign"))
def p_sign_boot():
    m = Mesh()
    cbox(m, (0, 1.5, -8), (10, 3, 34), 0, r=0.8)
    rod(m, (0, 0, 2), (0, 86, 2), 2.0, 0, 6); rod(m, (0, 2, -22), (0, 52, 0), 1.2, 0)
    for y in (26, 76): rod(m, (0, y, 1), (0, y, -16), 0.7, 0, 4)
    b = Mesh(); outline_prism(b, [(x * 1.35, z * 1.35) for x, z in BOOT], -3.5, 3.5, 2)
    outline_prism(b, [(x * 1.35, z * 1.35) for x, z in ((-22, 26), (-2, 26), (-2.5, 19), (-21.5, 19))], -4.6, 4.6, 3)
    outline_prism(b, [(x * 1.35, z * 1.35) for x, z in ((-24, -22), (25, -22), (25, -27), (-24, -27))], -4.6, 4.6, 1)
    b.xform(R=rot_z(90)); m.add(b, t=(0, 51, -50))
    return m

@npiece("nb_boot", ["Iron", "PaintTeal", "Clay", "EnamelGold"], "giant boot shop emblem 130 long on two chains from the origin, hangs to -130 (side B shoemakers' landmark)")
def p_boot():
    m = Mesh()
    b = Mesh(); outline_prism(b, [(x * 2.8, z * 2.8) for x, z in BOOT], -13, 13, 2)
    outline_prism(b, [(x * 2.8, z * 2.8) for x, z in ((-23, 27), (-1, 27), (-1.5, 19), (-22.5, 19))], -15, 15, 3)
    outline_prism(b, [(x * 2.8, z * 2.8) for x, z in ((-25, -22), (26, -22), (26, -28), (-25, -28))], -15, 15, 1)
    for k in range(3): outline_prism(b, [(x * 2.8, z * 2.8) for x, z in ((-4, 14 - 7 * k), (-1, 14 - 7 * k), (0, 11 - 7 * k), (-3.5, 11 - 7 * k))], -14.5, 14.5, 3)
    m.add(b, t=(0, 0, -112))
    for x in (-52, -8): rod(m, (0, 0, 0), (x, 0, -44), 1.4, 0, 5)
    return m

@npiece("nb_shoes", ["WoodDark", "Clay", "Iron"], "a pair of shoes hung by their laces over a wire, hangs 48 below the origin")
def p_shoes():
    m = Mesh()
    for sx, dz, mat in ((-9, 0, 1), (9, -7, 0)):
        rod(m, (0, 0, 0), (sx, 0, -28 + dz), 0.5, 2, 3)
        b = Mesh(); outline_prism(b, [(x * 0.46, z * 0.46) for x, z in BOOT], -4.5, 4.5, mat); m.add(b, t=(sx, 0, -38 + dz))
    return m

@npiece("nb_ladder", ["Wood", "Iron"], "wall ladder 46 wide x 300 high, 9 deep, on two iron hooks", ("wall",))
def p_ladder():
    m = Mesh()
    for sx in (-20, 20): cbox(m, (sx, 6, 150), (6, 5, 300), 0, r=1.2)
    for k in range(11): cbox(m, (0, 6, 18 + 27 * k), (38, 3.2, 3.6), 0, r=0.8, var=hash01(k, 1))
    for z in (60, 250):
        for sx in (-20, 20): cbox(m, (sx, 4, z), (9, 8, 4), 1, r=0.6)
    return m

@npiece("nb_bell", ["Iron", "EnamelGold", "WoodDark"], "watch bell d62 on a wall bracket 85 out; origin on the wall at the arm, bell hangs to -95", ("wall", "sign"))
def p_bell():
    m = Mesh()
    cbox(m, (0, 2, -18), (14, 4, 60), 0, r=1.0)
    cbox(m, (0, 45, 2), (8, 90, 9), 2, r=1.6)
    rod(m, (0, 2, -44), (0, 58, -2), 2.0, 0, 6)
    rod(m, (0, 60, 0), (0, 60, -28), 2.0, 0)
    lathe(m, [(0, 0), (31, 0), (30, 5), (23, 16), (19, 34), (16, 48), (8, 56), (0, 57)], 1, seg=18, at=(0, 60, -84), crease=60)
    lathe(m, [(0, -6), (6, 0), (0, 6)], 0, seg=8, at=(0, 60, -92))
    return m

@npiece("nb_clock", ["Iron", "EnamelCream", "EnamelGold", "EnamelBlue"], "depot clock d110, 12 deep; origin at its centre on the wall", ("wall", "sign"))
def p_clock():
    m = Mesh(); R = rot_x(-90)
    lathe(m, [(0, 0), (55, 0), (55, 9), (49, 12), (46, 7), (0, 7)], 0, seg=28, R=R)
    lathe(m, [(0, 0), (46, 0), (46, 8), (0, 8)], 1, seg=28, R=R)
    m.sweep(circle(2.2, 6), [(48 * math.cos(2 * math.pi * i / 36), 11, 48 * math.sin(2 * math.pi * i / 36)) for i in range(36)], closed_path=True, up=(0, 1, 0), mat=2, crease=60)
    for k in range(12):
        a = math.pi * k / 6; b = Mesh(); b.box((0, 0, 0), (3.2, 1.2, 9 if k % 3 == 0 else 5), r=0, mat=3, faces="xXYzZ")
        b.xform(R=rot_y(math.degrees(a))); m.add(b, t=(math.sin(a) * 39, 8.6, math.cos(a) * 39))
    for ang, l, w in ((-58, 24, 4.4), (66, 36, 2.8)):
        b = Mesh(); b.box((0, 0, l / 2), (w, 1.4, l), r=0, mat=3, faces="xXYzZ"); b.xform(R=rot_y(ang)); m.add(b, t=(0, 10, 0))
    lathe(m, [(0, 0), (5, 0), (4, 3), (0, 4)], 2, seg=10, at=(0, 10, 0), R=R)
    return m

@npiece("nb_hose", ["Iron", "Clay", "Sack"], "fire hose reel d76 on the wall, 13 deep; origin at its centre", ("wall",))
def p_hose():
    m = Mesh()
    for rr in (32, 26, 20, 14):
        m.sweep(circle(3.3, 6), [(rr * math.cos(2 * math.pi * i / 24), 7, rr * math.sin(2 * math.pi * i / 24)) for i in range(24)], closed_path=True, up=(0, 1, 0), mat=2, crease=60)
    lathe(m, [(0, 0), (10, 0), (10, 11), (0, 12)], 1, seg=14, R=rot_x(-90))
    for a in (45, 135):
        b = Mesh(); b.box((0, 0, 0), (76, 2.4, 6), r=0.5, mat=0, faces="xXyYzZ"); b.xform(R=rot_y(a)); m.add(b, t=(0, 2, 0))
    rod(m, (32, 7, -6), (36, 8, -52), 3.3, 2, 6); cbox(m, (36, 8, -57), (7, 7, 13), 0, r=1.5)
    return m

@npiece("nb_buckets", ["Iron", "Clay", "WoodDark"], "three fire buckets on a rail 130 long, 14 deep; origin at the rail", ("wall",))
def p_buckets():
    m = Mesh()
    cbox(m, (0, 2.5, 0), (130, 5, 9), 2, r=1.2)
    for x in (-44, 0, 44):
        rod(m, (x - 8, 5, -12), (x, 7, 0), 0.6, 0, 4); rod(m, (x + 8, 5, -12), (x, 7, 0), 0.6, 0, 4)
        o = Mesh(); o.revolve([(0, 0), (9, 0), (12.5, 25), (11.5, 26), (0, 24)], seg=12, closed=True, mat=1, crease=45)
        o.P = [(p[0], p[1] * 0.55, p[2]) for p in o.P]; m.add(o, t=(x, 7.2, -37))
        for z in (-32, -16):
            m.sweep(circle(0.8, 4), [(x + (10.2 if z < -20 else 12.2) * math.cos(2 * math.pi * i / 14), 7.2 + 6.5 * math.sin(2 * math.pi * i / 14), z) for i in range(14)], closed_path=True, mat=0, crease=60)
    return m

@npiece("nb_cartwheel", ["WoodDark", "Iron"], "old cart wheel d110 leaning flat on the wall, 10 deep; origin at its centre", ("wall",))
def p_cartwheel():
    m = Mesh()
    def ring(r, t, mat, y): m.sweep(circle(t, 6), [(r * math.cos(2 * math.pi * i / 28), y, r * math.sin(2 * math.pi * i / 28)) for i in range(28)], closed_path=True, up=(0, 1, 0), mat=mat, crease=60)
    ring(50, 4.2, 0, 5); ring(55, 1.6, 1, 5)
    for k in range(10):
        a = math.pi * k / 5
        rod(m, (0, 5, 0), (48 * math.cos(a), 5, 48 * math.sin(a)), 2.3, 0, 6)
    lathe(m, [(0, 0), (10, 0), (9, 8), (0, 10)], 1, seg=12, R=rot_x(-90))
    return m

@npiece("nb_crane", ["WoodDark", "Iron", "Sack", "Wood"], "warehouse crane: beam 160 out of the wall with a brace, pulley, rope and a slung bale at -150; place at z >= 460", ("wall",))
def p_crane():
    m = Mesh()
    cbox(m, (0, 80, 0), (14, 160, 16), 0, r=2.0); rod(m, (0, 3, -90), (0, 92, -8), 5.0, 0, 6)
    cbox(m, (0, 3, -46), (22, 6, 130), 0, r=1.4)
    lathe(m, [(0, -4), (12, -4), (9, 0), (12, 4), (0, 4)], 1, seg=12, at=(0, 146, -20), R=rot_y(90))
    rod(m, (0, 156, -20), (0, 156, -100), 1.1, 2, 4); rod(m, (0, 136, -20), (0, 4, -40), 1.1, 2, 4)
    for dx in (-22, 22):
        for dy in (-18, 18): rod(m, (0, 156, -100), (dx, 156 + dy, -128), 0.8, 2, 4)
    cbox(m, (0, 156, -150), (54, 44, 46), 2, r=12.0, var=0.4)
    for z in (-164, -138): cbox(m, (0, 156, z), (56, 46, 3), 1, r=0.5)
    return m

# ------------------------------------------------------------------ run
def emit_nb(rows):
    L = ["// generated by Scripts/make_kit_noc_b.py - do not edit. Same row format as OPKitTable_arch.inc"]
    for r in rows:
        tags = "|".join("EOPKitTag::" + t.capitalize() for t in r["tags"])
        slots = ", ".join('TEXT("%s")' % s for s in r["slots"])
        L.append('{ TEXT("%s"), TEXT("/Game/Kit/Meshes/SM_%s.SM_%s"), FVector(%.1f,%.1f,%.1f), FVector(%.1f,%.1f,%.1f), (uint32)(%s), { %s }, {  }, %d, TEXT("%s") },' % (
            r["name"], r["name"], r["name"], *r["bmin"], *r["bmax"], tags, slots, r["tris"][0], r["note"].replace('"', "'")))
    open(os.path.join(ROOT, "Source", "Overprint", "OPKitTable_noc_b.inc"), "w", encoding="utf-8").write("\n".join(L) + "\n")

try:
    only = os.environ.get("NB_ONLY")
    rows = run(set(only.split(",")) if only else set(NB))
    if not only and len(rows) == len(NB): emit_nb(rows)
    print("OK: nb pieces " + str(len(rows)))
except Exception as e:
    import traceback
    print("ERROR: nb: " + str(e) + " " + traceback.format_exc().replace("\n", " | ")[:800])
