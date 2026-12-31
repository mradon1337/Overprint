# make_kit.py - generates the architecture + cover props of the Overprint kit as static meshes in /Game/Kit/Meshes.
# Run through Scripts/kit.sh (headless editor). Pieces are registered with @piece; groups can be added by other scripts the same way.
# Local frame of wall pieces: X along the wall (centred), Y = 0 on the wall face and +Y outwards, Z up from the piece base.
# Props: origin at the bottom centre. Units cm. Outputs: Content/Kit/Meshes, Source/Overprint/OPKitTable_<group>.inc, Docs/stan/modele_tabela.md
import sys, os, math, importlib
import unreal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import kit_lib; importlib.reload(kit_lib)
from kit_lib import *
import cover_lib; importlib.reload(cover_lib)
from cover_lib import *

ROOT = os.path.abspath(os.path.join(HERE, ".."))
MESH_PATH = "/Game/Kit/Meshes"; MAT_PATH = "/Game/Kit/Materials"
PIECES = []

def piece(name, group, tags, slots, coll=None, lods=(1.0, 0.4, 0.15), note=""):
    def deco(fn):
        PIECES.append(dict(name=name, group=group, tags=tags, slots=slots, coll=coll or [], fn=fn, lods=lods, note=note)); return fn
    return deco

def _nc(*a, **k): return None
def S(x): return x * x * (3 - 2 * x)
def gao(lo=0.5, top=80.0):
    return lambda p: lerp(lo, 1.0, S(clamp(p[2] / top)))
def gcuts(z0, h, marks=(18, 45, 90)):
    c = [(z0 + mk) - (z0 + h / 2) for mk in marks if z0 + mk < z0 + h - 6 and mk > 6]
    return {2: c} if c else None

def blocks_x(m, x0, x1, z0, h, y0, y1, lens, seed, mat, r=1.4, gap=0.8, jit=0.5, faces="YZxX", ao=None, var=None):
    x = x0; i = 0
    while x < x1 - 1:
        L = lens[int(hash01(seed, i) * len(lens)) % len(lens)]
        L = min(L, x1 - x)
        if x1 - (x + L) < 14: L = x1 - x
        m.box(((x + L / 2), (y0 + y1) / 2, z0 + h / 2), (L - gap, y1 - y0, h - gap), r=r, seg=1, mat=mat, var=hash01(seed, i, 7) if var is None else var,
              jit=jit, seed=seed * 31 + i, faces=faces, ao=ao, cuts=gcuts(z0, h) if ao else None)
        x += L; i += 1

def circle(r, n=10): return [(math.cos(2 * math.pi * i / n) * r, math.sin(2 * math.pi * i / n) * r) for i in range(n)]
def rect(a0, b0, a1, b1): return [(a0, b0), (a1, b0), (a1, b1), (a0, b1)]

# ================================================================= ARCHITECTURE: trims
# from below: fillet, cove, bead, deep soffit with a drip, flat fascia, step, ogee to the top
CORNICE = [(0, 0), (5, 0), (5, 2.6), (3.6, 3.4), (4.4, 6.2), (7.5, 9.2), (11.5, 10.6), (13.5, 12.4), (19.6, 12.4), (19.6, 11.2), (21.2, 11.2), (21.2, 20.2), (19.2, 20.8), (19.6, 22.6), (22.2, 24.6), (23, 25.4), (23, 28.4), (20.4, 29.0), (19.0, 31.4), (9, 34.2), (0, 36)]

def cornice_mesh(L, kind):
    m = Mesh()
    m.extrude(fillet(CORNICE, [0, 0.8, 0.6, 0.5, 2.5, 3, 1.5, 0.8, 0.4, 0.4, 0.8, 0.9, 0.5, 1.5, 1.2, 0.8, 0.9, 0.6, 1.5, 1.5, 0], seg=2), -L / 2, L / 2, mat=0, crease=40, wear=0.9,
              ao=lambda p: 0.52 if p[2] < 12.6 and p[2] > 3.2 and p[1] < 19 else (0.66 if 20.6 < p[2] < 23.0 and p[1] < 20.5 else (0.8 if p[2] < 3.2 else 1.0)))   # baked shade under the ledges
    if kind == "dentil":
        n = int(round(L / 6.25))
        for i in range(n):
            x = -L / 2 + (i + 0.5) * L / n
            m.box((x, 14.4, 7.6), (3.9, 9.6, 8.4), r=0.7, seg=1, mat=1, var=hash01(i, 3), faces="YzxXZ", ao=lambda p: lerp(0.62, 1.0, clamp((p[1] - 10.0) / 7.0)))
    if kind == "bracket":
        n = max(1, int(L / 50))
        for i in range(n):
            x = -L / 2 + (i + 0.5) * L / n
            prof = fillet([(0, 0), (3, 0), (3, 4), (14, 10), (20, 13), (20, 24), (12, 24), (6, 12), (0, 12)], [0, 0.5, 0.8, 3, 1, 1, 1, 3, 0], seg=2)
            m.extrude(prof, x - 4.5, x + 4.5, mat=1, wear=1.0)
            m.extrude([(0, 12), (22, 20), (22, 22), (0, 22)], x - 6.0, x + 6.0, mat=1, wear=0.0) if False else None
    return m

@piece("cornice_a", "arch", ["wall", "trim"], ["Trim", "Stone"], note="plain moulded cornice, 100 cm run, 36 cm high, 23 proud")
def p_cornice_a(): return cornice_mesh(100, "plain")
@piece("cornice_b", "arch", ["wall", "trim"], ["Trim", "Stone"], note="cornice with dentils")
def p_cornice_b(): return cornice_mesh(100, "dentil")
@piece("cornice_c", "arch", ["wall", "trim"], ["Trim", "Stone"], note="cornice with scroll brackets every 50 cm")
def p_cornice_c(): return cornice_mesh(100, "bracket")

@piece("string_course", "arch", ["wall", "trim"], ["Trim"], note="thin band, 14 high")
def p_string():
    m = Mesh(); m.extrude(fillet([(0, 0), (5, 0), (6, 2), (6, 11), (4.5, 13), (0, 14)], [0, 0.7, 0.6, 0.6, 0.7, 0], seg=2), -50, 50, mat=0, wear=0.8); return m

@piece("plinth_a", "arch", ["wall", "trim"], ["Stone"], note="stone plinth 60 high from irregular blocks, 8 proud")
def p_plinth_a():
    m = Mesh(); ao = gao(0.45, 55)
    blocks_x(m, -50, 50, 0, 28, -0.5, 8, [48, 66, 34], 11, 0, r=1.6, ao=ao)
    blocks_x(m, -50, 50, 28, 26, -0.5, 6.5, [58, 40, 70], 12, 0, r=1.6, ao=ao)
    m.box((0, 3.4, 56.5), (100, 7.5, 5), r=1.6, mat=0, faces="YZxXz", var=0.4)  # cap
    return m

@piece("plinth_b", "arch", ["wall", "trim"], ["Stone", "Trim"], note="smooth rendered plinth 45 high with stone cap, 5 proud")
def p_plinth_b():
    m = Mesh(); ao = gao(0.5, 45)
    m.extrude(fillet([(0, 0), (5, 0), (5, 38), (7, 41), (7, 45), (0, 45)], [0, 0.5, 1.2, 1.2, 0.8, 0], seg=2), -50, 50, mat=1, wear=0.7, ao=ao)
    return m

def quoin_mesh(h=400, seed=3, foot=True):
    """outside corner at origin; the walls occupy x<=0 and y<=0; stones alternate long/short"""
    m = Mesh(); z = 0.0; i = 0
    while z < h - 1:
        sh = 38 if i % 2 == 0 else 28
        sh = min(sh, h - z)
        if not foot and h - (z + sh) < 15: sh = h - z     # no 4 cm sliver on top
        la, lb = (60, 34) if i % 2 == 0 else (36, 58)
        var = hash01(seed, i)
        pr = 10.0 if z < 64 and foot else 4.5
        m.box((-la / 2 + pr, -lb / 2 + pr + 0, z + sh / 2), (la - 0.9, lb - 0.9, sh - 0.9), r=1.8, seg=1, mat=0, var=var, jit=0.6, seed=seed * 7 + i,
              faces="xXyYZz" if True else "", ao=(gao(0.5, 90) if foot else None), cuts=gcuts(z, sh))
        z += sh; i += 1
    return m

@piece("quoin_corner_400", "arch", ["wall", "corner"], ["Stone"], note="outside corner quoins 4 m; corner edge at the origin, walls at x<=0 and y<=0, stones 4.5 proud")
def p_quoin(): return quoin_mesh(400, 3)
@piece("quoin_corner_400b", "arch", ["wall", "corner"], ["StoneDark"], note="darker variant")
def p_quoin_b(): return quoin_mesh(400, 9)
# upper storeys: the same stones without the wide dirty foot
@piece("quoin_corner_400_up", "arch", ["wall", "corner"], ["Stone"], note="upper 4 m of a tall corner: no foot stones")
def p_quoin_up(): return quoin_mesh(400, 5, False)
@piece("quoin_corner_400b_up", "arch", ["wall", "corner"], ["StoneDark"], note="upper 4 m of a tall corner, darker")
def p_quoin_b_up(): return quoin_mesh(400, 11, False)

def pilaster_mesh(h=400, kind="plain"):
    m = Mesh(); ao = gao(0.5, 70); w = 34
    m.box((0, 7, 11), (w + 12, 14, 22), r=1.6, mat=0, faces="YZxXz", ao=ao, cuts=gcuts(0, 22, (8,)))            # base block
    m.extrude(fillet([(0, 0), (5.5, 0), (5.5, 2), (4, 3), (4, 6), (0, 6)], [0, 0.6, 0.6, 1, 0.8, 0], 2), -(w + 8) / 2, (w + 8) / 2, mat=0) if False else None
    cap_h = 26; shaft0 = 22; shaft1 = h - cap_h
    if kind == "rustic":
        z = shaft0; i = 0
        while z < shaft1 - 1:
            sh = min(34 if i % 2 == 0 else 26, shaft1 - z)
            ww = w + (4 if i % 2 == 0 else 0)
            m.box((0, 7 - (0 if i % 2 else 0), z + sh / 2), (ww - 0.8, 14 - 0.5, sh - 0.8), r=2.0, seg=1, mat=0, var=hash01(5, i), jit=0.7, seed=70 + i, faces="YZzxX", ao=ao, cuts=gcuts(z, sh)); z += sh; i += 1
    else:
        prof = rect(-w / 2, 0, w / 2, 11) if kind == "plain" else None
        if kind == "plain":
            m.box((0, 5.5, (shaft0 + shaft1) / 2), (w, 11, shaft1 - shaft0), r=1.2, mat=1, faces="YZxXz", ao=ao, cuts=gcuts(shaft0, shaft1 - shaft0, (30, 70, 140)))
        else:  # fluted: shaft of 5 grooves
            fl = 5; pw = w / fl
            for k in range(fl):
                x = -w / 2 + pw * (k + 0.5)
                pr = fillet([(0, 0), (11, 0), (11, 0)], 0) if False else None
                m.box((x, 5.5, (shaft0 + shaft1) / 2), (pw - 1.4, 11, shaft1 - shaft0), r=2.0, seg=2, mat=1, var=0.5, faces="YZz", ao=ao, cuts=gcuts(shaft0, shaft1 - shaft0, (30, 70, 140)))
            m.box((0, 2.5, (shaft0 + shaft1) / 2), (w, 4, shaft1 - shaft0), r=0, mat=1, faces="xXZz", var=0.2)
    # capital
    zc = h - cap_h
    m.box((0, 6.5, zc + 4), (w + 4, 13, 8), r=1.4, mat=0, faces="YZxXz")
    m.extrude(fillet([(0, 0), (13, 0), (13, 3), (15, 5), (17, 7), (17, 12), (15, 14), (13, 14.5), (0, 14.5)], [0, 0.8, 1, 3, 1.5, 1, 1.5, 1, 0], 2), -(w + 12) / 2, (w + 12) / 2, mat=0, wear=1.0) if False else None
    cap = Mesh()
    cap.extrude(fillet([(0, 0), (12, 0), (14, 4), (17, 7), (17, 10), (15, 12), (0, 12)], [0, 1, 4, 3, 1, 1, 0], 2), -(w + 10) / 2, (w + 10) / 2, mat=0, wear=1.0)
    m.add(cap, t=(0, 0, zc + 8))
    m.box((0, 8.5, h - 5), (w + 14, 18, 6), r=1.4, mat=0, faces="YZxXz", var=0.7)
    return m

@piece("pilaster_a", "arch", ["wall", "trim"], ["Stone", "Trim"], note="smooth pilaster 4 m, 14 proud")
def p_pil_a(): return pilaster_mesh(400, "plain")
@piece("pilaster_b", "arch", ["wall", "trim"], ["Stone", "Trim"], note="fluted pilaster")
def p_pil_b(): return pilaster_mesh(400, "fluted")
@piece("pilaster_c", "arch", ["wall", "trim"], ["Stone", "Trim"], note="rusticated pilaster")
def p_pil_c(): return pilaster_mesh(400, "rustic")

def column_mesh(h, rad, kind):
    m = Mesh(); ao = gao(0.55, 80)
    base = [(0, 0), (rad * 1.55, 0), (rad * 1.55, 8), (rad * 1.35, 12), (rad * 1.2, 16), (rad * 1.05, 20), (rad * 1.05, 22)]
    cap_z = h - 34
    shaft = []
    n = 8
    for i in range(n + 1):
        t = i / n; z = 22 + (cap_z - 22) * t
        r_ = rad * (1.0 - 0.10 * t + 0.035 * math.sin(math.pi * t))   # slight entasis
        shaft.append((r_, z))
    cap = [(rad * 0.92, cap_z), (rad * 0.92, cap_z + 4), (rad * 1.25, cap_z + 12), (rad * 1.5, cap_z + 20), (rad * 1.6, cap_z + 24), (rad * 1.6, cap_z + 30), (rad * 1.7, cap_z + 30), (rad * 1.7, h), (0, h)]
    prof = base + shaft + cap
    seg = 24
    m.revolve(fillet(prof, [0] + [0.8] * (len(prof) - 1), 2, closed=True), seg=seg, closed=True, mat=0, crease=50, ao=ao, wear=0.8)
    if kind == "fluted":
        pass
    return m

@piece("column_300", "arch", ["column", "wall"], ["Stone"], coll=[(0, 0, 150, 26, 26, 150)], note="free-standing column 3 m, lathe with entasis")
def p_col3(): return column_mesh(300, 20, "plain")
@piece("column_400", "arch", ["column", "wall"], ["Stone"], coll=[(0, 0, 200, 30, 30, 200)], note="free-standing column 4 m")
def p_col4(): return column_mesh(400, 24, "plain")

# ================================================================= ARCHITECTURE: arches
def arch_mesh(W, spring, rise, depth, T=34, n=11, jamb_mat=0):
    m = Mesh(); D = depth
    Ri = (W * W / 4 + rise * rise) / (2 * rise) if rise < W / 2 - 0.1 else W / 2
    zc = spring + rise - Ri
    alpha = math.asin(min(1.0, (W / 2) / Ri)) if rise < W / 2 - 0.1 else math.pi / 2
    th0 = 90 + math.degrees(alpha); th1 = 90 - math.degrees(alpha)
    gap = 0.7 / Ri
    for i in range(n):
        a = math.radians(th0 + (th1 - th0) * i / n); b = math.radians(th0 + (th1 - th0) * (i + 1) / n)
        a -= gap * (0 if i == 0 else 1) * (1 if b < a else -1) * 0.0
        mid = (i == n // 2)
        t_ = T + (10 if mid else (3 if i % 2 else 0)); d_ = D + (6 if mid else 0)
        if mid: pad = math.radians(1.6) * (1 if b < a else -1); a2 = a + pad; b2 = b - pad
        else: a2 = a; b2 = b
        sg = 1 if b2 < a2 else -1
        a2 -= sg * gap * 0.5; b2 += sg * gap * 0.5
        prof = fillet(rect(Ri - 0.5, -d_ / 2, Ri + t_, d_ / 2), [1.4, 1.4, 1.4, 1.4], 1)
        fr = []
        for ang in [lerp(a2, b2, k / 4.0) for k in range(5)]:                       # four facets a stone: the ring reads as a curve
            fr.append(((0, 0, zc), (math.cos(ang), 0, math.sin(ang)), (0, 1, 0)))
        m.loft(prof, fr, mat=0, var=hash01(n, i, 5), wear=1.0, jit=0.5, seed=i + 100 * n)
    # solid dark backing behind the voussoir joints (recessed 5 cm from both faces): no sky/light shines through the mortar slits, joints stay dark
    nb = n * 4
    bfr = []
    for k in range(nb + 1):
        ang = math.radians(th0 + (th1 - th0) * k / nb)
        bfr.append(((0, 0, zc), (math.cos(ang), 0, math.sin(ang)), (0, 1, 0)))
    m.loft(rect(Ri + 2.0, -(D - 10) / 2, Ri + T - 2.0, (D - 10) / 2), bfr, mat=0, var=0.2, wear=0.0, ao=lambda p: 0.28, jit=0.0, seed=7)
    # jambs
    for sx in (-1, 1):
        z = 0.0; i = 0
        while z < spring - 1:
            sh = 40 if i % 2 == 0 else 28; sh = min(sh, spring - z)
            if spring - (z + sh) < 15: sh = spring - z
            wdt = T + (8 if i % 2 == 0 else 0)
            m.box((sx * (W / 2 + wdt / 2 + 0.3), 0, z + sh / 2), (wdt - 0.8, D - 0.6 + (2 if i % 2 == 0 else 0), sh - 0.8), r=1.6, seg=1, mat=jamb_mat,
                  var=hash01(W, i, sx), jit=0.6, seed=i * 3 + sx + int(W), faces="xXyYZ" if True else "", ao=gao(0.55, 90), cuts=gcuts(z, sh))
            z += sh; i += 1
    # plaster fill above the ring up to the wall top (the arch module is a complete lintel), x in +-(W/2+T)
    Xj = W / 2 + T; Ro = Ri + T
    pts = []
    N_ = 72
    for k in range(N_ + 1):
        x = -Xj + 2 * Xj * k / N_
        zz = zc + math.sqrt(max(0.0, Ro * Ro - x * x)) if abs(x) < Ro else spring
        pts.append((x, max(zz, spring) - 0.5))
    pts += [(Xj, 400.0), (-Xj, 400.0)]
    pts = [pts[0]] + [q for i, q in enumerate(pts[1:], 1) if abs(q[0] - pts[i - 1][0]) + abs(q[1] - pts[i - 1][1]) > 0.01]
    m.loft(fillet(pts, [0] * (len(pts) - 2) + [1.2, 1.2], 1), [((0, -(D - 8) / 2, 0), (1, 0, 0), (0, 0, 1)), ((0, (D - 8) / 2, 0), (1, 0, 0), (0, 0, 1))], mat=1, wear=0.0, var=0.3)   # no wear: the chips read as crumbs in the spandrel
    # spring stone ledge
    for sx in (-1, 1):
        m.box((sx * (W / 2 + T / 2 + 4), 0, spring + 3), (T + 14, D + 3, 6), r=1.6, mat=0, faces="xXyYZz", var=0.6)
    return m

def arch_piece(name, W, spring, rise, depth=104):
    @piece(name, "arch", ["wall", "arch"], ["Stone", "Plaster"], note="arch module (ring + jambs + plaster fill up to 4 m) over a %d cm lane: opening %d wide, springing at %d, intrados apex at %d, depth %d (Y may be scaled 0.4..1)" % (W, W, spring, spring + rise, depth))
    def f(): return arch_mesh(W, spring, rise, depth, n=11 if W < 450 else 15)
arch_piece("arch_300", 300, 190, 150)
arch_piece("arch_400", 400, 150, 190)
arch_piece("arch_500", 500, 255, 90)
arch_piece("arch_600", 600, 235, 105)

# ================================================================= windows, shutters, doors
def window_mesh(W, H, kind):
    m = Mesh(); RV = 11.0                      # the stone surround stands 11 cm out and the glass lies back at the wall: a reveal of 10 cm (it was 3)
    gy, fy = 1.4, 4.0                          # glass and sash
    ao = lambda p: lerp(0.42, 1.0, S(clamp((p[1] - 0.5) / 9.5)))
    sill_w = W + 30
    m.box((0, 9, 3.5), (sill_w, 18, 7), r=1.5, seg=1, mat=0, faces="YZzxXy", var=0.5)
    m.box((0, 6, -3), (sill_w - 18, 11, 6), r=1.0, mat=0, faces="YzxX", var=0.45)
    z0 = 7; jw = 11
    # stone surround
    for sx in (-1, 1):
        z = z0; i = 0; zt = z0 + H - (0 if kind != "arch" else W / 2)
        while z < zt - 1:
            sh = min(34 if i % 2 == 0 else 24, zt - z)
            if zt - (z + sh) < 12: sh = zt - z
            wd = jw + (3 if i % 2 == 0 else 0)
            m.box((sx * (W / 2 + wd / 2 + 1.5), RV / 2 + 0.2 * (i % 2), z + sh / 2), (wd - 0.8, RV, sh - 0.8), r=1.5, seg=1, mat=0, var=hash01(W, i, sx), jit=0.4, seed=i + sx * 9, faces="YZxXz", ao=ao); z += sh; i += 1
    if kind == "arch":
        a = Mesh(); Ri = W / 2 + 1.5
        n = 7
        for i in range(n):
            t0 = math.radians(180 - 180 * i / n - 0.8); t1 = math.radians(180 - 180 * (i + 1) / n + 0.8)
            tt = jw + (2.8 if i == n // 2 else (2 if i % 2 else 0))
            prof = fillet(rect(Ri, 0, Ri + tt, RV + (2 if i == n // 2 else 0)), 1.2, 1)
            a.loft(prof, [((0, 0, 0), (math.cos(t), 0, math.sin(t)), (0, 1, 0)) for t in [lerp(t0, t1, k / 4.0) for k in range(5)]], mat=0, ao=ao, var=hash01(i, 3), jit=0.4, seed=i)
        m.add(a, t=(0, 0, z0 + H - W / 2))
    else:
        m.box((0, RV / 2 + 0.4, z0 + H + 7), (W + 2 * (jw + 4), RV + 0.8, 14), r=1.6, mat=0, faces="YZxXz", var=0.3)
        m.box((0, RV / 2 + 1.6, z0 + H + 16), (W * 0.18, RV + 3.2, 10), r=1.6, mat=0, faces="YZxX", var=0.8)
    # wooden frame + glass
    fw = 5.0; zt = z0 + H
    inner_top = zt - (W / 2 if kind == "arch" else 0)
    m.box((0, gy, z0 + (H - (W / 2 if kind == "arch" else 0)) / 2 + 0), (W - 0.4, 1.4, H - (W / 2 if kind == "arch" else 0)), r=0, mat=2, faces="Y")
    if kind == "arch":
        g = Mesh(); g.revolve([(0, 0), (W / 2 - 0.2, 0), (W / 2 - 0.2, 1.4), (0, 1.4)], seg=28, a0=0, a1=180, closed=True, mat=2)
        g.xform(rot(90, 0, 0)); m.add(g, t=(0, gy + 0.7, inner_top))
        fr_ = Mesh(); fr_.loft(fillet(rect(W / 2 - fw, fy - 2.6, W / 2 + 0.6, fy + 2.6), 0.9, 1), [((0, 0, 0), (math.cos(t), 0, math.sin(t)), (0, 1, 0)) for t in [math.pi * (1 - k / 28.0) for k in range(29)]], mat=1, var=0.5, ao=ao); m.add(fr_, t=(0, 0, inner_top))   # bent sash
    bars = [((0, fy, z0 + 2.4), (W, 5.2, 4.8)), ((-W / 2 + fw / 2, fy, z0 + H / 2 - (W / 4 if kind == 'arch' else 0)), (fw, 5.2, H - (W / 2 if kind == 'arch' else 0))), ((W / 2 - fw / 2, fy, z0 + H / 2 - (W / 4 if kind == 'arch' else 0)), (fw, 5.2, H - (W / 2 if kind == 'arch' else 0)))]
    for c, sz in bars: m.box(c, sz, r=0.9, mat=1, faces="YZzxX", var=0.5, ao=ao)
    if kind != "arch": m.box((0, fy, zt - 2.4), (W, 5.2, 4.8), r=0.9, mat=1, faces="YzxX", ao=ao)
    mh = (H - (W / 2 if kind == "arch" else 0)) if kind != "double" else H
    m.box((0, fy + 0.4, z0 + mh * 0.56), (W - 6, 4.4, 3.2), r=0.7, mat=1, faces="YZzxX", var=0.55, ao=ao)  # transom bar
    m.box((0, fy + 0.4, z0 + mh * 0.5), (3.2, 4.4, mh - 6), r=0.7, mat=1, faces="YxX", var=0.5, ao=ao)      # mullion
    if kind == "double":
        for sx in (-1, 1): m.box((sx * W / 4, fy + 0.4, z0 + mh * 0.5), (3.2, 4.4, mh - 6), r=0.7, mat=1, faces="YxX", ao=ao)
    if kind == "bars":
        for k in range(-3, 4): m.box((k * (W - 10) / 6, 7.5, z0 + H / 2), (1.8, 2.4, H - 4), r=0.5, seg=1, mat=3, faces="YxXZz", var=0.5)
        for zz in (0.25, 0.75): m.box((0, 7.5, z0 + H * zz), (W - 4, 2.4, 2.4), r=0.5, mat=3, faces="YZzxX")
    return m

def win_piece(name, W, H, kind, note):
    @piece(name, "arch", ["wall", "window"], ["Stone", "PaintCream", "Glass", "Iron"], note=note)
    def f(): return window_mesh(W, H, kind)
win_piece("window_a", 90, 140, "rect", "rectangular window with stone surround, 90x140 opening, sill and lintel with keystone")
win_piece("window_b", 80, 170, "arch", "arched window 80x170")
win_piece("window_c", 60, 60, "bars", "small barred window 60x60")
win_piece("window_d", 130, 140, "double", "double window 130x140")

def shutter_leaf(w, h, louver=True, open_=False):
    """leaf 6.6 cm thick: thin back, stiles and rails of full depth, slanted slats set 4 cm into the frame"""
    m = Mesh(); T_ = 6.6; fw = 6.5
    m.box((0, 0.4, h / 2), (w, 0.8, h), r=0, mat=0, faces="YZzxX", var=0.15, ao=lambda p: 0.30)
    for s_ in (-1, 1): m.box((s_ * (w / 2 - fw / 2), T_ / 2, h / 2), (fw, T_, h), r=1.0, mat=0, faces="YZzxX", var=0.45 + 0.1 * s_, cuts={2: [-h * 0.3, 0, h * 0.3]})
    for k, zz in enumerate((fw * 0.62, h * 0.5, h - fw * 0.62)): m.box((0, T_ / 2 - 0.15, zz), (w - 2 * fw + 0.8, T_ - 0.3, fw * (1.24 if k != 1 else 0.95)), r=0.9, mat=0, faces="YZz", var=0.6 - 0.1 * k)
    if louver:
        lo = (fw * 1.24 + 0.4, h * 0.5 + fw * 0.475 + 0.4); hi = (h * 0.5 - fw * 0.475, h - fw * 1.24)
        for a, b in zip(lo, hi):
            n = max(1, int(round((b - a) / 6.6))); st = (b - a) / n
            for i in range(n):
                sl = Mesh(); y0, y1 = 0.7, T_ - 0.9
                sl.extrude(fillet([(y0, st * 1.05), (y1, 0.1), (y1 + 0.3, 1.0), (y1 * 0.62, st * 0.62 + 1.0), (y0, st * 1.05 + 1.2)], [0, 0.4, 0.5, 2.5, 0], 2), -(w - 2 * fw) / 2 - 0.2, (w - 2 * fw) / 2 + 0.2, mat=0, wear=0.8, var=0.35 + 0.4 * hash01(i, int(a)), ao=lambda p: lerp(0.40, 1.0, clamp((p[1] - 0.7) / 4.6)))
                m.add(sl, t=(0, 0, a + i * st))
    return m

def shutters(W, H, open_):
    m = Mesh(); lw = W / 2 + 0.6
    if not open_:
        for sx in (-1, 1): m.add(shutter_leaf(lw - 0.5, H), t=(sx * (lw / 2), 6.0, 7))
        for sx in (-1, 1): m.box((sx * lw / 2 * 1.0, 5.2, 7 + H * 0.35), (lw - 1, 2.0, 2.0), r=0.5, mat=1, faces="YZzxX") if False else None
    else:
        for sx in (-1, 1): m.add(shutter_leaf(lw - 0.5, H), R=rot(0, 0, 0), t=(sx * (W / 2 + 14 + lw / 2), 0.2, 7))
        for sx in (-1, 1):   # iron hinges
            for zz in (0.18, 0.82): m.box((sx * (W / 2 + 12), 3.0, 7 + H * zz), (4.0, 3.2, 3.2), r=0.6, mat=1, faces="YZzxX", var=0.5)
    return m

@piece("shutters_closed", "arch", ["wall", "window"], ["PaintTeal", "Iron"], note="pair of louvred shutters closed over a 90x140 window, 6 proud")
def p_sh_c(): return shutters(90, 140, False)
@piece("shutters_open", "arch", ["wall", "window"], ["PaintTeal", "Iron"], note="pair of louvred shutters open flat against the wall beside a 90 wide window")
def p_sh_o(): return shutters(90, 140, True)

def door_mesh(kind):
    m = Mesh(); W = 120; H = 230
    ao = gao(0.55, 80)
    if kind == "arch":
        spring = 170; Wd = 120
        m.add(arch_mesh(Wd, spring, Wd / 2, 18, T=20, n=9), t=(0, 0, 0)) if False else None
        # stone surround ring (thin) + jambs
        a = arch_mesh(Wd, spring, 60, 14, T=22, n=9); m.add(a, t=(0, 7, 0))
        # door leaf: separate vertical planks within the opening, arched top by clipping plank height
        n = 8; pw = Wd / n
        for i in range(n):
            x = -Wd / 2 + pw * (i + 0.5)
            yf = 10.2 + (hash01(i, 1) - 0.5) * 0.8                                   # 3-4 cm behind the face of the stones
            arch_plank(m, x - pw / 2 + 0.3, x + pw / 2 - 0.3, 5.5, yf, spring, Wd / 2 + 0.6, mat=1, var=hash01(i, 5), ao=ao)
        arch_plank(m, -Wd / 2 - 0.3, Wd / 2 + 0.3, 3.4, 9.0, spring, Wd / 2 + 0.6, mat=1, var=0.05, ao=lambda p: 0.3, n=20)   # dark behind the joints of the boards
        for zz in (38, 118, 170):
            hw = Wd - 8 - (14 if zz > 150 else 0)
            m.box((0, 10.8, zz), (hw, 2.0, 11), r=0.7, mat=2, faces="YZzxX", var=0.5)
            for k in range(-int(hw / 20), int(hw / 20) + 1):
                m.box((k * 20.0, 12.0, zz + 0), (3.4, 1.4, 3.4), r=0.5, mat=2, faces="YZ", var=0.5)
        # ring handle
        rg = Mesh(); rg.sweep([(c[0] * 0.9, c[1] * 0.9) for c in circle(1.0, 6)], [(math.cos(t) * 5.5, 0, math.sin(t) * 5.5) for t in [2 * math.pi * k / 14 for k in range(14)]], up=(0, 1, 0), closed_path=True, mat=2, crease=60)
        m.add(rg, t=(Wd * 0.28, 13.5, 108)); m.box((Wd * 0.28, 12.4, 114), (7, 2, 7), r=1.0, mat=2, faces="YZzxX")
        m.box((0, 5, 2), (Wd + 4, 10, 4), r=1.0, mat=0, faces="YZxX", var=0.5) if False else None
    elif kind == "panel":
        Wd = 110; Hd = 220
        m.box((0, 6.5, 0.8), (Wd + 34, 13, 1.6), r=0.3, mat=0, faces="Y") if False else None
        for sx in (-1, 1): m.box((sx * (Wd / 2 + 11), 5.5, Hd / 2 + 4), (18, 11, Hd + 8), r=2.0, seg=1, mat=0, faces="YZxXz", var=0.3 + 0.2 * sx, ao=ao, cuts=gcuts(0, Hd + 8, (30, 80, 140)))
        m.box((0, 6.0, Hd + 12), (Wd + 52, 12, 20), r=2.0, mat=0, faces="YZxXz", var=0.5)
        m.box((0, 10, Hd + 26), (Wd + 70, 20, 8), r=1.6, mat=0, faces="YZxXz", var=0.6)
        m.box((0, 9.2, Hd / 2), (Wd, 5.0, Hd), r=1.0, mat=1, faces="YZxXz", ao=ao, cuts=gcuts(0, Hd, (30, 80, 140)))     # painted slab
        # raised panels: 2 columns x 3 rows, top row glazed small
        pw = (Wd - 30) / 2; z = 12
        rows = [(70, 0), (70, 0), (56, 1)]
        for rh, gl in rows:
            for cx in (-1, 1):
                m.box((cx * (pw / 2 + 4), 12.4, z + rh / 2 + 6), (pw - 2, 2.6, rh - 4), r=1.4, seg=1, mat=1, faces="YZzxX", var=0.5 + 0.1 * cx)
                m.box((cx * (pw / 2 + 4), 13.6, z + rh / 2 + 6), (pw - 16, 1.0, rh - 18), r=0.8, mat=1, faces="YZzxX", var=0.6)
            z += rh + 4
        for k in range(2): m.box((0, 7.5, 118 + k * 3), (Wd - 4, 1.8, 4), r=0.6, mat=1, faces="YZzxX") if False else None
        m.cyl((Wd / 2 - 12, 14.0, 108), 3.0, 4.0, 10, r=0.6, mat=2); m.box((Wd / 2 - 12, 16.4, 108), (4, 4, 14), r=1.2, mat=2, faces="YZzxX")
    else:  # gate
        Wd = 200; Hd = 220
        for sx in (-1, 1): m.box((sx * (Wd / 2 + 10), 5.5, Hd / 2), (20, 11, Hd), r=2.0, seg=1, mat=0, faces="YZxXz", ao=ao, cuts=gcuts(0, Hd, (30, 80, 140)), var=0.4 + sx * 0.1)
        m.box((0, 6, Hd + 10), (Wd + 60, 12, 20), r=2.0, mat=0, faces="YZxXz", var=0.5)
        n = 20
        for i in range(n):
            x = -Wd / 2 + (i + 0.5) * Wd / n
            m.box((x, 10.0, Hd / 2 - 4), (2.2, 2.2, Hd - 10), r=0.5, seg=1, mat=1, faces="YxXZ", var=0.5)
            sp = Mesh(); sp.revolve([(0, 0), (1.9, 0), (1.9, 1), (0.2, 9), (0, 10)], seg=5, closed=True, mat=1, crease=70)
            m.add(sp, t=(x, 10.0, Hd - 9))
        for zz in (10, 70, 140, Hd - 18): m.box((0, 10.0, zz), (Wd, 2.6, 4.0), r=0.7, mat=1, faces="YZzxX", var=0.5)
        # scroll in the middle
        pth = [(math.cos(t) * 14 * (1 - t / 9.0), 0, 118 + math.sin(t) * 14 * (1 - t / 9.0)) for t in [k * 0.45 for k in range(20)]]
        sc = Mesh(); sc.sweep(circle(1.3, 6), pth, up=(0, 1, 0), mat=1, crease=60); m.add(sc, t=(-20, 11.8, 0)); m.add(sc, t=(20, 11.8, 0), mirror_x=True)
    return m

@piece("door_arch", "arch", ["wall", "door"], ["Stone", "Wood", "Iron"], note="arched plank door 120 wide in stone ring with iron straps")
def p_door_arch(): return door_mesh("arch")
@piece("door_panel", "arch", ["wall", "door"], ["Stone", "PaintTeal", "Iron"], note="painted panel door 110x220 with stone pilasters and pediment")
def p_door_panel(): return door_mesh("panel")
@piece("gate_iron", "arch", ["wall", "door"], ["Stone", "Iron"], note="wrought iron double gate 200 wide, spear tops, scrolls")
def p_gate(): return door_mesh("gate")

# ================================================================= balcony, awning, lamp, pipe, chimney
@piece("balcony_a", "arch", ["wall", "balcony"], ["Stone", "Iron"], note="balcony 200x80, slab on corbels, wrought-iron railing 100 high; place at z>=280")
def p_balcony():
    m = Mesh(); Wd = 200; Dp = 80
    m.box((0, Dp / 2 - 6, 0), (Wd, Dp + 6, 12), r=2.0, seg=1, mat=0, faces="XxyYZz", var=0.5)
    for sx in (-1, 1):
        for k in range(2):
            x = sx * (Wd / 2 - 24 - k * 70) if k == 0 else sx * (Wd / 2 - 24 - 60)
        x = sx * (Wd / 2 - 22)
        cb = Mesh(); cb.extrude(fillet([(-4, 0), (4, 0), (4, 2), (28, 2), (50, -12), (22, -34), (-4, -34)], [0, 1, 1, 2, 3, 3, 0], 2), -7, 7, mat=0, wear=1.0)
        m.add(cb, R=rot_z(0), t=(x, 0, -6))
        m.add(cb, t=(sx * 8 * 0, 0, -6)) if False else None
    cb = Mesh(); cb.extrude(fillet([(-4, 0), (4, 0), (4, 2), (30, 2), (55, -14), (24, -40), (-4, -40)], [0, 1, 1, 2, 3, 3, 0], 2), -8, 8, mat=0, wear=1.0)
    m.add(cb, t=(0, 0, -6))
    # railing
    rh = 100; ox = Wd / 2 - 4; oy = Dp - 5
    path = [(-ox, 2.5), (ox, 2.5), (ox, oy), (-ox, oy), (-ox, 2.5)]
    for (x0, y0), (x1, y1) in zip(path[:-1], path[1:]):
        L = math.hypot(x1 - x0, y1 - y0); ux, uy = (x1 - x0) / L, (y1 - y0) / L
        ang = math.degrees(math.atan2(uy, ux))
        seg = Mesh()
        seg.box((L / 2, 0, rh - 2), (L, 4.5, 4.0), r=1.2, mat=1, faces="XxYyZz", var=0.5)
        seg.box((L / 2, 0, 8.5), (L, 3.0, 3.0), r=0.7, mat=1, faces="XxYyZz", var=0.5)
        seg.box((L / 2, 0, 40), (L, 2.2, 2.2), r=0.5, mat=1, faces="XxYyZz", var=0.5) if False else None
        nb = max(2, int(L / 15))
        for i in range(nb + 1):
            x = i * L / nb
            seg.box((x, 0, 9.5 + 38), (2.4, 2.4, 76), r=0, mat=1, faces="XxYy", var=0.5)
            seg.box((x, 0, 9.5 + 40), (4.6, 4.6, 5), r=0, mat=1, faces="XxYyZz", var=0.5)
        if (x0, y0) == (-ox, 2.5) and (x1, y1) == (ox, 2.5): pass
        m.add(seg, R=rot_z(ang), t=(x0, y0, 6))
    for (x, y) in path[:-1]: m.box((x, y, 56), (5.0, 5.0, 104), r=1.4, mat=1, faces="XxYyZ", var=0.5)
    return m

@piece("awning_a", "arch", ["wall", "awning", "life"], ["Fabric", "Iron"], note="striped awning 250x130 on iron arms; attach at z>=285 so that the lower edge stays above 2.5 m")
def p_awning():
    m = Mesh(); Wd = 250
    prof = []   # profile along the slope (y,z): sloped top then front valance; thin fabric
    top = [(0, 0), (30, -8), (70, -20), (110, -34), (130, -40)]
    fr = [(130, -40), (131, -52), (130, -62)]
    outer = top + fr
    inner = [(y - 0.0, z - 1.8) for (y, z) in reversed(outer)]
    # scalloped valance: build as extrusions of a shell along X in segments with sine hang
    nseg = 10
    for i in range(nseg):
        x0 = -Wd / 2 + i * Wd / nseg; x1 = x0 + Wd / nseg
        sh = Mesh(); sh.extrude(fillet(outer + inner, 0.5, 1), x0, x1, mat=0, crease=50, wear=0.0)
        m.add(sh)
    # fabric folds: ribs bars underneath
    for sx in (-1, 1):
        arm = Mesh(); arm.sweep(circle(1.2, 6), [(0, 0, 0), (40, 0, -4), (80, 0, -16), (120, 0, -30), (130, 0, -41)], up=(0, 1, 0), mat=1, crease=60)
        # arm path was authored in (x=y-out,z) so rotate to (y out)
        arm.xform(rot_z(90)); m.add(arm, t=(sx * (Wd / 2 - 6), 0, -3))
    m.box((0, 2.5, 0), (Wd + 6, 5, 3.2), r=1.0, mat=1, faces="YyZzxX", var=0.5)
    m.box((0, 131, -41), (Wd, 2.6, 2.6), r=0.8, mat=1, faces="YyZzxX", var=0.5)
    return m

@piece("wall_lamp", "arch", ["wall", "lamp"], ["Iron", "Lamp"], note="iron bracket lantern with glass; emissive; place at z about 300")
def p_lamp():
    m = Mesh()
    m.box((0, 1.2, 0), (7, 2.4, 22), r=1.0, mat=0, faces="YZzxX", var=0.5)
    arm = Mesh(); arm.sweep(circle(1.3, 6), [(0, 0, 0), (0, 10, 2), (0, 22, 4), (0, 30, 0), (0, 31, -8)], up=(1, 0, 0), mat=0, crease=60); m.add(arm, t=(0, 2, 2))
    # curl under the arm
    cu = Mesh(); cu.sweep(circle(1.0, 6), [(0, 0, 0), (0, 8, -9), (0, 18, -12), (0, 24, -9), (0, 22, -3)], up=(1, 0, 0), mat=0, crease=60); m.add(cu, t=(0, 2, -4))
    lan = Mesh(); lan.revolve([(0, 0), (4.5, 0), (5.2, 2), (7, 14), (7, 22), (0, 22)], seg=10, closed=True, mat=1, crease=60)
    cap = Mesh(); cap.revolve([(0, 0), (8, 0), (7, 2), (3, 7), (1.6, 9), (1.6, 12), (0, 13)], seg=10, closed=True, mat=0, crease=60)
    m.add(lan, t=(0, 33, -26)); m.add(cap, t=(0, 33, -4))
    for k in range(4):
        a = k * 90 + 45; bar = Mesh(); bar.box((7.0, 0, 11), (1.2, 1.2, 22), r=0.3, mat=0)
        m.add(bar, R=rot_z(a), t=(0, 33, -26))
    return m

@piece("drain_pipe", "arch", ["wall", "pipe"], ["Terracotta", "Iron"], note="drain pipe 4 m with brackets and a hopper head, 9 proud")
def p_pipe():
    m = Mesh(); R_ = 4.6; y = R_ + 1.5
    m.revolve([(0, 0), (R_, 0), (R_, 372), (R_ + 1.2, 374), (R_ + 1.2, 378), (R_, 380), (0, 380)], seg=12, closed=True, mat=0, crease=50)
    m.xform(t=(0, y, 0))
    for zz in (20, 130, 240, 350):
        br = Mesh(); br.revolve([(R_ - 0.1, 0), (R_ + 1.2, 0), (R_ + 1.2, 4), (R_ - 0.1, 4)], seg=12, closed=True, mat=1, crease=50)
        m.add(br, t=(0, y, zz)); m.box((0, 0.9, zz + 2), (2.0, 3.0, 4.0), r=0.4, mat=1, faces="YyZz")
    hop = Mesh(); hop.revolve([(0, 0), (6, 0), (9, 14), (12, 24), (12, 26), (0, 26)], seg=8, closed=True, mat=1, crease=60)
    m.add(hop, t=(0, y, 380)) if False else m.add(hop, t=(0, y, 372))
    m.box((0, 10, 400), (16, 20, 3), r=0.5, mat=1, faces="YZ") if False else None
    # elbow at the foot
    el = Mesh(); el.sweep(circle(R_, 10), [(0, 0, 0), (0, 4, -6), (0, 10, -9), (0, 18, -10)], up=(1, 0, 0), mat=0, crease=60)
    m.add(el, t=(0, y, 12))
    return m

@piece("chimney_a", "arch", ["roof", "chimney"], ["Trim", "Terracotta", "Stone"], note="chimney stack 60x60x150 with stone cap and two clay pots (stands on a roof)")
def p_chimney():
    m = Mesh()
    m.box((0, 0, 70), (60, 60, 140), r=2.0, seg=1, mat=0, var=0.4, faces="XxYyZ")
    for z in (30, 78, 118): m.box((0, 0, z), (63, 63, 3.2), r=0.9, mat=2, faces="XxYyZz") if False else None
    m.box((0, 0, 143), (72, 72, 8), r=2.0, mat=2, faces="XxYyZz", var=0.5)
    m.box((0, 0, 150), (64, 64, 6), r=1.6, mat=2, faces="XxYyZ", var=0.6)
    for sx in (-1, 1):
        pot = Mesh(); pot.revolve([(0, 0), (11, 0), (11, 16), (13, 20), (12, 26), (0, 26)], seg=14, closed=True, mat=1, crease=50)
        m.add(pot, t=(sx * 14, 0, 153))
    return m

# ================================================================= roofs, low walls, stairs
@piece("gable_wall", "arch", ["wall", "roof"], ["Plaster", "Trim", "Terracotta"], note="gable end 1000 wide, rise 266 (pitch 28 deg), 40 thick, rake trim; the base is at the wall top")
def p_gable():
    m = Mesh(); Wd = 1000; rise = 266
    m.loft([(-Wd / 2, 0), (Wd / 2, 0), (0, rise)], [((0, -20, 0), (1, 0, 0), (0, 0, 1)), ((0, 20, 0), (1, 0, 0), (0, 0, 1))], mat=0, wear=0.5, var=0.3)
    ang = math.degrees(math.atan2(rise, Wd / 2)); Ls = math.hypot(Wd / 2, rise)
    for sx in (-1, 1):
        b = Mesh(); b.box((0, 0, 0), (Ls + 10, 46, 14), r=2.4, seg=2, mat=1, faces="XxYyZz", var=0.5 + 0.1 * sx)
        m.add(b, R=rot_y(-sx * ang), t=(-sx * Wd / 4, 0, rise / 2 + 7))
    return m

def tile_mesh(L=40.0, W=15.5, idx=0, mat=0):
    t = Mesh(); R_ = W / 2
    outer = [(-R_, 0), (-R_ * 0.8, R_ * 0.66), (-R_ * 0.4, R_ * 0.93), (0, R_), (R_ * 0.4, R_ * 0.93), (R_ * 0.8, R_ * 0.66), (R_, 0)]
    th = 1.1
    inner = [(x * 0.92, max(0.0, z - th)) for x, z in reversed(outer)]
    prof = outer + inner
    fr = []
    for i, (s, x) in enumerate(((1.0, 0.0), (0.93, L))):
        fr.append(((0, x, 0), (s, 0, 0), (0, 0, 1)))
    t.loft(prof, fr, mat=mat, crease=45, wear=0.8, var=hash01(idx, 11))
    return t

def eave_tile(L, W, idx, mat):
    """barrel tile of the lowest row, seen from the street: 2.4 cm thick with a rounded front lip"""
    t = Mesh(); R_ = W / 2; n = 12; th = 2.4; out = []; inn = []
    for k in range(n + 1):
        a = math.pi * (1 - k / float(n)); c, s_ = math.cos(a), math.sin(a); out.append((R_ * c, R_ * s_)); inn.append(((R_ - th) * c, max(0.0, (R_ - th) * s_)))
    prof = out + inn[::-1]
    t.loft(prof, [((0, y, 0), (k, 0, 0), (0, 0, 1)) for k, y in ((1.0, 0.0), (0.985, 0.0 + L * 0.35), (0.95, L * 0.92), (0.925, L))], mat=mat, crease=50, wear=0.9, var=hash01(idx, 11))
    return t

def roof_plane(Wd, Ls, pitch, seed):
    """Tiles lying on a plane sloping up in +Y... local: X along the eaves, the slope climbs from y=0,z=0; rows overlap."""
    m = Mesh(); P = math.radians(pitch)
    pan = Mesh(); pan.box((0, Ls / 2, -1.2), (Wd, Ls + 2, 2.4), r=0.8, mat=1, var=0.3, faces="ZzXx") if False else None
    ncol = int(round(Wd / 16.6)); pitch_x = Wd / ncol
    rows = int(Ls / 31.0) + 1
    # dark under layer (pans) as gentle channels: flat slab
    m.box((0, Ls / 2, -0.8), (Wd - 0.4, Ls + 4, 1.6), r=0.4, mat=1, var=0.2, faces="ZXx").xform(rot(0, 0, 0)) if False else None
    sl = Mesh(); sl.box((0, 0, 0), (Wd - 0.4, Ls + 2, 2), r=0.5, mat=1, var=0.2, faces="ZXx")
    layer = Mesh()
    for r_ in range(rows):
        y0 = r_ * 31.0
        for c in range(ncol):
            x = -Wd / 2 + pitch_x * (c + 0.5)
            k = hash01(seed, r_, c)
            tl = tile_mesh(40.0, 15.2, r_ * 19 + c)
            rr = hash01(seed * 977 + r_ * 131 + c * 7, 2); r2 = hash01(seed * 31 + c * 977 + r_ * 5, 4)
            vtile = 0.0 if rr < 0.09 else (1.0 if rr < 0.19 else 0.22 + 0.40 * r2)          # few lighter / darker tiles, the rest a soft spread
            moss = (0.35 + 0.65 * hash01(r_, c, seed, 8)) if (r_ == 0 and hash01(c, seed, 3) < 0.55) else (0.25 * hash01(r_, c, seed, 9) if (r_ == 1 and hash01(c, seed, 5) < 0.25) else 0.0)
            tl.C = [(cc[0], cc[1], vtile, 1.0 - moss) for cc in tl.C]
            yaw = (hash01(seed, r_, c, 3) - 0.5) * 3.0
            layer.add(tl, R=rot(0, 0, yaw), t=(x + (hash01(seed, r_, c, 5) - 0.5) * 0.8, y0 + (k - 0.5) * 1.2, 0.8 + 0.9 * (r_ % 2) * 0 + (hash01(seed, c, r_, 9) - 0.5) * 0.5))
    layer.add(sl, t=(0, Ls / 2, -1.2))
    m.add(layer, R=rot(pitch, 0, 0)) if False else None
    layer.xform(R=rot_x(pitch))
    return layer

@piece("roof_tiles", "arch", ["roof"], ["Terracotta", "StoneDark"], note="barrel-tile roof plane 100 wide x 200 on the slope, pitch 28 degrees; the slope climbs along +Y (away from the eaves)")
def p_roof(): return roof_plane(100, 200, 28, 1)
@piece("roof_tiles_b", "arch", ["roof"], ["Clay", "StoneDark"], note="barrel-tile roof, lighter clay variant")
def p_roof_b(): return roof_plane(100, 200, 28, 2)

@piece("roof_ridge", "arch", ["roof"], ["Terracotta"], note="ridge cap, 100 long, 22 high")
def p_ridge():
    m = Mesh()
    for i in range(3):
        t = Mesh(); R_ = 11
        prof = [(-R_ * 1.1, 0), (-R_ * 0.8, R_ * 1.0), (-R_ * 0.35, R_ * 1.45), (0, R_ * 1.5), (R_ * 0.35, R_ * 1.45), (R_ * 0.8, R_ * 1.0), (R_ * 1.1, 0)]
        inner = [(x * 0.9, max(0.0, z - 1.4)) for x, z in reversed(prof)]
        t.loft(prof + inner, [((0, 0, 0), (1, 0, 0), (0, 0, 1)), ((0, 34, 0), (1, 0, 0), (0, 0, 1))], mat=0, crease=45, wear=0.9, var=hash01(i, 3))
        t.xform(R=rot_z(-90))
        m.add(t, t=(-50 + i * 33.4, 0, 0))
    return m

@piece("roof_eave", "arch", ["roof", "trim"], ["Trim", "Terracotta", "WoodDark"], note="eave: fascia board, rafter tails and a tile overhang, 100 long, 30 proud")
def p_eave():
    m = Mesh()
    m.extrude(fillet([(0, 0), (8, 0), (8, 12), (6, 14), (0, 14)], [0, 0.8, 0.8, 0.8, 0], 1), -50, 50, mat=0, wear=0.7)
    for i in range(6):                                                                      # rafter tails with a curved cut
        x = -50 + 8.33 + i * 16.7
        m.extrude(fillet([(0, 3), (13, 3), (18, 5.2), (22, 4.6), (28, 6.2), (28, 9), (0, 9)], [0, 1.5, 2.5, 2.5, 0.8, 0.8, 0], 3), x - 3, x + 3, mat=2, wear=0.9, var=hash01(i, 8), crease=50)
    row = Mesh()
    for c in range(6):
        row.add(eave_tile(36.0, 15.2, c, 1), t=(-50 + 8.33 + c * 16.7, 0, 0))
    row.xform(R=rot_x(-14)); m.add(row, t=(0, 0, 14))
    return m

def lowwall(L, h, kind):
    m = Mesh(); ao = gao(0.5, 60); t = 34
    if kind == "wall":
        blocks_x(m, -L / 2, L / 2, 0, 26, -t / 2, t / 2, [52, 34, 64], 21, 0, r=1.6, ao=ao, faces="YyZxX")
        m.box((0, 0, 26 + 30), (L - 1, t - 5, 60), r=1.4, mat=1, var=0.4, faces="YyZxX", ao=ao, cuts=gcuts(26, 60, (6, 20)))
        m.extrude(fillet([(-t / 2 - 3.5, 0), (t / 2 + 3.5, 0), (t / 2 + 3.5, 4), (t / 2 + 1, 9), (-t / 2 - 1, 9), (-t / 2 - 3.5, 4)], [1, 1, 0.8, 1.4, 1.4, 0.8], 1), -L / 2 + 0.5, L / 2 - 0.5, mat=0, wear=1.0)
        # (cap is extruded along X with its profile in (y,z); fix orientation below)
    return m

def lowwall_mesh(L, h=100, pier=False):
    m = Mesh(); ao = gao(0.5, 60); t = 36 if not pier else 52
    body_h = h - 12
    if not pier:
        blocks_x(m, -L / 2, L / 2, 0, 28, -t / 2, t / 2, [56, 38, 66], 21, 0, r=1.6, ao=ao, faces="YyZxX")
        m.box((0, 0, 28 + (body_h - 28) / 2), (L - 0.6, t - 5, body_h - 28), r=1.4, mat=1, var=0.4, faces="YyZxX", ao=ao, cuts=gcuts(28, body_h - 28, (8, 30)))
    else:
        blocks_x(m, -t / 2, t / 2, 0, 34, -t / 2, t / 2, [t], 22, 0, r=1.8, ao=ao, faces="YyZxX")
        m.box((0, 0, 34 + (body_h + 30 - 34) / 2), (t - 6, t - 6, body_h + 30 - 34), r=1.6, mat=1, var=0.5, faces="XxYyZ", ao=ao, cuts=gcuts(34, body_h - 4, (8, 30)))
    cw = (L if not pier else t) + 6; cd = t + 8
    cap = Mesh(); cap.box((0, 0, 0), (cw, cd, 12), r=2.4, seg=2, mat=0, var=0.55, faces="XxYyZz")
    m.add(cap, t=(0, 0, body_h + (30 if pier else 0) + 6))
    return m

@piece("lowwall_100", "arch", ["cover", "prop", "wall"], ["Stone", "Trim"], coll=[(0, 0, 50, 54, 22, 50)], note="low wall 100 high, 100 long, 36 thick, stone cap; place end to end")
def p_lw(): return lowwall_mesh(100, 100)
@piece("lowwall_pier", "arch", ["cover", "prop", "wall"], ["Stone", "Trim"], coll=[(0, 0, 65, 29, 29, 65)], note="end pier 52x52x130 for the low wall")
def p_lwp(): return lowwall_mesh(52, 100, True)

def stairs_mesh(W, rise, steps, run=30, ramp=False):
    m = Mesh(); sh = rise / steps; ao = gao(0.55, 50)
    for i in range(steps):
        z1 = (i + 1) * sh
        m.box((0, i * run + run / 2 - 1.0, z1 / 2), (W - 40 - 0.6, run + 2, z1 - 0.5), r=1.6, seg=1, mat=0, var=hash01(i, 3, W), jit=0.4, seed=i, faces="YZxX" if True else "", ao=ao, cuts=gcuts(0, z1, (18, 45)))
        m.box((0, i * run + run * 0.35 - 3, z1 - 1.0), (W - 40, 5, 3), r=1.2, mat=0, faces="XxYZz", var=0.6) if False else None
    # stringers: stone walls following the slope, stepped top
    for sx in (-1, 1):
        for i in range(steps):
            z1 = (i + 1) * sh + 16
            m.box((sx * (W / 2 - 10), i * run + run / 2, z1 / 2), (20 - 0.6, run - 0.6 + 0.0, z1 - 0.5), r=1.6, mat=0, var=hash01(i, sx, 5), jit=0.4, seed=i + 40 * sx, faces="XxYyZ", ao=gao(0.55, 60), cuts=gcuts(0, z1, (18, 45)))
        m.box((sx * (W / 2 - 10), steps * run / 2, rise + 17.5), (26, steps * run + 4, 7), r=2.0, mat=0, faces="XxYyZz", var=0.6) if False else None
    return m

def ramp_mesh(W, rise, run):
    m = Mesh(); ao = gao(0.55, 50); ang = math.atan2(rise, run); Ls = math.hypot(run, rise)
    slab = Mesh(); slab.box((0, 0, 0), (W - 40, Ls + 2, 10), r=1.6, mat=0, faces="YyZzXx", var=0.5, ao=None)
    # surface slab laid on the slope, grooves as separate transverse strips for the stone look
    n = int(Ls / 40)
    for i in range(n):
        s = Mesh(); s.box((0, 0, 0), (W - 40 - 0.6, Ls / n - 0.8, 8), r=1.2, mat=0, var=hash01(i, 4), jit=0.3, seed=i, faces="YyZXx")
        yy = -Ls / 2 + (i + 0.5) * Ls / n
        s.xform(t=(0, yy, 0)); slab.P = slab.P if i else slab.P
        m.add(s, R=rot_x(math.degrees(ang)), t=(0, run / 2, rise / 2 - 4 * math.cos(ang)))
    for sx in (-1, 1):
        k = Mesh()
        prof = [(0, 0), (run, 0), (run, rise + 18), (0, 18)]
        k.extrude(fillet(prof, [0.8, 0.8, 1.6, 1.6], 1), -10, 10, mat=0, wear=1.0, ao=None)
        # extrude along X with (y,z) profile: y = along ramp
        m.add(k, t=(sx * (W / 2 - 10), 0, 0))
    return m

@piece("stairs_200x100", "arch", ["stairs"], ["Stone"], note="stairs 200 wide, rise 100 in 5 steps, run 150 (30 per step), stone stringers; climbs along +Y")
def p_st1(): return stairs_mesh(200, 100, 5)
@piece("stairs_300x150", "arch", ["stairs"], ["Stone"], note="stairs 300 wide, rise 150 in 8 steps (18.75), run 240")
def p_st2(): return stairs_mesh(300, 150, 8)
@piece("ramp_300x100", "arch", ["stairs", "ramp"], ["Stone"], note="ramp 300 wide, rise 100 over run 300, stone kerbs; climbs along +Y")
def p_ramp(): return ramp_mesh(300, 100, 300)

# ================================================================= cover props
def plank_box(m, c, size, seed, mat_board=0, mat_post=1, slats=True, gap=0.8, orient="z"):
    pass

def crate_handle(m, x, zc, mat=3):
    """wooden cleat to lift the crate by, on an X face (a thin rope loop fell apart into dots at a distance)"""
    m.box((x, 0, zc), (5.0, 26, 6.0), r=0.8, seg=1, mat=1, faces="xXyYZz", var=0.8)
    m.box((0, 0, 50), (2, 2, 2), r=0, mat=mat, faces="Z")      # inside the body: keeps the material slot in use

def arrow_mark(m, x, y, z, face_dir, mat):
    """stencil arrow (no text) on a Y face; face_dir +1 front / -1 back"""
    a = Mesh()
    a.box((0, 0, 0), (4.2, 0.9, 24), r=0, mat=mat, faces="Yy", var=0.5)
    for sx in (-1, 1):
        b = Mesh(); b.box((0, 0, 0), (3.6, 0.9, 13), r=0, mat=mat, faces="Yy", var=0.5); b.xform(R=rot_y(sx * 45)); a.add(b, t=(sx * 5.3, 0, 8.5))
    if face_dir < 0: a.xform(R=rot_z(180))
    m.add(a, t=(x, y, z))

def crate_faces(m, fn):
    """fn(face mesh, side) four times round a 100 cm crate; the face looks to +Y"""
    for i in range(4): f = Mesh(); fn(f, i); m.add(f, R=rot_z(90 * i))

def crate_cube(style):
    """100 cm cube; everything stays inside +-50 so the collision box is exact. mats: 0 body, 1 frame, 2 iron, 3 rope/paint. Separate boards of uneven width and depth on a dark core."""
    m = Mesh()
    m.box((0, 0, 48), (88, 88, 94), r=0, mat=0, var=0.1, faces="xXyY")
    def face(f, i):
        z = 1.5
        for k, w in enumerate((18.0, 20.5, 19.0, 21.0, 17.5)):                                                    # horizontal boards
            slab(f, 0, z + w / 2, 95, w - 0.8, 42.5, 45.2 + 1.2 * hash01(k, i, 1, ord(style)), 0, k * 5 + i, ch=1.1, crown=0.05, n=3); z += w
        for s_ in (-1, 1):
            slab(f, s_ * 43.2, 49, 98, 12.6, 43, 49.4, 1, 20 + i + s_, ang=90, ch=1.8, ragged=0.5, n=4)              # posts
            for z_ in (11, 30, 50, 70, 89): stud(f, s_ * 42.6, z_, 49.3, 1.15, 0.6, 2, seg=6)
        for z_, sd_ in ((6.2, 1), (90.2, 2)): slab(f, 0, z_, 73.6, 11.4, 43, 48.6, 1, 30 + sd_ + i, ch=1.7, n=2)       # rails
        if style == "a":
            if i % 2 == 0:
                for x in (-20, 20):
                    slab(f, x, 48, 73, 6.0, 44, 47.8, 2, 2, ang=90, ch=0.6, wood=False)
                    for z_ in (18, 38, 58, 78): stud(f, x, z_, 47.7, 1.3, 0.8, 2, seg=6)
                relief(f, [(-2.1, 34), (2.1, 34), (2.1, 52), (9, 45.6), (11.6, 48.8), (0, 60.5), (-11.6, 48.8), (-9, 45.6), (-2.1, 52)], 46.6, 0.7, 3, bev=0.4)
            else:
                slab(f, 0, 48, 73.6, 9, 44, 47.8, 1, 40 + i, ch=1.5, n=2)
        else:
            for g_, d in ((1, 0.0), (-1, -1.3)): slab(f, 0, 48, 96, 10.4, 44, 48.3 + d, 1, 50 + g_ + i, ang=g_ * 44.5, ch=1.6, n=3)   # cross braces, one over the other
            for q in range(4): stud(f, (-1.8, 1.8, 0, 0)[q], 48 + (0, 0, 2.6, -2.6)[q], 48.2, 1.1, 0.7, 2, seg=6)
        if i % 2:                                                                                                  # carved lifting cleat
            slab(f, 0, 68, 30, 7.0, 45, 49.7, 1, 60 + i, ch=2.0); slab(f, 0, 66, 18, 2.2, 45, 49.9, 2, 1, ch=0.4, wood=False) if style == "a" else None
    crate_faces(m, face)
    for k in range(5): timber(m, (-39.2 + k * 19.6, 0, 97.2), (18.9, 97.6 - 1.4 * hash01(k, 3), 4.6 - 0.9 * hash01(k, 8)), 0, 70 + k, r=1.1, faces="xXyYZ", n=3)   # lid
    for sy in (-1, 1): timber(m, (0, sy * 33, 98.6), (98.8, 11, 2.8), 1, 80 + sy, r=0.9, faces="xXyYZ", n=2)
    if style == "a":
        for sx in (-1, 1):
            for sy in (-1, 1): m.box((sx * 43.6, sy * 43.6, 94.2), (12.4, 12.4, 11.2), r=1.4, mat=2, faces="xXyYZ", var=0.5)     # iron corner shoes
    m.box((0, 0, 50), (2, 2, 2), r=0, mat=3, faces="Z")      # inside the body: keeps the material slot in use
    return bake_ao(m)

def crate_mesh(kind):
    if kind in ("a", "d"): return crate_cube(kind)
    m = Mesh(); ao = gao(0.55, 70)
    if kind == "b":  # long low crate 120x60x66 (z 0..66), slatted
        L, Wd, H = 120, 60, 66
        m.box((0, 0, H / 2 - 1), (112, 52, H - 6), r=0, mat=1, var=0.2, faces="xXyYz")
        for cx in (-1, 1):
            for cy in (-1, 1): m.box((cx * (L / 2 - 5), cy * (Wd / 2 - 5), H / 2), (10, 10, H), r=0, mat=1, var=0.5, faces="xXyYZz", ao=ao)
        for z in (17, 45):
            for sy in (-1, 1): m.box((0, sy * (Wd / 2 - 2.5), z), (L - 20, 5, 22), r=1.3, mat=0, var=hash01(z, sy, 2), faces="YyZzXx", ao=ao)
            for sx in (-1, 1): m.box((sx * (L / 2 - 2.5), 0, z), (5, Wd - 20, 22), r=1.3, mat=0, var=hash01(z, sx, 6), faces="XxZzYy", ao=ao)
        m.box((0, 0, H - 1.5), (L - 4, Wd - 4, 3), r=0, mat=1, faces="Zz", var=0.5)
        for sx in (-1, 1): m.box((sx * 40, 0, 65.0), (8, Wd - 2, 2), r=0, mat=2, faces="XxZ", var=0.5)
    else:  # c: open fruit crate 100x100x62 (z 0..62) with lemons; mats 0 wood 1 frame 2 lemon 3 iron
        H = 62
        for sx in (-1, 1):
            for sy in (-1, 1): m.box((sx * 45, sy * 45, H / 2), (10, 10, H), r=0, mat=1, var=0.5, faces="xXyYZz", ao=ao)
        for sy in (-1, 1): m.box((0, sy * 47.5, 30), (80, 5, 56), r=1.3, mat=0, var=hash01(sy, 9), faces="YyZzXx", ao=ao)
        for sx in (-1, 1): m.box((sx * 47.5, 0, 30), (5, 80, 56), r=1.3, mat=0, var=hash01(sx, 8), faces="XxZzYy", ao=ao)
        m.box((0, 0, 5), (90, 90, 6), r=0, mat=1, faces="Zz", var=0.5)
        m.box((0, 0, 28), (84, 84, 52), r=3.0, seg=2, mat=2, var=0.6, faces="Z")
        for i in range(14):
            a = hash01(i, 1) * 6.283; rr = (hash01(i, 2) ** 0.5) * 34
            fr = Mesh(); fr.revolve([(0, -5.0), (3.6, -2.5), (4.8, 0), (3.6, 2.5), (0, 5.2)], seg=6, closed=True, mat=2, crease=80)
            fr.xform(R=rot(hash01(i, 5) * 40, hash01(i, 6) * 40, hash01(i, 7) * 360)); m.add(fr, t=(math.cos(a) * rr, math.sin(a) * rr, 56 + 2.0 * hash01(i, 9)))
    return m

@piece("crate_a", "arch", ["cover", "prop"], ["Wood", "WoodH", "Iron", "Trim"], coll=[(0, 0, 50, 50, 50, 50)], note="100 cm shipping crate: boards, corner posts, lid battens")
def p_crate_a(): return crate_mesh("a")
@piece("crate_b", "arch", ["cover", "prop"], ["Wood", "WoodDark", "Iron"], coll=[(0, 0, 33, 60, 30, 33)], note="low slatted crate 120x60x66")
def p_crate_b(): return crate_mesh("b")
@piece("crate_c", "arch", ["cover", "prop"], ["Wood", "WoodDark", "Lemon", "Iron"], coll=[(0, 0, 31, 50, 50, 31)], note="open fruit crate 100x100x62 with lemons (ready-made decoration, no cover above 62)")
def p_crate_c(): return crate_mesh("c")
@piece("crate_d", "arch", ["cover", "prop"], ["WoodDark", "Wood", "Iron", "FabricSand"], coll=[(0, 0, 50, 50, 50, 50)], note="100 cm crate with X braces and rope handles (variant of crate_a, same collision box)")
def p_crate_d(): return crate_mesh("d")

def barrel_mesh(lying=False, h=95, R_=34, hoops=(12, 31, 64, 83)):
    """separate staves with rounded long edges, a sunk head of boards, four iron hoops with a riveted lap"""
    m = Mesh(); NS = 16; rad = lambda z: R_ * (0.845 + 0.155 * math.sin(math.pi * clamp(z / h)) ** 0.9)
    zs = [0.0, 1.2, h * 0.13, h * 0.30, h * 0.5, h * 0.70, h * 0.87, h - 1.2, h]
    for k in range(NS):
        v_ = hash01(k, 5, int(h)); up = 0.7 * hash01(k, 6, int(h)); rows = []
        for t, d, wr in ((0.0, -1.1, 0.0), (0.08, -0.15, 0.7), (0.5, 0.12, 0.0), (0.92, -0.15, 0.7), (1.0, -1.1, 0.0)):
            a = 2 * math.pi * (k + t) / NS; tl = (t - 0.5) * 0.45; row = []
            for i, z in enumerate(zs):
                lip = -0.9 if i in (0, len(zs) - 1) else 0.0; r = rad(z) + d + lip; nz = 0.35 * (z / h * 2 - 1) + (0.7 if i >= len(zs) - 2 and lip else 0.0)
                row.append(m.v((math.cos(a) * r, math.sin(a) * r, z - (up if i == len(zs) - 1 else 0.0)), (math.cos(a + tl), math.sin(a + tl), nz), ((t - 0.5) * 0.12, z * 0.01), (1.0 - max(wr, 0.8 if lip else 0.0) * 0.8, 0.45 if d < -1 else 1.0, v_, WOOD_A)))
            rows.append(row)
        for r0, r1 in zip(rows, rows[1:]):
            for i in range(len(zs) - 1): m.quad(r0[i], r0[i + 1], r1[i + 1], r1[i], 0)
    rt = rad(h) - 0.9; sg = 2 * NS; ring_ = lambda r, z, n, w, g: [m.v((math.cos(2 * math.pi * k / sg) * r, math.sin(2 * math.pi * k / sg) * r, z), n(math.cos(2 * math.pi * k / sg), math.sin(2 * math.pi * k / sg)), (0.02, 0.0), (w, g, 0.4, WOOD_A)) for k in range(sg)]
    A = ring_(rt - 0.6, h - 0.35, lambda c, s_: (0, 0, 1), 0.4, 1.0); B = ring_(rt - 3.2, h - 0.35, lambda c, s_: (0, 0, 1), 0.5, 1.0); C_ = ring_(rt - 3.4, h - 3.2, lambda c, s_: (-c, -s_, 0.3), 1.0, 0.5)
    for k in range(sg):
        j = (k + 1) % sg; m.quad(A[k], A[j], B[j], B[k], 0); m.quad(B[k], B[j], C_[j], C_[k], 0)
    rh = rt - 3.3; W = 2 * rh / 5                                                                                   # head: five boards cut to the round
    for q in range(5):
        x0, x1 = -rh + W * q + 0.25, -rh + W * (q + 1) - 0.25; lo = []; hi = []
        for t in range(6): x = lerp(x0, x1, t / 5.0); y = math.sqrt(max(0.0, rh * rh - x * x)); lo.append((x, -y)); hi.append((x, y))
        zt = h - 2.4 - 0.5 * hash01(q, 11, int(h)); ids = [[m.v((x, y, zt), (0, 0, 1), (x * 0.01, y * 0.01), (1.0, 1.0, hash01(q, 12), WOOD_A)) for x, y in row] for row in (lo, hi)]
        for t in range(5): m.quad(ids[0][t], ids[0][t + 1], ids[1][t + 1], ids[1][t], 0)
    m.revolve([(rh + 2.0, h - 3.6), (0.05, h - 3.6)], seg=sg, mat=0, wear=0.0, var=0.0)                                  # dark floor under the head boards: no light through the joints
    for z in hoops:
        z0, z1 = z - 2.6, z + 2.6; r0, r1 = rad(z0), rad(z1)
        o = Mesh(); o.revolve([(r0 - 0.4, z0), (r0 + 0.55, z0 + 0.3), (r1 + 0.55, z1 - 0.3), (r1 - 0.4, z1)], seg=2 * NS, mat=1, crease=50, wear=0.45, var=0.5); m.add(o)
        lap = Mesh(); slab(lap, 0, z, 7.0, 4.6, max(r0, r1) - 0.6, max(r0, r1) + 1.0, 1, 1, ch=0.3, wood=False)
        for x in (-1.8, 1.8): stud(lap, x, z, max(r0, r1) + 0.9, 0.8, 0.6, 1, seg=6)
        m.add(lap, R=rot_z(37 * z))
    lim = R_ - 0.05
    m.P = [(p[0] * min(1.0, (lim + 1.6) / max(math.hypot(p[0], p[1]), 1e-3)), p[1] * min(1.0, (lim + 1.6) / max(math.hypot(p[0], p[1]), 1e-3)), p[2]) for p in m.P]
    bake_ao(m, cell=2.0, reach=8.0, low=0.5)
    if lying: m.xform(R=rot_x(90)); m.xform(t=(0, 0, R_ + 2))
    return m

@piece("barrel_a", "arch", ["cover", "prop"], ["Wood", "Iron"], coll=[(0, 0, 47, 34, 34, 47)], note="upright barrel 68x68x95, iron hoops")
def p_barrel_a(): return barrel_mesh()
@piece("barrel_b", "arch", ["cover", "prop"], ["WoodDark", "Iron"], coll=[(0, 0, 40, 30, 30, 40)], note="smaller barrel 60x60x80")
def p_barrel_b(): return barrel_mesh(h=80, R_=29, hoops=(15, 30, 50, 65))
@piece("barrel_lying", "arch", ["cover", "prop"], ["Wood", "Iron"], coll=[(0, 0, 36, 48, 36, 36)], note="barrel on its side on two wedges, 95 long")
def p_barrel_l():
    b = barrel_mesh(); m = Mesh(); b.xform(R=rot_y(90)); b.xform(t=(-47.5, 0, 36))
    m.add(b)
    for sx in (-1, 1): m.box((sx * 30, 0, 5), (10, 64, 10), r=1.2, mat=0, faces="XxYyZ", var=0.4)
    return m

def amphora(h, R_, seed, handles=True):
    m = Mesh()
    pr = [(0, 0), (R_ * 0.18, 0), (R_ * 0.3, h * 0.04), (R_ * 0.7, h * 0.18), (R_ * 1.0, h * 0.42), (R_ * 0.96, h * 0.6), (R_ * 0.6, h * 0.8), (R_ * 0.36, h * 0.88), (R_ * 0.34, h * 0.92), (R_ * 0.46, h * 0.96), (R_ * 0.5, h), (R_ * 0.34, h), (0, h * 0.96)]
    m.revolve(fillet(pr, [0, 0.4, 2, 3, 6, 6, 4, 2, 1, 1.5, 0.6, 0.6, 0], 2, closed=True), seg=18, closed=True, mat=0, crease=60, wear=0.8, var=hash01(seed, 1), ao=gao(0.5, 40))
    # bands
    for zz, rr in ((h * 0.46, R_ * 0.99), (h * 0.55, R_ * 0.98)):
        b = Mesh(); b.revolve(fillet(rect(rr - 0.3, -0.7, rr + 0.5, 0.7), 0.2, 1), seg=18, closed=True, mat=1, crease=50); m.add(b, t=(0, 0, zz))
    if handles:
        for sx in (-1, 1):
            pth = [(sx * (R_ * 0.4 + math.sin(t * math.pi) * R_ * 0.55 + t * R_ * 0.05), 0, h * 0.9 - t * h * 0.22) for t in [k / 8 for k in range(9)]]
            hm = Mesh(); hm.sweep(circle(1.9, 6), pth, up=(0, 1, 0), mat=0, crease=60); m.add(hm)
    return m

@piece("amphora_a", "arch", ["prop", "cover"], ["Clay", "Terracotta"], coll=[(0, 0, 45, 18, 18, 45)], note="amphora 90 high, standing on its pointed foot in a ring, with handles")
def p_amp_a():
    m = Mesh(); a = amphora(90, 22, 1); m.add(a, t=(0, 0, 8))
    rg = Mesh(); rg.revolve(fillet([(0, 0), (16, 0), (18, 6), (14, 12), (0, 12)], [0, 1, 3, 1, 0], 1, closed=True), seg=14, closed=True, mat=1, crease=60)
    m.add(rg); return m
@piece("amphora_b", "arch", ["prop"], ["Terracotta", "Clay"], coll=[(0, 0, 35, 22, 22, 35)], note="round water jar 70 high")
def p_amp_b():
    m = Mesh(); pr = [(0, 0), (14, 0), (22, 8), (28, 28), (26, 44), (16, 56), (12, 62), (14, 68), (13, 72), (0, 70)]
    m.revolve(fillet(pr, [0, 2, 8, 8, 8, 6, 2, 1.5, 1, 0], 2, closed=True), seg=20, closed=True, mat=0, crease=60, wear=0.8, ao=gao(0.5, 40))
    for zz in (30, 36): b = Mesh(); rr = 28; b.revolve(fillet(rect(rr - 0.4, -0.8, rr + 0.6, 0.8), 0.2, 1), seg=20, closed=True, mat=1, crease=50); m.add(b, t=(0, 0, zz)) if False else None
    for sx in (-1, 1):
        pth = [(sx * (13 + math.sin(t * math.pi) * 10 + t * 4), 0, 66 - t * 20) for t in [k / 8 for k in range(9)]]
        hm = Mesh(); hm.sweep(circle(1.8, 6), pth, up=(0, 1, 0), mat=0, crease=60); m.add(hm)
    return m

def sacks_mesh(seed):
    m = Mesh(); ao = gao(0.55, 50)
    def sack(c, rot_, s, i):
        k = Mesh(); R_ = 24 * s; Hh = 54 * s
        pr = [(0, 0), (R_ * 0.8, 0), (R_ * 1.0, Hh * 0.12), (R_ * 1.12, Hh * 0.38), (R_ * 0.98, Hh * 0.7), (R_ * 0.5, Hh * 0.88), (R_ * 0.22, Hh * 0.96), (R_ * 0.3, Hh), (R_ * 0.1, Hh * 1.06), (0, Hh * 1.02)]
        k.revolve(fillet(pr, [0, 3, 6, 8, 8, 5, 1.5, 1, 1, 0], 2, closed=True), seg=14, closed=True, mat=0, crease=80, wear=0.4, var=hash01(seed, i, 4), ao=ao)
        # lumpy: displace + smooth normals
        for j, p in enumerate(k.P):
            d = 1.0 + 0.10 * math.sin(p[0] * 0.21 + i * 1.3) * math.cos(p[1] * 0.19 + p[2] * 0.11) + 0.05 * math.sin(p[2] * 0.4 + i)
            k.P[j] = (p[0] * d, p[1] * d * (1.0 + 0.2 * math.sin(p[2] * 0.15)), p[2])
        k.smooth_normals() if hasattr(k, "smooth_normals") else None
        k.xform(R=rot_x(rot_[0])); k.xform(R=rot_z(rot_[1])); m.add(k, t=c)
    sack((0, 0, 0), (0, 10), 1.0, 0); sack((46, 12, 0), (0, 80), 0.95, 1); sack((22, -36, 0), (0, 150), 1.0, 2)
    sack((22, -8, 44), (78, 30), 0.9, 3)
    return m

@piece("sacks_a", "arch", ["prop", "cover"], ["Sack"], coll=[(22, -10, 34, 48, 48, 34)], note="pile of four grain sacks 130x120x80")
def p_sacks(): return sacks_mesh(1)

@piece("planks_stack", "arch", ["prop", "cover"], ["WoodH", "WoodDark"], coll=[(0, 0, 28, 80, 30, 28)], note="stack of boards on sleepers 160x60x58")
def p_planks():
    m = Mesh(); ao = gao(0.55, 50)
    for sx in (-1, 0, 1): m.box((sx * 66, 0, 5), (10, 64, 10), r=1.4, mat=1, faces="XxYyZ", var=0.3, ao=ao)
    z = 10
    for layer in range(6):
        for k in range(5):
            y = -25 + k * 12.5; off = (hash01(layer, k, 7) - 0.5) * 6
            ln = 158 - hash01(layer, k, 9) * 4
            m.box((off, y, z + 2.5), (ln, 12.0, 5.0), r=0.8, seg=1, mat=0, var=hash01(layer, k, 3), jit=0.2, seed=layer * 5 + k, faces="XxYyZz", ao=ao, cuts=gcuts(z, 5, (3,)) if False else None)
        z += 5.0
        if layer in (1, 3):
            for sx in (-1, 0, 1): m.box((sx * 66, 0, z + 1.2), (8, 66, 2.4), r=0.6, mat=1, faces="XxYyZ", var=0.4); z += 2.4
    return m

@piece("planter_stone", "arch", ["prop", "cover"], ["Stone", "Soil"], coll=[(0, 0, 30, 60, 25, 30)], note="stone planter 120x50x60 with moulded rim and soil")
def p_planter():
    m = Mesh(); ao = gao(0.5, 60)
    m.box((0, 0, 22), (120, 50, 44), r=2.0, seg=1, mat=0, var=0.4, faces="XxYyZ", ao=ao, cuts=gcuts(0, 44, (14, 30)))
    m.box((0, 0, 4), (126, 56, 8), r=2.0, mat=0, var=0.5, faces="XxYyZz", ao=ao)
    rim = Mesh(); rim.extrude(fillet([(-30, 0), (30, 0), (30, 10), (26, 12), (22, 12), (22, 6), (-22, 6), (-22, 12), (-26, 12), (-30, 10)], 0.8, 1), -62, 62, mat=0) if False else None
    for sx in (-1, 1): m.box((sx * 56.5, 0, 52), (9, 56, 16), r=2.0, mat=0, faces="XxYyZz", var=0.6 + 0.1 * sx)
    for sy in (-1, 1): m.box((0, sy * 21.5, 52), (104, 9, 16), r=2.0, mat=0, faces="XxYyZz", var=0.5)
    soil = Mesh(); soil.box((0, 0, 0), (104, 36, 12), r=3.0, seg=2, mat=1, faces="XxYyZ", var=0.9); m.add(soil, t=(0, 0, 50))
    return m

@piece("fountain_round", "arch", ["prop", "cover", "landmark"], ["Stone", "StoneDark", "Water"], coll=[(0, 0, 40, 150, 150, 40)], note="round fountain 300 diameter, basin 80 high, tiered column to 230, water surface")
def p_fountain():
    m = Mesh(); ao = gao(0.55, 70)
    basin = [(0, 0), (150, 0), (150, 62), (154, 68), (158, 74), (158, 82), (138, 82), (138, 76), (132, 70), (132, 40), (0, 40)]
    m.revolve(fillet(basin, [0, 1.5, 1.5, 3, 2, 1.5, 1.2, 1.2, 2, 1.5, 0], 2, closed=True), seg=30, closed=True, mat=0, crease=50, ao=ao, wear=1.0)
    # moulded ring bands
    for z0, rr, hh in ((20, 148, 4), (44, 150, 4)):
        b = Mesh(); b.revolve(fillet(rect(rr - 0.3, 0, rr + 3.5, hh), 0.8, 1), seg=30, closed=True, mat=0, crease=55); m.add(b, t=(0, 0, z0))
    # water: bright stylised disc, flat upward normals, vertex colour R carries ripple rings (light crests), light rim at the edge
    seg = 30; rad = [0, 28, 29.5, 56, 57.5, 84, 85.5, 112, 113.5, 126, 133]
    crest = {2: 0.0, 4: 0.0, 6: 0.0, 8: 0.0}
    ring_idx = []
    for ri, rr in enumerate(rad):
        zz = 66.0 + (0.5 if ri in (2, 4, 6, 8) else 0.0)
        row = []
        for k in range(seg):
            a_ = 2 * math.pi * k / seg
            lightness = 0.0 if ri in (1, 3, 5, 7) else (0.55 if ri in (2, 4, 6, 8) else 1.0)
            if ri == len(rad) - 1: lightness = 0.1
            row.append(m.v((math.cos(a_) * rr, math.sin(a_) * rr, zz), (0, 0, 1), (math.cos(a_) * rr / 60.0, math.sin(a_) * rr / 60.0), (lightness, 1.0, 0.5, 1.0)))
        ring_idx.append(row)
    for ri in range(len(rad) - 1):
        for k in range(seg):
            k2 = (k + 1) % seg
            a0, b0, a1, b1 = ring_idx[ri][k], ring_idx[ri][k2], ring_idx[ri + 1][k], ring_idx[ri + 1][k2]
            m.tri(a0, a1, b1, 2); m.tri(a0, b1, b0, 2) if ri > 0 else None
    col = [(0, 0), (30, 0), (30, 6), (22, 12), (18, 20), (13, 28), (11, 60), (14, 70), (18, 74), (46, 76), (60, 84), (62, 92), (62, 96), (48, 96), (40, 92), (16, 92), (14, 100), (10, 110), (8, 150), (14, 156), (24, 162), (28, 172), (22, 178), (6, 184), (4, 196), (8, 204), (0, 212)]
    c = Mesh(); c.revolve(fillet(col, [0] + [1.8] * (len(col) - 2) + [0], 2, closed=True), seg=24, closed=True, mat=0, crease=55, wear=0.9)
    m.add(c, t=(0, 0, 60))
    # water spouts: thin arcs
    for k in range(6):
        a = 60 * k; pth = [(0, 0, 0)]
        sp = Mesh(); pts = [(t * 38, 0, 216 + math.sin(t * math.pi) * 10 - t * t * 60) for t in [i / 8 for i in range(9)]]
        sp.sweep(circle(0.9, 5), pts, up=(0, 1, 0), mat=2, crease=70, wear=0.0)
        m.add(sp, R=rot_z(a), t=(0, 0, 60)) if False else None
    return m

@piece("bench_a", "arch", ["prop", "cover"], ["WoodH", "Iron"], coll=[(0, 0, 22, 90, 22, 22)], note="park bench 180x50x85 with iron ends and slatted seat/back")
def p_bench():
    m = Mesh(); ao = gao(0.6, 40)
    for sx in (-1, 1):
        e = Mesh()
        e.extrude(fillet([(-20, 0), (-17, 0), (-16, 40), (-8, 42), (-6, 85), (-12, 85), (-14, 46), (22, 46), (22, 43), (-6, 41), (-12, 2), (-20, 2)], 0.8, 1), -3, 3, mat=1, wear=0.9) if False else None
        legs = Mesh()
        for (y0, z0, y1, z1, w) in ((-18, 0, -14, 43, 5), (18, 0, 22, 43, 5), (-22, 43, -18, 88, 4)):
            legs.box(((y0 + y1) / 2, 0, (z0 + z1) / 2), (w, 4.0, z1 - z0), r=0.8, mat=1, faces="XxYyZz", var=0.5) if False else None
        # side frame as thin extruded plate with scroll cut-outs approximated by bars
        for yy in (-18, 18): m.box((sx * 82, yy, 22), (5, 4.2, 44), r=1.0, mat=1, faces="XxYyZz", var=0.5)
        m.box((sx * 82, -22, 66), (5, 4.2, 46), r=1.0, mat=1, faces="XxYyZz", var=0.5)
        m.box((sx * 82, 0, 44), (5, 44, 4), r=1.0, mat=1, faces="XxYyZz", var=0.5)
        m.box((sx * 82, 0, 4), (5, 44, 4), r=1.0, mat=1, faces="XxYyZz", var=0.5) if False else None
        arm = Mesh(); arm.sweep(circle(1.8, 6), [(0, 20, 46), (0, 12, 60), (0, 0, 66)], up=(1, 0, 0), mat=1, crease=60) if False else None
        m.box((sx * 82, -2, 66), (5, 4.2, 4), r=1.0, mat=1, faces="XxYyZz", var=0.5)
    for i in range(5): m.box((0, -22 + i * 11, 46), (176, 9, 3.6), r=1.0, seg=1, mat=0, var=hash01(i, 6), jit=0.2, seed=i, faces="XxYyZz", ao=None)
    for i in range(3):
        b = Mesh(); b.box((0, 0, 0), (176, 3.4, 11), r=0.9, mat=0, var=hash01(i, 9), jit=0.2, seed=40 + i, faces="XxYyZz")
        b.xform(R=rot_x(-8)); m.add(b, t=(0, -22.5, 56 + i * 12.5))
    return m

def stretch(o, k=1.6):
    o.P = [(p[0] * k, p[1], p[2]) for p in o.P]; o.N = [norm((n[0] / k, n[1], n[2])) for n in o.N]

@piece("stall_market", "arch", ["prop", "cover", "life"], ["WoodH", "Wood", "Fabric", "Lemon", "Iron", "PaperAmber", "PaintCream", "Banner"], coll=[(0, 0, 50, 100, 50, 50)], note="festival food stall 200x110: counter 100 high (cover), striped canopy above 215 with lanterns under it, steamer baskets, dumplings and skewers")
def p_stall():
    m = Mesh(); ao = gao(0.55, 80)
    for sx in (-1, 1):
        for sy in (-1, 1):
            h = 250 if sy < 0 else 225
            m.box((sx * 93, sy * 45, h / 2), (13, 9, h), r=1.2, seg=1, mat=1, var=hash01(sx, sy, 2), faces="xXyYZ", ao=ao, cuts=_nc(0, h, (30, 80)))
    # counter: a closed stall body as deep as the cover cell, planked on all sides
    m.box((0, 0, 48), (180, 88, 96), r=0, mat=1, var=0.2, faces="XxYyZ")
    def front(f, i):
        for q in range(6): slab(f, 0, 8.4 + q * 14.6, 173.6, 14.0, 43, 46.2 + 1.0 * hash01(q, i, 5), 0, q + 9 * i, ch=1.0, n=5, crown=0.05)
        for x in (-62, 0, 62): slab(f, x, 47, 92, 8, 44, 48.8, 1, 5, ang=90, ch=1.5, n=3)
        for x in (-62, 0, 62):
            for z_ in (10, 84): stud(f, x, z_, 48.7, 1.6, 0.8, 4)
        slab(f, 0, 92, 173.6, 7, 44, 49.0, 1, 6, ch=1.6, n=4)
    for i_ in range(2): f_ = Mesh(); front(f_, i_); m.add(f_, R=rot_z(180 * i_))
    def side_(f, i):
        for q in range(5): slab(f, -32 + q * 16, 48, 92, 15.4, 90, 93.0 + 0.8 * hash01(q, i, 7), 1, q + 5 * i, ang=90, ch=1.0, n=3)
    for i_ in range(2): f_ = Mesh(); side_(f_, i_); m.add(f_, R=rot_z(90 + 180 * i_))
    for q in range(5): timber(m, (0, -41.4 + q * 20.7, 99), (200 - 1.2 * hash01(q, 21), 20.1, 6), 0, 30 + q, r=1.6, n=5)
    # canopy: sloping sheet with a hanging valance in two colours
    can = Mesh()
    outer = [(0, 0), (30, -4), (60, -9), (90, -14), (110, -17), (111, -21), (110, -26)]
    outer = [(-46 + y * 0.84, 252 + z) for y, z in outer]
    inner = [(y, z - 1.6) for (y, z) in reversed(outer)]
    can.extrude(fillet(outer + inner, 0.4, 1), -100, 100, mat=2, crease=50, wear=0.0)
    m.add(can)
    for i in range(10):
        x = -90 + i * 20.0                                                              # exactly the width of the cell: neighbouring stalls must not overlap
        m.box((x, 47.5, 222), (19.6, 1.0, 13 + 3 * (i % 2)), r=0, mat=2 if i % 2 else 7, faces="XxYyz", var=0.5)
    m.box((0, -46, 251), (200, 3.4, 3.4), r=0.8, mat=4, faces="XxYyZz", var=0.5); m.box((0, 46, 228), (200, 3.4, 3.4), r=0.8, mat=4, faces="XxYyZz", var=0.5)
    # three lanterns under the front rail (their light is baked, see OPLanterns)
    for k, x in enumerate((-64, 0, 64)):
        ln = Mesh(); ln.add(lan_round_mesh(16.0, 24.0), matmap={0: 4, 1: 5}); ln.P = [(p[0] * 1.7, p[1], p[2]) for p in ln.P]; ln.N = [norm((n[0] / 1.7, n[1], n[2])) for n in ln.N]; m.add(ln, t=(x, 43, 228))
    # food on the counter, all lower than 18 cm: steamer baskets with dumplings, a tray of skewers, bowls
    for k, (x, n) in enumerate(((-72, 3), (-32, 2))):
        for j in range(n):
            bk = Mesh(); bk.revolve([(0, 0), (13, 0), (13.6, 3.5), (13, 4.6), (12, 4.0), (0, 4.0)], seg=14, closed=True, mat=0, crease=55, var=hash01(k, j)); stretch(bk); m.add(bk, t=(x, 36, 102 + j * 4.6))
        for i in range(5):
            a_ = i * 1.257; d_ = Mesh(); d_.revolve([(0, 0), (3.6, 0.6), (3.8, 2.6), (2.0, 4.6), (0, 5.4)], seg=7, closed=True, mat=6, crease=80)
            stretch(d_); m.add(d_, t=(x + math.cos(a_) * 10.5, 36 + math.sin(a_) * 6.5, 102 + n * 4.6 - 0.8))
    m.box((10, 37, 103.5), (40, 26, 3), r=0.8, mat=4, faces="XxYyZz", var=0.5)
    for i in range(6):
        x = -6 + i * 6.4
        m.box((x, 37, 106.4), (0.7, 34, 0.7), r=0, mat=1, faces="XxYyZz")
        for j in range(3):
            d_ = Mesh(); d_.revolve([(0, -2.6), (2.0, -1.4), (2.6, 0), (2.0, 1.4), (0, 2.6)], seg=6, closed=True, mat=3, crease=80); m.add(d_, t=(x, 30 + j * 6.5, 107))
    for k, x in enumerate((48, 80)):
        bw = Mesh(); bw.revolve([(0, 0), (6, 0), (10.5, 7), (10.0, 8), (8.6, 6.4), (0, 5.6)], seg=14, closed=True, mat=6, crease=55); stretch(bw, 1.5); m.add(bw, t=(x, 36 + (3 if k else -2), 102))
        for i in range(7):
            a_ = hash01(k, i, 1) * 6.283; rr = (hash01(k, i, 2) ** 0.5) * 6
            fr = Mesh(); fr.revolve([(0, -2.4), (1.8, -1.2), (2.4, 0), (1.8, 1.2), (0, 2.6)], seg=5, closed=True, mat=3, crease=80); stretch(fr, 1.5); m.add(fr, t=(x + math.cos(a_) * rr * 1.5, 36 + (3 if k else -2) + math.sin(a_) * rr, 109))
    return m

def wheel_mesh(R_, th=5.0, spokes=6):
    m = Mesh()
    rim = Mesh(); rim.revolve(fillet(rect(R_ - 5, -th / 2, R_, th / 2), 0.8, 1), seg=18, closed=True, mat=0, crease=50)
    tyre = Mesh(); tyre.revolve(fillet(rect(R_, -th / 2 - 0.4, R_ + 1.4, th / 2 + 0.4), 0.4, 1), seg=18, closed=True, mat=1, crease=50)
    hub = Mesh(); hub.revolve(fillet([(0, -5), (6, -5), (6, 5), (0, 5)], 1.2, 1), seg=10, closed=True, mat=0, crease=50)
    for k in range(spokes):
        sp = Mesh(); sp.box((R_ / 2 - 1, 0, 0), (R_ - 6, 3.0, 3.0), r=0, mat=0, faces="XxYyZz", var=hash01(k, 4)); m.add(sp, R=rot_x(360.0 * k / spokes))
    m.add(rim); m.add(tyre); m.add(hub)
    return m
@piece("cart_hand", "arch", ["prop", "cover"], ["WoodH", "Wood", "Iron", "Sack"], coll=[(-10, 0, 52, 80, 40, 30), (-10, 0, 90, 80, 40, 10)], note="two-wheel hand cart 220x110x110 with bed, side rails, shafts and wheels")
def p_cart():
    m = Mesh(); ao = gao(0.55, 70)
    # bed planks
    for i in range(7): m.box((-10, -36 + i * 12, 50), (150, 11, 4), r=0.7, mat=0, var=hash01(i, 5), jit=0.2, seed=i, faces="XxYyZz")
    for sy in (-1, 1):
        m.box((-10, sy * 44, 62), (156, 5, 26), r=1.2, mat=1, var=0.5, faces="XxYyZz", ao=ao)
        for k in range(6): m.box((-10 + (k - 2.5) * 28, sy * 46, 68), (3.4, 3.4, 26), r=0.6, mat=1, faces="XxYyZz", var=0.5) if False else None
    for sx in (-1, 1): m.box((-10 + sx * 76, 0, 62), (5, 90, 26), r=1.2, mat=1, var=0.5, faces="XxYyZz")
    for sx in (-1, 1): m.box((-10 + sx * 50, 0, 44), (7, 98, 6), r=1.0, mat=1, faces="XxYyZz", var=0.5)
    # shafts
    for sy in (-1, 1): m.box((100, sy * 30, 56), (130, 6, 6), r=1.4, seg=1, mat=1, var=0.4, faces="XxYyZz")
    m.box((166, 0, 56), (5, 76, 5), r=1.0, mat=1, faces="XxYyZz", var=0.5)
    # axle + wheels (axis along Y)
    m.box((-10, 0, 36), (6, 124, 6), r=0.8, mat=2, faces="XxYyZz", var=0.5)
    for sy in (-1, 1):
        w = wheel_mesh(36); w.xform(R=rot_z(90)); m.add(w, t=(-10, sy * 62, 36), matmap={1: 2})
    # sacks on the bed
    for k, (x, y, rz) in enumerate(((-58, -18, 10), (-30, 16, -25))):
        sk = Mesh(); sk.revolve([(0, 0), (15, 0), (19, 9), (20, 20), (15, 31), (8, 36), (0, 37)], seg=8, closed=True, mat=3, crease=70)
        sk.xform(R=rot_z(rz)); m.add(sk, t=(x, y, 52))
    # iron corner brackets on the bed rails and a stencil mark on the side rail
    for sy in (-1, 1):
        for sx in (-1, 1): m.box((-10 + sx * 77, sy * 44, 62), (7, 7, 22), r=0, mat=2, faces="XxYyZz", var=0.5)
    arrow_mark(m, -30, 46.8, 62, 1, 1)
    return m

exec(compile(open(os.path.join(HERE, 'make_kit_more.py'), encoding='utf-8').read(), 'make_kit_more.py', 'exec'), globals())
# ----- registry of mesh/table emission is in kit_run.py logic below
def run(pieces=None):
    mats = {}
    def M(n):
        if n not in mats:
            mats[n] = unreal.load_asset(MAT_PATH + "/MI_Kit_" + n)
            if mats[n] is None: raise RuntimeError("material missing " + n)
        return mats[n]
    unreal.EditorAssetLibrary.make_directory(MESH_PATH)
    rows = []
    for p in PIECES:
        if pieces and p["name"] not in pieces: continue
        try:
            m = p["fn"]()
            if not m.T: raise RuntimeError("empty mesh")
            near_ = p["name"].startswith(("cv_", "barrel_", "stall_market")) or p["name"] in ("crate_a", "crate_d", "crate_e")   # cover the player stands next to: full model to about 11 m, middle one to 26 m
            counts = save_static_mesh(MESH_PATH, "SM_" + p["name"], m, [M(s) for s in p["slots"]], lod_ratios=(1.0, 0.5, 0.2) if near_ else p["lods"], screens=(1.0, 0.11, 0.045) if near_ else None)
            (x0, y0, z0), (x1, y1, z1) = m.bounds()
            rows.append(dict(p, tris=counts, bmin=(x0, y0, z0), bmax=(x1, y1, z1)))
            print("OK: %s tris %s bounds %.0f,%.0f,%.0f .. %.0f,%.0f,%.0f" % (p["name"], counts, x0, y0, z0, x1, y1, z1))
        except Exception as e:
            import traceback
            print("ERROR: " + p["name"] + ": " + str(e)); print(traceback.format_exc().replace("\n", " | ")[:600])
    return rows

def emit_tables(rows):
    groups = {}
    for r in rows: groups.setdefault("props" if ("prop" in r["tags"] or "cover" in r["tags"]) else r["group"], []).append(r)
    for g, rs in groups.items():
        L = ["// generated by Scripts/make_kit.py - do not edit. name, path, bounds min, bounds max, tags, material slots, collision boxes (cx,cy,cz, ex,ey,ez), triangles LOD0, note"]
        for r in rs:
            tags = "|".join("EOPKitTag::" + t.capitalize() for t in r["tags"])
            slots = ", ".join('TEXT("%s")' % s for s in r["slots"])
            coll = ", ".join("FBox(FVector(%.1f,%.1f,%.1f),FVector(%.1f,%.1f,%.1f))" % (c[0] - c[3], c[1] - c[4], c[2] - c[5], c[0] + c[3], c[1] + c[4], c[2] + c[5]) for c in r["coll"])
            L.append('{ TEXT("%s"), TEXT("/Game/Kit/Meshes/SM_%s.SM_%s"), FVector(%.1f,%.1f,%.1f), FVector(%.1f,%.1f,%.1f), (uint32)(%s), { %s }, { %s }, %d, TEXT("%s") },' % (
                r["name"], r["name"], r["name"], *r["bmin"], *r["bmax"], tags, slots, coll, r["tris"][0], r["note"].replace('"', "'")))
        open(os.path.join(ROOT, "Source", "Overprint", "OPKitTable_%s.inc" % g), "w", encoding="utf-8").write("\n".join(L) + "\n")
    md = ["# Zestaw modeli: tabela elementów (generowana przez Scripts/make_kit.py)", "", "| Nazwa | Grupa | Rozmiar X×Y×Z (cm) | Trójkąty LOD0/1/2 | Kolizja (pół-rozmiary) | Tagi | Uwagi |", "|---|---|---|---|---|---|---|"]
    for r in rows:
        sz = tuple(b - a for a, b in zip(r["bmin"], r["bmax"]))
        cl = "; ".join("c(%.0f,%.0f,%.0f) e(%.0f,%.0f,%.0f)" % c for c in r["coll"]) or "-"
        md.append("| %s | %s | %.0f×%.0f×%.0f | %s | %s | %s | %s |" % (r["name"], r["group"], sz[0], sz[1], sz[2], "/".join(str(t) for t in r["tris"]), cl, ",".join(r["tags"]), r["note"]))
    open(os.path.join(ROOT, "Docs", "stan", "modele_tabela.md"), "w", encoding="utf-8").write("\n".join(md) + "\n")

if __name__ == "__main__" or True:
    only = os.environ.get("KIT_ONLY")
    rows = run(set(only.split(",")) if only else None)
    if not only: emit_tables(rows)
    else:                                              # KIT_ONLY: triangle counts and bounds of the rebuilt pieces go into the existing tables
        import glob, re
        by = {r["name"]: r for r in rows}
        for path in glob.glob(os.path.join(ROOT, "Source", "Overprint", "OPKitTable_*.inc")):
            t = open(path, encoding="utf-8").read(); o = []
            for l in t.splitlines():
                r = by.get(l.split('"')[1]) if l.startswith("{") else None
                if r:
                    l = re.sub(r'(\.SM_\w+"\), )FVector\([^)]*\), FVector\([^)]*\)', lambda k: k.group(1) + "FVector(%.1f,%.1f,%.1f), FVector(%.1f,%.1f,%.1f)" % (*r["bmin"], *r["bmax"]), l, count=1)
                    l = re.sub(r"\}, \d+, TEXT\(", "}, %d, TEXT(" % r["tris"][0], l, count=1)
                o.append(l)
            n_ = "\n".join(o) + "\n"
            if n_ != t: open(path, "w", encoding="utf-8").write(n_)
    print("OK: kit pieces " + str(len(rows)))
