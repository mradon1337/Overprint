# make_cover_kit.py - cover pieces of the Lantern Night town (names cv_*). Own table: Source/Overprint/OPKitTable_cover.inc.
# Run: bash Scripts/kitrun_py.sh Scripts/make_cover_materials.py ; bash Scripts/kitrun_py.sh Scripts/make_cover_kit.py
# Every piece fills its collision box: footprint 100x100 (or 100x200, long axis Y), height exactly 100 or 200, flat top, solid core
# (nothing recessed deeper than about 6 cm, so nobody is seen through it). Origin = bottom centre. Units cm.
import os, sys, math
os.environ["KIT_ONLY"] = "__none__"
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
exec(compile(open(os.path.join(HERE, "make_kit.py"), encoding="utf-8").read(), "make_kit.py", "exec"), globals())
COVER = []

def cpiece(name, slots, coll, note=""):
    def deco(fn):
        PIECES.append(dict(name=name, group="cover", tags=["cover", "prop"], slots=slots, coll=[coll], fn=fn, lods=(1.0, 0.55, 0.3), note=note)); COVER.append(name); return fn
    return deco

C1 = (0, 0, 50, 50, 50, 50)
C2 = (0, 0, 100, 50, 50, 100)
CL = (0, 0, 100, 50, 100, 100)

def bx(m, c, size, mat, r=0.0, faces="xXyYzZ", var=0.5):
    m.box(c, size, r=r, seg=1, mat=mat, faces=faces, var=var)

def plate(m, pts, y, mat, var=0.5):
    """flat painted shape on a face: pts (x, z), at the given y, facing +Y."""
    pts = list(pts)
    if area2(pts) < 0: pts.reverse()
    ids = [m.v((p[0], y, p[1]), (0, 1, 0), (p[0] * 0.01, p[1] * 0.01), (1.0, 1.0, var, 1.0)) for p in pts]
    for a, b, c in ear_clip(pts): m.tri(ids[a], ids[b], ids[c], mat)

def disc(m, x, z, r, y, mat, n=14, rz=None):
    plate(m, [(x + math.cos(2 * math.pi * i / n) * r, z + math.sin(2 * math.pi * i / n) * (rz or r)) for i in range(n)], y, mat)

def ring(m, x, z, r0, r1, y, mat, n=18, a0=0.0, a1=360.0):
    for i in range(n):
        t0 = math.radians(a0 + (a1 - a0) * i / n); t1 = math.radians(a0 + (a1 - a0) * (i + 1) / n)
        plate(m, [(x + math.cos(t0) * r0, z + math.sin(t0) * r0), (x + math.cos(t0) * r1, z + math.sin(t0) * r1),
                  (x + math.cos(t1) * r1, z + math.sin(t1) * r1), (x + math.cos(t1) * r0, z + math.sin(t1) * r0)], y, mat)

def line(m, a, b, w, y, mat):
    dx, dz = b[0] - a[0], b[1] - a[1]; l = math.hypot(dx, dz) or 1.0; nx, nz = -dz / l * w / 2, dx / l * w / 2
    plate(m, [(a[0] + nx, a[1] + nz), (b[0] + nx, b[1] + nz), (b[0] - nx, b[1] - nz), (a[0] - nx, a[1] - nz)], y, mat)

def around(m, fn, angles=(0, 90, 180, 270)):
    """build fn(face_mesh) once per face (front = +Y) and rotate it around Z."""
    for i, a in enumerate(angles):
        f = Mesh(); fn(f, i); m.add(f, R=rot_z(a))

def strip(m, xs, ys, z0, z1, mat, var=0.5, bulge=0.0, sh=None, lvl=(1.0, 1.0, 1.0)):
    """band on a face (+Y): columns at xs with depth ys, from height z0(x) to z1(x); bulge rounds it outwards at mid height."""
    n = len(xs); zz0 = z0 if isinstance(z0, list) else [z0] * n; zz1 = z1 if isinstance(z1, list) else [z1] * n
    for i in range(n - 1):
        dx = xs[i + 1] - xs[i]; nn = (-(ys[i + 1] - ys[i]) / dx, 1.0, 0.0)
        levels = ((0.0, 0.0, -0.8), (0.5, bulge, 0.0), (1.0, 0.0, 0.8)) if bulge else ((0.0, 0.0, 0.0), (1.0, 0.0, 0.0))
        rows = []
        for li, (t, d, tz) in enumerate(levels):
            row = []
            for k in (i, i + 1):
                z = zz0[k] + (zz1[k] - zz0[k]) * t
                g = (sh[k] if sh else 1.0) * lvl[li if bulge else li * 2]
                row.append(m.v((xs[k], ys[k] + d, z), (nn[0], 1.0, tz), (xs[k] * 0.01, z * 0.01), (1.0, g, var, 1.0)))
            rows.append(row)
        for a, b in zip(rows, rows[1:]): m.quad(a[0], a[1], b[1], b[0], mat)

def squashed(o, y0, k):
    o.P = [(p[0], y0 + (p[1] - y0) * k, p[2]) for p in o.P]
    o.N = [norm((n[0], n[1] / max(k, 0.05), n[2])) for n in o.N]
    return o

# ------------------------------------------------------------------ lantern maker's chest
@cpiece("cv_chest", ["CvRed", "CvBrass", "CvWoodDark"], C1, "lantern maker's chest: red lacquer, brass corners and lock plate")
def p_chest():
    m = Mesh()
    bx(m, (0, 0, 5), (100, 100, 10), 2, r=2.0, faces="xXyYZ")
    bx(m, (0, 0, 47), (95, 95, 76), 0, r=3.0, faces="xXyY")
    bx(m, (0, 0, 85), (92, 92, 4), 2, faces="xXyY")
    bx(m, (0, 0, 93), (100, 100, 14), 0, r=3.0)
    for sx in (-1, 1):                                                                # one cap per lid corner, proud of the lid (two plates level with it flickered into a ragged edge)
        for sy in (-1, 1): bx(m, (sx * 45, sy * 45, 92.6), (11, 11, 14), 1, r=1.0)
    def face(f, i):
        for sx in (-1, 1):
            for z0, z1 in ((10, 30), (62, 82)):
                plate(f, [(sx * 47.5, z0), (sx * 33, z0), (sx * 33, z0 + 4), (sx * 43, z0 + 4), (sx * 43, z1 - 4), (sx * 33, z1 - 4), (sx * 33, z1), (sx * 47.5, z1)] if False else
                      [(sx * 47.5, z0), (sx * 34, z0), (sx * 47.5, z1 - 6 if z0 < 40 else z0)], 47.8, 1)
        for x, z, w, h in ((0, 66, 54, 3.5), (0, 24, 54, 3.5), (-27, 45, 3.5, 42), (27, 45, 3.5, 42)):
            bx(f, (x, 48.2, z), (w, 1.4, h), 1, faces="xXYzZ")
        disc(f, 0, 45, 15, 47.9, 1); disc(f, 0, 45, 10, 48.1, 2); disc(f, 0, 45, 5, 48.3, 1, n=10)
        bx(f, (0, 50.0, 84), (14, 1.2, 15), 1, faces="xXYzZ")
    around(m, face)
    return m

# ------------------------------------------------------------------ tea chest with painted labels
@cpiece("cv_tea", ["CvWood", "CvIron", "CvSkin", "CvTeal"], C1, "tea chest: planks, metal edges, painted labels")
def p_tea():
    m = Mesh()
    bx(m, (0, 0, 50), (96, 96, 99), 0, r=1.5)
    for sx in (-1, 1):
        for sy in (-1, 1): bx(m, (sx * 46.5, sy * 46.5, 50), (7, 7, 100), 1, r=1.0, faces="xXyYZ")
    def face(f, i):
        for z in (4, 96): bx(f, (0, 49, z), (86, 2, 8), 1, faces="XxYzZ")
        plate(f, [(-27, 24), (27, 24), (27, 78), (-27, 78)], 48.4, 2)
        for a, b in (((-23, 28), (23, 28)), ((-23, 74), (23, 74))): line(f, a, b, 2.4, 48.6, 3)
        if i % 2 == 0:                                   # a lantern silhouette
            disc(f, 0, 52, 13, 48.7, 3, rz=16)
            for z in (69, 35): bx(f, (0, 48.6, z), (15, 0.6, 4), 3, faces="Y")
            for z in (46, 52, 58): line(f, (-11, z), (11, z), 1.4, 48.9, 2)
        else:                                            # three tea leaves over a wave
            for x, a in ((-11, 40), (0, 0), (11, -40)):
                ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a))
                plate(f, [(x + ca * u - sa * v, 58 + sa * u + ca * v) for u, v in ((0, -11), (5, 0), (0, 12), (-5, 0))], 48.7, 3)
            for k in range(3):
                ring(f, -14 + k * 14, 36, 4.5, 7.5, 48.7, 3, n=6, a0=0, a1=180)
    around(m, face)
    return m

# ------------------------------------------------------------------ stacked woven baskets
def rsquare(half, rad, z, n=3):
    pts = []
    for cx, cy, a0 in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)):
        for i in range(n):
            a = math.radians(a0 + 90.0 * i / (n - 1))
            pts.append((cx * (half - rad) + math.cos(a) * rad, cy * (half - rad) + math.sin(a) * rad, z))
    return pts

@cpiece("cv_baskets", ["CvBasket", "CvWoodDark", "WoodDark"], C1, "two woven baskets with round rims")
def p_baskets():
    m = Mesh()
    round_prof = [(math.cos(2 * math.pi * i / 6) * 4.6, math.sin(2 * math.pi * i / 6) * 4.6) for i in range(6)]
    for k, z0 in enumerate((0, 50)):
        bx(m, (0, 0, z0 + 22), (88, 88, 44), 2, faces="xXyYz")                      # dark core behind the weave
        def face(f, i, z0=z0, k=k):
            for row in range(5):
                xs = [-40 + 80.0 * j / 5 for j in range(6)]
                ys = [48.6 if (j + row) % 2 == 0 else 45.0 for j in range(6)]
                za = z0 + 1.0 + row * 8.4
                strip(f, xs, ys, za, za + 7.4, 0, var=0.35 + 0.3 * ((row + k) % 2), bulge=1.4)
                for j in range(1, 5):                                                # the upright stakes show where a strand passes under
                    if (j + row) % 2: plate(f, [(xs[j] - 3.0, za - 1.0), (xs[j] + 3.0, za - 1.0), (xs[j] + 3.0, za + 8.4), (xs[j] - 3.0, za + 8.4)], 47.6, 1)
        around(m, face)
        for sx in (-1, 1):
            for sy in (-1, 1):
                o = Mesh(); o.revolve([(8.0, z0 + 0.0), (10.0, z0 + 22.0), (8.0, z0 + 43.0)], seg=6, mat=0, wear=0.0, var=0.3)
                m.add(o, t=(sx * 39.5, sy * 39.5, 0))
        m.sweep(round_prof, rsquare(45.6, 13.0, z0 + 45.5), mat=1, closed_path=True, wear=0.0, caps=False)
        bx(m, (0, 0, z0 + 46.6), (86, 86, 6.8), 1, faces="Zxx", var=0.5)
    return m

# ------------------------------------------------------------------ fish crates
def fish_shape(cx, cz, s, d):
    pts = [(-20, 0), (-12, 7), (0, 9), (10, 6), (15, 2), (22, 9), (20, 0), (22, -9), (15, -2), (10, -6), (0, -9), (-12, -7)]
    return [(cx + d * p[0] * s, cz + p[1] * s) for p in pts]

@cpiece("cv_fish", ["CvSlat", "CvWoodDark", "CvTeal", "CvSkin"], C1, "three fish crates with a painted fish board")
def p_fish():
    m = Mesh()
    bx(m, (0, 0, 49), (91, 91, 97), 1, faces="xXyY")
    for k in range(3):
        z0 = k * 33.4
        bx(m, (0, 0, z0 + 31.6), (99, 99, 3.4), 0, var=0.3 + 0.2 * k)
        def face(f, i, z0=z0, k=k):
            for j, z in enumerate((5.5, 21.0)):
                bx(f, (0, 47.6, z0 + z), (98, 4.0, 11), 0, faces="xXYzZ", var=hash01(k, j, i))
        around(m, face)
    for sx in (-1, 1):
        for sy in (-1, 1): bx(m, (sx * 46, sy * 46, 50), (8, 8, 100), 2, r=1.2, faces="xXyYZ")
    def sign(f, i):
        plate(f, [(-30, 36), (30, 36), (30, 66), (-30, 66)], 50.0, 3)
        plate(f, fish_shape(0, 51, 1.15, 1 if i == 0 else -1), 50.25, 2)
        disc(f, (-13 if i == 0 else 13), 53, 2.2, 50.45, 3, n=8)
    around(m, sign, (0, 180))
    return m

# ------------------------------------------------------------------ fabric bales and rolls
@cpiece("cv_bales", ["CvOchre", "CvIndigo", "CvRope", "WoodDark"], C1, "two soft bales of cloth tied with rope, bolt ends showing")
def p_bales():
    m = Mesh()
    xs  = [-49.5, -42, -33, -28.5, -25, -21.5, -17, -6, 6, 17, 21.5, 25, 28.5, 33, 42, 49.5]
    dep = [44.0, 48.2, 49.2, 48.4, 46.0, 48.4, 49.4, 50.2, 50.2, 49.4, 48.4, 46.0, 48.4, 49.2, 48.2, 44.0]   # pinched under the ropes
    for k, z0 in enumerate((0, 50)):
        mat, other = (0, 1) if k == 0 else (1, 0)
        bx(m, (0, 0, z0 + 25), (86, 86, 48), 3, faces="xXyYz")
        def face(f, i, z0=z0, mat=mat, other=other, k=k):
            zs = [z0 + 0.3, z0 + 6, z0 + 17, z0 + 33, z0 + 44, z0 + 49.7]; yo = [-5.0, -1.4, 0.0, 0.0, -1.4, -5.0]
            for r in range(5):
                for c in range(len(xs) - 1):
                    ids = []
                    for x, y, z, ny, nz in ((xs[c], dep[c] + yo[r], zs[r], 1, (yo[r] - yo[r + 1]) / 8.0), (xs[c + 1], dep[c + 1] + yo[r], zs[r], 1, (yo[r] - yo[r + 1]) / 8.0),
                                            (xs[c + 1], dep[c + 1] + yo[r + 1], zs[r + 1], 1, (yo[r] - yo[r + 1]) / 8.0), (xs[c], dep[c] + yo[r + 1], zs[r + 1], 1, (yo[r] - yo[r + 1]) / 8.0)):
                        col_ = c if x == xs[c] else c + 1
                        g = (0.55 if dep[col_] < 46.5 else (0.82 if dep[col_] < 48.5 else 1.0)) * (0.55, 0.78, 0.97, 1.0, 0.95, 0.72)[zs.index(z)]
                        ids.append(f.v((x, y, z), ((dep[c] - dep[c + 1]) / 9.0, ny, nz), (x * 0.01, z * 0.01), (1.0, g, 0.5, 1.0)))
                    f.quad(ids[0], ids[1], ids[2], ids[3], mat)
            if i % 2 == k % 2:
                disc(f, 0, z0 + 25, 9.5, 50.3, 2, n=12); disc(f, 0, z0 + 25, 7.0, 50.45, other, n=12); disc(f, 0, z0 + 25, 2.5, 50.6, 2, n=8)
            for zc, lift in ((z0 + 14, 1.6), (z0 + 36, -1.4)):                          # soft creases of the folded cloth
                zs0 = [zc + lift * math.sin(c * 1.7 + k) - 1.3 for c in range(len(xs))]
                strip(f, xs, [d_ + 0.25 for d_ in dep], zs0, [z_ + 2.6 for z_ in zs0], mat, sh=[0.35] * len(xs))
            for x in (-25, 25):
                strip(f, [x - 2.2, x, x + 2.2], [46.6, 48.6, 46.6], z0 + 1.5, z0 + 48.5, 2)
        around(m, face)
    bx(m, (0, 0, 49.4), (89, 89, 1.2), 0, faces="Z")
    ss = [-1.0, -0.92, -0.72, -0.4, 0.0, 0.4, 0.72, 0.92, 1.0]                        # top: three bolts of cloth lying side by side
    def crown(t): return 94.0 + 6.0 * math.sqrt(max(0.0, 1.0 - t * t * 0.96))
    for b, mat in enumerate((1, 0, 1)):
        cx = (b - 1) * 29.4; hw = 14.6
        for k in range(len(ss) - 1):
            ids = []
            for t, y in ((ss[k], -44.5), (ss[k + 1], -44.5), (ss[k + 1], 44.5), (ss[k], 44.5)):
                g = 0.55 + 0.45 * math.sqrt(max(0.0, 1.0 - t * t))
                ids.append(m.v((cx + t * hw, y, crown(t)), (t * 0.8, 0.0, 1.0), ((cx + t * hw) * 0.01, y * 0.01), (1.0, g, 0.5, 1.0)))
            m.quad(ids[0], ids[1], ids[2], ids[3], mat)
        for sy in (-1, 1):                                                           # rolled ends
            pts = [(cx + t * hw, crown(t)) for t in ss] + [(cx + hw, 93.0), (cx - hw, 93.0)]
            def cap(f, i, pts=pts, cx=cx):
                plate(f, pts, 44.5, mat, var=0.4)
                disc(f, cx, 96.2, 2.6, 44.7, 2, n=8)
            around(m, cap, (90 * (1 - sy),))
    for y in (-24, 24):                                                              # two cords across the bolts
        for b in range(3):
            cx = (b - 1) * 29.4
            for k in range(len(ss) - 1):
                ids = [m.v((cx + t * 14.6, y + d, crown(t) + 0.35), (t * 0.8, 0.0, 1.0), (t, d * 0.1), (1.0, 0.9, 0.5, 1.0))
                       for t, d in ((ss[k], -2.0), (ss[k + 1], -2.0), (ss[k + 1], 2.0), (ss[k], 2.0))]
                m.quad(ids[0], ids[1], ids[2], ids[3], 2)
    return m

# ------------------------------------------------------------------ covered handcart
@cpiece("cv_cart", ["CvWood", "CvOchre", "WoodDark", "CvIron", "CvRope", "CvIndigo"], C1, "covered handcart: two spoked wheels, lashed canvas cover, folded shafts")
def p_cart():
    m = Mesh()
    bx(m, (0, 0, 31), (91, 83, 62), 2, faces="xXyY")                                  # dark solid core
    bx(m, (0, 0, 56), (99, 93, 12), 0, r=1.5, var=0.4)                                # cart bed
    bx(m, (0, 0, 77), (92, 92, 28), 1, faces="xXyY")                                  # load under the canvas
    crown = lambda x: 100.0 - 8.0 * (abs(x) / 50.0) ** 3                              # soft rounded load, not a slab
    nt = 16
    for k in range(nt):                                                               # top of the tarpaulin with shallow folds
        rows = []
        for y in (49.5, -49.5):
            row = []
            for j in (k, k + 1):
                x = -50 + 100.0 * j / nt; z = crown(x); g = 0.90 + (0.10 if j % 3 else 0.0)
                row.append(m.v((x, y, z), ((abs(x) / 50.0) ** 2 * (0.5 if x > 0 else -0.5), 0.0, 1.0), (x * 0.01, y * 0.01), (1.0, g, 0.5, 1.0)))
            rows.append(row)
        m.quad(rows[0][0], rows[0][1], rows[1][1], rows[1][0], 1)
    def wheel(f, i):
        zc, R = 38.0, 38.0
        tyre = [(R - 2.6, 0.0), (R, 0.0), (R, 7.0), (R - 2.6, 7.0)]
        felloe = [(R - 8.0, 0.5), (R - 2.6, 0.5), (R - 2.6, 5.5), (R - 8.0, 5.5)]
        for prof, mat in ((tyre, 3), (felloe, 0)):
            o = Mesh(); o.revolve(prof, seg=12, mat=mat, closed=True, wear=0.0, var=0.7); o.xform(R=rot_x(-90)); o.xform(t=(0, 42.6, zc)); f.add(o)
        for a in range(8):
            t = math.radians(a * 45 + 22.5); c, sn = math.cos(t), math.sin(t)
            line(f, (c * 5, zc + sn * 5), (c * (R - 7), zc + sn * (R - 7)), 4.6, 46.4 + a * 0.01, 0)
        o = Mesh(); o.revolve([(8.5, 0.0), (8.5, 6.0), (4.0, 7.6), (0.1, 7.8)], seg=8, mat=3, wear=0.0); o.xform(R=rot_x(-90)); o.xform(t=(0, 42.4, zc)); f.add(o)
        disc(f, 0, zc, 3.2, 50.3, 0, n=8)
    around(m, wheel, (0, 180))
    def cloth(f, i):                                                               # waxed tarpaulin: soft shallow folds, gently sagging hem
        n = 24
        xs = [-50 + 100.0 * j / n for j in range(n + 1)]
        ys = [48.2 + 1.5 * math.sin(j / n * 2 * math.pi * 3 + i * 1.7) * math.sin(math.pi * j / n) for j in range(n + 1)]
        hem = [68 + 3.5 * math.sin(j / n * math.pi * 3) ** 2 - 2.0 + (8 if i % 2 == 0 else 0) for j in range(n + 1)]
        sh = [0.93 + 0.07 * math.sin(j / n * 2 * math.pi * 3 + i * 1.7) * math.sin(math.pi * j / n) for j in range(n + 1)]
        strip(f, xs, ys, hem, [h + 6 for h in hem], 5, sh=sh, lvl=(0.85, 0.90, 0.95))     # painted band along the hem
        top = [crown(x) if i % 2 == 0 else 92.0 for x in xs]
        strip(f, xs, ys, [h + 6 for h in hem], top, 1, sh=sh, lvl=(0.90, 0.96, 1.0))
        for x in (-30, 30):                                                          # rope lashing down to the bed
            line(f, (x, crown(x) if i % 2 == 0 else 92.0), (x + (6 if x < 0 else -6), 64), 2.6, 50.2, 4)
            disc(f, x + (6 if x < 0 else -6), 64, 3.4, 50.3, 3, n=8)
    around(m, cloth)
    for x in (-30, 30): bx(m, (x, 0, crown(x) + 0.5), (2.6, 99, 0.7), 4, faces="Z")
    def shafts(f, i):
        for x in (-27, 27):
            bx(f, (x, 48.0, 45), (7, 4, 68), 0, r=1.2, faces="xXYzZ", var=0.8)
            bx(f, (x, 48.6, 70), (9, 2.8, 5), 3, faces="xXYzZ")
        bx(f, (0, 48.0, 75), (60, 3.6, 5), 0, faces="xXYzZ", var=0.8)
    around(m, shafts, (90,))
    def tail(f, i):
        for q in range(4): bx(f, (-34.5 + q * 23, 47.2, 33), (22, 3.0, 40), 0, r=0.8, faces="xXYzZ", var=0.2 + 0.2 * q)
        for z in (20, 46): bx(f, (0, 49.3, z), (94, 1.4, 5), 3, faces="xXYzZ")
        for n_, r0 in enumerate((9,)): ring(f, 0, 35, r0, r0 + 4.0, 49.5 + n_ * 0.3, 4, n=12)
    around(m, tail, (270,))
    return m

# ------------------------------------------------------------------ tool chest of the carters
@cpiece("cv_tools", ["CvWood", "CvIron", "CvRope", "CvWoodDark", "CvSteel"], C1, "carter's tool chest: wooden lid with iron straps, saw, mallet, coiled rope")
def p_tools():
    m = Mesh()
    bx(m, (0, 0, 43), (91, 91, 86), 3, r=2.0, faces="xXyYz", var=0.35)
    for q in range(5): bx(m, (-40 + q * 20, 0, 93), (19.4, 100, 14), 0, r=1.6, var=0.25 + 0.15 * q)
    bx(m, (0, 0, 92), (98, 98, 10), 3, faces="Z")
    for x in (-32, 32):
        bx(m, (x, 0, 99.6), (8, 100, 0.8), 1, faces="Z")
        for sy in (-1, 1): bx(m, (x, sy * 49.6, 93), (8, 0.8, 14), 1, faces="xXy" if sy < 0 else "xXY")
    for sx in (-1, 1):
        for sy in (-1, 1): bx(m, (sx * 45, sy * 45, 43), (9, 9, 86), 1, r=1.2, faces="xXyYz")
    bx(m, (0, 0, 3), (97, 97, 6), 1, faces="xXyYz")
    def saw(f, i):
        bx(f, (0, 46.4, 78), (78, 2.0, 5), 0, faces="xXYzZ")                           # hanging rail
        blade = [(-34, 30), (16, 50), (16, 66), (-34, 40)]
        plate(f, blade, 48.2, 4)
        for k in range(7):
            x = -34 + k * 7.0; z = 30 + (x + 34) * 0.4
            plate(f, [(x, z), (x + 3.5, z - 4.6), (x + 7.0, z + 2.8)], 48.2, 4)
        ring(f, 24, 58, 6, 12, 49.4, 0, n=10); bx(f, (15, 48.8, 58), (6, 2.4, 20), 0, faces="xXYzZ", var=0.9)
        bx(f, (22, 48.4, 72), (3, 3, 10), 1, faces="xXYzZ")
    def mallet(f, i):
        bx(f, (0, 46.4, 78), (78, 2.0, 5), 0, faces="xXYzZ")
        bx(f, (-18, 48.0, 46), (8, 3.6, 52), 0, r=1.2, faces="xXYzZ", var=0.8)
        bx(f, (-18, 47.8, 68), (30, 4.4, 17), 0, r=1.5, faces="xXYzZ", var=0.2)
        for x in (-30, -6): bx(f, (x, 48.2, 68), (3, 4.2, 18), 1, faces="xXYzZ")
        line(f, (14, 74), (30, 24), 4.5, 48.0, 1); ring(f, 12, 79, 3.5, 8, 48.4, 1, n=10)    # wrench
    def rope(f, i):
        for n_, (r0, dx_, dz_) in enumerate(((19.0, 0.0, 0.0), (14.0, 1.5, -1.0), (9.5, -0.5, 0.5))):
            o = Mesh(); o.revolve([(r0 + 2.6, 0.0), (r0 + 1.8, 3.0), (r0, 4.1), (r0 - 1.8, 3.0), (r0 - 2.6, 0.0)], seg=14, mat=2, wear=0.0, var=0.3 + 0.2 * n_)
            o.C = [(c[0], 0.40 if p[2] < 1.0 else (0.75 if p[2] < 3.0 else 1.0), c[2], c[3]) for p, c in zip(o.P, o.C)]   # dark in the grooves between the strands
            o.xform(R=rot_x(-90)); o.xform(t=(dx_, 45.6 + n_ * 0.3, 44 + dz_)); f.add(o)
        disc(f, 0.5, 44.5, 7.0, 45.9, 3, n=12)
        bx(f, (0, 48.6, 66), (9, 3.0, 16), 1, faces="xXYzZ")
        line(f, (14, 30), (24, 8), 4.2, 48.0, 2)
    around(m, saw, (0,)); around(m, mallet, (180,)); around(m, rope, (90, 270))
    return m

# ------------------------------------------------------------------ rack of folded paper lanterns (2 m)
@cpiece("cv_rack", ["CvWoodDark", "CvPaper", "CvIndigo"], C2, "rack of folded paper lanterns with a faint glow (2 m)")
def p_rack():
    m = Mesh()
    bx(m, (0, 0, 100), (88, 88, 196), 2, faces="xXyY")
    for sx in (-1, 1):
        for sy in (-1, 1): bx(m, (sx * 45.5, sy * 45.5, 100), (9, 9, 200), 0, r=1.5, faces="xXyYZ")
    bx(m, (0, 0, 7), (100, 100, 14), 0, r=2.0, faces="xXyYZ")
    for z in (73, 135): bx(m, (0, 0, z), (100, 100, 6), 0)
    bx(m, (0, 0, 196), (100, 100, 8), 0, r=2.0)
    def face(f, i):
        for row, (z0, z1) in enumerate(((14, 70), (76, 132), (138, 192))):
            for q, x in enumerate((-21, 21)):
                h = 34.0 + 8.0 * ((q + row + i) % 2)
                prof = [(9.0, 0.0), (14.5, h * 0.12), (17.0, h * 0.3), (17.8, h * 0.5), (17.0, h * 0.7), (14.5, h * 0.86), (9.0, h - 1)]
                o = Mesh(); o.revolve(prof, seg=14, a0=0.0, a1=180.0, mat=1, crease=60, wear=0.0, var=hash01(i, row, q))
                o.xform(t=(x, 43.5, z0 + 3)); squashed(o, 43.5, 0.36); f.add(o)
                for zc, rc in ((z0 + 1.0, 10.5), (z0 + h + 1.5, 10.0)):                    # wooden caps, round like the lantern and closed onto it
                    o = Mesh(); o.revolve([(0.5, -0.1), (rc, 0.0), (rc, 4.0), (0.5, 4.1)], seg=14, a0=0.0, a1=180.0, mat=0, crease=40, wear=0.0, var=0.9)
                    o.xform(t=(x, 43.5, zc)); squashed(o, 43.5, 0.36); f.add(o)
                line(f, (x, z0 + h + 5), (x, z1 + 3), 1.4, 46.0, 0)
    around(m, face)
    return m

# ------------------------------------------------------------------ merchant's cabinet (2 m)
@cpiece("cv_cabinet", ["CvPlum", "CvWoodDark", "CvBrass"], C2, "merchant's cabinet of small drawers (2 m)")
def p_cabinet():
    m = Mesh()
    bx(m, (0, 0, 5), (100, 100, 10), 1, r=2.0, faces="xXyYZ")
    bx(m, (0, 0, 100), (95, 95, 182), 1, r=2.0, faces="xXyY")
    bx(m, (0, 0, 189), (98, 98, 6), 0, faces="xXyYz")
    bx(m, (0, 0, 196), (100, 100, 8), 1, r=2.0)
    def face(f, i):
        z = 13.0
        for row, h in enumerate((34, 30, 28, 25, 23, 21)):
            n = 2 if row < 2 else 3
            w = 88.0 / n
            for q in range(n):
                x = -44 + w * (q + 0.5)
                bx(f, (x, 48.2, z + h / 2), (w - 3.0, 2.6, h - 3.0), 0, faces="xXYzZ", var=hash01(i, row, q))
                bx(f, (x, 50.0, z + h / 2 + 1), (7, 1.2, 4), 2, faces="xXYzZ")
            z += h + 2.3
    around(m, face)
    return m

# ------------------------------------------------------------------ the great festival drum (100 x 200 x 200): landmark of site A
@cpiece("cv_drum", ["CvWoodDark", "CvRed", "CvSkin", "CvBrass", "WoodDark", "CvIron"], CL, "great festival barrel drum in its cradle (landmark, 1x2 m, 2 m)")
def p_drum():
    m = Mesh()
    bx(m, (0, 0, 7), (100, 200, 14), 0, r=2.0, faces="xXyYZ")                         # plinth
    bx(m, (0, 0, 193), (100, 200, 14), 0, r=2.0)                                      # lintel, flat top
    for sy in (-1, 1): bx(m, (0, sy * 95, 100), (100, 10, 172), 0, faces="xXyY", var=0.7)   # end walls of the cradle
    bx(m, (0, 0, 100), (36, 184, 174), 4, faces="xX")                                 # dark back panel behind the barrel
    zc = 100.5
    prof = [(71.0, -46.5), (78.0, -36.0), (83.5, -20.0), (85.5, 0.0), (83.5, 20.0), (78.0, 36.0), (71.0, 46.5)]
    def lay(o):                                                                      # lathe axis Z -> world X
        o.xform(R=rot_y(90)); o.xform(t=(0, 0, zc)); m.add(o)
    for k in range(16):                                                              # staves
        o = Mesh(); d = 0.0 if k % 2 == 0 else -1.0
        o.revolve([(r + d, z) for r, z in prof], seg=3, a0=k * 22.5 + 0.6, a1=(k + 1) * 22.5 - 0.6, mat=1, crease=60, wear=0.0, var=0.15 if k % 2 else 0.85); lay(o)
    o = Mesh(); o.revolve([(68.0, -44.0), (80.0, 0.0), (68.0, 44.0)], seg=48, mat=4, wear=0.0); lay(o)    # closes the grooves between staves
    for x0 in (-27.0, 27.0):                                                         # two iron hoops
        o = Mesh(); o.revolve([(80.5, x0 - 4), (85.6, x0 - 3), (85.6, x0 + 3), (80.5, x0 + 4)], seg=48, mat=4, wear=0.0); lay(o)
    for sx in (-1, 1):                                                               # rims of the skins
        o = Mesh(); o.revolve([(68.0, sx * 45.0), (74.5, sx * 45.5), (73.0, sx * 49.0), (66.0, sx * 49.2)][::sx], seg=48, mat=1, wear=0.0, var=0.5); lay(o)
    def head(f, i):
        disc(f, 0, zc, 68, 48.0, 2, n=48)
        for k in range(12):
            a = 2 * math.pi * k / 12
            disc(f, math.cos(a) * 62.5, zc + math.sin(a) * 62.5, 3.4, 48.6, 3, n=6)
        ring(f, 0, zc, 29, 32.5, 48.4, 1, n=36)
        for k in range(3):                                                           # three swirling commas
            a0 = 2 * math.pi * k / 3 + 0.5
            outer = [(math.cos(a0 + t * 1.9) * 25, zc + math.sin(a0 + t * 1.9) * 25) for t in (0.0, 0.25, 0.5, 0.75, 1.0)]
            inner = [(math.cos(a0 + t * 1.9) * (25 - 17 * (1 - t)), zc + math.sin(a0 + t * 1.9) * (25 - 17 * (1 - t))) for t in (0.75, 0.5, 0.25, 0.0)]
            plate(f, outer + inner, 48.6, 1)
        disc(f, 0, zc, 6, 48.9, 3, n=8)
    around(m, head, (90, 270))
    def chocks(f, i):                                                                # cradle board with a round opening, clear of the rim
        for sx in (-1, 1):
            for sz in (-1, 1):
                arc = [(sx * 78.0 * math.cos(math.radians(d)), zc + sz * 78.0 * math.sin(math.radians(d))) for d in range(90, -1, -10)]
                plate(f, [(sx * 92, zc + sz * 86.5), (0.0, zc + sz * 86.5)] + arc + [(sx * 92, zc)], 49.4, 0, var=0.35)
    around(m, chocks, (90, 270))
    def end(f, i):
        for z in (30, 160):                                                          # oak battens with brass studs
            bx(f, (0, 100.3, z + 5), (90, 1.2, 10), 0, faces="xXYzZ", var=0.25)
            for x in (-38, -19, 0, 19, 38): disc(f, x, z + 5, 2.2, 101.1, 3, n=8)
        disc(f, 0, zc, 27, 100.2, 3, n=20); disc(f, 0, zc, 23.5, 100.35, 2, n=20)     # small painted drum head
        ring(f, 0, zc, 15, 17.5, 100.5, 1, n=20)
        for k in range(3):
            a0 = 2 * math.pi * k / 3 + 0.5
            outer = [(math.cos(a0 + t * 1.9) * 13, zc + math.sin(a0 + t * 1.9) * 13) for t in (0.0, 0.25, 0.5, 0.75, 1.0)]
            inner = [(math.cos(a0 + t * 1.9) * (13 - 9 * (1 - t)), zc + math.sin(a0 + t * 1.9) * (13 - 9 * (1 - t))) for t in (0.75, 0.5, 0.25, 0.0)]
            plate(f, outer + inner, 100.65, 1)
        for k in range(10):
            a = 2 * math.pi * k / 10
            disc(f, math.cos(a) * 20.5, zc + math.sin(a) * 20.5, 1.5, 100.6, 3, n=6)
    around(m, end, (0, 180))
    return m

# ------------------------------------------------------------------ festival float (100 x 200 x 200): second landmark of site A
@cpiece("cv_float", ["CvTeal", "CvWoodDark", "CvRed", "CvBrass"], CL, "festival float on wheels with a red roof (landmark, 1x2 m, 2 m)")
def p_float():
    m = Mesh()
    bx(m, (0, 0, 18), (84, 184, 36), 1, faces="xXyY")
    bx(m, (0, 0, 46), (99, 199, 24), 1, r=2.5)
    bx(m, (0, 0, 100), (95, 195, 84), 0, r=2.0, faces="xXyY")
    bx(m, (0, 0, 146), (100, 200, 8), 3, r=1.5)
    bx(m, (0, 0, 169), (90, 190, 38), 2, faces="xXyY")
    bx(m, (0, 0, 190), (100, 200, 8), 2, r=2.0)
    bx(m, (0, 0, 197), (100, 200, 6), 1, r=1.5)
    for sx in (-1, 1):
        for sy in (-1, 1): bx(m, (sx * 45.5, sy * 95.5, 122), (9, 9, 136), 1, r=1.5, faces="xXyY")
    def side(f, i):
        y = 47.8
        for x in (-62, 62):                                  # wheels
            ring(f, x, 31, 23, 31, 48.6, 1, n=16)
            disc(f, x, 31, 23, 48.0, 2, n=16)
            for a in range(0, 180, 45):
                c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
                line(f, (x - c * 24, 31 - s * 24), (x + c * 24, 31 + s * 24), 4.5, 49.0 + a * 0.001, 3)
            disc(f, x, 31, 7, 49.6, 3, n=10)
        for x in (-32, 32): bx(f, (x, 48.6, 100), (5, 2.0, 82), 3, faces="xXY")
        for x in (-62, 0, 62):
            disc(f, x, 102, 22 if x == 0 else 19, y, 3); disc(f, x, 102, 17 if x == 0 else 14, y + 0.3, 2)
            disc(f, x, 102, 8, y + 0.6, 3, n=10)
        for k in range(12):                                  # tassels of the roof
            x = -82.5 + k * 15
            plate(f, [(x - 5, 186), (x + 5, 186), (x + 3, 168), (x, 160), (x - 3, 168)], 46.0, 3)
    around(m, side, (90, 270))
    def end(f, i):
        ring(f, 0, 102, 24, 30, 97.8, 3); disc(f, 0, 102, 24, 97.7, 2)
        plate(f, [(-9, 88), (9, 88), (14, 102), (9, 116), (-9, 116), (-14, 102)], 98.1, 3)
        for k in range(6):
            x = -37.5 + k * 15
            plate(f, [(x - 5, 186), (x + 5, 186), (x + 3, 168), (x, 160), (x - 3, 168)], 95.6, 3)
    around(m, end, (0, 180))
    return m

# ------------------------------------------------------------------ harbour cargo with the anchor (100 x 200 x 200): landmark of site B
def anchor(f, y, mat):
    ring(f, 0, 158, 9, 17, y, mat, n=16)
    plate(f, [(-6, 46), (6, 46), (6, 143), (-6, 143)], y + 0.02, mat)
    plate(f, [(-34, 120), (34, 120), (34, 131), (-34, 131)], y + 0.04, mat)
    ring(f, 0, 90, 48, 60, y + 0.06, mat, n=18, a0=196, a1=344)
    for s in (-1, 1):
        plate(f, [(s * 62, 92), (s * 68, 62), (s * 40, 72)], y + 0.08, mat)
    plate(f, [(-10, 38), (0, 26), (10, 38), (0, 48)], y + 0.1, mat)

@cpiece("cv_anchor", ["CvTeal", "CvSkin", "CvWoodDark", "CvRope"], CL, "harbour cargo case with a painted anchor and rope net (landmark, 1x2 m, 2 m)")
def p_anchor():
    m = Mesh()
    bx(m, (0, 0, 100), (95, 195, 199), 0, r=2.0)
    for z in (6, 195): bx(m, (0, 0, z), (100, 200, 11 if z < 100 else 10), 2, r=2.0)
    for sx in (-1, 1):
        for sy in (-1, 1): bx(m, (sx * 45, sy * 95, 100), (10, 10, 190), 2, r=1.5, faces="xXyY")
    def side(f, i):
        anchor(f, 48.0, 1)
        for x in (-80, 80):
            bx(f, (x, 48.4, 100), (7, 2.0, 182), 3, faces="xXY")
    around(m, side, (90, 270))
    def end(f, i):
        for k in range(-3, 4):
            c = k * 40.0
            for d in (1, -1):
                # rope net: diagonals clipped to the face
                pts = []
                for t in (0.0, 1.0):
                    z = 12 + 178 * t; x = c + d * (z - 100) * 0.55
                    pts.append((x, z))
                (x0, z0), (x1, z1) = pts
                lo, hi = 0.0, 1.0
                for bound, sign in ((-40, 1), (40, -1)):
                    v0, v1 = (x0 - bound) * sign, (x1 - bound) * sign
                    if v0 < 0 and v1 < 0: hi = -1; break
                    if v0 < 0: lo = max(lo, v0 / (v0 - v1))
                    if v1 < 0: hi = min(hi, v0 / (v0 - v1))
                if hi - lo < 0.05: continue
                line(f, (x0 + (x1 - x0) * lo, z0 + (z1 - z0) * lo), (x0 + (x1 - x0) * hi, z0 + (z1 - z0) * hi), 3.0, 98.0 + (0.3 if d > 0 else 0.0), 3)
    around(m, end, (0, 180))
    return m

# ------------------------------------------------------------------ plant of a planter box (origin on the soil; the box rim is 12 above it, 38 inside, 50 outside)
def p_plant():
    """hosta-like rosette: broad, bowed blades with a fold along the midrib and a wavy rim; three rings and short upright leaves in the heart. Material M_KitLeaf (make_air_materials.py):
    vertex colour R = towards the tip, G = shade, B = random per leaf; UV across / along. Stays inside the old outline (r 63, 19 high): it must never hide a head."""
    m = Mesh(); NV = 7
    def curve(path, t):                                                              # Catmull-Rom through the control points
        n = len(path) - 1; f = min(t * n, n - 1e-6); i = int(f); u = f - i
        p = [path[max(i - 1, 0)], path[i], path[i + 1], path[min(i + 2, n)]]
        return [0.5 * (2 * p[1][k] + (p[2][k] - p[0][k]) * u + (2 * p[0][k] - 5 * p[1][k] + 4 * p[2][k] - p[3][k]) * u * u + (3 * p[1][k] - p[0][k] - 3 * p[2][k] + p[3][k]) * u ** 3) for k in (0, 1)]
    def leaf(a, path, wid, shade, rnd, tilt):
        ca, sa = math.cos(a), math.sin(a); G = []
        for i in range(NV + 1):
            t = i / NV; r, z = curve(path, t)
            w = wid * 0.5 * max(math.sin(math.pi * min(1.0, 0.06 + 0.94 * t) ** 0.72), 0.0) ** 0.75 if i < NV else 0.15
            w = max(w, 1.0 if i < NV else 0.15); row = []
            for j in range(5):
                x = (j - 2) / 2.0; fold = 0.20 * w * abs(x) ** 1.3 * (1.0 - 0.5 * t); wave = 0.9 * abs(x) ** 2 * math.sin(t * 9.0 + rnd * 20.0 + (1.7 if x > 0 else 0.0))
                zz = min(z + fold + wave + tilt * x * w * 0.25, 18.6)
                row.append((ca * r - sa * x * w, sa * r + ca * x * w, zz))
            G.append(row)
        ids = []
        for i in range(NV + 1):
            row = []
            for j in range(5):
                du = sub(G[i][min(j + 1, 4)], G[i][max(j - 1, 0)]); dv = sub(G[min(i + 1, NV)][j], G[max(i - 1, 0)][j]); nn = cross(dv, du)
                if length(nn) < 1e-6: nn = (0, 0, 1)
                nn = norm(nn)
                if nn[2] < 0: nn = mul(nn, -1)
                t = i / NV
                row.append(m.v(G[i][j], norm(add(nn, (ca * 0.15, sa * 0.15, 0.1))), (j / 4.0, t), (t, shade * (0.55 + 0.45 * min(1.0, t * 1.8)), rnd, 1.0)))
            ids.append(row)
        for i in range(NV):
            for j in range(4): m.quad(ids[i][j], ids[i][j + 1], ids[i + 1][j + 1], ids[i + 1][j], 0)
    for ring_, (n, a0, path, wid, sh) in enumerate(((10, 0.0, ((6, 1), (22, 11), (42, 14.5), (58, 4)), 27.0, 0.80),
                                                    (9, 0.33, ((5, 1), (16, 13), (32, 17), (46, 11)), 24.0, 0.92),
                                                    (7, 0.10, ((3, 1), (9, 13), (18, 17.5), (30, 15)), 19.0, 1.0),
                                                    (5, 0.50, ((1, 2), (4, 11), (8, 16), (13, 18)), 11.0, 1.0))):
        for i in range(n):
            h = hash01(i, ring_, 7); k = 0.94 + 0.12 * h
            leaf(2 * math.pi * (i + 0.35 * (hash01(i, ring_, 3) - 0.5)) / n + a0, [(r * k, z * (1.04 - 0.16 * hash01(i, ring_, 5))) for r, z in path], wid * (0.85 + 0.3 * hash01(i, ring_, 9)), sh, h, hash01(i, ring_, 11) - 0.5)
    return m
PIECES.append(dict(name="cv_plant", group="cover", tags=["prop"], slots=["CvLeaf"], coll=[(0, 0, 12, 30, 30, 12)], fn=p_plant, lods=(1.0, 0.6, 0.35), note="broad-leaved plant of a planter box")); COVER.append("cv_plant")

# ------------------------------------------------------------------ box of a planter (stands on the stone base, 52 above the floor) and pallet under the barrels: real size, so the wood pattern is not squeezed
def p_planter():
    m = Mesh()
    bx(m, (0, 0, 20), (96, 96, 40), 0, faces="xXyY", var=0.5)
    for sy in (-1, 1):
        bx(m, (0, sy * 42.5, 43), (99, 13, 6), 1, r=0.0, var=0.4)      # square ends: rounded ones left an open joint at the corner
        bx(m, (sy * 43.0, 0, 43), (13, 72.0, 6), 1, r=0.0, faces="xXzZ", var=0.6)
    bx(m, (0, 0, 30), (84, 84, 8), 2, faces="Z")
    return m
PIECES.append(dict(name="cv_planter", group="cover", tags=["prop"], slots=["WoodDark", "CvSlat", "Soil"], coll=[(0, 0, 23, 48, 48, 23)], fn=p_planter, lods=(1.0, 1.0, 1.0), note="wooden box of a planter with a rim and soil")); COVER.append("cv_planter")

def p_pallet():
    m = Mesh()
    bx(m, (0, 0, 20), (100, 100, 40), 0, faces="xXyY", var=0.5)
    bx(m, (0, 0, 41), (104, 104, 4), 1, r=0.6, var=0.5)
    return m
PIECES.append(dict(name="cv_pallet", group="cover", tags=["prop"], slots=["WoodDark", "WoodH"], coll=[(0, 0, 21.5, 50, 50, 21.5)], fn=p_pallet, lods=(1.0, 1.0, 1.0), note="platform under four barrels")); COVER.append("cv_pallet")

# ------------------------------------------------------------------ run
def emit_cover(rows):
    L = ["// generated by Scripts/make_cover_kit.py - do not edit. Same row format as OPKitTable_arch.inc"]
    for r in rows:
        tags = "|".join("EOPKitTag::" + t.capitalize() for t in r["tags"])
        slots = ", ".join('TEXT("%s")' % s for s in r["slots"])
        coll = ", ".join("FBox(FVector(%.1f,%.1f,%.1f),FVector(%.1f,%.1f,%.1f))" % (c[0] - c[3], c[1] - c[4], c[2] - c[5], c[0] + c[3], c[1] + c[4], c[2] + c[5]) for c in r["coll"])
        L.append('{ TEXT("%s"), TEXT("/Game/Kit/Meshes/SM_%s.SM_%s"), FVector(%.1f,%.1f,%.1f), FVector(%.1f,%.1f,%.1f), (uint32)(%s), { %s }, { %s }, %d, TEXT("%s") },' % (
            r["name"], r["name"], r["name"], *r["bmin"], *r["bmax"], tags, slots, coll, r["tris"][0], r["note"].replace('"', "'")))
    open(os.path.join(ROOT, "Source", "Overprint", "OPKitTable_cover.inc"), "w", encoding="utf-8").write("\n".join(L) + "\n")

only = os.environ.get("CV_ONLY")
rows = run(set(only.split(",")) if only else set(COVER))
if not only: emit_cover(rows)
print("OK: cover pieces " + str(len(rows)))
