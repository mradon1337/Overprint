# make_kit_noc_a.py - festival pieces of the north half of the map (Lantern Night, side A). Names start with na_. Own table: OPKitTable_noc_a.inc.
# Run: bash Scripts/kitrun_py.sh Scripts/make_kit_noc_a.py   (needs the kit materials of make_kit_materials.py)
# Local frames as in make_kit.py: wall pieces X along the wall (centred), Y = 0 on the wall surface, +Y out, Z up; hanging pieces: origin = hang point. Units cm.
import os, sys, math
os.environ["KIT_ONLY"] = "__none__"
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
exec(compile(open(os.path.join(HERE, "make_kit.py"), encoding="utf-8").read(), "make_kit.py", "exec"), globals())
NOC = []

def npiece(name, tags, slots, note=""):
    def deco(fn):
        PIECES.append(dict(name=name, group="noc_a", tags=tags, slots=slots, coll=[], fn=fn, lods=(1.0, 0.45, 0.2), note=note)); NOC.append(name); return fn
    return deco

def revolve(m, prof, seg, mat, z=0.0, closed=False, var=0.5, crease=60, wear=0.0):
    o = Mesh(); o.revolve(prof, seg=seg, closed=closed, mat=mat, crease=crease, wear=wear, var=var); m.add(o, t=(0, 0, z))

# ------------------------------------------------------------------ the great lantern of site A
@npiece("na_great_lantern", ["lamp", "life"], ["WoodDark", "PaperAmber", "EnamelGold", "PaperOrange"], note="giant festival lantern d220, hangs from its origin, 310 long with tassels")
def p_great():
    m = Mesh()
    m.box((0, 0, -12), (5, 5, 24), r=1.0, mat=0, faces="xXyY")
    H, R = 190.0, 110.0
    top = -48.0
    # paper body: ribbed barrel, alternating amber and orange belts
    n = 16
    prof = [(R * (0.56 + 0.44 * math.sin(math.pi * i / n) ** 0.8), -H * i / n) for i in range(n + 1)]
    for i in range(n):
        seg = [prof[i + 1], prof[i]]
        revolve(m, seg, 40, 1 if (i // 3) % 2 == 0 else 3, z=top, var=0.55)
    for i in range(1, n):                                  # thin ribs
        r, z = prof[i]
        revolve(m, [(r + 0.2, z - 1.0), (r + 2.0, z), (r + 0.2, z + 1.0)], 40, 0, z=top)
    for zz, rr, hh, mat in ((top, R * 0.56, 16, 0), (top - H - 16, R * 0.56, 16, 0)):
        revolve(m, [(0, 0), (rr, 0), (rr + 3, 4), (rr + 3, hh - 4), (rr, hh), (0, hh)], 40, mat, z=zz, closed=True, crease=45)
        revolve(m, [(rr + 3.2, hh * 0.35), (rr + 4.6, hh * 0.5), (rr + 3.2, hh * 0.65)], 40, 2, z=zz)
    revolve(m, [(0, 0), (34, 0), (22, 16), (0, 18)], 16, 0, z=top + 16, closed=True, crease=45)
    for i in range(8):
        a = math.pi * 2 * i / 8; x, y = math.cos(a) * R * 0.5, math.sin(a) * R * 0.5
        m.box((x, y, top - H - 46), (2.2, 2.2, 60), r=0, mat=0, faces="xXyY")
        m.box((x, y, top - H - 80), (7, 7, 10), r=1.0, mat=2, faces="xXyYZz")
        m.box((x, y, top - H - 100), (5, 5, 32), r=0.6, mat=3, faces="xXyYz")
    return m

# ------------------------------------------------------------------ festival gate relief (wall)
@npiece("na_fest_gate", ["wall", "life"], ["Terracotta", "WoodDark", "EnamelGold", "Stone", "PaintTeal", "BannerWarm"],
        note="festival gate 440 x 420 on a wall: two posts (max 13 cm proud), lintels, tiled cap and a crest plaque above 2.6 m (max 45 cm)")
def p_gate():
    m = Mesh(); ao = gao(0.6, 80)
    for sx in (-1, 1):
        x = sx * 165
        m.box((x, 7, 14), (52, 13, 28), r=2.0, mat=3, faces="xXYzZ", ao=ao)
        m.box((x, 6.5, 186), (30, 12, 320), r=3.0, mat=0, faces="xXYzZ", ao=ao, var=0.6)
        for zz in (50, 250, 320): m.box((x, 7.5, zz), (34, 13, 7), r=1.2, mat=2 if zz == 250 else 1, faces="xXYzZ")
    m.box((0, 9, 292), (396, 14, 24), r=2.0, mat=0, faces="xXYzZ", var=0.4)          # lower lintel
    m.box((0, 14, 352), (452, 26, 26), r=3.0, mat=0, faces="xXYzZ", var=0.6)         # upper lintel
    m.box((0, 18, 372), (472, 36, 12), r=2.0, mat=1, faces="xXYzZ")
    n = 24
    for i in range(n):                                                             # tiled cap, up-turned ends
        x = -236 + 472 * (i + 0.5) / n; lift = 14.0 * (abs(x) / 236.0) ** 3
        m.box((x, 23, 383 + lift), (472 / n - 1.5, 45, 9), r=2.5, mat=4, faces="xXyYzZ", var=hash01(i, 9))
    m.box((0, 10, 322), (96, 10, 40), r=2.0, mat=1, faces="xXYzZ")
    disc = Mesh(); disc.revolve([(0, 0), (15, 0), (15, 2.2), (0, 2.2)], seg=24, closed=True, mat=2, crease=40, wear=0.0); disc.xform(R=rot_x(-90)); m.add(disc, t=(0, 15.5, 322))
    for sx in (-1, 1):                                                             # short cloth streamers under the lintel
        for k, x in enumerate((66, 112)):
            m.box((sx * x, 13, 252 - k * 4), (26, 1.0, 56 - k * 8), r=0, mat=5, faces="Yy", var=0.5)
    return m

# ------------------------------------------------------------------ round crest
@npiece("na_mon", ["wall", "trim"], ["WoodDark", "PaintCream", "EnamelGold", "PaintTeal"], note="round festival crest d130, 7 cm proud, origin in the centre")
def p_mon():
    m = Mesh()
    def disc(r, y0, th, mat, ox=0.0, oz=0.0, seg=48):
        d = Mesh(); d.revolve([(0, 0), (r, 0), (r, th), (0, th)], seg=seg, closed=True, mat=mat, crease=40, wear=0.0); d.xform(R=rot_x(-90)); m.add(d, t=(ox, y0, oz))
    disc(65, 0.0, 3.0, 0); disc(58, 3.0, 1.6, 2); disc(52, 4.6, 0.8, 1)
    disc(27, 5.4, 0.8, 3)                                 # a lantern silhouette: body, caps, tail
    m.box((0, 6.6, 34), (30, 1.2, 9), r=0.5, mat=2, faces="xXYzZ")
    m.box((0, 6.6, -34), (30, 1.2, 9), r=0.5, mat=2, faces="xXYzZ")
    m.box((0, 6.4, 42), (3, 1.0, 12), r=0, mat=2, faces="xXY")
    for i in range(3): m.box((0, 6.8, -12 + i * 12), (44 - abs(i - 1) * 8, 0.6, 2.4), r=0, mat=2, faces="xXYzZ")
    m.box((0, 6.4, -44), (2.4, 1.0, 12), r=0, mat=2, faces="xXY")
    return m

# ------------------------------------------------------------------ hanging cloth of the tailors' lane
@npiece("na_drape", ["life"], ["WoodDark", "Banner", "EnamelGold"], note="cloth 130 wide hanging 170 down from its origin (the rope), wavy, gold hem; yaw = plane of the cloth is X-Z")
def p_drape():
    m = Mesh(); nx, nz = 10, 8; W, D = 130.0, 170.0
    def pt(i, j):
        u = i / nx; t = j / nz
        x = -W / 2 + W * u
        y = math.sin(u * math.pi * 3.0 + 0.6) * 9.0 * (0.35 + t)
        z = -4 - D * t + math.sin(u * math.pi * 2.0) * 4.0 * t
        return (x, y, z)
    for side in (1, -1):
        for j in range(nz):
            for i in range(nx):
                p = [pt(i, j), pt(i + 1, j), pt(i + 1, j + 1), pt(i, j + 1)]
                nn = norm(cross(sub(p[1], p[0]), sub(p[3], p[0])))
                if nn[1] * side < 0: nn = mul(nn, -1)
                v = [m.v((q[0], q[1] + side * 0.4, q[2]), nn, (q[0] * 0.01, q[2] * 0.01), (0.0, 1.0, 0.5, 1.0)) for q in p]
                mat = 2 if j == nz - 1 else 1
                m.quad(v[0], v[1], v[2], v[3], mat)
    for i in range(nx):
        a = pt(i, 0); b = pt(i + 1, 0)
        m.box(((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, -3), (W / nx + 0.5, 4, 4), r=1.0, mat=0, faces="xXyYZz")
    return m

# ------------------------------------------------------------------ paper parasol hung overhead
@npiece("na_parasol", ["life"], ["WoodDark", "PaperAmber", "EnamelGold"], note="paper parasol d170, hangs from its origin, 70 high")
def p_parasol():
    m = Mesh(); R = 85.0
    prof = [(R, -44.0), (R * 0.72, -28.0), (R * 0.4, -16.0), (4.0, -8.0)]
    revolve(m, prof, 20, 1, crease=70)
    revolve(m, [(prof[3][0], -9.0), (prof[2][0] - 1, -17.0), (prof[1][0] - 1, -29.0), (R - 1.5, -45.0)], 20, 1, crease=70)
    revolve(m, [(R - 1, -46), (R + 1.4, -44), (R - 1, -42)], 20, 2)
    for i in range(10):
        a = math.pi * 2 * i / 10
        m.sweep(circle(0.9, 4), [(math.cos(a) * r, math.sin(a) * r, z + 0.8) for r, z in reversed(prof)], up=(0, 0, 1), mat=0, crease=60)
    m.box((0, 0, -38), (3.0, 3.0, 62), r=0.6, mat=0, faces="xXyYz")
    revolve(m, [(0, 0), (6, 0), (6, 8), (0, 8)], 12, 0, z=-8, closed=True, crease=45)
    return m

# ------------------------------------------------------------------ boathouse: rowing boat hung flat on a wall, oars, net
@npiece("na_boat", ["wall", "life"], ["Wood", "WoodDark", "PaintTeal", "PaintCream"], note="rowing boat 320 x 90 seen side on, hung on a wall on two brackets (34 cm proud): place above 2.8 m")
def p_boat():
    m = Mesh(); n = 24; L = 320.0
    def outline(t):
        x = -L / 2 + L * t
        sheer = 30.0 + 20.0 * (2 * t - 1) ** 4
        keel = sheer - 76.0 * max(0.0, 1.0 - abs(2 * t - 1) ** 3.2) ** 0.6 - 8.0
        depth = 8.0 + 26.0 * max(0.0, 1.0 - abs(2 * t - 1) ** 2.4)
        return x, sheer, keel, depth
    bands = ((0.0, 0.16, 3), (0.16, 0.42, 2), (0.42, 0.72, 0), (0.72, 1.0, 1))
    for i in range(n):
        x0, s0, k0, d0 = outline(i / n); x1, s1, k1, d1 = outline((i + 1) / n)
        for a, b, mat in bands:
            def P(x, s, k, d, f): return (x, d * (1.0 - 0.75 * f * f) + 4.0, s + (k - s) * f)
            p = [P(x0, s0, k0, d0, a), P(x1, s1, k1, d1, a), P(x1, s1, k1, d1, b), P(x0, s0, k0, d0, b)]
            nn = norm(cross(sub(p[1], p[0]), sub(p[3], p[0])))
            if nn[1] < 0: nn = mul(nn, -1)
            v = [m.v(q, nn, (q[0] * 0.01, q[2] * 0.01), (1.0, 1.0, hash01(i, mat), 1.0)) for q in p]
            m.quad(v[0], v[1], v[2], v[3], mat)
        m.box(((x0 + x1) / 2, (d0 + d1) / 4 + 2, (s0 + s1) / 2 + 2), (x1 - x0 + 1.0, (d0 + d1) / 2 + 6, 6), r=1.0, mat=1, faces="xXYzZ")
    for x in (-95, 95):
        m.box((x, 16, -40), (9, 30, 8), r=1.5, mat=1, faces="xXyYZz")
        m.box((x, 3, -22), (9, 6, 44), r=1.5, mat=1, faces="xXyYZz")
    return m

@npiece("na_oars", ["wall", "trim"], ["Wood", "PaintTeal", "Iron"], note="two crossed oars 240 long, 8 cm proud, origin at the crossing")
def p_oars():
    m = Mesh()
    for k, ang in enumerate((38.0, -38.0)):
        o = Mesh()
        o.box((0, 0, 0), (5.0, 4.0, 200), r=1.6, mat=0, faces="xXyYZz")
        o.box((0, 0, 118), (26, 2.4, 58), r=8.0, mat=1, faces="xXyYZz")
        o.box((0, 0, -112), (8, 5.0, 26), r=2.0, mat=0, faces="xXyYZz")
        m.add(o, R=rot_y(ang), t=(0, 3.2 + k * 3.4, 0))
    m.box((0, 8.0, 0), (14, 3, 14), r=3.0, mat=2, faces="xXYzZ")
    return m

@npiece("na_net", ["wall", "trim"], ["Sack", "Wood", "PaintTeal"], note="fishing net 220 x 150 draped on a wall with cork floats, 6 cm proud, origin at the top centre")
def p_net():
    m = Mesh(); W, D = 220.0, 150.0; nx, nz = 11, 8
    def pt(i, j):
        u = i / nx; t = j / nz
        sag = math.sin(u * math.pi * 2.0) ** 2 * 16.0 * t
        return (-W / 2 + W * u * (1 - 0.12 * t) + 13 * t, 2.2 + math.sin(u * 7 + t * 4) * 1.2, -D * t - sag - 5 * math.sin(u * math.pi) * (1 - t))
    def seg(a, b, r, mat):
        m.sweep(circle(r, 4), [a, b], up=(0, 1, 0), mat=mat, crease=60)
    for i in range(nx + 1):
        for j in range(nz):
            if i < nx: seg(pt(i, j), pt(i + 1, j + 1), 0.8, 0)
            if i > 0: seg(pt(i, j), pt(i - 1, j + 1), 0.8, 0)
    for i in range(nx):
        seg(pt(i, 0), pt(i + 1, 0), 1.8, 1)
        c = pt(i, 0); m.box((c[0], c[1] + 1.5, c[2]), (9, 6, 7), r=2.5, mat=2 if i % 2 else 1, faces="xXyYZz")
    return m

# ------------------------------------------------------------------ split door curtain
@npiece("na_noren", ["wall", "life"], ["WoodDark", "Banner", "EnamelGold"], note="split shop curtain 130 x 66 on a rod, origin at the rod on the wall (y 0..8)")
def p_noren():
    m = Mesh()
    m.box((0, 6, 0), (146, 3.6, 3.6), r=1.4, mat=0, faces="xXyYZz")
    for sx in (-66, 66): m.box((sx, 3, 0), (4, 7, 6), r=1.0, mat=0, faces="xXyYZz")
    for i in range(4):
        x = -48 + i * 32; y = 6.0 + (i % 2) * 0.9
        m.box((x, y, -35), (30, 0.8, 66), r=0, mat=1, faces="Yy", var=0.5)
        m.box((x, y + 0.5, -62), (30, 0.4, 4), r=0, mat=2, faces="Y")
    disc = Mesh(); disc.revolve([(0, 0), (16, 0), (16, 0.6), (0, 0.6)], seg=20, closed=True, mat=2, crease=40, wear=0.0); disc.xform(R=rot_x(-90)); m.add(disc, t=(0, 7.4, -28))
    return m

# ------------------------------------------------------------------ run
def emit_noc(rows):
    L = ["// generated by Scripts/make_kit_noc_a.py - do not edit. Same row format as OPKitTable_arch.inc"]
    for r in rows:
        tags = "|".join("EOPKitTag::" + t.capitalize() for t in r["tags"])
        slots = ", ".join('TEXT("%s")' % s for s in r["slots"])
        L.append('{ TEXT("%s"), TEXT("/Game/Kit/Meshes/SM_%s.SM_%s"), FVector(%.1f,%.1f,%.1f), FVector(%.1f,%.1f,%.1f), (uint32)(%s), { %s }, {  }, %d, TEXT("%s") },' % (
            r["name"], r["name"], r["name"], *r["bmin"], *r["bmax"], tags, slots, r["tris"][0], r["note"].replace('"', "'")))
    open(os.path.join(ROOT, "Source", "Overprint", "OPKitTable_noc_a.inc"), "w", encoding="utf-8").write("\n".join(L) + "\n")

try:
    only = os.environ.get("NOC_ONLY")   # rebuild a few pieces without touching the others (or the table)
    rows = run(set(only.split(",")) if only else set(NOC))
    if not only: emit_noc(rows)
    print("OK: noc_a pieces " + str(len(rows)) + " " + str([(r["name"], r["tris"][0]) for r in rows]))
except Exception as e:
    import traceback
    print("ERROR: noc_a: " + str(e) + " " + traceback.format_exc().replace("\n", " | ")[:1500])
