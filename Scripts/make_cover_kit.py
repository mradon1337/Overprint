# make_cover_kit.py - cover pieces of the Lantern Night town (names cv_*). Own table: Source/Overprint/OPKitTable_cover.inc.
# Run: bash Scripts/kitrun_py.sh Scripts/make_cover_materials.py ; bash Scripts/kitrun_py.sh Scripts/make_cover_kit.py
# Every piece fills its collision box: footprint 100x100 (or 100x200, long axis Y), height exactly 100 or 200, flat top, solid core
# (nothing recessed deeper than about 6 cm, so nobody is seen through it). Origin = bottom centre. Units cm.
import os, sys, math
os.environ["KIT_ONLY"] = "__none__"
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
exec(compile(open(os.path.join(HERE, "make_kit.py"), encoding="utf-8").read(), "make_kit.py", "exec"), globals())
from cover_lib import *
COVER = []
ROUGH = set()   # pieces without baked shade

def cpiece(name, slots, coll, note=""):
    def deco(fn):
        PIECES.append(dict(name=name, group="cover", tags=["cover", "prop"], slots=slots, coll=[coll], fn=(lambda: bake_ao(fn())), lods=(1.0, 0.5, 0.2), note=note)); COVER.append(name); return fn
    return deco

C1 = (0, 0, 50, 50, 50, 50)
C2 = (0, 0, 100, 50, 50, 100)
CL = (0, 0, 100, 50, 100, 100)

def bx(m, c, size, mat, r=0.0, faces="xXyYzZ", var=0.5):
    m.box(c, size, r=r, seg=1, mat=mat, faces=faces, var=var)

def prism(m, pts, z0, z1, mat, var=0.4):
    """upright solid core with a lid: pts (x, y) in order round the outline"""
    pts = [(p[0], p[1]) for p in pts]
    if area2(pts) < 0: pts.reverse()
    n = len(pts)
    for i in range(n):
        a, b = pts[i], pts[(i + 1) % n]; l = math.hypot(b[0] - a[0], b[1] - a[1]) or 1.0; nn = ((b[1] - a[1]) / l, -(b[0] - a[0]) / l, 0)
        q = [m.v((p[0], p[1], z), nn, (p[0] * 0.01, z * 0.01), (1.0, 0.7, var, 1.0)) for p, z in ((a, z0), (b, z0), (b, z1), (a, z1))]; m.quad(q[0], q[1], q[2], q[3], mat)
    ids = [m.v((p[0], p[1], z1), (0, 0, 1), (p[0] * 0.01, p[1] * 0.01), (1.0, 0.8, var, 1.0)) for p in pts]
    for a, b, c in ear_clip(pts): m.tri(ids[a], ids[b], ids[c], mat)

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
@cpiece("cv_chest", ["CvRed", "CvBrass", "CvWoodDark"], C1, "lantern maker's chest: red lacquer panels in a frame, brass corners, lock and handles")
def p_chest():
    m = Mesh()
    bx(m, (0, 0, 46), (90, 90, 88), 2, faces="xXyY")
    for sx in (-1, 1):
        for sy in (-1, 1):
            timber(m, (sx * 42, sy * 42, 5), (16, 16, 10), 2, 1, r=2.6, faces="xXyYz")                        # bun feet
            post(m, sx * 44, sy * 44, 9, 83, 9.5, 9.5, 0, 2, r=2.4, faces="xXyY")
    def face(f, i):
        slab(f, 0, 12.5, 82, 9, 44, 48.8, 0, 3 + i, ch=1.4, wood=False); slab(f, 0, 79, 82, 8, 44, 48.8, 0, 4 + i, ch=1.4, wood=False)
        for s in (-1, 1): slab(f, s * 21.5, 46, 57, 36, 44, 46.4, 0, 5 + s, ang=90, ch=2.6, wood=False, crown=0.10)          # two raised panels
        slab(f, 0, 46, 58, 7, 44, 48.2, 0, 6, ang=90, ch=1.2, wood=False)
        for s in (-1, 1):                                                                                     # brass corner plates with a cut-out edge, nailed
            for z, d in ((9.5, 1), (82.0, -1)):
                relief(f, [(s * x, z + d * h) for x, h in [(48.6, 0), (31.6, 0)] + arc(31.6, 6, 5.0, -90, 90, 8)[1:] + arc(45.0, 19, 5.0, 180, 90, 5) + [(48.6, 24.0)]], 48.6, 0.9, 1, bev=0.5)
                for x, zz in ((35, 2.8), (45.5, 3.0), (45.5, 14.0)): stud(f, s * x, z + d * zz, 49.4, 1.3, 0.8, 1)
        if i % 2 == 0:                                                                                        # hasp and lock plate
            relief(f, circ(0, 66, 9.5, 28), 48.2, 1.3, 1); ribbon(f, circ(0, 66, 6.6, 24), 1.3, 49.4, 0.5, 1, closed=True)
            relief(f, arc(0, 67.2, 1.9, -50, 230, 10) + [(-2.0, 61.5), (2.0, 61.5)], 49.5, 0.25, 2, bev=0.1)
        else:                                                                                                 # drop handles
            for s in (-1, 1): relief(f, circ(s * 9, 60, 4.0, 16), 48.2, 0.9, 1); stud(f, s * 9, 60, 49.0, 1.9, 1.3, 1)
            rope(f, [(-9 + 18 * t, 50.0, 59.5 - 11 * math.sin(math.pi * t) ** 0.7) for t in [k / 14.0 for k in range(15)]], 1.0, 1)
    around(m, face)
    timber(m, (0, 0, 85.2), (96, 96, 3.0), 2, 7, r=1.0, faces="xXyY")
    bx(m, (0, 0, 93.3), (100, 100, 13.4), 0, r=4.2)
    for s in (-1, 1): bx(m, (s * 26, 0, 93.4), (6.5, 100.6, 13.2), 1, r=4.3)                                  # brass bands over the lid
    for sx in (-1, 1):
        for sy in (-1, 1): bx(m, (sx * 44.6, sy * 44.6, 93.4), (11.4, 11.4, 13.2), 1, r=4.0)
    return m

# ------------------------------------------------------------------ tea chest with painted labels
@cpiece("cv_tea", ["CvWood", "CvIron", "CvSkin", "CvTeal"], C1, "tea chest: planks, nailed metal edges, painted label boards")
def p_tea():
    m = Mesh()
    bx(m, (0, 0, 48), (91, 91, 94), 0, faces="xXyY", var=0.2)
    def face(f, i):
        z = 1.0
        for k, w in enumerate((16.5, 20.0, 18.5, 21.0, 20.0)):
            slab(f, 0, z + w / 2, 95.5, w - 0.7, 44, 47.0 + 0.9 * hash01(k, i, 2), 0, k * 7 + i, ch=1.1, n=4, crown=0.05); z += w
        for s in (-1, 1): slab(f, s * 45.6, 50, 97, 8.4, 44, 49.6, 1, 3, ang=90, ch=0.8, wood=False)
        slab(f, 0, 4.2, 83, 8.0, 44, 49.4, 1, 5, ch=0.8, wood=False)
        for k in range(7):
            stud(f, -36 + 12 * k, 4.2, 49.3, 1.2, 0.7, 1)
            for s in (-1, 1): stud(f, s * 45.6, 8 + 14 * k, 49.5, 1.2, 0.7, 1)
        lab = fillet([(-29, 22), (29, 22), (29, 80), (-29, 80)], 6.0, 5)                                       # label board with cut corners and a painted frame
        relief(f, lab, 47.6, 1.0, 2, bev=0.6)
        ribbon(f, fillet([(-25.5, 25.5), (25.5, 25.5), (25.5, 76.5), (-25.5, 76.5)], 4.5, 6), 1.7, 48.65, 0.3, 3, closed=True)
        if i % 2 == 0:                                                                                        # a lantern
            for k in range(5):
                t0, t1 = -1 + 0.4 * k + 0.035, -1 + 0.4 * (k + 1) - 0.035
                r = lambda t: 14.0 * math.sqrt(max(0.0, 1 - (t * 0.80) ** 2))
                relief(f, [(-r(t0), 51 + 14.5 * t0)] + [(-r(t0 + (t1 - t0) * q / 3.0), 51 + 14.5 * (t0 + (t1 - t0) * q / 3.0)) for q in (1, 2)] + [(-r(t1), 51 + 14.5 * t1), (r(t1), 51 + 14.5 * t1)] + [(r(t0 + (t1 - t0) * q / 3.0), 51 + 14.5 * (t0 + (t1 - t0) * q / 3.0)) for q in (2, 1)] + [(r(t0), 51 + 14.5 * t0)], 48.65, 0.35, 3, bev=0.3)
            for z_ in (68.4, 33.6): relief(f, fillet([(-7.5, z_ - 1.7), (7.5, z_ - 1.7), (7.5, z_ + 1.7), (-7.5, z_ + 1.7)], 1.0, 3), 48.65, 0.4, 3, bev=0.3)
        else:                                                                                                 # three tea leaves over waves
            for x, a in ((-11.5, 42), (0, 0), (11.5, -42)):
                ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a))
                for s in (-1, 1):
                    half = [(s * 0.5, -12.0)] + [(s * (0.5 + 5.6 * math.sin(math.pi * q / 8.0) ** 0.8), -12 + 25.0 * q / 8.0) for q in range(1, 8)] + [(s * 0.5, 13.0)]
                    relief(f, [(x + ca * u - sa * v, 59 + sa * u + ca * v - abs(x) * 0.25) for u, v in half], 48.65, 0.35, 3, bev=0.3)
            for r_ in range(2): ribbon(f, [(-21 + 42.0 * q / 28, 37.5 - r_ * 6 + 1.8 * math.sin(q / 28.0 * 6 * math.pi + r_ * 1.5)) for q in range(29)], 1.8, 48.65, 0.3, 3)
    around(m, face)
    for k in range(5): timber(m, (-39 + k * 19.5, 0, 97.6), (19.0, 98.6, 4.6), 0, 40 + k, r=1.0, faces="xXyYZ", n=3)
    for s in (-1, 1): timber(m, (0, s * 45.4, 98.4), (99.6, 8.6, 3.2), 1, 3, r=0.7, faces="xXyYZ", var=0.5)
    return m

# ------------------------------------------------------------------ stacked woven baskets
def rsquare(half, rad, z, n=3):
    pts = []
    for cx, cy, a0 in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)):
        for i in range(n):
            a = math.radians(a0 + 90.0 * i / (n - 1))
            pts.append((cx * (half - rad) + math.cos(a) * rad, cy * (half - rad) + math.sin(a) * rad, z))
    return pts

@cpiece("cv_baskets", ["CvBasket", "CvWoodDark", "WoodDark"], C1, "two woven baskets with bound rims")
def p_baskets():
    m = Mesh(); N = 44; H = 6
    base = rsquare(47.2, 15.0, 0, 7)                                                                          # outline of a basket, walked at equal steps
    seg = [math.hypot(base[(i + 1) % len(base)][0] - base[i][0], base[(i + 1) % len(base)][1] - base[i][1]) for i in range(len(base))]; tot = sum(seg)
    def at(s):
        s = s % tot
        for i, l in enumerate(seg):
            if s <= l:
                a, b = base[i], base[(i + 1) % len(base)]; t = s / l; return (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, (b[1] - a[1]) / l, -(b[0] - a[0]) / l)
            s -= l
        return base[0] + (0,)
    for k, z0 in enumerate((0, 50)):
        prism(m, rsquare(44.6, 13.0, 0, 5), z0 + 0.2, z0 + 49.9, 2)
        for row in range(H):                                                                                  # flat withies going over and under the stakes
            za = z0 + 0.8 + row * 7.0; rows = []
            for j in range(N):
                x, y, nx, ny = at(tot * j / N); o = 1.5 if (j + row) % 2 == 0 else -2.0; bel = 1.4 * math.sin(math.pi * (row + 0.5) / H); r_ = []
                for dz, d, nz, g in ((0.0, -1.2, -0.8, 0.35), (1.8, 0.2, -0.3, 0.9), (4.9, 0.2, 0.3, 1.0), (6.7, -1.2, 0.8, 0.5)):
                    r_.append(m.v((x + nx * (o + d + bel), y + ny * (o + d + bel), za + dz), (nx, ny, nz), (0, 0), (1.0, g * (1.0 if o > 0 else 0.62), 0.3 + 0.4 * ((row + k) % 2), 1.0)))
                rows.append(r_)
            for j in range(N):
                a, b = rows[j], rows[(j + 1) % N]
                for q in range(3): m.quad(a[q], a[q + 1], b[q + 1], b[q], 0)
        for j in range(0, N, 1):                                                                              # stakes, seen where a withy passes behind
            x, y, nx, ny = at(tot * j / N); tx, ty = -ny, nx
            for row in range(H):
                if (j + row) % 2 == 0: continue
                za = z0 + row * 7.0; ids = [m.v((x + nx * dn + tx * s, y + ny * dn + ty * s, za + dz), (nx + tx * s * 0.25, ny + ty * s * 0.25, 0), (0, 0), (1.0, 0.8, 0.8, 1.0)) for s, dn, dz in ((-1.7, -0.6, -0.6), (0, 0.8, -0.6), (1.7, -0.6, -0.6), (1.7, -0.6, 8.2), (0, 0.8, 8.2), (-1.7, -0.6, 8.2))]
                m.quad(ids[0], ids[1], ids[4], ids[5], 1); m.quad(ids[1], ids[2], ids[3], ids[4], 1)
        ringp = [(p[0], p[1], z0 + 45.6) for p in rsquare(46.6, 14.0, 0, 6)]
        rope(m, ringp, 3.9, 0, var=0.15, seg=8, closed=True, up=(0, 0, 1))
        for j in range(28):                                                                                   # binding round the rim
            x, y, nx, ny = at(tot * (j + 0.5) / 28); tx, ty = -ny, nx; c_ = (x - nx * 0.6, y - ny * 0.6, z0 + 45.6)
            rr = [(math.cos(a) * 4.5, math.sin(a) * 4.5) for a in [math.pi * (-0.55 + 1.35 * q / 6.0) for q in range(7)]]
            L_ = [[m.v((c_[0] + nx * a + tx * (s + b * 0.35), c_[1] + ny * a + ty * (s + b * 0.35), c_[2] + b), (nx * a, ny * a, b), (0, 0), (1.0, 1.0, 0.9, 1.0)) for a, b in rr] for s in (-1.3, 1.3)]
            for q in range(6): m.quad(L_[0][q], L_[0][q + 1], L_[1][q + 1], L_[1][q], 1)
        if k:
            for q in range(4):                                                                                # lid of woven strips
                for s in (-1, 1): timber(m, (s * (q * 11.6 + 5.6), 0, 98.8), (11.0, 84 - q * 3, 2.4), 0, q, r=0.8, faces="xXyYZ")
    for i, c in enumerate(m.C): m.C[i] = (c[0], c[1], c[2], 1.0)
    return m

# ------------------------------------------------------------------ fish crates
def fish_shape(cx, cz, s, d):
    p = spline([(-21, 0), (-15, 6), (-4, 9.2), (7, 7), (14, 2.6), (22, 9.5), (19.5, 0), (22, -9.5), (14, -2.6), (7, -7), (-4, -9.2), (-15, -6)], 5, closed=True)
    return [(cx + d * a * s, cz + b * s) for a, b in p]

@cpiece("cv_fish", ["CvSlat", "CvWoodDark", "CvTeal", "CvSkin"], C1, "three slatted fish crates with a painted fish board")
def p_fish():
    m = Mesh()
    bx(m, (0, 0, 49), (89, 89, 97), 1, faces="xXyY")
    for k in range(3):
        z0 = k * 33.4
        def face(f, i, z0=z0, k=k):
            for j, z in enumerate((5.6, 16.6, 27.2)):
                slab(f, 0, z0 + z, 97.5, 9.4 - 0.5 * hash01(k, j, i), 43, 47.3 + 1.3 * hash01(k, j, i, 4), 0, k * 9 + j * 3 + i, ang=1.4 * (hash01(i, j, k, 8) - 0.5), ch=1.0, ragged=1.2, n=3)
                for s in (-1, 1): stud(f, s * 40.5, z0 + z + 1.5, 48.2, 0.9, 0.6, 2 if False else 1, seg=6)
        around(m, face)
    for sx in (-1, 1):
        for sy in (-1, 1): post(m, sx * 45.6, sy * 45.6, 0, 100, 8.4, 8.4, 1, 3, r=1.6, n=4)
    def sign(f, i):
        d = 1 if i == 0 else -1
        relief(f, fillet([(-33, 34), (33, 34), (33, 68), (-33, 68)], 5.0, 5), 48.0, 1.5, 3, bev=0.8)
        ribbon(f, fillet([(-30, 37), (30, 37), (30, 65), (-30, 65)], 3.5, 5), 1.4, 49.5, 0.25, 2, closed=True)
        relief(f, fish_shape(-1 * d, 51.5, 1.02, d), 49.5, 0.6, 2, bev=0.7)
        ribbon(f, arc(-16 * d, 51.5, 9.0, -48 if d > 0 else 132, 48 if d > 0 else 228, 10), 1.0, 50.05, 0.2, 3)
        for q in range(2): ribbon(f, arc((-4 + q * 7) * d, 51.5, 5.2 - q, -65 if d > 0 else 115, 65 if d > 0 else 245, 8), 0.9, 50.05, 0.2, 3)
        relief(f, circ(-15.5 * d, 54.2, 1.7, 12), 50.05, 0.3, 3, bev=0.2)
        for s in (-1, 1): stud(f, s * 28, 51.5, 49.4, 1.3, 0.8, 1)
    around(m, sign, (0, 180))
    def grip(f, i): rope(f, [(-15 + 30 * t, 48.6 + 1.0 * math.sin(math.pi * t), 88 - 13 * math.sin(math.pi * t) ** 0.8) for t in [k / 14.0 for k in range(15)]], 1.4, 3, up=(0, 1, 0)); [stud(f, s * 15, 88, 48.0, 2.4, 1.6, 1) for s in (-1, 1)]
    around(m, grip, (90, 270))
    bx(m, (0, 0, 97), (92, 92, 2), 1, faces="Z")
    for q in range(6): timber(m, (-40.5 + q * 16.2, 0, 98.6), (15.0 - hash01(q, 5), 99.4 - 1.6 * hash01(q, 6), 2.8), 0, 60 + q, r=0.8, faces="xXyYZ", n=2)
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
def cart_wheel(f, x, zc, R, y, wood, iron, spokes=10, seg=36, depth=6.0):
    """spoked wheel on a face: iron tyre, felloe with joints, turned spokes, nave with an iron cap"""
    lathe_y(f, [(R - 1.8, 0.0), (R, 0.4), (R, depth + 0.6), (R - 0.6, depth + 1.0), (R - 1.8, depth + 1.0)], x, y, zc, seg, iron, wear=0.7)
    for k in range(6):
        lathe_y(f, [(R - 1.6, depth - 0.8), (R - 2.4, depth), (R - 6.8, depth), (R - 7.6, depth - 0.8), (R - 7.6, 0.0)], x, y, zc, seg // 6, wood, var=hash01(k, 3), wear=0.9, a0=k * 60 + 0.8, a1=k * 60 + 59.2)
    for a in range(spokes):
        t = 360.0 * a / spokes + 9; c, s = math.cos(math.radians(t)), math.sin(math.radians(t)); r0, r1 = R * 0.17, R - 6.5
        slab(f, x + c * (r0 + r1) / 2, zc + s * (r0 + r1) / 2, r1 - r0, 4.2, y + 1.0, y + depth - 1.0, wood, a, ang=t, ch=1.2, ends=False, n=1)
    lathe_y(f, [(R * 0.24, 0.0), (R * 0.24, depth), (R * 0.21, depth + 1.0), (R * 0.15, depth + 1.2)], x, y, zc, 18, wood, wear=0.6, var=0.8)
    lathe_y(f, [(R * 0.155, depth), (R * 0.155, depth + 1.6), (R * 0.11, depth + 2.2), (0.1, depth + 2.4)], x, y, zc, 14, iron, wear=0.6)

@cpiece("cv_cart", ["CvWood", "CvOchre", "WoodDark", "CvIron", "CvRope", "CvIndigo"], C1, "covered handcart: two spoked wheels, lashed canvas cover, folded shafts")
def p_cart():
    m = Mesh()
    bx(m, (0, 0, 31), (89, 81, 62), 2, faces="xXyY")
    for q in range(6): timber(m, (0, -40.4 + q * 16.2, 57), (98.6 - 1.4 * hash01(q, 3), 15.4, 7), 0, q, r=1.0, faces="xXyYZ", n=3)
    bx(m, (0, 0, 77), (90, 90, 28), 1, faces="xXyY")
    crown = lambda x: 100.0 - 8.0 * (abs(x) / 50.0) ** 3
    nt = 20
    for k in range(nt):
        rows = []
        for q in range(5):
            y = 49.4 - 98.8 * q / 4; row = []
            for j in (k, k + 1):
                x = -50 + 100.0 * j / nt; sag = 0.7 * math.sin(j * 1.9 + q) * (1 if 0 < q < 4 else 0); g = 0.92 + 0.08 * math.sin(j * 1.9 + q)
                row.append(m.v((x, y, crown(x) - 0.7 + sag * 0.9 if 0 < q < 4 else crown(x) - 1.2), ((abs(x) / 50.0) ** 2 * (0.5 if x > 0 else -0.5) - 0.12 * math.cos(j * 1.9 + q), (0.5 if q == 0 else (-0.5 if q == 4 else 0)), 1.0), (x * 0.01, y * 0.01), (1.0, g, 0.5, 1.0)))
            rows.append(row)
        for a, b in zip(rows, rows[1:]): m.quad(a[0], a[1], b[1], b[0], 1)
    around(m, lambda f, i: cart_wheel(f, 0, 38, 38, 42.6, 0, 3), (0, 180))
    def cloth(f, i):                                                               # waxed tarpaulin: soft folds, scalloped hem
        n = 32
        xs = [-50 + 100.0 * j / n for j in range(n + 1)]
        fold = [math.sin(j / n * 2 * math.pi * 4 + i * 1.7) * math.sin(math.pi * j / n) for j in range(n + 1)]
        hem = [66 + 4.0 * math.sin(j / n * math.pi * 3) ** 2 + (9 if i % 2 == 0 else 0) for j in range(n + 1)]
        top = [crown(x) - 1.2 if i % 2 == 0 else 90.8 for x in xs]
        lv = ((0.0, 0.9, 5, 0.80), (0.24, 1.0, 5, 0.95), (0.24, 1.0, 1, 0.95), (0.62, 0.75, 1, 1.0), (1.0, 0.0, 1, 1.0))
        rows = []
        for t, amp, mat, g in lv:
            rows.append([f.v((xs[j], 48.6 + 1.5 * fold[j] * amp - 1.0 * t ** 3, hem[j] + (top[j] - hem[j]) * t), (-0.45 * math.cos(j / n * 2 * math.pi * 4 + i * 1.7) * amp, 1.0, 0.7 * t ** 3), (xs[j] * 0.01, t), (1.0, g * (0.86 + 0.14 * fold[j]), 0.5, 1.0)) for j in range(n + 1)])
        for (a, b), mat in zip(((0, 1), (2, 3), (3, 4)), (5, 1, 1)):
            for j in range(n): f.quad(rows[a][j], rows[a][j + 1], rows[b][j + 1], rows[b][j], mat)
        ribbon(f, [(xs[j], hem[j] + 0.4) for j in range(n + 1)], 1.5, 49.0, 0.7, 4)
        for x in (-30, 30):                                                          # rope lashing down to the bed, tied to a cleat
            x1 = x + (6 if x < 0 else -6); rope(f, [(lerp(x, x1, t), 50.0 - 0.8 * abs(t - 0.5), lerp((crown(x) if i % 2 == 0 else 91.0), 60.5, t)) for t in (0, 0.25, 0.5, 0.75, 1.0)], 1.1, 4)
            stud(f, x1, 60, 48.6, 2.9, 1.7, 3)
    around(m, cloth)
    for x in (-30, 30): rope(m, [(x, y, crown(x) - 0.75) for y in (-49.8, -25, 0, 25, 49.8)], 0.85, 4, up=(0, 0, 1))
    def shafts(f, i):
        for x in (-27, 27):
            slab(f, x, 44, 70, 7.4, 44, 49.6, 0, x + 40, ang=90, ch=1.8, ragged=0.6, n=3); slab(f, x, 70, 9.4, 5, 44, 50.2, 3, 2, ch=0.6, wood=False)
        slab(f, 0, 75, 62, 5.4, 44, 49.9, 0, 9, ch=1.6)
        for q in range(3): slab(f, 0, 17 + q * 16, 46, 14.6, 42, 45.4, 0, 30 + q, ch=0.9, ragged=0.8)
    around(m, shafts, (90,))
    def tail(f, i):
        for q in range(4): slab(f, -34.5 + q * 23, 32, 44, 22, 43, 47.6 + 0.8 * hash01(q, 7), 0, 50 + q, ang=90, ch=1.0, ragged=0.9)
        for z in (19, 46):
            slab(f, 0, z, 95, 5, 44, 49.3, 3, 3, ch=0.7, wood=False)
            for q in range(4): stud(f, -34.5 + q * 23, z, 49.2, 1.3, 0.8, 3)
        for q in range(3): ribbon(f, circ(0.6 * q, 33 - q, 9.5 - q * 0.8, 26), 2.0, 49.2 + 0.25 * q, 0.8, 4, closed=True, var=0.3 + 0.2 * q)
    around(m, tail, (270,))
    return m

# ------------------------------------------------------------------ tool chest of the carters
@cpiece("cv_tools", ["CvWood", "CvIron", "CvRope", "CvWoodDark", "CvSteel"], C1, "carter's tool chest: wooden lid with iron straps, saw, mallet, coiled rope")
def p_tools():
    m = Mesh()
    bx(m, (0, 0, 44), (87, 87, 86), 3, faces="xXyYz", var=0.35)
    def body(f, i):
        for q in range(5): slab(f, -36 + q * 18, 45, 78, 17.3, 42, 44.6 + 0.9 * hash01(q, i, 3), 3, q * 3 + i, ang=90, ch=1.0, n=4)
        slab(f, 0, 4, 99, 8, 42, 49.0, 3, 20 + i, ch=1.2)
    around(m, body)
    for sx in (-1, 1):
        for sy in (-1, 1): post(m, sx * 45.2, sy * 45.2, 7, 87, 9, 9, 1, 3, r=1.2, faces="xXyY"); m.C[-1] = m.C[-1]
    for q in range(5): timber(m, (-40 + q * 20, 0, 93), (19.3, 100 - 1.2 * hash01(q, 4), 13.4), 0, 70 + q, r=1.7, n=4, faces="xXyYzZ")
    for x in (-32, 32):
        bx(m, (x, 0, 93), (8, 100.6, 14), 1, r=1.4, faces="xXyYZ")
        def st(f, i, x=x): stud(f, x, 93, 50.2, 1.5, 0.4, 1); stud(f, -x, 93, 50.2, 1.5, 0.4, 1)
        if x > 0: around(m, st, (0, 180))
    def rail(f): slab(f, 0, 79, 80, 5.4, 43, 47.6, 0, 11, ch=1.2)
    def saw(f, i):
        rail(f); T = 14; L_ = 60.0
        blade = [(-35, 41)] + [p for k in range(T) for p in ((-35 + k * L_ / T, 30 + 0.40 * k * L_ / T), (-35 + (k + 0.5) * L_ / T, 26.6 + 0.40 * (k + 0.5) * L_ / T))][0:] + [(25, 54), (25, 68)]
        relief(f, blade, 46.6, 0.8, 4, bev=0.25)
        relief(f, fillet([(15, 48), (24, 44), (37, 50), (39, 66), (30, 73), (17, 68)], 5.0, 5), 46.9, 2.2, 0, bev=1.0, var=0.9)
        relief(f, circ(28, 58.5, 4.6, 18, rz=7.0), 49.1, 0.25, 3, bev=0.1)
        for p in ((19.5, 52), (20.5, 64)): stud(f, p[0], p[1], 49.0, 1.2, 0.6, 1)
        rope(f, [(28, 48.4, 66), (27, 49.0, 73), (26, 48.8, 79)], 0.9, 2)
    def mallet(f, i):
        rail(f)
        slab(f, -18, 45, 54, 7.0, 45, 49.0, 0, 3, ang=90, ch=1.9, crown=0.2)
        slab(f, -18, 68, 32, 17, 44, 49.6, 0, 4, ch=2.2, var=0.2)
        for x in (-30.5, -5.5): slab(f, x, 68, 18, 3.4, 44, 50.1, 1, 2, ang=90, ch=0.6, wood=False)
        w = spline([(12, 70), (15.5, 52), (24, 30), (29, 23), (33, 27), (29.5, 34), (21, 54), (18.5, 71)], 4, closed=True)     # spanner
        relief(f, w, 46.0, 1.8, 4, bev=0.8); ribbon(f, arc(15, 76.5, 5.6, -30, 250, 20), 4.0, 46.2, 1.8, 4)
    def coil(f, i):
        for n_, (r0, dx_, dz_) in enumerate(((19.5, 0, 0), (15.2, 1.0, -0.8), (10.9, -0.3, 0.4))):
            rope(f, [(dx_ + math.cos(t) * r0, 46.4 + 0.5 * math.sin(3 * t + n_), 44 + dz_ + math.sin(t) * r0) for t in [2 * math.pi * k / 30 for k in range(30)]], 2.4, 2, var=0.25 + 0.25 * n_, closed=True)
        rope(f, [(6, 48, 25), (13, 48.4, 21), (17, 48.2, 13), (15, 47.8, 9)], 1.9, 2)
        slab(f, 0, 68, 20, 7, 43, 48.6, 1, 2, ang=90, ch=1.2, wood=False); stud(f, 0, 72, 48.5, 1.8, 1.0, 1)
    around(m, saw, (0,)); around(m, mallet, (180,)); around(m, coil, (90, 270))
    return m

# ------------------------------------------------------------------ rack of folded paper lanterns (2 m)
@cpiece("cv_rack", ["CvWoodDark", "CvPaper", "CvIndigo"], C2, "rack of folded paper lanterns with a faint glow (2 m)")
def p_rack():
    m = Mesh()
    bx(m, (0, 0, 100), (86, 86, 196), 2, faces="xXyY")
    for sx in (-1, 1):
        for sy in (-1, 1): post(m, sx * 45.2, sy * 45.2, 0, 200, 9.4, 9.4, 0, 2, r=2.0, n=5)
    timber(m, (0, 0, 7), (99.6, 99.6, 13.6), 0, 1, r=2.4, faces="xXyYZ", n=2)
    for z in (73, 135): timber(m, (0, 0, z), (99.0, 99.0, 5.6), 0, z, r=1.4, n=2)
    timber(m, (0, 0, 196), (100, 100, 8), 0, 5, r=2.4, n=2)
    def face(f, i):
        for row, (z0, z1) in enumerate(((14, 70), (76, 132), (138, 192))):
            for s in (-1, 1): slab(f, s * 36.6, z1 - 4.4, 15, 3.6, 43, 47.0, 0, row, ang=-45 * s, ch=0.9)                # knee braces under the shelves
            for q, x in enumerate((-21, 21)):
                h = 34.0 + 8.0 * ((q + row + i) % 2); prof = []; N = 6                                                    # paper bellies between the hoops: a ribbed outline
                for k in range(N):
                    for t in (0.06, 0.5, 0.94):
                        u = (k + t) / N; prof.append((8.6 + 9.6 * math.sin(math.pi * (0.10 + 0.80 * u)) ** 0.8 - (0.9 if t != 0.5 else 0.0), h * u))
                o = Mesh(); o.revolve(prof, seg=12, a0=0.0, a1=180.0, mat=1, crease=80, wear=0.0, var=hash01(i, row, q))
                o.xform(t=(x, 43.0, z0 + 3)); squashed(o, 43.0, 0.36); f.add(o)
                for zc, rc in ((z0 + 1.0, 10.5), (z0 + h + 1.5, 10.0)):
                    o = Mesh(); o.revolve([(0.5, -0.1), (rc, 0.0), (rc, 4.0), (0.5, 4.1)], seg=12, a0=0.0, a1=180.0, mat=0, crease=40, wear=0.5, var=0.9)
                    o.xform(t=(x, 43.0, zc)); squashed(o, 43.0, 0.40); f.add(o)
                rope(f, [(x, 45.0, z0 + h + 5), (x, 45.6, z1 + 2)], 0.6, 0, seg=5)
    around(m, face)
    return m

# ------------------------------------------------------------------ merchant's cabinet (2 m)
@cpiece("cv_cabinet", ["CvPlum", "CvWoodDark", "CvBrass"], C2, "merchant's cabinet of small drawers (2 m)")
def p_cabinet():
    m = Mesh()
    bx(m, (0, 0, 100), (89, 89, 190), 1, faces="xXyY")
    timber(m, (0, 0, 5.5), (99.6, 99.6, 11), 1, 1, r=2.6, faces="xXyYZ")
    timber(m, (0, 0, 188.5), (97, 97, 5), 0, 2, r=1.6, faces="xXyYz", var=0.5)
    timber(m, (0, 0, 195.5), (100, 100, 9), 1, 3, r=3.2)
    for sx in (-1, 1):
        for sy in (-1, 1): post(m, sx * 45.4, sy * 45.4, 11, 186, 7.6, 7.6, 1, 2, r=1.6, faces="xXyY", n=5)
    def face(f, i):
        z = 13.0
        for row, h in enumerate((34, 30, 28, 25, 23, 21)):
            n = 2 if row < 2 else 3; w = 83.0 / n
            slab(f, 0, z - 1.2, 84, 2.6, 43, 48.4, 1, row, ch=0.7, n=2)
            for q in range(n):
                x = -41.5 + w * (q + 0.5); d = 0.9 * hash01(i, row, q, 3); v = hash01(i, row, q)
                slab(f, x, z + h / 2 + 0.6, w - 2.4, h - 3.4, 43, 47.0 + d, 0, row * 5 + q, ch=0.9, wood=False, var=v, n=2)
                slab(f, x, z + h / 2 + 0.6, w - 9.0, h - 10.0, 46, 47.9 + d, 0, row * 5 + q, ch=1.6, wood=False, var=v, n=2)
                zz = z + h / 2 + 2.2; relief(f, fillet([(x - 6.0, zz - 2.2), (x + 6.0, zz - 2.2), (x + 6.0, zz + 2.2), (x - 6.0, zz + 2.2)], 2.0, 4), 47.8 + d, 0.6, 2, bev=0.3)
                rope(f, [(x - 4.4 + 8.8 * t, 49.0 + d, zz + 0.4 - 4.6 * math.sin(math.pi * t) ** 0.6) for t in [k / 8.0 for k in range(9)]], 0.7, 2, seg=5)
            z += h + 2.3
    around(m, face)
    return m

# ------------------------------------------------------------------ the great festival drum (100 x 200 x 200): landmark of site A
@cpiece("cv_drum", ["CvWoodDark", "CvRed", "CvSkin", "CvBrass", "WoodDark", "CvRope"], CL, "great festival barrel drum in its cradle (landmark, 1x2 m, 2 m)")
def p_drum():
    """Barrel with its axis along X. The skins stand 49 out, the red staves swell behind them from r 73 to 86, the cradle boards lie 13 back: the round body is seen from the front.
    Sight is closed by the centre panel, the end walls, the plinth and the lintel (no line through the collision box is open)."""
    m = Mesh(); zc = 100.5
    timber(m, (0, 0, 7), (100, 200, 14), 0, 1, r=3.0, faces="xXyYZ", n=4); timber(m, (0, 0, 193), (100, 200, 14), 0, 2, r=3.0, n=4)
    bx(m, (0, 0, 100), (40, 186, 174), 4, faces="xX")
    for sy in (-1, 1): bx(m, (0, sy * 93, 100), (92, 10, 174), 4, faces="xXyY")
    for sx in (-1, 1):
        for sy in (-1, 1): post(m, sx * 43, sy * 93, 13, 187, 14, 14, 0, 3, r=2.4, faces="xXyY", n=5)                     # corner posts of the cradle
    prof = [(71.5, -46.0), (75.5, -40.0), (80.0, -30.0), (83.6, -18.0), (85.6, -6.0), (85.6, 6.0), (83.6, 18.0), (80.0, 30.0), (75.5, 40.0), (71.5, 46.0)]
    def lay(o): o.xform(R=rot_y(90)); o.xform(t=(0, 0, zc)); m.add(o)
    for k in range(20):                                                                                                 # staves, each with rounded long edges
        a0, a1 = k * 18.0, (k + 1) * 18.0; o = Mesh(); rows = []
        for t, d, wr in ((0.02, -1.5, 0.0), (0.09, -0.25, 0.7), (0.35, 0.0, 0.0), (0.65, 0.0, 0.0), (0.91, -0.25, 0.7), (0.98, -1.5, 0.0)):
            a = math.radians(lerp(a0, a1, t)); tilt = (t - 0.5) * 0.7; row = []
            for i, (r, z) in enumerate(prof):
                p0, p1 = prof[max(i - 1, 0)], prof[min(i + 1, len(prof) - 1)]; nz = -(p1[0] - p0[0]) / (p1[1] - p0[1])
                row.append(o.v((math.cos(a) * (r + d), math.sin(a) * (r + d), z), (math.cos(a + tilt), math.sin(a + tilt), nz), (0, 0), (1.0 - wr * 0.6, 0.55 if d < -1 else (0.70 + 0.30 * (1 - abs(z) / 46.0) if abs(z) < 40 else 0.72), hash01(k, 5), 1.0)))
            rows.append(row)
        for r0, r1 in zip(rows, rows[1:]):
            for i in range(len(prof) - 1): o.quad(r0[i], r0[i + 1], r1[i + 1], r1[i], 1)
        lay(o)
    o = Mesh(); o.revolve([(r - 1.6, z) for r, z in prof], seg=40, mat=4, wear=0.0); lay(o)
    for x0 in (-16.0, 16.0):
        o = Mesh(); o.revolve([(83.6, x0 - 3.6), (86.2, x0 - 2.8), (86.2, x0 + 2.8), (83.6, x0 + 3.6)], seg=48, mat=3, wear=0.0); lay(o)
    def head(f, i):
        # skin: stretched over the rim, a shade lighter where it is struck, two rows of domed nails
        rows = []; S = 56
        for r, y, ny, g in ((0.0, 47.6, 1.0, 1.0), (24.0, 47.5, 1.0, 1.0), (44.0, 47.3, 1.0, 0.97), (58.0, 47.4, 0.97, 0.88), (64.5, 48.3, 0.95, 0.95), (69.5, 48.9, 0.9, 1.0), (72.6, 48.2, 0.5, 0.92), (73.8, 46.2, 0.05, 0.80), (74.2, 41.0, 0.0, 0.72), (74.0, 38.6, -0.1, 0.45)):
            rows.append([f.v((math.cos(2 * math.pi * k / S) * r, y - 0.3, zc + math.sin(2 * math.pi * k / S) * r), (math.cos(2 * math.pi * k / S) * math.sqrt(1 - ny * ny) * (1 if ny < 0.96 else -1), ny, math.sin(2 * math.pi * k / S) * math.sqrt(1 - ny * ny) * (1 if ny < 0.96 else -1)), (r * 0.01, k * 0.02), (1.0, g, 0.5, 1.0)) for k in range(S)])
        for a, b in zip(rows, rows[1:]):
            for k in range(S): f.quad(a[k], a[(k + 1) % S], b[(k + 1) % S], b[k], 2)
        for k in range(40): t = 2 * math.pi * k / 40; stud(f, math.cos(t) * 69.6, zc + math.sin(t) * 69.6, 48.3, 2.1, 1.7, 3, seg=7)
        for k in range(40):
            t = 2 * math.pi * (k + 0.5) / 40; o = Mesh(); stud(o, 0, 0, 0, 2.0, 1.4, 3, seg=6)                             # second row, on the side of the skin
            o.xform(R=rot_x(-90)); o.xform(R=rot_y(90)); o.xform(R=IDENT); c, s = math.cos(t), math.sin(t)
            P = []
            for p, n in zip(o.P, o.N): P.append(((c * (74.0 + p[0]) - s * p[1], 43.0 + p[2], zc + s * (74.0 + p[0]) + c * p[1]), (c * n[0] - s * n[1], n[2], s * n[0] + c * n[1])))
            o.P = [q[0] for q in P]; o.N = [q[1] for q in P]
            for ti, (a, b, c_) in enumerate(o.T): 
                nn = cross(sub(o.P[b], o.P[a]), sub(o.P[c_], o.P[a]))
                if dot(nn, add(add(o.N[a], o.N[b]), o.N[c_])) > 0: o.T[ti] = (a, c_, b)
            f.add(o)
        ribbon(f, circ(0, zc, 33.0, 56), 3.4, 47.15, 0.35, 1, closed=True); ribbon(f, circ(0, zc, 53.5, 64), 1.4, 47.05, 0.3, 1, closed=True)
        swirl(f, 0, zc, 25.5, 47.15, 0.4, 1, n=18)
    around(m, head, (90, 270))
    def cradle(f, i):                                                                                                   # boards with a round opening, 13 behind the skins, and a carved foot under the barrel
        R = 88.0
        for sx in (-1, 1):
            for sz in (-1, 1):
                a_ = [(sx * R * math.sin(math.radians(d)), zc + sz * R * math.cos(math.radians(d))) for d in range(12, 91, 6)]
                a_ = [(max(-87.5, min(87.5, p[0])), max(13.5, min(187.5, p[1]))) for p in a_]
                plate(f, a_ + [(sx * 87.5, zc + sz * 87.0)], 36.0, 4, var=0.35)
        foot = arc(0, zc, 80.5, 222, 318, 24) + [(64, 13), (-64, 13)]
        relief(f, foot, 37.0, 10.5, 0, bev=1.6, var=0.3)
        for s in (-1, 1): relief(f, [(s * 86.5, 186.5), (s * 46, 186.5), (s * 46, 181.0)] + arc(s * 46, 145.5, 34, 90, 0 if s > 0 else 180, 10)[1:] + [(s * 86.5, 145.5)], 38.0, 6.0, 0, bev=1.2, var=0.6)         # knee brackets
        rp = [(-88 + 176 * t, 48.2, 191.5 - 9.0 * math.sin(math.pi * t) - 1.8 * math.sin(math.pi * 3 * t) ** 2) for t in [k / 36.0 for k in range(37)]]
        for q in range(2): rope(f, [(p[0], p[1] - 0.6 + 1.3 * math.sin(k * 0.9 + q * math.pi), p[2] + 1.3 * math.cos(k * 0.9 + q * math.pi)) for k, p in enumerate(rp)], 1.7, 5, var=0.3 + 0.4 * q)            # twisted festival rope on the lintel
        for x in (-58.7, 0.0, 58.7):
            k = int(round((x + 88) / 176 * 36)); zt = rp[k][2] - 1; lathe_y(f, [(2.6, 0), (2.6, 1.6), (0.1, 2.4)], x, 47.0, zt, 10, 3)
            o = Mesh(); o.revolve([(0.1, -13), (3.6, -13), (2.0, -3.5), (2.4, -2), (1.6, 0)], seg=9, mat=5, wear=0.0, crease=50); f.add(o, t=(x, 46.8, zt - 1))
    around(m, cradle, (90, 270))
    def end(f, i):
        for q in range(5): slab(f, -30 + q * 15, 100, 173, 14.4, 95, 98.4 + 0.6 * hash01(q, i), 0, q + 9 * i, ang=90, ch=1.0, n=6)
        for z in (32, 168):
            slab(f, 0, z, 92, 11, 96, 100.2, 0, 3, ch=1.4, n=3, var=0.25)
            for x in (-38, -19, 0, 19, 38): stud(f, x, z, 100.1, 2.2, 0.9, 3)
        relief(f, circ(0, zc, 29, 40), 98.0, 2.0, 3, bev=1.0); relief(f, circ(0, zc, 25, 40), 99.6, 0.9, 2, bev=0.6)
        ribbon(f, circ(0, zc, 18.0, 36), 1.8, 100.4, 0.3, 1, closed=True); swirl(f, 0, zc, 13.5, 100.4, 0.35, 1, n=12)
        for k in range(16): a = 2 * math.pi * k / 16; stud(f, math.cos(a) * 22, zc + math.sin(a) * 22, 100.4, 1.1, 0.6, 3, seg=6)
    around(m, end, (0, 180))
    return m

# ------------------------------------------------------------------ festival float (100 x 200 x 200): second landmark of site A
@cpiece("cv_float", ["CvTeal", "CvWoodDark", "CvRed", "CvBrass", "CvWood"], CL, "festival float on wheels with a red roof (landmark, 1x2 m, 2 m)")
def p_float():
    m = Mesh()
    bx(m, (0, 0, 18), (82, 184, 36), 1, faces="xXyY")
    timber(m, (0, 0, 46), (99, 199, 22), 1, 1, r=3.4, n=4)
    bx(m, (0, 0, 100), (91, 191, 88), 0, faces="xXyY")
    for z, h, w in ((61, 6, 98), (143, 7, 100)): bx(m, (0, 0, z), (w, w + 100, h), 3, r=2.2)
    bx(m, (0, 0, 167), (88, 188, 42), 2, faces="xXyY")
    bx(m, (0, 0, 189.5), (100, 200, 8), 2, r=2.8); timber(m, (0, 0, 196.8), (100, 200, 6.4), 1, 3, r=2.2, n=4)
    for sx in (-1, 1):
        for sy in (-1, 1): post(m, sx * 45.2, sy * 95.2, 57, 187, 9, 9, 1, 2, r=2.0, faces="xXyY", n=4)
    def garland(f, x0, x1, y, n):                                                                                       # scalloped cloth under the eave, with tassels
        w = (x1 - x0) / n
        for k in range(n):
            xa = x0 + w * k; pts = [(xa + 0.4, 186)] + [(xa + w * t, 175.5 - 7.5 * math.sin(math.pi * t)) for t in [j / 10.0 for j in range(11)]] + [(xa + w - 0.4, 186)]
            relief(f, pts, y, 1.0, 2 if k % 2 else 0, bev=0.5, var=hash01(k, 3)); ribbon(f, [(xa + w * t, 176.0 - 7.5 * math.sin(math.pi * t)) for t in [j / 10.0 for j in range(11)]], 1.6, y + 0.7, 0.7, 3)
        for k in range(1, n):
            o = Mesh(); o.revolve([(0.1, -13), (2.9, -13), (1.5, -3), (2.0, -1), (0.2, 0)], seg=8, mat=3, wear=0.0, crease=50); f.add(o, t=(x0 + w * k, y + 0.6, 177))
    def rosette(f, x, z, r, y, s):
        relief(f, circ(x, z, r, 40), y, 1.4, 3, bev=1.0); relief(f, circ(x, z, r * 0.84, 36), y + 1.0, 0.8, 2, bev=0.5)
        for k in range(s):                                                                                              # petals
            a = 360.0 * k / s; ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a)); L = r * 0.72; w = r * 1.9 / s
            relief(f, [(x + ca * u - sa * v, z + sa * u + ca * v) for u, v in [(r * 0.2 + (L - r * 0.2) * t, w * math.sin(math.pi * t ** 0.8) * 0.8) for t in [j / 6.0 for j in range(7)]] + [(r * 0.2 + (L - r * 0.2) * t, -w * math.sin(math.pi * t ** 0.8) * 0.8) for t in [j / 6.0 for j in range(5, 0, -1)]]], y + 1.7, 0.6, 3, bev=0.4, var=hash01(k))
        stud(f, x, z, y + 1.9, r * 0.22, 1.4, 0, seg=16)
    def side(f, i):
        for x in (-62, 62): cart_wheel(f, x, 31, 31, 41.5, 4, 3, spokes=8, seg=36, depth=6.4)
        for x in (-31, 31): slab(f, x, 102, 76, 7, 44, 48.6, 1, 5, ang=90, ch=1.4)
        for x, w in ((-62, 50), (0, 50), (62, 50)): ribbon(f, fillet([(x - w / 2, 67), (x + w / 2, 67), (x + w / 2, 137), (x - w / 2, 137)], 7, 5), 1.6, 45.5, 0.6, 3, closed=True)
        rosette(f, 0, 102, 21, 45.4, 12); rosette(f, -62, 102, 18, 45.4, 10); rosette(f, 62, 102, 18, 45.4, 10)
        garland(f, -90, 90, 44.6, 9)
        for k in range(13): stud(f, -90 + 15 * k, 143, 49.9, 1.5, 0.4, 3)
    around(m, side, (90, 270))
    def end(f, i):
        ribbon(f, fillet([(-37, 67), (37, 67), (37, 137), (-37, 137)], 8, 6), 1.6, 95.5, 0.6, 3, closed=True)
        rosette(f, 0, 102, 28, 95.4, 14); garland(f, -40, 40, 94.6, 4)
        for q in range(2): slab(f, 0, 9.5 + q * 17.5, 82, 16.4, 90, 93.0, 1, q, ch=1.0)
    around(m, end, (0, 180))
    return m

# ------------------------------------------------------------------ harbour cargo with the anchor (100 x 200 x 200): landmark of site B
def anchor(f, y, mat):
    ribbon(f, circ(0, 160, 12.5, 40), 7.6, y, 1.2, mat, closed=True)
    relief(f, spline([(-5.0, 148), (-5.6, 120), (-6.8, 80), (-8.5, 46), (0, 30), (8.5, 46), (6.8, 80), (5.6, 120), (5.0, 148)], 6), y, 1.3, mat, bev=1.6)
    relief(f, fillet([(-37, 121), (-31, 119.5), (31, 119.5), (37, 121), (37, 129), (31, 130.5), (-31, 130.5), (-37, 129)], 3.0, 4), y + 0.4, 1.3, mat, bev=1.4)
    for s in (-1, 1): stud(f, s * 37, 125, y + 0.4, 5.6, 1.9, mat, seg=16)
    A = arc(0, 98, 56, 200, 340, 48); ribbon(f, A, [5.5 + 8.5 * math.sin(math.pi * k / 48.0) ** 0.8 for k in range(49)], y + 0.3, 1.4, mat)
    for s in (-1, 1): relief(f, [(s * a, b) for a, b in spline([(66, 107), (66.5, 88), (62, 72), (55, 77), (47, 79), (41, 78), (52, 92)], 5, closed=True)], y + 0.4, 1.3, mat, bev=1.3)
    rp = [(14 * math.sin(t * 5.2) * (0.4 + t * 0.6) + 2, 150 - 104 * t) for t in [k / 44.0 for k in range(45)]]
    rope(f, [(p[0], y + 2.4 + 1.2 * math.cos((k / 44.0) * 5.2) , p[1]) for k, p in enumerate(rp)], 1.7, 3)

@cpiece("cv_anchor", ["CvTeal", "CvSkin", "CvWoodDark", "CvRope", "CvIron"], CL, "harbour cargo case with a painted anchor and rope net (landmark, 1x2 m, 2 m)")
def p_anchor():
    m = Mesh()
    bx(m, (0, 0, 100), (90, 190, 196), 0, faces="xXyY")
    timber(m, (0, 0, 6), (100, 200, 12), 2, 1, r=2.6, n=4, faces="xXyYZ"); timber(m, (0, 0, 194.5), (100, 200, 11), 2, 2, r=2.6, n=4)
    for sx in (-1, 1):
        for sy in (-1, 1): post(m, sx * 44.6, sy * 94.6, 11, 190, 10.4, 10.4, 2, 2, r=2.0, faces="xXyY", n=5)
    def side(f, i):
        for q in range(9): slab(f, -80 + q * 20, 100, 178, 19.3, 43, 46.0 + 0.7 * hash01(q, i, 2), 0, q + 11 * i, ang=90, ch=1.0, wood=False, n=5)              # tarred boards
        anchor(f, 46.5, 1)
        for x in (-79, 79):
            slab(f, x, 100, 177, 8, 44, 48.8, 4, 1, ang=90, ch=0.9, wood=False, n=4)
            for z in range(7): stud(f, x, 22 + z * 26, 48.7, 1.7, 1.0, 4)
        for x in (-79, 79):
            for z in (11, 189): relief(f, fillet([(x - 14, z - 5), (x + 14, z - 5), (x + 14, z + 5), (x - 14, z + 5)], 2.0, 3), 49.2, 0.9, 4, bev=0.4)
    around(m, side, (90, 270))
    def end(f, i):
        for q in range(4): slab(f, -30 + q * 20, 100, 178, 19.3, 93, 95.8 + 0.6 * hash01(q, i, 3), 0, q + 40 * i, ang=90, ch=1.0, wood=False, n=5)
        nodes = [[(-38 + 19 * a + 0.0, 24 + 25.3 * b + 2.0 * math.sin(a * 1.9 + b)) for a in range(5)] for b in range(7)]                                      # cargo net: sagging meshes with knots
        for b in range(7):
            for a in range(5):
                x, z = nodes[b][a]; stud(f, x, z, 96.4, 2.6, 2.0, 3, seg=7)
                for (b2, a2, sg) in ((b, a + 1, 2.6), (b + 1, a, 0.0)):
                    if b2 < 7 and a2 < 5:
                        x2, z2 = nodes[b2][a2]; rope(f, [(lerp(x, x2, t) + (1.2 * math.sin(math.pi * t) if sg == 0 else 0), 97.4, lerp(z, z2, t) - sg * math.sin(math.pi * t)) for t in (0, 0.25, 0.5, 0.75, 1.0)], 1.2, 3, seg=5)
    around(m, end, (0, 180))
    return m

# ------------------------------------------------------------------ plant of a planter box (origin on the soil; the box rim is 12 above it, 38 inside, 50 outside)
def p_plant():
    """hosta-like rosette: broad, bowed blades with a fold along the midrib and a wavy rim; three rings and short upright leaves in the heart. Material M_KitLeaf (make_air_materials.py):
    vertex colour R = towards the tip, G = shade, B = random per leaf; UV across / along. Stays inside the old outline (r 63, 19 high): it must never hide a head. Outside the soil (35 cm) every leaf stays above the rim of the box (12 over the soil): it hangs over the board, never through it."""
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
                px, py = ca * r - sa * x * w, sa * r + ca * x * w; edge = clamp((max(abs(px), abs(py)) - 28.0) / 9.0)
                zz = min(max(z + fold + wave + tilt * x * w * 0.25, lerp(-9.0, 14.6, edge)), 18.6)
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
    for ring_, (n, a0, path, wid, sh) in enumerate(((10, 0.0, ((6, 1), (20, 12), (40, 17.5), (57, 15.0)), 27.0, 0.80),
                                                    (9, 0.33, ((5, 1), (16, 14), (31, 18), (44, 16.0)), 24.0, 0.92),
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
    bx(m, (0, 0, 20), (88, 88, 40), 0, faces="xXyY", var=0.5)
    def face(f, i):
        for q in range(6): slab(f, -38.5 + q * 15.4, 20.0, 40.5, 14.8, 42, 46.4 + 1.1 * hash01(q, i, 3), 0, q * 3 + i, ang=90, ch=1.0, n=3)
        for z in (7, 33):
            slab(f, 0, z, 97, 5.2, 44, 48.8, 1, z + i, ch=1.0, n=2)
            for q in range(4): stud(f, -30.8 + q * 20.5, z, 48.7, 1.0, 0.6, 0, seg=6)
    around(m, face)
    for sy in (-1, 1):
        timber(m, (0, sy * 42.6, 43), (99, 13, 6), 1, 5 + sy, r=1.3, n=3); timber(m, (sy * 43.0, 0, 43), (13, 72.4, 6), 1, 9 + sy, r=1.3, n=2)
    bx(m, (0, 0, 30), (84, 84, 8), 2, faces="Z")
    for s_ in (-1, 1): bx(m, (0, s_ * 41, 36), (86, 4, 11), 0, faces="yY", var=0.3); bx(m, (s_ * 41, 0, 36), (4, 86, 11), 0, faces="xX", var=0.3)   # inside of the box above the soil
    return bake_ao(m)
PIECES.append(dict(name="cv_planter", group="cover", tags=["prop"], slots=["WoodDark", "CvSlat", "Soil"], coll=[(0, 0, 23, 48, 48, 23)], fn=p_planter, lods=(1.0, 0.5, 0.25), note="wooden box of a planter with a rim and soil")); COVER.append("cv_planter")

def p_pallet():
    m = Mesh()
    bx(m, (0, 0, 20), (92, 92, 40), 0, faces="xXyY", var=0.5)
    def face(f, i):
        for q in range(3): slab(f, 0, 6.8 + q * 13.2, 97.5, 12.4, 43, 47.6 + 1.0 * hash01(q, i, 5), 0, q * 5 + i, ch=1.1, ragged=0.8, n=3)
        for s in (-1, 1): slab(f, s * 44.0, 19.6, 39, 10, 44, 49.8, 1, s + 3 + i, ang=90, ch=1.3)
    around(m, face)
    for q in range(6): timber(m, (-43.4 + q * 17.36, 0, 41), (16.8, 103.8 - 1.4 * hash01(q, 9), 4), 1, 20 + q, r=1.0, n=3)
    return bake_ao(m)
PIECES.append(dict(name="cv_pallet", group="cover", tags=["prop"], slots=["WoodDark", "WoodH"], coll=[(0, 0, 21.5, 50, 50, 21.5)], fn=p_pallet, lods=(1.0, 0.5, 0.25), note="platform under four barrels")); COVER.append("cv_pallet")

# ------------------------------------------------------------------ run
def emit_cover(rows, part=False):
    path = os.path.join(ROOT, "Source", "Overprint", "OPKitTable_cover.inc")
    L = ["// generated by Scripts/make_cover_kit.py - do not edit. Same row format as OPKitTable_arch.inc"]
    for r in rows:
        tags = "|".join("EOPKitTag::" + t.capitalize() for t in r["tags"])
        slots = ", ".join('TEXT("%s")' % s for s in r["slots"])
        coll = ", ".join("FBox(FVector(%.1f,%.1f,%.1f),FVector(%.1f,%.1f,%.1f))" % (c[0] - c[3], c[1] - c[4], c[2] - c[5], c[0] + c[3], c[1] + c[4], c[2] + c[5]) for c in r["coll"])
        L.append('{ TEXT("%s"), TEXT("/Game/Kit/Meshes/SM_%s.SM_%s"), FVector(%.1f,%.1f,%.1f), FVector(%.1f,%.1f,%.1f), (uint32)(%s), { %s }, { %s }, %d, TEXT("%s") },' % (
            r["name"], r["name"], r["name"], *r["bmin"], *r["bmax"], tags, slots, coll, r["tris"][0], r["note"].replace('"', "'")))
    if part:                                                                          # CV_ONLY: only the lines of the rebuilt pieces
        new = {l.split('"')[1]: l for l in L[1:]}; L = [new.get(l.split('"')[1], l) if l.startswith("{") else l for l in open(path, encoding="utf-8").read().splitlines()]
    open(path, "w", encoding="utf-8").write("\n".join(L) + "\n")

only = os.environ.get("CV_ONLY")
rows = run(set(only.split(",")) if only else set(COVER))
emit_cover(rows, bool(only))
print("OK: cover pieces " + str(len(rows)))
