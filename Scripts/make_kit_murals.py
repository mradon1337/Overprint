# make_kit_murals.py - painted wall murals (flat, painted straight on the plaster) and the eye-level wall layer (dado, panels, boards, hanging tools).
# Run: bash Scripts/kitrun_py.sh Scripts/make_kit_murals.py   -> material instances MI_Kit_Mural*, meshes, Source/Overprint/OPKitTable_murals.inc
# Frames as in make_kit.py: X along the wall, Y = 0 on the wall surface (+Y out; the plaster slab is 3 cm proud), Z up from the bottom edge. Units cm.
import os, sys, math, random
os.environ["KIT_ONLY"] = "__none__"
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
exec(compile(open(os.path.join(HERE, "make_kit.py"), encoding="utf-8").read(), "make_kit.py", "exec"), globals())
MU = []

# ---------------------------------------------------------------- paint colours: instances of the plaster master, so murals take the same brush marks and dirt as the wall
MURAL = {
    "MuralNavy": (0.17, 0.21, 0.38), "MuralSea": (0.25, 0.42, 0.56), "MuralTeal": (0.23, 0.43, 0.40),
    "MuralCream": (0.72, 0.66, 0.54), "MuralOchre": (0.76, 0.52, 0.23), "MuralRust": (0.55, 0.29, 0.21),
}
def make_paints():
    lib_ = unreal.MaterialEditingLibrary; tools_ = unreal.AssetToolsHelpers.get_asset_tools()
    master = unreal.load_asset(MAT_PATH + "/M_Kit_S0")
    if master is None: raise RuntimeError("master M_Kit_S0 missing")
    for i, (nm, c) in enumerate(sorted(MURAL.items())):
        full = MAT_PATH + "/MI_Kit_" + nm
        mi = unreal.load_asset(full) if unreal.EditorAssetLibrary.does_asset_exist(full) else tools_.create_asset("MI_Kit_" + nm, MAT_PATH, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mi.set_editor_property("parent", master)
        lin_ = lambda v: unreal.LinearColor(*[max(0.0, x) ** 2.2 for x in v], 1)
        for pn, v in (("C1", c), ("C2", (c[0] * 0.8, c[1] * 0.8, c[2] * 0.85)), ("C3", (c[0] * 0.55, c[1] * 0.6, c[2] * 0.75))):
            lib_.set_material_instance_vector_parameter_value(mi, pn, lin_(v))
        for pn, v in (("Style", 0.0), ("Seed", 50.0 + i), ("Alt", 0.0), ("Wear", 0.8), ("Scale", 1.0), ("Emis", 0.0), ("Cube", 0.0)):
            lib_.set_material_instance_scalar_parameter_value(mi, pn, v)
        unreal.EditorAssetLibrary.save_asset(full)

def rod_(m, a, b, r, mat, seg=6):
    d = sub(b, a); up = (0, 0, 1) if abs(d[2]) < 0.95 * length(d) else (0, 1, 0)
    m.sweep(circle(r, seg), [a, b], up=up, mat=mat, crease=60)

def lathe_(m, prof, mat, at, seg=12):
    o = Mesh(); o.revolve(prof, seg=seg, closed=True, mat=mat, crease=55, wear=0.0); m.add(o, t=at)

def mpiece(name, slots, note="", tags=("wall",), lods=(1.0, 0.6, 0.35)):
    def deco(fn):
        PIECES.append(dict(name=name, group="arch", tags=list(tags), slots=slots, coll=[], fn=fn, lods=lods, note=note)); MU.append(name); return fn
    return deco

# ---------------------------------------------------------------- 2D helpers (x, z)
L0, L1, L2 = 3.3, 3.65, 4.0      # paint layers just in front of the plaster slab

def poly(m, pts, y, mat, var=0.5):
    p = list(pts)
    if area2(p) < 0: p.reverse()
    vs = [m.v((x, y, z), (0, 1, 0), (x * 0.01, z * 0.01), (1, 1, var, 1)) for x, z in p]
    for a, b, c in ear_clip(p): m.tri(vs[a], vs[b], vs[c], mat)

def ragged(pts, amp=1.6, step=11.0, seed=1):
    """worn outline: subdivide and nudge every point a little across its edge"""
    rnd = random.Random(seed); out = []; n = len(pts)
    for i in range(n):
        a, b = pts[i], pts[(i + 1) % n]; dx, dz = b[0] - a[0], b[1] - a[1]; L = math.hypot(dx, dz) or 1.0
        k = max(1, int(L / step))
        for j in range(k):
            t = j / k; e = rnd.uniform(-amp, amp) if j else rnd.uniform(-amp, amp) * 0.4
            out.append((a[0] + dx * t - dz / L * e, a[1] + dz * t + dx / L * e))
    return out

def rp(m, pts, y, mat, seed=1, amp=1.4, step=12.0, var=0.5): poly(m, ragged(pts, amp, step, seed), y, mat, var)

def circ(cx, cz, rx, rz=None, n=40, a0=0.0, a1=360.0):
    rz = rx if rz is None else rz
    full = abs(a1 - a0) >= 360.0
    k = n if full else max(3, int(n * abs(a1 - a0) / 360.0))
    return [(cx + rx * math.cos(math.radians(a0 + (a1 - a0) * i / k)), cz + rz * math.sin(math.radians(a0 + (a1 - a0) * i / k))) for i in range(k if full else k + 1)]

def stroke(m, pts, widths, y, mat, seed=3, amp=0.8):
    """brush stroke along a polyline; widths = one number, or per point"""
    rnd = random.Random(seed); n = len(pts)
    W = widths if isinstance(widths, (list, tuple)) else [widths] * n
    a = []; b = []
    for i in range(n):
        p0 = pts[max(0, i - 1)]; p1 = pts[min(n - 1, i + 1)]; dx, dz = p1[0] - p0[0], p1[1] - p0[1]; L = math.hypot(dx, dz) or 1.0
        nx, nz = -dz / L, dx / L; w = max(0.2, W[i] * 0.5 + rnd.uniform(-amp, amp))
        a.append((pts[i][0] + nx * w, pts[i][1] + nz * w)); b.append((pts[i][0] - nx * w, pts[i][1] - nz * w))
    va = [m.v((x, y, z), (0, 1, 0), (0, 0), (1, 1, 0.5, 1)) for x, z in a]
    vb = [m.v((x, y, z), (0, 1, 0), (0, 0), (1, 1, 0.5, 1)) for x, z in b]
    for i in range(n - 1): m.quad(va[i], va[i + 1], vb[i + 1], vb[i], mat)

def bez(p0, p1, p2, p3, n=18):
    out = []
    for i in range(n + 1):
        t = i / n; u = 1 - t
        out.append(tuple(u * u * u * p0[k] + 3 * u * u * t * p1[k] + 3 * u * t * t * p2[k] + t * t * t * p3[k] for k in (0, 1)))
    return out

def taper(n, w0, w1): return [w0 + (w1 - w0) * i / (n - 1) for i in range(n)]

def swirl(cx, cz, r0, r1, a0, a1, n=30):
    return [(cx + (r0 + (r1 - r0) * i / n) * math.cos(math.radians(a0 + (a1 - a0) * i / n)), cz + (r0 + (r1 - r0) * i / n) * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)]

def flecks(m, mat, x0, x1, z0, z1, k, seed):
    rnd = random.Random(seed)
    for i in range(k):
        x, z, r = rnd.uniform(x0, x1), rnd.uniform(z0, z1), rnd.uniform(1.2, 3.5)
        poly(m, ragged(circ(x, z, r * 1.4, r, 7), 0.6, 4, seed + i), L0, mat)

# ---------------------------------------------------------------- murals
@mpiece("mu_wave", ["MuralNavy", "MuralSea", "MuralCream"], "painted great wave 340 x 225")
def p_wave():
    m = Mesh()
    rp(m, circ(-92, 160, 52), L0, 2, 5, 1.6)
    crest = bez((-170, 18), (-80, 30), (-40, 190), (60, 220)) + bez((60, 220), (130, 230), (170, 190), (162, 140))[1:]
    back = bez((162, 140), (140, 180), (90, 176), (78, 140)) + bez((78, 140), (64, 96), (110, 70), (170, 60))[1:]
    rp(m, crest + back[1:] + [(170, 2), (-170, 2)], L1, 0, 7, 1.2, 14)
    inner = bez((-150, 22), (-60, 40), (-20, 150), (60, 188))
    stroke(m, inner, taper(len(inner), 8, 30), L2, 1)
    inner2 = bez((-90, 14), (-30, 40), (0, 100), (62, 130))
    stroke(m, inner2, taper(len(inner2), 6, 20), L2, 1, 11)
    lip = bez((-20, 148), (20, 214), (120, 236), (158, 160))
    stroke(m, lip, taper(len(lip), 4, 13), L2, 2, 13)
    rnd = random.Random(9)
    for i, (x, z) in enumerate(lip[5::2] + [(158, 142), (146, 158)]):
        a = -25 - i * 14
        claw = swirl(x + 6, z - 3, 13, 5, 100 + a * 0.3, -60 + a * 0.3, 10)
        stroke(m, claw, taper(len(claw), 7, 1.5), L2, 2, 20 + i, 0.4)
        rp(m, circ(x + rnd.uniform(8, 30), z - rnd.uniform(10, 34), 3.4), L2, 2, 40 + i, 0.5, 4)
    for k, z in enumerate((14, 34)):
        line = [(-165 + 22 * i, z + 7 * math.sin(i * 1.3 + k)) for i in range(16)]
        stroke(m, line, [1] + [7 - 3 * k] * 14 + [1], L2, 2 if k == 0 else 1, 30 + k)
    flecks(m, 0, -172, 172, 2, 30, 14, 61)
    return m

@mpiece("mu_fish", ["MuralRust", "MuralCream", "MuralSea"], "painted leaping carp 290 x 230")
def p_fish():
    m = Mesh()
    rp(m, circ(0, 118, 112), L0, 2, 11, 2.0, 16)
    top = bez((-104, 70), (-80, 170), (20, 214), (112, 158))
    bot = bez((112, 158), (60, 126), (10, 66), (-72, 62))
    rp(m, top + bot[1:] + [(-96, 24), (-122, 30), (-116, 58), (-140, 92), (-112, 82)], L1, 0, 13, 1.0, 12)
    rp(m, bez((-70, 66), (-20, 70), (40, 108), (104, 156)) + bez((104, 156), (40, 140), (-20, 118), (-72, 86))[1:], L2, 1, 14, 0.8)
    for r in range(3):
        for c in range(5 - r):
            x = -70 + c * 34 + r * 16; z = 88 + c * 17 + r * 24
            arc = circ(x, z, 14, 14, 24, 100, 260)
            stroke(m, arc, [1.5] + [5] * (len(arc) - 2) + [1.5], L2, 1, 50 + r * 9 + c, 0.3)
    rp(m, circ(80, 166, 11), L2, 1, 15, 0.4, 5); rp(m, circ(82, 167, 5), L2 + 0.1, 2, 16, 0.2, 4)
    rp(m, [(-6, 190), (-30, 232), (26, 222), (34, 197)], L1, 0, 17)
    rp(m, [(34, 104), (44, 56), (66, 92), (66, 124)], L1, 0, 18)
    for k, (z, w) in enumerate(((20, 130), (0, 146))):
        line = [(-w + i * w / 9.0, z + 8 + 8 * math.sin(i * math.pi / 3 + k * 2)) for i in range(19)]
        stroke(m, line, [1] + [9] * 17 + [1], L1, 2, 70 + k)
    for i, (x, z, r) in enumerate(((-124, 128, 6), (-112, 154, 4), (128, 132, 5), (122, 104, 3.5))):
        rp(m, circ(x, z, r), L2, 1, 80 + i, 0.4, 4)
    return m

@mpiece("mu_boat", ["MuralNavy", "MuralCream", "MuralOchre"], "painted harbour boat under sail 340 x 270")
def p_boat():
    m = Mesh()
    rp(m, circ(92, 206, 46), L0, 2, 21)
    rp(m, [(-128, 72), (-60, 60), (100, 62), (158, 94), (116, 30), (-96, 28)], L1, 0, 22)
    stroke(m, [(-120, 56), (-40, 48), (60, 49), (132, 68)], 8, L2, 1, 23)
    stroke(m, [(-10, 62), (-8, 268)], 7, L1, 0, 24)
    sail = bez((-14, 252), (-90, 214), (-122, 150), (-116, 88)) + [(-14, 82)]
    rp(m, sail, L1, 1, 25)
    for k, z in enumerate((112, 152, 192)):
        x = -108 + k * 20
        stroke(m, [(x, z - 4), ((x - 14) * 0.5, z + 3), (-15, z)], 13, L2, 2, 26 + k)
    rp(m, bez((0, 246), (60, 206), (92, 150), (104, 100)) + [(0, 92)], L1, 1, 30)
    stroke(m, [(2, 100), (50, 180)], 3, L2, 0, 31)
    rp(m, [(-6, 270), (44, 258), (-6, 244)], L2, 2, 32, 0.8)
    for k, (z, w) in enumerate(((24, 170), (6, 140))):
        line = [(-w + i * w / 10.0 + k * 22, z + 7 * math.sin(i * math.pi / 2.5 + k)) for i in range(21)]
        stroke(m, line, [1] + [10 - 3 * k] * 19 + [1], L1 if k == 0 else L0, 0, 33 + k)
    flecks(m, 0, -170, 170, 0, 16, 10, 62)
    return m

@mpiece("mu_lighthouse", ["MuralCream", "MuralRust", "MuralNavy"], "painted lighthouse on rocks 240 x 320")
def p_lighthouse():
    m = Mesh()
    rp(m, circ(0, 168, 112, 148), L0, 2, 41, 2.2, 18)
    for k, (a, b) in enumerate((((-118, 282), (-112, 246)), ((118, 286), (116, 250)), ((-122, 222), (-114, 196)))):
        rp(m, [(0, 262), a, b], L1, 0, 42 + k, 1.0)
    def w(z): return 40 - (z - 56) / 180.0 * 16
    rp(m, [(-w(56), 56), (w(56), 56), (w(236), 236), (-w(236), 236)], L2, 0, 45, 0.8)
    for i, z in enumerate((88, 148, 206)):
        rp(m, [(-w(z), z), (w(z), z + 6), (w(z + 26), z + 30), (-w(z + 26), z + 24)], L2 + 0.1, 1, 46 + i, 0.6)
    rp(m, [(-33, 236), (33, 236), (33, 244), (-33, 244)], L2 + 0.1, 1, 50, 0.5)
    rp(m, [(-19, 244), (19, 244), (19, 276), (-19, 276)], L2 + 0.1, 0, 51, 0.5)
    rp(m, [(-28, 276), (28, 276), (0, 308)], L2 + 0.1, 1, 52, 0.8)
    rp(m, [(-8, 58), (8, 58), (8, 82), (0, 90), (-8, 82)], L2 + 0.2, 2, 53, 0.4)
    rp(m, [(-112, 6), (-96, 46), (-62, 40), (-38, 64), (6, 52), (44, 66), (70, 36), (102, 44), (116, 6)], L2 + 0.1, 2, 54, 2.0)
    for k, z in enumerate((14, 34)):
        line = [(-118 + 14 * i, z + 6 * math.sin(i * 1.2 + k * 2)) for i in range(18)]
        stroke(m, line, [1] + [6] * 16 + [1], L2 + 0.2, 0, 55 + k)
    return m

@mpiece("mu_heron", ["MuralNavy", "MuralCream", "MuralOchre"], "painted heron among reeds 230 x 330")
def p_heron():
    m = Mesh()
    rp(m, circ(26, 232, 76), L0, 2, 101, 1.8)
    for k, x in enumerate((-96, -74, -52, 66, 88, 104)):
        h = 120 + (k * 47) % 90
        stroke(m, bez((x, 8), (x + 3, h * 0.4), (x - 4, h * 0.7), (x + (14 if k % 2 else -16), h)), taper(19, 7, 2), L1, 0, 102 + k)
        rp(m, circ(x + (13 if k % 2 else -15), h - 8, 5, 17, 14), L1, 0, 110 + k, 0.5, 6)
    for x, z1 in ((-12, 20), (18, 30)):
        stroke(m, [(x - 4, 128), (x + 10, 84), (x, z1), (x + 24, z1 - 12)], 6, L1, 0, 120)
    body = bez((-66, 102), (-50, 170), (30, 196), (50, 162)) + bez((50, 162), (44, 110), (-10, 108), (-66, 102))[1:]
    rp(m, body, L2, 1, 121, 1.0)
    neck = bez((30, 168), (82, 200), (-4, 226), (22, 278))
    stroke(m, neck, taper(19, 30, 15), L2, 1, 122)
    rp(m, circ(28, 282, 17, 13, 20), L2 + 0.1, 1, 123, 0.4, 5)
    rp(m, [(40, 288), (102, 268), (40, 276)], L2 + 0.2, 2, 124, 0.5)
    stroke(m, bez((36, 286), (10, 298), (-14, 296), (-40, 282)), taper(19, 7, 2), L2 + 0.2, 0, 125)
    rp(m, circ(32, 283, 3.4), L2 + 0.3, 0, 126, 0.2, 3)
    for k in range(3):
        stroke(m, bez((-58 + 12 * k, 112 + 8 * k), (-30, 144 + 12 * k), (6, 162 + 6 * k), (36, 150 + 8 * k)), taper(19, 3, 9), L2 + 0.2, 0, 127 + k)
    stroke(m, [(-112 + 16 * i, 10 + 4 * math.sin(i * 1.4)) for i in range(15)], [1] + [8] * 13 + [1], L2, 0, 131)
    return m

@mpiece("mu_moon", ["MuralCream", "MuralOchre", "MuralNavy"], "painted festival moon with hanging lanterns 320 x 300")
def p_moon():
    m = Mesh()
    rp(m, circ(10, 172, 112), L0, 0, 131, 1.8, 16)
    for i, (x, z, r) in enumerate(((44, 206, 20), (-30, 196, 12), (24, 120, 15))):
        stroke(m, circ(x, z, r, r, 26, 0, 290), 5, L1, 1, 132 + i)
    for i, (x, z, s) in enumerate(((-112, 204, 1.0), (-62, 122, 0.8), (108, 130, 1.15))):
        stroke(m, [(x, 300), (x, z + 34 * s)], 3.2, L1, 2, 140 + i, 0.3)
        rp(m, circ(x, z, 30 * s, 34 * s, 28), L2, 1, 143 + i, 0.8, 7)
        for k in (-1, 0, 1):
            stroke(m, bez((x + k * 8 * s, z - 33 * s), (x + k * 30 * s, z - 14 * s), (x + k * 30 * s, z + 14 * s), (x + k * 8 * s, z + 33 * s), 14), 2.4, L2 + 0.1, 2, 146 + i * 3 + k, 0.3)
        for zz in (z + 36 * s, z - 36 * s):
            rp(m, [(x - 13 * s, zz - 5), (x + 13 * s, zz - 5), (x + 13 * s, zz + 5), (x - 13 * s, zz + 5)], L2 + 0.1, 2, 150 + i, 0.4)
        stroke(m, [(x, z - 40 * s), (x + 3, z - 66 * s)], [7, 3], L2, 2, 160 + i, 0.4)
    for k, (cx, cz) in enumerate(((-58, 46), (60, 70), (20, 24))):
        cloud = [(cx - 78, cz), (cx - 58, cz + 20), (cx - 30, cz + 16), (cx - 8, cz + 34), (cx + 26, cz + 22), (cx + 56, cz + 24), (cx + 80, cz), (cx + 30, cz - 9), (cx - 40, cz - 7)]
        rp(m, cloud, L2 + 0.2 + 0.1 * k, 2, 170 + k, 1.2, 9)
        curl = swirl(cx - 6, cz + 10, 16, 3, -20, 380, 30)
        stroke(m, curl, taper(31, 4, 1.5), L2 + 0.55, 0, 180 + k, 0.3)
    return m

@mpiece("mu_octopus", ["MuralRust", "MuralCream", "MuralTeal"], "painted octopus 320 x 260")
def p_octopus():
    m = Mesh()
    rp(m, circ(0, 134, 124, 116), L0, 2, 201, 2.4, 18)
    for k, (p0, p1, p2, p3) in enumerate((
        ((-36, 130), (-110, 140), (-70, 34), (-150, 44)), ((-20, 116), (-70, 70), (-30, 14), (-92, 10)), ((-6, 112), (-26, 62), (20, 46), (-18, 8)),
        ((12, 112), (20, 46), (60, 6), (84, 30)), ((28, 122), (80, 100), (66, 36), (138, 58)), ((38, 138), (100, 180), (140, 120), (148, 150)))):
        line = bez(p0, p1, p2, p3, 24)
        end = line[-1]; d = (end[0] - line[-4][0], end[1] - line[-4][1]); a = math.degrees(math.atan2(d[1], d[0])); side = 1 if k < 3 else -1
        cx, cz = end[0] + 14 * math.cos(math.radians(a + 90 * side)), end[1] + 14 * math.sin(math.radians(a + 90 * side))
        curl = swirl(cx, cz, 14, 6, a - 90 * side, a - 90 * side + 240 * side, 14)
        stroke(m, line + curl[1:], taper(len(line) + len(curl) - 1, 30, 4), L1, 0, 202 + k)
        for i in range(5, 22, 4):
            x, z = line[i]; rp(m, circ(x, z, 4.4 - i * 0.1), L2, 1, 220 + k * 9 + i, 0.3, 4)
    rp(m, circ(2, 166, 56, 66, 34), L1 + 0.05, 0, 250, 1.0, 10)
    for i, x in enumerate((-20, 26)):
        rp(m, circ(x, 148, 16, 18, 24), L2, 1, 251 + i, 0.5, 6); rp(m, circ(x + 3, 145, 7, 10, 16), L2 + 0.1, 2, 253 + i, 0.3, 4)
    for i, (x, z, r) in enumerate(((-18, 206, 9), (8, 214, 5), (-34, 188, 5), (108, 214, 7), (96, 236, 4), (-118, 188, 6))):
        stroke(m, circ(x, z, r, r, 20, 0, 360) + [(x + r, z)], 3.2, L2, 1, 260 + i, 0.3)
    return m

@mpiece("mu_guild", ["MuralNavy", "MuralCream", "MuralOchre"], "painted harbour guild mark: anchor in a rope ring 240 x 280")
def p_guild():
    m = Mesh()
    rp(m, circ(0, 158, 106), L0, 0, 301, 1.6, 14)
    for k in range(34):
        a = 360.0 * k / 34
        stroke(m, circ(0, 158, 94, 94, 160, a, a + 8), [4] + [10] * (len(circ(0, 158, 94, 94, 160, a, a + 8)) - 2) + [4], L1, 1, 302 + k, 0.3)
    stroke(m, [(0, 96), (0, 208)], 15, L2, 2, 340)
    stroke(m, circ(0, 222, 14, 14, 30, -90, 270), 8, L2, 2, 341, 0.3)
    stroke(m, [(-40, 190), (40, 190)], 11, L2, 2, 342)
    arm = bez((-60, 134), (-50, 82), (-18, 90), (0, 92)) + bez((0, 92), (18, 90), (50, 82), (60, 134))[1:]
    stroke(m, arm, 13, L2 + 0.1, 2, 343)
    for i, sx in enumerate((-1, 1)):
        rp(m, [(sx * 60, 152), (sx * 78, 122), (sx * 46, 128)], L2 + 0.2, 2, 344 + i, 0.6)
    rope = bez((0, 214), (44, 186), (-52, 146), (4, 120), 26) + bez((4, 120), (30, 106), (34, 130), (18, 138), 12)[1:]
    stroke(m, rope, 5, L2 + 0.3, 1, 346, 0.3)
    ribbon = [(-118, 58), (-60, 36), (0, 28), (60, 36), (118, 58), (104, 34), (122, 14), (60, 6), (0, -2), (-60, 6), (-122, 14), (-104, 34)]
    rp(m, [(x, z + 6) for x, z in ribbon], L1, 2, 347, 1.0)
    for k, x in enumerate((-58, -29, 0, 29, 58)):
        rp(m, circ(x, 23 + abs(x) * 0.13, 6), L2, 0, 350 + k, 0.4, 4)
    return m

@mpiece("mu_kite", ["MuralTeal", "MuralOchre", "MuralCream"], "painted festival kite with a ribbon tail 290 x 290")
def p_kite():
    m = Mesh()
    rp(m, [(-20, 292), (70, 210), (26, 96), (-80, 188)], L0, 2, 401, 1.4)
    rp(m, [(-16, 270), (-9, 198), (-60, 190)], L1, 0, 402, 0.8); rp(m, [(-7, 198), (48, 208), (17, 122)], L1, 0, 403, 0.8)
    rp(m, [(-11, 268), (48, 214), (-6, 204)], L1, 1, 404, 0.8); rp(m, [(-62, 184), (-9, 192), (15, 120)], L1, 1, 405, 0.8)
    stroke(m, [(-19, 286), (22, 102)], 4, L2, 0, 406, 0.3); stroke(m, [(-74, 188), (64, 210)], 4, L2, 0, 407, 0.3)
    rp(m, circ(-7, 198, 18), L2 + 0.1, 2, 408, 0.4, 6); rp(m, circ(-7, 198, 8), L2 + 0.2, 0, 409, 0.3, 4)
    tail = bez((26, 96), (60, 40), (-30, 76), (-20, 20), 24) + bez((-20, 20), (-12, -6), (60, 26), (124, 14), 16)[1:]
    stroke(m, tail, 4, L1, 2, 410, 0.3)
    for k, i in enumerate((6, 13, 21, 29, 37)):
        x, z = tail[i]
        rp(m, [(x, z), (x - 22, z + 11), (x - 19, z - 11)], L2, 1 if k % 2 == 0 else 0, 411 + k, 0.5, 8)
        rp(m, [(x, z), (x + 22, z + 11), (x + 19, z - 11)], L2, 1 if k % 2 == 0 else 0, 421 + k, 0.5, 8)
    for k, (cx, cz, s) in enumerate(((-100, 258, 1.0), (104, 140, 1.25), (-96, 90, 0.8))):
        for j in range(3):
            stroke(m, bez((cx - 40 * s, cz - 13 * j), (cx - 12 * s, cz - 13 * j + 8), (cx + 8 * s, cz - 13 * j - 8), (cx + (40 - 10 * j) * s, cz - 13 * j), 14), [1] + [5] * 13 + [1], L1, 2, 430 + k * 3 + j, 0.3)
    return m

@mpiece("mu_compass", ["MuralNavy", "MuralCream", "MuralOchre"], "painted compass rose 270 x 270")
def p_compass():
    m = Mesh(); c = (0, 136)
    def pol(a, r): return (c[0] + r * math.cos(math.radians(a)), c[1] + r * math.sin(math.radians(a)))
    rp(m, circ(0, 136, 122), L0, 1, 501, 1.6, 14)
    stroke(m, circ(0, 136, 110, 110, 70, 0, 360) + [pol(0, 110)], 9, L1, 0, 502)
    stroke(m, circ(0, 136, 70, 70, 50, 0, 360) + [pol(0, 70)], 4, L1, 0, 503, 0.3)
    for k in range(32):
        a = 360.0 * k / 32
        stroke(m, [pol(a, 92 if k % 2 else 84), pol(a, 104)], 4, L1, 0, 510 + k, 0.3)
    for k in range(4):
        a = 45 + 90 * k
        rp(m, [pol(a, 82), pol(a + 45, 17), c], L1 + 0.1, 0, 550 + k, 0.5); rp(m, [pol(a, 82), c, pol(a - 45, 17)], L1 + 0.1, 2, 554 + k, 0.5)
    for k in range(4):
        a = 90 * k; r = 134 if k == 1 else 124
        rp(m, [pol(a, r), pol(a + 45, 27), c], L2, 0, 560 + k, 0.6); rp(m, [pol(a, r), c, pol(a - 45, 27)], L2, 2, 564 + k, 0.6)
    rp(m, circ(0, 136, 15), L2 + 0.2, 1, 570, 0.4, 5); rp(m, circ(0, 136, 7), L2 + 0.3, 0, 571, 0.3, 4)
    return m

@mpiece("mu_teapot", ["MuralTeal", "MuralCream", "MuralOchre"], "painted tea house pot and cups 300 x 240")
def p_teapot():
    m = Mesh()
    rp(m, circ(0, 112, 138, 108), L0, 2, 601, 2.0, 16)
    body = circ(-10, 90, 66, 56, 36)
    rp(m, body, L1, 0, 602, 0.8, 9)
    stroke(m, bez((44, 72), (86, 80), (80, 128), (116, 142)), taper(19, 26, 9), L1, 0, 603)
    stroke(m, bez((-68, 116), (-128, 138), (-124, 50), (-66, 62)), 13, L1, 0, 604)
    rp(m, circ(-10, 144, 36, 14, 24, 0, 180), L2, 0, 605, 0.6); rp(m, circ(-10, 164, 10), L2, 2, 606, 0.3, 5)
    stroke(m, [(-70, 100), (-40, 92), (-10, 90), (20, 92), (50, 100)], 15, L2, 1, 607)
    for k in range(5): rp(m, circ(-58 + 24 * k, 99 - 9 * math.sin(math.pi * k / 4), 6.0), L2 + 0.1, 2, 608 + k, 0.3, 4)
    rp(m, [(-50, 36), (30, 36), (24, 24), (-44, 24)], L2, 0, 615, 0.6)
    for k, x in enumerate((76, 122)):
        z = 22 + 6 * k
        rp(m, [(x - 22, z + 30), (x + 22, z + 30), (x + 14, z), (x - 14, z)], L2 + 0.1 * k, 1, 616 + k, 0.5, 8)
        stroke(m, [(x - 19, z + 20), (x + 19, z + 20)], 5, L2 + 0.2 + 0.1 * k, 0, 618 + k, 0.3)
    for k, (x, z) in enumerate(((-22, 176), (20, 186), (112, 156))):
        stroke(m, bez((x, z), (x - 28, z + 24), (x + 30, z + 34), (x - 2, z + 62)), [1] + [8] * 13 + [6, 4, 3, 2, 1], L2, 1, 620 + k, 0.4)
    stroke(m, [(-138 + 23 * i, 8 + 3 * math.sin(i * 1.7)) for i in range(13)], [1] + [8] * 11 + [1], L1, 0, 625)
    return m


# ---------------------------------------------------------------- eye level: dado, panelling, boards, tools (never more than 15 cm proud)
def box(m, c, s, mat, r=0.6, var=0.5, rotz=0.0, faces="xXYzZ"):
    m.box(c, s, r=r, mat=mat, faces=faces, var=var, rotz=rotz)

def band(name, base, ink, style, note):
    @mpiece(name, [base, ink], note, lods=(1.0, 0.5, 0.25))
    def fn():
        m = Mesh(); rnd = random.Random(len(name))
        rp(m, [(-100, 42), (100, 42), (100, 116), (-100, 116)], L0, 0, 700, 0.7, 25)
        for z in (104, 58): poly(m, [(-100, z), (100, z), (100, z + 4), (-100, z + 4)], L1, 1)
        for i in range(8):
            x = -87.5 + 25 * i
            if style == 0: poly(m, [(x - 9, 82), (x, 94), (x + 9, 82), (x, 70)], L1, 1)
            elif style == 1:
                stroke(m, circ(x, 75, 11, 13, 14, 0, 180), 4.5, L1, 1, 720 + i, 0.3)
            else: rp(m, circ(x, 82, 6.5), L1, 1, 730 + i, 0.4, 5)
        return m

band("dt_band_sea", "MuralSea", "MuralCream", 1, "painted dado with a wave stencil 200 x 116")
band("dt_band_teal", "MuralTeal", "MuralCream", 0, "painted dado with a diamond stencil 200 x 116")
band("dt_band_navy", "MuralNavy", "MuralCream", 2, "painted dado with a dot stencil 200 x 116")
band("dt_band_rust", "MuralRust", "MuralCream", 0, "painted dado with a diamond stencil 200 x 116")

@mpiece("dt_tiles", ["EnamelTeal", "EnamelCream", "StoneDark"], "glazed tile dado 200 x 40..122 with a stone cap", lods=(1.0, 0.5, 0.25))
def p_tiles():
    m = Mesh(); rnd = random.Random(8)
    box(m, (0, 3.0, 80), (200, 0.8, 76), 2, r=0, faces="Y")
    for i in range(8):
        for j in range(3):
            x = -87.5 + 25 * i; z = 54.5 + 25 * j
            mat = 1 if (j == 1 and i % 2 == 0) else 0
            box(m, (x, 4.0, z), (23.6, 2.0, 23.6), mat, r=0.8, var=0.3 + 0.4 * rnd.random(), faces="xXYzZ")
            if j == 1 and i % 2 == 0: box(m, (x, 5.2, z), (9, 0.8, 9), 0, r=0.3, faces="xXYzZ")
    box(m, (0, 4.2, 122), (200, 4.0, 7), 2, r=1.2)
    return m

@mpiece("dt_end", ["MuralCream"], "painted end motif of a dado band: upright stripe with a diamond")
def p_end():
    m = Mesh()
    poly(m, [(-5, 42), (1, 42), (1, 116), (-5, 116)], L2, 0)
    poly(m, [(-11, 80), (-2, 94), (7, 80), (-2, 66)], L2, 0)
    return m

def paper(m, x, z, w, h, mat, tilt, seed):
    c, s = math.cos(tilt), math.sin(tilt)
    pts = [(x + px * c - pz * s, z + px * s + pz * c) for px, pz in ((-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2))]
    poly(m, pts, 6.2 + 0.05 * (seed % 7), mat)
    for k in range(3):
        zz = h * 0.22 - k * h * 0.2
        q = [(x + px * c - pz * s, z + px * s + pz * c) for px, pz in ((-w * 0.34, zz), (w * (0.34 - 0.1 * k), zz), (w * (0.34 - 0.1 * k), zz + 2.4), (-w * 0.34, zz + 2.4))]
        poly(m, q, 6.7, 3)

@mpiece("dt_notice", ["WoodDark", "MuralCream", "MuralOchre", "MuralNavy"], "notice board with pinned bills 136 x 96, origin bottom centre", lods=(1.0, 0.5, 0.25))
def p_notice():
    m = Mesh()
    box(m, (0, 4.0, 48), (132, 2.4, 92), 0, r=0.8)
    for x in (-66, 66): box(m, (x, 5.4, 48), (6, 5.0, 100), 0, r=1.0)
    box(m, (0, 6.0, 98), (146, 7.0, 6), 0, r=1.2); box(m, (0, 5.4, 1), (136, 5.0, 6), 0, r=1.0)
    for i, (x, z, w, h, mat, t) in enumerate(((-38, 62, 36, 48, 1, 0.05), (2, 52, 34, 58, 2, -0.04), (40, 64, 32, 40, 1, -0.09), (-36, 20, 40, 26, 2, -0.06), (38, 24, 34, 32, 1, 0.08))):
        paper(m, x, z, w, h, mat, t, i)
    return m

@mpiece("dt_prices", ["WoodDark", "MuralNavy", "MuralCream", "MuralOchre"], "shop price board with chalk rows 84 x 116, origin bottom centre", lods=(1.0, 0.5, 0.25))
def p_prices():
    m = Mesh(); rnd = random.Random(31)
    box(m, (0, 4.2, 56), (80, 3.0, 108), 0, r=1.0)
    poly(m, [(-33, 9), (33, 9), (33, 103), (-33, 103)], 6.0, 1)
    rp(m, circ(0, 90, 11), 6.4, 3, 800, 0.5, 6)
    for i in range(5):
        z = 68 - 13 * i
        x = -26.0
        while x < 2:
            w = rnd.uniform(5, 11); stroke(m, [(x, z + rnd.uniform(-1, 1)), (x + w, z + rnd.uniform(-1, 1))], 3.4, 6.4, 2, 810 + i, 0.3); x += w + 3.5
        rp(m, circ(17, z, 3.6), 6.4, 3 if i % 2 else 2, 820 + i, 0.2, 4); stroke(m, [(23, z), (29, z)], 3.4, 6.4, 2, 830 + i, 0.3)
    stroke(m, [(-26, 110), (0, 122), (26, 110)], 1.2, 6.0, 0, 840, 0.1)
    return m

def p_tools():
    m = Mesh()
    box(m, (0, 4.6, 190), (184, 3.4, 9), 0, r=1.0)
    def peg(x): rod_(m, (x, 6, 190), (x, 12, 190), 1.6, 1)
    for x in (-72, -28, 18, 62): peg(x)
    for k in range(3):
        ring = [(-72 + (19 - 2.5 * k) * math.cos(2 * math.pi * i / 22), 8.0 + 1.6 * k, 160 + (26 - 3 * k) * math.sin(2 * math.pi * i / 22)) for i in range(22)]
        m.sweep(circle(2.0, 6), ring, closed_path=True, mat=2, crease=60)
    rod_(m, (-28, 9, 188), (-28, 9, 82), 2.0, 3); box(m, (-28, 9, 86), (26, 4, 10), 1, r=1.5)
    for dx in (-10, 10): rod_(m, (-28 + dx, 9, 84), (-28 + dx, 9, 62), 1.3, 1)
    rod_(m, (14, 9, 196), (30, 9, 62), 2.4, 3)
    box(m, (33, 9, 46), (15, 3.0, 40), 3, r=1.4, rotz=0.0)
    rod_(m, (62, 9, 188), (62, 9, 158), 0.7, 1)
    lathe_(m, [(0, 0), (4.6, 0), (5.8, 24), (5.0, 24), (4.0, 2), (0, 2)], 1, (62, 9.4, 134))
    rod_(m, (56, 9.4, 158), (68, 9.4, 158), 0.9, 1)
    return m

def p_shutters():
    m = Mesh()
    for k, (x, h, y) in enumerate(((-48, 188, 4.6), (2, 172, 6.0), (38, 160, 8.6))):
        for dx in (-22, 22): box(m, (x + dx, y, h / 2), (8, 3.0, h), 0, r=0.7)
        for z in (6, h / 2, h - 6): box(m, (x, y, z), (40, 3.0, 11), 0, r=0.7)
        n = int((h - 34) / 11)
        for i in range(n):
            z = 18 + i * 11
            if abs(z - h / 2) > 9: box(m, (x, y, z), (38, 1.6, 6.5), 0, r=0.5, var=0.3 + 0.1 * (i % 4))
        for z in (h * 0.2, h * 0.8): box(m, (x - 24, y + 1.6, z), (12, 1.0, 4), 1, r=0.3)
    return m

@mpiece("dt_retain", ["Stone", "StoneDark"], "stone courses and coping on a 120 cm retaining face, 200 wide", lods=(1.0, 0.5, 0.25))
def p_retain():
    m = Mesh(); rnd = random.Random(77)
    for row, (z0, h) in enumerate(((0, 40), (40, 38), (78, 34))):
        x = -100.0 - (row % 2) * 24
        while x < 100:
            w = rnd.uniform(46, 68); a = max(x, -100.0); b = min(x + w, 100.0)
            if b - a > 8: box(m, ((a + b) / 2, 3.6, z0 + h / 2), (b - a - 2.2, 3.4 + rnd.uniform(0, 1.2), h - 2.2), 0, r=1.6, var=0.2 + 0.6 * rnd.random())
            x += w
    box(m, (0, 5.0, 117), (200, 10, 11), 1, r=2.0)
    return m

# ---------------------------------------------------------------- storytelling of the festival: the boat parade, lanterns drying, what lies on the ground
@mpiece("mu_parade", ["MuralNavy", "MuralCream", "MuralOchre"], "painted boat parade: three lantern boats on the night water 520 x 190, origin bottom centre")
def p_parade():
    m = Mesh()
    rp(m, [(-262, 2), (262, 2), (262, 170), (232, 192), (-232, 192), (-262, 170)], L0, 0, 201, 2.2, 22)
    for k, (cx, s) in enumerate(((-168, 0.82), (6, 1.0), (178, 0.82))):
        rp(m, [(cx - 68 * s, 52), (cx - 48 * s, 28), (cx + 48 * s, 28), (cx + 76 * s, 60), (cx + 40 * s, 50), (cx - 44 * s, 50)], L1, 1, 210 + k)
        stroke(m, [(cx - 8 * s, 50), (cx - 8 * s, 50 + 112 * s)], 3.4, L1, 1, 214 + k, 0.3)
        a_, top, c_ = (cx - 56 * s, 62), (cx - 8 * s, 50 + 108 * s), (cx + 58 * s, 62)
        stroke(m, [a_, top, c_], 1.8, L1, 1, 218 + k, 0.2)
        for end, ts in ((a_, (0.28, 0.6, 0.9)), (c_, (0.28, 0.6))):
            for t in ts:
                x = end[0] + (top[0] - end[0]) * t; z = end[1] + (top[1] - end[1]) * t - 9 * s
                rp(m, circ(x, z, 7.5 * s, 9.5 * s), L2, 2, 222 + k, 0.3, 5)
    for k, z in enumerate((20, 9)):
        stroke(m, [(-244 + i * 24.4 + k * 9, z + 3.5 * math.sin(i * math.pi / 2.0 + k)) for i in range(21 - k)], 3.2, L2, 1, 230 + k, 0.3)
    rp(m, circ(-216, 154, 20), L2, 1, 236)
    flecks(m, 1, -236, 236, 96, 182, 14, 237)
    return m

def lantern_(m, at, r, h, mat, n=6):
    """festival paper lantern: a barrel of paper over ribs, dark wooden caps; origin at its bottom"""
    w = lambda t: r * (0.56 + 0.44 * math.sin(math.pi * t))
    o = Mesh(); o.revolve([(w(j / 8.0), h * j / 8.0) for j in range(9)], seg=10, mat=mat, crease=60, wear=0.0); m.add(o, t=at)
    for j in range(1, n):
        t = j / float(n); q = w(t)
        o = Mesh(); o.revolve([(q - 0.2, h * t - 0.9), (q + 0.9, h * t), (q - 0.2, h * t + 0.9)], seg=10, mat=0, crease=60, wear=0.0); m.add(o, t=at)
    for z in (-1.5, h + 1.5): m.box((at[0], at[1], at[2] + z), (r * 1.15, r * 1.15, 4.0), r=0, seg=1, mat=0)
    m.box((at[0], at[1], at[2] - 8.0), (1.6, 1.6, 9.0), r=0, seg=1, mat=0)

@mpiece("dt_drying", ["WoodDark", "MuralCream", "MuralRust", "MuralTeal"], "drying rack with ribbed festival lanterns 210 x 100, origin at the pole, lanterns hang below", lods=(1.0, 0.5, 0.25))
def p_drying():
    m = Mesh(); rnd = random.Random(31)
    for x in (-86, 86): m.box((x, 6.5, 2), (5, 8, 14), r=0, seg=1, mat=0)
    rod_(m, (-106, 11.0, 0), (106, 11.0, 0), 2.6, 0, seg=6)
    for i, (x, drop, r, h, c) in enumerate(((-80, 12, 13.5, 40, 1), (-46, 26, 11, 50, 2), (-10, 10, 15, 36, 3), (30, 22, 12, 46, 1), (66, 12, 14, 38, 2))):
        rod_(m, (x, 11.0, 0), (x, 11.0, -drop), 0.5, 0, seg=3)
        lantern_(m, (x, 11.0, -drop - h), r, h, c)
    return m

@mpiece("gd_scraps", ["MuralCream"], "paper scraps and petals lying on the ground, about 260 x 260, origin at the centre", tags=("floor",), lods=(1.0, 0.5, 0.25))
def p_scraps():
    m = Mesh(); rnd = random.Random(77)
    for cx, cy, n, sp in ((0, 0, 26, 48), (-70, 55, 14, 30), (82, -38, 14, 34), (30, 92, 8, 22), (-52, -84, 9, 26)):
        for i in range(n):
            x = cx + rnd.gauss(0, sp * 0.55); y = cy + rnd.gauss(0, sp * 0.55)
            w = rnd.uniform(3.0, 7.0); h = w * rnd.uniform(0.45, 0.8)
            m.box((x, y, 0.5 + rnd.random() * 0.4), (w, h, 0.3), r=0, seg=1, mat=0, faces="Z", rotz=rnd.uniform(0, 180), var=rnd.random())
    return m

# ---------------------------------------------------------------- wall architecture: shallow real depth (at most 15 cm proud, no collision)
def prism(m, pts, y0, y1, mat, var=0.5):
    """block with the outline pts (x, z), from the wall depth y0 out to y1: front face and sides"""
    p = list(pts)
    if area2(p) < 0: p.reverse()
    poly(m, p, y1, mat, var)
    for i in range(len(p)):
        a, b = p[i], p[(i + 1) % len(p)]; dx, dz = b[0] - a[0], b[1] - a[1]; l = math.hypot(dx, dz)
        if l < 0.01: continue
        n = (dz / l, 0, -dx / l)
        v = [m.v(q, n, (q[0] * 0.01, q[2] * 0.01), (1, 0.8, var, 1)) for q in ((a[0], y0, a[1]), (b[0], y0, b[1]), (b[0], y1, b[1]), (a[0], y1, a[1]))]
        m.tri(v[0], v[1], v[2], mat); m.tri(v[0], v[2], v[3], mat)

def rect(x0, z0, x1, z1): return [(x0, z0), (x1, z0), (x1, z1), (x0, z1)]

def ring(m, cx, cz, r0, r1, y1, mat, n, a0=0.0, a1=180.0, seed=0, gap=0.8):
    """arch of separate voussoirs"""
    rnd = random.Random(seed)
    for i in range(n):
        u = math.radians(a0 + (a1 - a0) * i / n + gap * 0.5); v = math.radians(a0 + (a1 - a0) * (i + 1) / n - gap * 0.5)
        o = r1 + (4.0 if i == n // 2 else rnd.uniform(-1.0, 1.0))
        prism(m, [(cx + r0 * math.cos(u), cz + r0 * math.sin(u)), (cx + o * math.cos(u), cz + o * math.sin(u)), (cx + o * math.cos(v), cz + o * math.sin(v)), (cx + r0 * math.cos(v), cz + r0 * math.sin(v))],
              2.0, y1 + rnd.uniform(-0.8, 0.8), mat, rnd.random())

@mpiece("wa_arch", ["Stone", "StoneDark"], "blind arch with stone jambs, voussoirs and sill over a dark recess panel 224 x 322, origin bottom centre", lods=(1.0, 0.5, 0.25))
def p_arch():
    m = Mesh(); rnd = random.Random(3)
    prism(m, rect(-80, 0, 80, 218) , 2.0, 4.6, 1)
    prism(m, circ(0, 218, 80, 80, 20, 0, 180), 2.0, 4.6, 1)
    for s in (-1, 1):
        z = 30.0
        for i in range(5):
            h = 188.0 / 5; w = 30 if i % 2 else 22
            prism(m, rect(min(s * 80, s * (80 + w)), z + 0.6, max(s * 80, s * (80 + w)), z + h - 0.6), 2.0, 11.0 + rnd.uniform(-0.6, 0.6), 0, rnd.random()); z += h
        prism(m, rect(min(s * 76, s * 112), 208, max(s * 76, s * 112), 222), 2.0, 14.0, 0)         # impost
    ring(m, 0, 222, 80, 108, 11.5, 0, 9, seed=4)
    for i, x in enumerate((-72, -24, 24, 72)): prism(m, rect(x - 23.4, 0, x + 23.4, 17), 2.0, 13.0, 0, rnd.random())
    prism(m, rect(-100, 17, 100, 30), 2.0, 14.5, 0)
    for x in (-38, 0, 38): prism(m, rect(x - 2.2, 30, x + 2.2, 270 if x == 0 else 252), 4.0, 6.0, 1, 0.9)   # bricked up: joints of the old doorway
    for z in (86, 146, 206): prism(m, rect(-78, z, 78, z + 3), 4.0, 5.6, 1, 0.1)
    return m

@mpiece("wa_timber", ["WoodDark", "Stone"], "half-timber bay: posts, rails and braces on a stone footing 300 x 330, origin bottom centre", lods=(1.0, 0.5, 0.25))
def p_timber():
    m = Mesh(); rnd = random.Random(11)
    x = -150.0
    while x < 149:
        w = min(rnd.uniform(48, 82), 150 - x)
        prism(m, rect(x + 0.7, 0, x + w - 0.7, 34), 2.0, 11.0 + rnd.uniform(-1, 1), 1, rnd.random()); x += w
    for cx in (-141, 0, 141): prism(m, rect(cx - 9, 36, cx + 9, 314), 2.0, 9.5, 0, rnd.random())
    for z, h in ((34, 14), (184, 13), (314, 17)): prism(m, rect(-150, z, 150, z + h), 2.0, 11.0, 0, rnd.random())
    def brace(a, b, w=12.0):
        dx, dz = b[0] - a[0], b[1] - a[1]; l = math.hypot(dx, dz); nx, nz = -dz / l * w / 2, dx / l * w / 2
        prism(m, [(a[0] + nx, a[1] + nz), (a[0] - nx, a[1] - nz), (b[0] - nx, b[1] - nz), (b[0] + nx, b[1] + nz)], 2.0, 7.5, 0, rnd.random())
    for s in (-1, 1):
        brace((s * 136, 52), (s * 14, 180)); brace((s * 134, 200), (s * 72, 312)); brace((s * 8, 200), (s * 70, 312))
    for cx in (-141, 0, 141):
        for z in (41, 190, 322): prism(m, circ(cx, z, 3.2, 3.2, 8), 10.0, 12.5, 1, 0.1)               # pegs
    return m

@mpiece("wa_shrine", ["Stone", "MuralNavy", "MuralOchre"], "wall shrine: stone niche with a little roof, shelf, jar and candles 104 x 160, origin bottom centre of the shelf", lods=(1.0, 0.5, 0.25))
def p_shrine():
    m = Mesh(); rnd = random.Random(21)
    prism(m, rect(-34, 10, 34, 96), 2.0, 4.4, 1, 0.3); prism(m, circ(0, 96, 34, 34, 14, 0, 180), 2.0, 4.4, 1, 0.3)
    for s in (-1, 1): prism(m, rect(min(s * 34, s * 46), 8, max(s * 34, s * 46), 96), 2.0, 10.0, 0, rnd.random())
    ring(m, 0, 96, 34, 46, 10.5, 0, 7, seed=8)
    prism(m, rect(-52, -4, 52, 10), 2.0, 14.5, 0); prism(m, [(-30, -4), (30, -4), (10, -26), (-10, -26)], 2.0, 9.0, 0)
    for s in (-1, 1): prism(m, [(0, 160), (s * 62, 128), (s * 60, 118), (0, 148)], 2.0, 14.5, 0, rnd.random())
    prism(m, [(-6, 10), (6, 10), (13, 22), (13, 36), (6, 46), (6, 52), (-6, 52), (-6, 46), (-13, 36), (-13, 22)], 4.4, 12.0, 2, 0.2)
    for x, h in ((-24, 18), (-18, 11), (22, 24)):
        prism(m, rect(x - 2.5, 10, x + 2.5, 10 + h), 4.4, 10.0, 0, 1.0)
        prism(m, [(x - 2.4, 12 + h), (x, 10 + h), (x + 2.4, 12 + h), (x, 21 + h)], 6.0, 9.0, 2, 1.0)
    return m

@mpiece("wa_buttress", ["Stone"], "stepped wall buttress 64 x 340, 14 cm proud, origin bottom centre", lods=(1.0, 0.5, 0.25))
def p_buttress():
    m = Mesh(); rnd = random.Random(31); z = 0.0; i = 0
    while z < 300:
        h = rnd.uniform(34, 48); h = min(h, 300 - z)
        w = 34 if z < 110 else 28; d = 14.5 if z < 110 else 11.0
        if i % 3 == 1: prism(m, rect(-w, z + 0.6, -2, z + h - 0.6), 2.0, d, 0, rnd.random()); prism(m, rect(0, z + 0.6, w, z + h - 0.6), 2.0, d - 0.5, 0, rnd.random())
        else: prism(m, rect(-w, z + 0.6, w, z + h - 0.6), 2.0, d, 0, rnd.random())
        z += h; i += 1
    prism(m, [(-34, 108), (34, 108), (28, 118), (-28, 118)], 2.0, 15.0, 0, 0.9)
    prism(m, [(-32, 300), (32, 300), (32, 312), (0, 340), (-32, 312)], 2.0, 13.0, 0, 0.8)
    return m

@mpiece("wa_ladder", ["WoodDark", "MuralOchre"], "ladder left against the wall with two festival lanterns hung on it, 70 x 300, origin bottom centre", lods=(1.0, 0.5, 0.25))
def p_ladder():
    m = Mesh()
    for s in (-1, 1): rod_(m, (s * 27, 11.0, 0), (s * 21, 4.5, 298), 2.6, 0)
    for i in range(1, 10):
        t = i / 10.0; y = 11.0 - 6.5 * t; rod_(m, (-27 + 6 * t, y, 298 * t), (27 - 6 * t, y, 298 * t), 1.6, 0, seg=5)
    for x, z, r, h in ((-30, 296, 9, 28), (27, 294, 8, 24)):
        rod_(m, (x * 0.8, 9, z + 16), (x, 11, z), 0.5, 0, seg=3)
        lantern_(m, (x, 11.0, z - h), r, h, 1)
    return m

# ---------------------------------------------------------------- ground: flat inlays, 1 cm, nothing to trip on
@mpiece("gd_inlay", ["Stone"], "paving border 400 x 46 with arrow stones pointing along +X, origin at the centre", tags=("floor",), lods=(1.0, 0.5, 0.25))
def p_inlay():
    m = Mesh(); rnd = random.Random(41)
    def flat(pts, var):
        p = list(pts)
        if area2(p) < 0: p.reverse()
        vs = [m.v((x, y, 1.0), (0, 0, 1), (x * 0.01, y * 0.01), (1, 0.75, var, 1)) for x, y in p]
        for a, b, c in ear_clip(p): m.tri(vs[a], vs[b], vs[c], 0)
    for y in (-20, 20):
        x = -200.0
        while x < 199:
            w = min(rnd.uniform(30, 48), 200 - x); flat([(x + 1, y - 3.5), (x + w - 1, y - 3.5), (x + w - 1, y + 3.5), (x + 1, y + 3.5)], rnd.random()); x += w
    for cx in (-150, -50, 50, 150): flat([(cx - 22, -13), (cx - 6, -13), (cx + 16, 0), (cx - 6, 13), (cx - 22, 13), (cx, 0)], rnd.random())
    return m

@mpiece("gd_gutter", ["StoneDark", "Stone"], "drain channel with stone edges 400 x 36, along X, origin at the centre", tags=("floor",), lods=(1.0, 0.5, 0.25))
def p_gutter():
    m = Mesh(); rnd = random.Random(43)
    m.box((0, 0, 0.6), (400, 18, 0.4), r=0, seg=1, mat=0, faces="Z")
    for s in (-1, 1):
        x = -200.0
        while x < 199:
            w = min(rnd.uniform(36, 70), 200 - x); m.box((x + w / 2, s * 13.5, 1.0), (w - 2, 9, 0.4), r=0, seg=1, mat=1, faces="Z", var=rnd.random()); x += w
    return m

def emit_mu(rows):
    L = ["// generated by Scripts/make_kit_murals.py - do not edit. Same row format as OPKitTable_arch.inc"]
    for r in rows:
        tags = "|".join("EOPKitTag::" + t.capitalize() for t in r["tags"])
        slots = ", ".join('TEXT("%s")' % s for s in r["slots"])
        L.append('{ TEXT("%s"), TEXT("/Game/Kit/Meshes/SM_%s.SM_%s"), FVector(%.1f,%.1f,%.1f), FVector(%.1f,%.1f,%.1f), (uint32)(%s), { %s }, {  }, %d, TEXT("%s") },' % (
            r["name"], r["name"], r["name"], *r["bmin"], *r["bmax"], tags, slots, r["tris"][0], r["note"].replace('"', "'")))
    open(os.path.join(ROOT, "Source", "Overprint", "OPKitTable_murals.inc"), "w", encoding="utf-8").write("\n".join(L) + "\n")

try:
    make_paints()
    only = os.environ.get("MU_ONLY")
    rows = run(set(only.split(",")) if only else set(MU))
    if not only and len(rows) == len(MU): emit_mu(rows)
    print("OK: mural pieces " + str(len(rows)))
except Exception as e:
    import traceback; traceback.print_exc(); print("ERROR: murals: " + str(e))
