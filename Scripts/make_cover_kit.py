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

def squashed(o, y0, k):
    o.P = [(p[0], y0 + (p[1] - y0) * k, p[2]) for p in o.P]
    o.N = [norm((n[0], n[1] / max(k, 0.05), n[2])) for n in o.N]
    return o

# ------------------------------------------------------------------ lantern maker's chest
@cpiece("cv_chest", ["CvRed", "CvBrass", "WoodDark"], C1, "lantern maker's chest: red lacquer, brass corners and lock plate")
def p_chest():
    m = Mesh()
    bx(m, (0, 0, 5), (100, 100, 10), 2, r=2.0, faces="xXyYZ")
    bx(m, (0, 0, 47), (95, 95, 76), 0, r=3.0, faces="xXyY")
    bx(m, (0, 0, 85), (92, 92, 4), 2, faces="xXyY")
    bx(m, (0, 0, 93), (100, 100, 14), 0, r=3.0)
    def face(f, i):
        for sx in (-1, 1):
            for z0, z1 in ((10, 30), (62, 82)):
                plate(f, [(sx * 47.5, z0), (sx * 33, z0), (sx * 33, z0 + 4), (sx * 43, z0 + 4), (sx * 43, z1 - 4), (sx * 33, z1 - 4), (sx * 33, z1), (sx * 47.5, z1)] if False else
                      [(sx * 47.5, z0), (sx * 34, z0), (sx * 47.5, z1 - 6 if z0 < 40 else z0)], 47.8, 1)
            bx(f, (sx * 43, 49.2, 93), (11, 1.6, 14), 1, faces="xXYzZ")
        for x, z, w, h in ((0, 66, 54, 3.5), (0, 24, 54, 3.5), (-27, 45, 3.5, 42), (27, 45, 3.5, 42)):
            bx(f, (x, 48.2, z), (w, 1.4, h), 1, faces="xXYzZ")
        disc(f, 0, 45, 15, 47.9, 1); disc(f, 0, 45, 10, 48.1, 2); disc(f, 0, 45, 5, 48.3, 1, n=10)
        bx(f, (0, 50.0, 84), (14, 1.2, 15), 1, faces="xXYzZ")
    around(m, face)
    return m

# ------------------------------------------------------------------ tea chest with painted labels
@cpiece("cv_tea", ["Wood", "Iron", "CvSkin", "CvTeal"], C1, "tea chest: planks, metal edges, painted labels")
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

# ------------------------------------------------------------------ stacked square baskets
@cpiece("cv_baskets", ["CvBasket", "WoodDark", "CvOchre"], C1, "two woven square baskets with lids")
def p_baskets():
    m = Mesh()
    for k, z0 in enumerate((0, 50)):
        bx(m, (0, 0, z0 + 21), (93, 93, 42), 0, r=3.0, faces="xXyYz", var=0.3 + 0.4 * k)
        bx(m, (0, 0, z0 + 45.5), (100, 100, 9), 0, r=2.5, var=0.8 - 0.4 * k)
        def face(f, i, z0=z0, k=k):
            for x in (-30, 0, 30):
                bx(f, (x, 47.4, z0 + 21), (4.5, 2.6, 41), 1, faces="xXY")
            for j, z in enumerate((10, 30)):
                for q in range(5):                                          # weave: alternating over / under
                    x = -40 + q * 20
                    bx(f, (x, 47.2 + (1.6 if (q + j) % 2 else 0.0), z0 + z), (19.5, 1.6, 17), 0 if (q + j) % 2 else 2, faces="xXYzZ", var=0.9 if (q + j) % 2 else 0.2)
            if k == 1 and i % 2 == 0:
                plate(f, [(-12, z0 + 30), (0, z0 + 18), (12, z0 + 30), (0, z0 + 40)], 50.0, 1)
        around(m, face)
    return m

# ------------------------------------------------------------------ fish crates
def fish_shape(cx, cz, s, d):
    pts = [(-20, 0), (-12, 7), (0, 9), (10, 6), (15, 2), (22, 9), (20, 0), (22, -9), (15, -2), (10, -6), (0, -9), (-12, -7)]
    return [(cx + d * p[0] * s, cz + p[1] * s) for p in pts]

@cpiece("cv_fish", ["Wood", "WoodDark", "CvTeal", "CvSkin"], C1, "three fish crates with a painted fish board")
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
@cpiece("cv_bales", ["CvOchre", "CvIndigo", "Sack"], C1, "two bales of cloth tied with rope, bolt ends showing")
def p_bales():
    m = Mesh()
    for k, z0 in enumerate((0, 50)):
        mat, other = (0, 1) if k == 0 else (1, 0)
        bx(m, (0, 0, z0 + 25), (99, 99, 49.6), mat, r=6.0)
        def face(f, i, z0=z0, mat=mat, other=other, k=k):
            if i % 2 == k % 2:
                for q, x in enumerate((-29, 0, 29)):                          # ends of rolled bolts
                    disc(f, x, z0 + 25, 13.5, 49.7, 2); disc(f, x, z0 + 25, 11, 49.9, other if q != 1 else mat)
                    ring(f, x, z0 + 25, 4.5, 6.0, 50.1, 2, n=10)
            else:
                for x in (-25, 25):
                    bx(f, (x, 49.6, z0 + 25), (6, 1.4, 46), 2, faces="xXY")
                    bx(f, (x, 49.9, z0 + 25), (10, 1.8, 8), 2, faces="xXYzZ")
        around(m, face)
    return m

# ------------------------------------------------------------------ covered handcart
@cpiece("cv_cart", ["Wood", "CvCanvas", "WoodDark", "Iron"], C1, "covered handcart: wheels within the footprint, canvas cover, flat top")
def p_cart():
    m = Mesh()
    bx(m, (0, 0, 14), (92, 84, 28), 2, faces="xXyY")
    bx(m, (0, 0, 50), (99, 90, 44), 2, r=2.5)
    bx(m, (0, 0, 87), (100, 100, 26), 1, r=5.0)
    def wheel(f, i):
        disc(f, 0, 33, 30, 47.6, 3, n=16); ring(f, 0, 33, 27, 33, 48.6, 1, n=16); ring(f, 0, 33, 22, 27, 48.4, 0, n=16); disc(f, 0, 33, 8, 50.0, 1, n=10)
        for a in range(0, 180, 30):
            c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
            line(f, (-c * 23, 33 - s * 23), (c * 23, 33 + s * 23), 5.5, 48.8 + a * 0.001, 0)
        
        for x in (-40, 40): bx(f, (x, 45.6, 50), (6, 2.0, 42), 3, faces="xXY")
        for q in range(5):                                                   # scalloped hem of the cover
            x = -40 + q * 20
            plate(f, [(x - 10, 75), (x, 64), (x + 10, 75)], 49.2, 1)
        for x in (-22, 22): line(f, (x - 8, 99), (x + 8, 74), 2.2, 50.15, 2)
    around(m, wheel, (0, 180))
    def end(f, i):
        for z in (36, 52, 66): line(f, (-42, z), (42, z), 1.6, 49.7, 2)
        bx(f, (0, 49.2, 50), (8, 1.6, 44), 3, faces="xXY")
        plate(f, [(-22, 75), (0, 58), (22, 75)], 50.1, 1)
    around(m, end, (90, 270))
    return m

# ------------------------------------------------------------------ tool chest of the carters
@cpiece("cv_tools", ["Wood", "Iron", "Sack", "CvCanvas"], C1, "carter's tool chest: tools and rope coils strapped to the sides")
def p_tools():
    m = Mesh()
    bx(m, (0, 0, 44), (95, 95, 88), 0, r=2.0, faces="xXyYz")
    bx(m, (0, 0, 94), (100, 100, 12), 3, r=2.5)
    for sx in (-1, 1):
        for sy in (-1, 1): bx(m, (sx * 45.5, sy * 45.5, 44), (9, 9, 88), 3, r=1.2, faces="xXyYz")
    def tools(f, i):
        bx(f, (0, 48.4, 68), (80, 2.4, 6), 3, faces="xXYzZ")
        line(f, (-26, 18), (14, 80), 5, 48.3, 2)                              # spade
        plate(f, [(-34, 8), (-22, 8), (-16, 24), (-30, 30), (-38, 20)], 48.8, 1)
        line(f, (28, 14), (4, 78), 5, 48.5, 2)                                # pick
        for a, b in (((-10, 70), (4, 82)), ((4, 82), (22, 76))): line(f, a, b, 6, 49.0, 1)
    around(m, tools, (0, 180))
    def rope(f, i):
        for r0 in (10, 15, 20): ring(f, 0, 46, r0, r0 + 3.6, 48.6 + r0 * 0.01, 2, n=16)
        bx(f, (0, 49.2, 66), (7, 2.6, 12), 1, faces="xXYzZ")
    around(m, rope, (90, 270))
    return m

# ------------------------------------------------------------------ rack of folded paper lanterns (2 m)
@cpiece("cv_rack", ["WoodDark", "CvPaper", "CvIndigo"], C2, "rack of folded paper lanterns with a faint glow (2 m)")
def p_rack():
    m = Mesh()
    bx(m, (0, 0, 100), (88, 88, 196), 2, faces="xXyY")
    for sx in (-1, 1):
        for sy in (-1, 1): bx(m, (sx * 45.5, sy * 45.5, 100), (9, 9, 200), 0, r=1.5, faces="xXyYZ")
    bx(m, (0, 0, 7), (100, 100, 14), 0, r=2.0, faces="xXyYZ")
    for z in (73, 135): bx(m, (0, 0, z), (100, 100, 6), 0, r=1.0)
    bx(m, (0, 0, 196), (100, 100, 8), 0, r=2.0)
    def face(f, i):
        for row, (z0, z1) in enumerate(((14, 70), (76, 132), (138, 192))):
            for q, x in enumerate((-21, 21)):
                h = 34.0 + 8.0 * ((q + row + i) % 2)
                prof = [(9.0, 0.0), (17.5, h * 0.18), (14.5, h * 0.36), (17.5, h * 0.54), (14.5, h * 0.72), (17.5, h * 0.84), (9.0, h - 1)]
                o = Mesh(); o.revolve(prof, seg=5, a0=0.0, a1=180.0, mat=1, crease=50, wear=0.0, var=hash01(i, row, q))
                o.xform(t=(x, 43.5, z0 + 3)); squashed(o, 43.5, 0.36); f.add(o)
                plate(f, [(x - 9, z0 + h), (x + 9, z0 + h), (x + 9, z0 + h + 5), (x - 9, z0 + h + 5)], 48.6, 0)
                line(f, (x, z0 + h + 5), (x, z1 + 3), 1.4, 46.0, 0)
    around(m, face)
    return m

# ------------------------------------------------------------------ merchant's cabinet (2 m)
@cpiece("cv_cabinet", ["CvPlum", "WoodDark", "CvBrass"], C2, "merchant's cabinet of small drawers (2 m)")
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
@cpiece("cv_drum", ["WoodDark", "CvRed", "CvSkin", "CvBrass"], CL, "great festival drum in its frame (landmark, 1x2 m, 2 m)")
def p_drum():
    m = Mesh()
    bx(m, (0, 0, 7), (100, 200, 14), 0, r=2.0, faces="xXyYZ")
    bx(m, (0, 0, 100), (86, 190, 176), 0, faces="xXyY")
    bx(m, (0, 0, 194), (100, 200, 12), 0, r=2.5)
    bx(m, (0, 0, 185), (94, 194, 6), 3, faces="xXyYz")
    for sx in (-1, 1):
        for sy in (-1, 1): bx(m, (sx * 44.5, sy * 94.5, 100), (11, 11, 182), 1, r=1.5, faces="xXyY")
    zc, R = 103.0, 76.0
    prof = [(R - 8, -47.0), (R - 1, -42.0), (R + 2, -20.0), (R + 3, 0.0), (R + 2, 20.0), (R - 1, 42.0), (R - 8, 47.0)]
    b = Mesh(); b.revolve(prof, seg=28, mat=1, crease=60, wear=0.0); b.xform(R=rot_y(90)); b.xform(t=(0, 0, zc)); m.add(b)
    def head(f, i):
        # built facing +Y at y = 47.5, then turned to +-X
        y = 47.6
        disc(f, 0, zc, R - 8, y, 2, n=28)
        ring(f, 0, zc, R - 9, R - 2, y + 0.4, 1, n=28)
        for k in range(20):
            a = 2 * math.pi * k / 20
            bx(f, (math.cos(a) * (R - 5.5), y + 1.0, zc + math.sin(a) * (R - 5.5)), (6, 2.0, 6), 3, faces="xXYzZ")
        ring(f, 0, zc, 36, 42, y + 0.3, 3, n=24)
        for k in range(3):                                   # three swirling commas
            a0 = 2 * math.pi * k / 3 + 0.5
            outer = [(math.cos(a0 + t * 1.9) * 33, zc + math.sin(a0 + t * 1.9) * 33) for t in (0.0, 0.25, 0.5, 0.75, 1.0)]
            inner = [(math.cos(a0 + t * 1.9) * (33 - 22 * (1 - t)), zc + math.sin(a0 + t * 1.9) * (33 - 22 * (1 - t))) for t in (0.75, 0.5, 0.25, 0.0)]
            plate(f, outer + inner, y + 0.5, 1)
        disc(f, 0, zc, 8, y + 0.8, 3, n=10)
        for x in (-84, 84):                                  # side braces of the frame
            line(f, (x, 16), (x * 0.55, 62), 8, y - 1.0, 1)
    around(m, head, (90, 270))
    def end(f, i):
        for z in (24, 164):
            f2 = [(-38, z), (38, z), (38, z + 12), (-38, z + 12)]
            plate(f, f2, 96.0, 1)
        disc(f, 0, zc, 24, 95.6, 3); disc(f, 0, zc, 19, 95.8, 1)
    around(m, end, (0, 180))
    return m

# ------------------------------------------------------------------ festival float (100 x 200 x 200): second landmark of site A
@cpiece("cv_float", ["CvTeal", "WoodDark", "CvRed", "CvBrass"], CL, "festival float on wheels with a red roof (landmark, 1x2 m, 2 m)")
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

@cpiece("cv_anchor", ["CvTeal", "CvSkin", "WoodDark", "Sack"], CL, "harbour cargo case with a painted anchor and rope net (landmark, 1x2 m, 2 m)")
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
