"""Nature pieces: trees, bushes, wall plants, pots, ground cover. Units cm, Z up.
Frames: floor pieces: origin at the centre of the base on the floor. Wall pieces: origin on the wall surface at the bottom centre,
+X leaves the wall (towards the lane), Y runs along the wall. Foliage never starts below 2.5 m unless the piece is solid (collision) or flat on a wall (< 30 cm deep)."""
import math, random
from nature_geo import *
import nature_geo as G
from kit_registry import piece

# ---------------------------------------------------------------- helpers
def rand_perp(rng, axis):
    u, v = perp_frame(axis)
    a = rng.uniform(0, 6.2832)
    return add(mul(u, math.cos(a)), mul(v, math.sin(a)))

def bez(p0, p1, p2, p3, n):
    out = []
    for i in range(n + 1):
        t = i / n; a = 1 - t
        out.append(tuple(a * a * a * p0[k] + 3 * a * a * t * p1[k] + 3 * a * t * t * p2[k] + t ** 3 * p3[k] for k in range(3)))
    return out

def wood_tube(m, slot, pts, r0, r1, segs, wind0=0.0, wind1=0.0, normal_bias=None):
    n = len(pts)
    radii = [lerp(r0, r1, (i / (n - 1)) ** 0.8) for i in range(n)]
    tube(m, slot, pts, radii, segs, color_fn=lambda t: (lerp(wind0, wind1, t), 0.0, 0.5, 1.0), normal_bias=normal_bias)

def leaf_pad(m, slot, rng, center, radii, n, size, aspect, crown_c, crown_r, droop=0.18, rows=2, bent_pad=0.55, up_bias=0.3,
             wind_base=0.25, ao_low=0.0, surface=(0.45, 1.0), bend=0.12, bent_amt=0.85, zfloor=0.0, ao_min=0.42):
    """a cloud of leaf cards on and in an ellipsoid; cards point outward (+ up bias), normals bent toward the pad and crown centres"""
    dirs = ellipsoid_dirs(rng, n)
    for d in dirs:
        rr = rng.uniform(*surface)
        pos = (center[0] + d[0] * radii[0] * rr, center[1] + d[1] * radii[1] * rr, center[2] + d[2] * radii[2] * rr)
        up = norm(add(d, (0, 0, up_bias)))
        side = rand_perp(rng, up)
        L = size * rng.uniform(0.8, 1.25)
        W = L / aspect
        cc = center
        nb = lambda p, cc=cc: norm(add(mul(norm(sub(p, cc)), bent_pad), mul(norm(sub(p, crown_c)), 1 - bent_pad)))
        def ao(p, cc=cc):
            dc = length(sub(p, crown_c)) / crown_r
            a = ao_min + (1 - ao_min) * smoothstep(0.15, 1.0, dc)
            low = clamp((p[2] - (crown_c[2] - crown_r * 0.9)) / (crown_r * 1.2))
            return a * (0.62 + 0.38 * low) + ao_low * 0
        card(m, slot, pos, up, side, L, W, droop=droop * rng.uniform(0.4, 1.2), rows=rows, cols=1, bend=bend, n_bent=nb, bent_amt=bent_amt,
             phase=rng.random(), wind=(min(1.0, wind_base + 0.4 * clamp((pos[2]) / 500.0)), 1.0), ao_fn=ao)

def clump_pad(m, slot, rng, center, radii, n, size, crown_c, crown_r, ao_min=0.4, bent_pad=0.5, wind_base=0.25):
    """dense base mass: n big clump cards on the pad surface facing outward (bent normals, darker inside/below)"""
    for d in ellipsoid_dirs(rng, n):
        pos = (center[0] + d[0] * radii[0] * 0.85, center[1] + d[1] * radii[1] * 0.85, center[2] + d[2] * radii[2] * 0.85)
        up = norm(sub((0, 0, 1), mul(d, d[2])), (1, 0, 0))
        side = norm(cross(up, d))
        L = size * rng.uniform(0.85, 1.2)
        nb = lambda p, cc=center: norm(add(mul(norm(sub(p, cc)), bent_pad), mul(norm(sub(p, crown_c)), 1 - bent_pad)))
        def ao(p):
            dc = length(sub(p, crown_c)) / crown_r
            low = clamp((p[2] - (crown_c[2] - crown_r * 0.9)) / (crown_r * 1.2))
            return (ao_min + (1 - ao_min) * smoothstep(0.1, 1.0, dc)) * (0.6 + 0.4 * low)
        card(m, slot, add(pos, mul(up, -L * 0.5)), up, side, L, L, rows=1, cols=1, n_bent=nb, bent_amt=0.9, phase=rng.random(), wind=(min(1.0, wind_base + 0.3 * clamp(pos[2] / 500.0)), 0.8), ao_fn=ao)

# ---------------------------------------------------------------- Olive tree (hero tree, 5 m)
def build_olive(lod):
    m = Mesh()
    rng = random.Random(11)
    # trunk: three twisting strands, base flare
    ncard = (46, 18, 7)[lod]; size = (86.0, 120.0, 170.0)[lod]; rows = (1, 1, 1)[lod]
    tsegs = (7, 5, 4)[lod]; tn = (11, 6, 4)[lod]
    lathe(m, "bark", [(38, 0), (30, 18), (24, 55), (21, 90), (15, 112)], 10 if lod == 0 else 6, (0, 0, 0), (0, 0, 0.5, 1.0))
    solid_out(m, ("bark",))                                          # only the lathe: wood_tube winds the right way already
    crown_c = (0, 0, 395); crown_r = 215.0
    ends = []
    for k in range(3):
        a0 = k * 2.094 + 0.4
        pts = []
        for i in range(tn + 1):
            t = i / tn
            ro = 8 + 20 * math.sin(t * 3.14159) * 0.9 + 6 * t
            a = a0 + t * 1.5
            pts.append((math.cos(a) * ro, math.sin(a) * ro, 80 + t * 190))
        pts.insert(0, (pts[0][0], pts[0][1], 30.0))                 # rooted in the flared foot: the strands used to begin above it
        wood_tube(m, "bark", pts, 17 - k * 2, 9, tsegs)
        ends.append(pts[-1])
        # two limbs from each strand end
        for j in range(2):
            ang = a0 + (j - 0.5) * 1.5 + 0.3 * k
            dirv = (math.cos(ang), math.sin(ang), 0.0)
            reach = 85 + 35 * rng.random()
            p0 = pts[-1]
            p3 = (p0[0] + dirv[0] * reach, p0[1] + dirv[1] * reach, p0[2] + 130 + 30 * rng.random())
            p1 = (p0[0], p0[1], p0[2] + 60); p2 = (p3[0] - dirv[0] * 40, p3[1] - dirv[1] * 40, p3[2] - 50)
            lp = bez(p0, p1, p2, p3, max(3, tn // 2))
            wood_tube(m, "bark", lp, 8, 3.2, max(4, tsegs - 1), 0.1, 0.4)
            ends.append(p3)
    # pads at limb ends and one on top
    pads = []
    for e in ends[3:] if False else ends:
        if e[2] > 330: pads.append(e)
    pads = [e for e in ends if e[2] > 300]
    pads.append((0, 0, 440))
    for k, e in enumerate(pads):
        c = (e[0] * 1.0, e[1] * 1.0, e[2] + 28)
        r = random.Random(100 + k)
        leaf_pad(m, "leaf", r, c, (74, 74, 50), ncard, size, 1.0, crown_c, crown_r, droop=0.1, rows=rows, surface=(0.7, 1.15))
    # one skirt pad per limb group fills the gaps under the crown (never below 270 cm)
    for k in range(5):
        a = k * 1.2566 + 0.5
        c = (math.cos(a) * 120, math.sin(a) * 120, 330)
        r = random.Random(300 + k)
        leaf_pad(m, "leaf", r, c, (54, 54, 38), max(2, ncard // 2), size, 1.0, crown_c, crown_r, droop=0.1, rows=rows, surface=(0.7, 1.15))
    return m

@piece("Olive", "Nature", ["nature", "floor", "landmark"], {"bark": "MI_Bark", "leaf": "MI_Olive"}, collision=("cyl", 30.0, 300.0, 0.0), screen=(1.0, 0.22, 0.07, 0.02),
       notes="Olive tree 5 m, silvery crown from 2.7 m up, solid trunk (cylinder 30 cm x 3 m)")
def olive():
    return [build_olive(0), build_olive(1), build_olive(2)]

# ---------------------------------------------------------------- Cypress (solid column, 5.6 m)
def build_cypress(lod):
    m = Mesh(); rng = random.Random(5)
    H = 560.0
    lathe(m, "bark", [(12, 0), (9, 40), (7, 90)], 6 if lod else 8, (0, 0, 0), (0, 0, 0.5, 1.0))
    n = (14, 9, 6)[lod]; rows = (7, 4, 3)[lod]
    for k in range(n):
        a = k / n * 6.2832 + rng.uniform(-0.1, 0.1)
        ca, sa = math.cos(a), math.sin(a)
        hh = H * (1.0 if k % 2 == 0 else rng.uniform(0.72, 0.86))
        w = (hh / 4.8) * rng.uniform(0.9, 1.1)
        off = rng.uniform(2, 12)
        tilt = rng.uniform(-0.03, 0.03)
        base = (ca * off, sa * off, 30.0 + (0 if k % 2 == 0 else rng.uniform(0, 30)))
        up = norm((tilt * ca, tilt * sa, 1.0))
        side = norm((-sa, ca, 0.0))
        nb = lambda p: norm((p[0], p[1], 14.0))
        card(m, "leaf", base, up, side, hh, w, rows=rows, cols=2, bend=0.25, n_bent=nb, bent_amt=0.92, phase=rng.random(), wind=(0.02, 0.45), ao_fn=lambda p: 0.45 + 0.55 * clamp(math.hypot(p[0], p[1]) / 30.0 + p[2] / 900.0))
    solid_out(m, ("bark",))
    return m

@piece("Cypress", "Nature", ["nature", "floor", "landmark"], {"bark": "MI_Bark", "leaf": "MI_Cypress"}, collision=("cyl", 34.0, 540.0, 0.0), screen=(1.0, 0.18, 0.06, 0.02),
       notes="Cypress 5.6 m, narrow solid column (cylinder 34 cm)")
def cypress():
    return [build_cypress(0), build_cypress(1), build_cypress(2)]

# ---------------------------------------------------------------- shared small builders
def solid_out(m, slots, up=()):
    """this generator winds triangles the wrong way round for the engine: invisible on two-sided leaves, but a one-sided pot shows only its far inner wall. Turns the given slots outwards; "up" slots (soil) get upward normals."""
    for s in slots: m.sec[s] = [(a, c, b) for a, b, c in m.sec.get(s, [])]
    for s in up:
        for t in m.sec.get(s, []):
            for i in t: m.N[i] = (0.0, 0.0, 1.0)

def terracotta_pot(m, slot, h, r_base, r_top, soil_slot="soil", color=(0, 0, 0.5, 1.0), lip=3.0):
    prof = [(r_base * 0.85, 0), (r_base, 2), (lerp(r_base, r_top, 0.5), h * 0.5), (r_top - 2, h - 5), (r_top + lip, h - 3), (r_top + lip, h + 1), (r_top - 1.5, h + 1)]
    lathe(m, slot, prof, 16, (0, 0, 0), color)
    lathe(m, slot, [(r_top - 1.5, h + 1), (r_top - 4, h - 7)], 16, (0, 0, 0), color)    # inner wall (hidden by soil)
    lathe(m, soil_slot, [(0.01, h - 6), (r_top - 4, h - 6)], 14, (0, 0, 0), (0, 0, 0.5, 1.0))

def fan_cards(m, slot, rng, center, n, length, aspect, r0, angle_lo, angle_hi, droop=0.0, rows=2, crown_c=None, ao_lo=0.45, wind=(0.15, 1.0), yaw0=0.0, bend=0.1, bent_amt=0.8, bent_up=0.6):
    """cards radiating from a rosette centre; angle = elevation of the card direction above horizontal"""
    crown_c = crown_c or (center[0], center[1], center[2] + length * 0.3)
    for i in range(n):
        a = math.radians(yaw0) + (i + rng.uniform(-0.3, 0.3)) / n * 6.2832
        el = math.radians(rng.uniform(angle_lo, angle_hi))
        d = (math.cos(a) * math.cos(el), math.sin(a) * math.cos(el), math.sin(el))
        base = (center[0] + math.cos(a) * r0, center[1] + math.sin(a) * r0, center[2])
        side = norm(cross((0, 0, 1), d)) if abs(d[2]) < 0.99 else (1, 0, 0)
        L = length * rng.uniform(0.8, 1.15)
        nb = lambda p, cc=crown_c: norm(add(mul(norm(sub(p, cc)), 1 - bent_up), (0, 0, bent_up)))
        card(m, slot, base, d, side, L, L / aspect, droop=droop * rng.uniform(0.6, 1.3), rows=rows, cols=1, bend=bend, n_bent=nb, bent_amt=bent_amt,
             phase=rng.random(), wind=wind, ao_fn=lambda p, c0=center, L0=length: ao_lo + (1 - ao_lo) * clamp((p[2] - c0[2]) / (L0 * 0.8) + 0.25))

def stem_with_head(m, stem_slot, head_slot, rng, base, height, lean, head_size, wind_amp=0.7, segs=4):
    d = norm((lean[0], lean[1], 1.0))
    top = add(base, mul(d, height))
    pts = [lerp3(base, top, i / 3.0) for i in range(4)]
    pts = [(p[0] + 0.0, p[1], p[2]) for p in pts]
    tube(m, stem_slot, pts, [0.7, 0.6, 0.5, 0.45], segs, color_fn=lambda t: (t * wind_amp, 0, 0.5, 1.0))
    up = norm(add(d, (0.0, 0.0, 0.2)))
    side = rand_perp(rng, up)
    card(m, head_slot, add(top, mul(up, -head_size * 0.4)), up, side, head_size, head_size, rows=1, cols=1, bend=0.0, n_bent=lambda p: (0, 0, 1), bent_amt=0.6, phase=rng.random(), wind=(wind_amp * 0.9, wind_amp), ao_fn=lambda p: 1.0)

def patch_mask(rng, w, h, n_blobs=5):
    """irregular blob coverage of a rectangle: returns f(y, z) -> 0..1"""
    blobs = [(rng.uniform(-w * 0.35, w * 0.35), rng.uniform(h * 0.2, h * 0.85), rng.uniform(0.28, 0.5) * w) for _ in range(n_blobs)]
    def f(y, z):
        v = 0.0
        for by, bz, br in blobs:
            d = math.hypot((y - by), (z - bz) * 0.8) / br
            v = max(v, 1.0 - d)
        return v
    return f

def wall_cards(m, slot, rng, w, h, n, size, aspect, dmin, dmax, mask, z0=0.0, down_bias=0.55, rows=1, fall=0.15, wind_base=0.15, bent_x=0.72, ao_dmax=26.0):
    """cards lying on a wall (face +X), up direction mixed random / downward; depth dmin..dmax from the wall"""
    tries = 0; made = 0
    while made < n and tries < n * 40:
        tries += 1
        y = rng.uniform(-w / 2, w / 2); z = rng.uniform(0, h)
        if rng.random() > clamp(mask(y, z) * 1.6): continue
        dep = rng.uniform(dmin, dmax) * (0.5 + 0.5 * mask(y, z))
        nf = norm((1.0, rng.uniform(-0.35, 0.35), rng.uniform(-0.35, 0.35)))
        ang = rng.uniform(0, 6.2832)
        raw = (0.0, math.cos(ang), math.sin(ang) - down_bias)
        up = norm(sub(raw, mul(nf, dot(raw, nf))))
        side = norm(cross(up, nf))
        L = size * rng.uniform(0.75, 1.3)
        cc = (0.0, 0.0, h * 0.5)
        nb = lambda p, cc=cc: norm(add(mul((1, 0, 0), bent_x), mul(norm(sub(p, cc)), 1 - bent_x)))
        ao = lambda p: 0.42 + 0.58 * clamp(p[0] / ao_dmax)
        card(m, slot, (dep, y, z0 + z), up, side, L, L / aspect, droop=fall * rng.random(), rows=rows, cols=1, bend=0.08, n_bent=nb, bent_amt=0.85,
             phase=rng.random(), wind=(wind_base + 0.15 * clamp(z / h), 1.0), ao_fn=ao)
        made += 1

def wall_vines(m, slot, rng, w, h, n, r0, mask, z0=0.0):
    for k in range(n):
        y0 = rng.uniform(-w * 0.35, w * 0.35)
        pts = [(rng.uniform(3, 7), y0, z0 + (0.0 if k % 2 == 0 else rng.uniform(0, h * 0.3)))]
        y, z = y0, pts[0][2]
        for s in range(6):
            y += rng.uniform(-w * 0.12, w * 0.12); z += h / 7.0 * rng.uniform(0.7, 1.2)
            pts.append((rng.uniform(3, 9), y, z))
        wood_tube(m, slot, pts, r0, r0 * 0.4, 5, 0.0, 0.15)

# ---------------------------------------------------------------- Bougainvillea on a wall (3 colours via variants), 2 x 1.5 m
def build_bougain_wall(lod):
    m = Mesh(); rng = random.Random(21)
    w, h = 210.0, 160.0
    mask = patch_mask(rng, w, h, 6)
    n = (110, 48, 20)[lod]; size = (40.0, 56.0, 84.0)[lod]
    wall_vines(m, "wood", rng, w, h, 5 if lod == 0 else 3, 1.8, mask)
    wall_cards(m, "leaf", rng, w, h, n, size, 1.0, 5.0, 22.0, mask, rows=2 if lod == 0 else 1)
    return m

@piece("BougainWall", "Nature", ["nature", "wall"], {"wood": "MI_Bark", "leaf": "MI_BougainOrange"}, shadow=False, variants="1:MI_BougainOrange|MI_BougainYellow|MI_BougainWhite", screen=(1.0, 0.2, 0.06),
       notes="Bougainvillea on a wall 2.1 x 1.6 m, <= 26 cm deep. Origin bottom centre on the wall. Pink/violet kept pale; orange default.")
def bougain_wall():
    return [build_bougain_wall(i) for i in range(3)]

# ---------------------------------------------------------------- Bougainvillea strands hanging over the top of a wall (origin = wall top)
def build_bougain_hang(lod):
    m = Mesh(); rng = random.Random(23)
    n = (70, 30, 12)[lod]; size = (34.0, 50.0, 74.0)[lod]
    # clump on top of the wall
    for k in range(n // 3):
        y = rng.uniform(-95, 95); x = rng.uniform(-10, 14); z = rng.uniform(4, 36)
        up = norm((rng.uniform(-0.3, 0.6), rng.uniform(-0.5, 0.5), rng.uniform(0.3, 1.0)))
        side = rand_perp(rng, up)
        card(m, "leaf", (x, y, z), up, side, size, size / 1.1, droop=0.3, rows=2 if lod == 0 else 1, n_bent=lambda p: norm((p[0] * 0.5 + 0.8, p[1] * 0.005, 0.7)), bent_amt=0.85,
             phase=rng.random(), wind=(0.3, 1.0), ao_fn=lambda p: 0.55 + 0.45 * clamp(p[2] / 40.0))
    # hanging strands, never longer than 1.1 m
    for s in range(5):
        y = -80 + s * 40 + rng.uniform(-10, 10)
        ln = rng.uniform(70, 110)
        pts = [(8, y, 0), (14 + rng.uniform(0, 8), y + rng.uniform(-8, 8), -ln * 0.35), (16 + rng.uniform(0, 8), y + rng.uniform(-12, 12), -ln * 0.7), (14, y + rng.uniform(-12, 12), -ln)]
        wood_tube(m, "wood", pts, 1.2, 0.5, 4, 0.2, 0.9)
        for j in range(max(2, int((n // 5) * (1 if lod == 0 else 0.6)))):
            t = rng.uniform(0.1, 1.0)
            p = bez(pts[0], pts[1], pts[2], pts[3], 8)[int(t * 8)]
            up = norm((rng.uniform(-0.2, 0.5), rng.uniform(-0.6, 0.6), -1.0))
            side = rand_perp(rng, up)
            card(m, "leaf", p, up, side, size * 0.9, size * 0.8, droop=0.1, rows=1, n_bent=lambda q: (0.8, 0, 0.1), bent_amt=0.8, phase=rng.random(), wind=(0.45, 1.0), ao_fn=lambda q: 0.7 + 0.3 * clamp(-q[2] / 100.0))
    return m

@piece("BougainHang", "Nature", ["nature", "wall"], {"wood": "MI_Bark", "leaf": "MI_BougainOrange"}, variants="1:MI_BougainOrange|MI_BougainYellow|MI_BougainWhite", screen=(1.0, 0.2, 0.06),
       notes="Bougainvillea clump over a wall top with strands hanging <= 1.1 m (lowest point 2.9 m when the wall is 4 m). Origin = wall top, centre.")
def bougain_hang():
    return [build_bougain_hang(i) for i in range(3)]

# ---------------------------------------------------------------- Bougainvillea over an arch (origin = arch centre at the springline, arch in the YZ plane)
def build_bougain_arch(R, lod):
    m = Mesh(); rng = random.Random(25 + int(R))
    n = int(R * (0.55, 0.26, 0.11)[lod]); size = (36.0, 52.0, 78.0)[lod]
    path = []
    for i in range(25):
        a = math.pi * i / 24
        path.append((0.0, -math.cos(a) * (R + 2), math.sin(a) * (R + 2)))
    for off in (-8.0, 10.0):
        pts = [(off + rng.uniform(-3, 3), p[1] + rng.uniform(-3, 3), p[2] + rng.uniform(-2, 2)) for p in path]
        wood_tube(m, "wood", pts, 2.0, 1.4, 5 if lod == 0 else 4, 0.0, 0.15)
    ctr = (0, 0, R * 0.4)
    for k in range(n * 2):
        a = rng.uniform(0.0, math.pi)
        rr = R + rng.uniform(-4, 22)
        x = rng.uniform(-22, 22)
        p = (x, -math.cos(a) * rr, math.sin(a) * rr)
        tang = norm((0, math.sin(a), math.cos(a)))
        nf = norm((rng.uniform(-0.6, 0.6), -math.cos(a) * 0.5, math.sin(a) * 0.5 + 0.2))
        up = norm(add(mul(tang, rng.uniform(-1, 1)), mul(nf, 0.35)))
        up = norm(sub(up, mul(nf, dot(up, nf))))
        side = norm(cross(up, nf))
        nb = lambda q, c=ctr: norm(add(mul(norm(sub(q, c)), 0.7), (0, 0, 0.3)))
        card(m, "leaf", p, up, side, size * rng.uniform(0.8, 1.25), size / 1.1, droop=0.12, rows=2 if lod == 0 else 1, n_bent=nb, bent_amt=0.85, phase=rng.random(),
             wind=(0.2, 1.0), ao_fn=lambda q: 0.5 + 0.5 * clamp((math.hypot(q[1], q[2]) - R + 10) / 34.0))
    # short tails down the pillars (flat, <= 30 cm deep, end 90 cm below the springline)
    for sd in (-1, 1):
        for j in range(3):
            y = sd * (R + rng.uniform(-6, 14)); z = -rng.uniform(10, 60)
            up = norm((0.1, 0.0, -1.0)); side = (1, 0, 0)
            card(m, "leaf", (rng.uniform(-14, 14), y, 0.0 + z * 0.1), up, side, 50, 38, droop=0.0, rows=1, n_bent=lambda q: (0, sd * 0.4, 0.3), bent_amt=0.8, phase=rng.random(), wind=(0.3, 1.0), ao_fn=lambda q: 0.65)
    return m

for _R, _nm in ((150.0, "3"), (225.0, "45")):
    def _mk(R=_R, nm=_nm):
        @piece("BougainArch_" + nm, "Nature", ["nature", "span"], {"wood": "MI_Bark", "leaf": "MI_BougainOrange"}, variants="1:MI_BougainOrange|MI_BougainYellow|MI_BougainWhite", span=(R * 2 - 1, R * 2 + 1), screen=(1.0, 0.2, 0.06),
               notes="Garland over a round arch of span %.1f m: origin = arch centre at the springline, arch in the YZ plane (walk along X), band 40 cm thick, 25-30 cm wide pillars tails. Lowest point 0.9 m below the springline." % (R * 2 / 100))
        def f(): return [build_bougain_arch(R, i) for i in range(3)]
    _mk()

# ---------------------------------------------------------------- Ivy on a wall, 2 x 2.4 m, depth <= 12 cm
def build_ivy(lod):
    m = Mesh(); rng = random.Random(31)
    w, h = 200.0, 240.0
    mask = patch_mask(rng, w, h, 7)
    n = (120, 56, 24)[lod]; size = (34.0, 50.0, 76.0)[lod]
    wall_vines(m, "wood", rng, w, h, 6 if lod == 0 else 3, 1.5, mask)
    wall_cards(m, "leaf", rng, w, h, n, size, 1.0, 2.0, 11.0, mask, rows=1, down_bias=0.1, fall=0.0, wind_base=0.05, bent_x=0.8, ao_dmax=12.0)
    return m

@piece("IvyWall", "Nature", ["nature", "wall"], {"wood": "MI_Bark", "leaf": "MI_Ivy"}, shadow=False, screen=(1.0, 0.2, 0.06),
       notes="Ivy on a wall 2 x 2.4 m, at most 12 cm deep, rises from the floor. Origin bottom centre on the wall.")
def ivy_wall():
    return [build_ivy(i) for i in range(3)]

# ---------------------------------------------------------------- Flower box (1 m, hangs under a window)
def build_flowerbox(lod):
    m = Mesh(); rng = random.Random(41)
    box(m, "wood", (11.0, 0, 9.0), (22.0, 100.0, 18.0), 0, (0, 0, 0.5, 1))
    box(m, "wood", (22.5, 0, 12.0), (1.5, 102.0, 24.0), 0, (0, 0, 0.5, 1))        # front board rim
    box(m, "soil", (11.0, 0, 17.8), (19.0, 96.0, 0.6), 0, (0, 0, 0.5, 1))
    nclump = (7, 5, 3)[lod]
    for i in range(nclump):
        y = lerp(-42, 42, i / max(1, nclump - 1)) + rng.uniform(-3, 3); x = 10 + rng.uniform(-3, 3)
        fan_cards(m, "leaf", rng, (x, y, 18.0), (7, 4, 3)[lod], 24, 1.2, 1.0, 38, 78, droop=0.25, rows=1 if lod else 2, crown_c=(11, y, 14), ao_lo=0.5)
    if lod == 0:
        for i in range(10):
            y = rng.uniform(-44, 44)
            slot = ("flw0", "flw1", "flw2")[i % 3]
            stem_with_head(m, "stem", slot, rng, (rng.uniform(6, 16), y, 18.0), rng.uniform(16, 30), (rng.uniform(0.0, 0.5), rng.uniform(-0.15, 0.15)), rng.uniform(7, 10))
    # trailing ivy under the box front
    for i in range(3 if lod < 2 else 1):
        y = -30 + i * 30 + rng.uniform(-5, 5)
        for j in range(4):
            card(m, "ivy", (23.0 + rng.uniform(0, 4), y + rng.uniform(-6, 6), 14.0 - j * 8.0), norm((0.05, rng.uniform(-0.2, 0.2), -1.0)), (1, 0, 0), 26, 22, droop=0.0, rows=1,
                 n_bent=lambda p: (0.8, 0, 0.2), bent_amt=0.85, phase=rng.random(), wind=(0.3, 1.0), ao_fn=lambda p: 0.7)
    solid_out(m, ("wood", "soil"))
    return m

@piece("FlowerBox", "Nature", ["nature", "wall"], {"wood": "MI_WoodBox", "soil": "MI_Soil", "leaf": "MI_PotLeaf", "stem": "MI_StemGreen", "flw0": "MI_FlowerWhite", "flw1": "MI_FlowerYellow", "flw2": "MI_FlowerOrange", "ivy": "MI_Ivy"},
       variants="", screen=(1.0, 0.18, 0.05), notes="Flower box 1 m x 22 cm, stands on the window sill; origin = bottom centre on the wall; plants up to 45 cm.")
def flowerbox():
    return [build_flowerbox(i) for i in range(3)]

# ---------------------------------------------------------------- Lemon tree in a pot (solid)
def build_lemon(lod):
    m = Mesh(); rng = random.Random(51)
    terracotta_pot(m, "pot", 52, 22, 30)
    trunk = [(0, 0, 50), (3, -2, 90), (-4, 2, 130), (2, 1, 160)]
    wood_tube(m, "bark", [ (p[0], p[1], p[2]) for p in bez(trunk[0], trunk[1], trunk[2], trunk[3], 6)], 6.0, 3.5, 6 if lod == 0 else 4)
    crown_c = (0, 0, 175); crown_r = 70.0
    pads = [((0, 0, 190), (46, 46, 34)), ((26, 8, 160), (34, 32, 26)), ((-26, -6, 164), (34, 32, 26)), ((4, -28, 150), (30, 30, 24)), ((-6, 26, 152), (30, 28, 24))]
    ncard = (22, 10, 5)[lod]; size = (50.0, 66.0, 90.0)[lod]
    for k, (c, r) in enumerate(pads):
        leaf_pad(m, "leaf", random.Random(60 + k), c, r, ncard, size, 1.0, crown_c, crown_r, droop=0.1, rows=2 if lod == 0 else 1, ao_min=0.5, surface=(0.7, 1.15))
    if lod == 0:
        for k in range(7):
            a = rng.uniform(0, 6.28); rr = rng.uniform(18, 48)
            p = (math.cos(a) * rr, math.sin(a) * rr, rng.uniform(140, 185))
            lathe(m, "fruit", [(0.01, -3.6), (2.8, -2.0), (3.4, 0.5), (2.6, 3.0), (0.01, 4.4)], 6, p, (0, 0, 0.5, 1.0))
    solid_out(m, ("pot", "fruit"), ("soil",))
    return m

@piece("LemonPot", "Nature", ["nature", "floor"], {"pot": "MI_Terracotta", "soil": "MI_Soil", "bark": "MI_Bark", "leaf": "MI_Lemon", "fruit": "MI_Fruit"}, collision=("cyl", 40.0, 215.0, 0.0), screen=(1.0, 0.2, 0.06),
       notes="Lemon tree in a terracotta pot, 2.2 m, solid (cylinder 40 cm x 2.15 m).")
def lemon():
    return [build_lemon(i) for i in range(3)]

# ---------------------------------------------------------------- Potted plants
def build_potA(lod):
    m = Mesh(); rng = random.Random(61)
    terracotta_pot(m, "pot", 36, 17, 25)
    fan_cards(m, "leaf", rng, (0, 0, 34), (22, 10, 6)[lod], 50, 1.15, 3, 28, 80, droop=0.35, rows=2 if lod == 0 else 1, crown_c=(0, 0, 40), ao_lo=0.45)
    fan_cards(m, "leaf", rng, (0, 0, 34), (10, 5, 3)[lod], 34, 1.15, 2, 60, 85, droop=0.15, rows=1, crown_c=(0, 0, 40), ao_lo=0.55, yaw0=17)
    solid_out(m, ("pot",), ("soil",))
    return m
@piece("PotPlantA", "Nature", ["nature", "floor"], {"pot": "MI_Terracotta", "soil": "MI_Soil", "leaf": "MI_PotLeaf"}, collision=("cyl", 30.0, 90.0, 0.0), screen=(1.0, 0.2, 0.06),
       notes="Terracotta pot with a leafy plant, 90 cm, solid (cylinder 30 x 90 cm).")
def pot_a(): return [build_potA(i) for i in range(3)]

def build_potB(lod):
    m = Mesh(); rng = random.Random(62)
    lathe(m, "pot", [(15, 0), (20, 4), (24, 25), (23, 42), (26, 46), (26, 49), (22, 49)], 16, (0, 0, 0), (0, 0, 0.5, 1.0))
    lathe(m, "soil", [(0.01, 44), (21, 44)], 12, (0, 0, 0), (0, 0, 0.5, 1))
    fan_cards(m, "blade", rng, (0, 0, 44), (13, 7, 5)[lod], 62, 0.42, 2, 55, 88, droop=0.28, rows=2 if lod == 0 else 1, crown_c=(0, 0, 50), ao_lo=0.5, bend=0.25)
    solid_out(m, ("pot",), ("soil",))
    return m
@piece("PotPlantB", "Nature", ["nature", "floor"], {"pot": "MI_GlazeTeal", "soil": "MI_Soil", "blade": "MI_Agave"}, collision=("cyl", 28.0, 100.0, 0.0), screen=(1.0, 0.2, 0.06),
       notes="Glazed pot with an agave-like plant, 1 m, solid.")
def pot_b(): return [build_potB(i) for i in range(3)]

# ---------------------------------------------------------------- Agave in the ground
def build_agave(lod):
    m = Mesh(); rng = random.Random(71)
    nb = (16, 9, 6)[lod]
    for ring, (n, ang0, ang1, L) in enumerate(((nb, 18, 40, 82.0), (max(4, nb // 2), 50, 75, 66.0))):
        fan_cards(m, "blade", rng, (0, 0, 10), n, L, 0.42, 4, ang0, ang1, droop=0.18, rows=2 if lod == 0 else 1, crown_c=(0, 0, 25), ao_lo=0.45, yaw0=ring * 20, bend=0.3)
    return m
@piece("Agave", "Nature", ["nature", "floor"], {"blade": "MI_Agave"}, collision=("cyl", 14.0, 55.0, 0.0), screen=(1.0, 0.2, 0.06),
       notes="Agave rosette 1.7 m wide, 70 cm high; only the core is solid (cylinder 14 x 55 cm).")
def agave(): return [build_agave(i) for i in range(3)]

# ---------------------------------------------------------------- Oleander bush (solid)
def build_oleander(lod):
    m = Mesh(); rng = random.Random(81)
    crown_c = (0, 0, 80); crown_r = 85.0
    for k in range(6):
        a = k * 1.0472 + 0.3
        p0 = (math.cos(a) * 10, math.sin(a) * 10, 0); p3 = (math.cos(a) * 42, math.sin(a) * 42, 90 + rng.uniform(0, 30))
        wood_tube(m, "bark", bez(p0, (p0[0], p0[1], 40), (p3[0] * 0.7, p3[1] * 0.7, 60), p3, 5), 3.0, 1.2, 5 if lod == 0 else 3)
        c = (p3[0] * 1.15, p3[1] * 1.15, p3[2] + 8)
        leaf_pad(m, "leaf", random.Random(90 + k), c, (38, 38, 30), (14, 6, 3)[lod], (50.0, 66.0, 90.0)[lod], 1.0, crown_c, crown_r, droop=0.2, rows=2 if lod == 0 else 1, ao_min=0.5)
    leaf_pad(m, "leaf", random.Random(99), (0, 0, 120), (34, 34, 24), (12, 5, 3)[lod], (50.0, 66.0, 90.0)[lod], 1.0, crown_c, crown_r, droop=0.2, rows=2 if lod == 0 else 1, ao_min=0.5)
    return m
@piece("Oleander", "Nature", ["nature", "floor"], {"bark": "MI_Bark", "leaf": "MI_Oleander"}, collision=("cyl", 50.0, 135.0, 0.0), screen=(1.0, 0.2, 0.06),
       notes="Oleander bush 1.4 m with pale cream flowers, solid (cylinder 50 x 135 cm).")
def oleander(): return [build_oleander(i) for i in range(3)]

# ---------------------------------------------------------------- Ground cover
def build_grass(lod):
    m = Mesh(); rng = random.Random(91)
    for i in range((3, 2, 2)[lod]):
        yaw = i * 60.0 + rng.uniform(-10, 10)
        d = (math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), 0)
        card(m, "leaf", (0, 0, 0), (0, 0, 1), d, 20, 22, rows=2 if lod == 0 else 1, cols=1, n_bent=lambda p: (0, 0, 1), bent_amt=0.6, phase=rng.random(), wind=(0.1, 1.0), ao_fn=lambda p: 0.55 + 0.45 * clamp(p[2] / 16.0))
    return m
@piece("GrassTuft", "Nature", ["nature", "floor"], {"leaf": "MI_Grass"}, variants="0:MI_Grass|MI_GrassDry", screen=(1.0, 0.15, 0.04), notes="Grass tuft 20 cm, no collision.")
def grass(): return [build_grass(i) for i in range(3)]

def build_wallflowers(lod):
    m = Mesh(); rng = random.Random(95)
    for i in range((6, 4, 3)[lod]):
        a = rng.uniform(0, 6.28); r = rng.uniform(0, 8)
        stem_with_head(m, "stem", "flw", rng, (math.cos(a) * r, math.sin(a) * r, 0), rng.uniform(10, 22), (math.cos(a) * 0.15, math.sin(a) * 0.15), rng.uniform(5, 8))
    for i in range((4, 3, 2)[lod]):
        d = rand_perp(rng, (0, 0, 1))
        card(m, "grass", (rng.uniform(-4, 4), rng.uniform(-4, 4), 0), (d[0] * 0.2, d[1] * 0.2, 1), d, 14, 14, rows=1, n_bent=lambda p: (0, 0, 1), bent_amt=0.6, phase=rng.random(), wind=(0.1, 1.0), ao_fn=lambda p: 0.7)
    return m
@piece("WallFlowers", "Nature", ["nature", "floor"], {"stem": "MI_StemGreen", "flw": "MI_FlowerWhite", "grass": "MI_Grass"}, variants="1:MI_FlowerWhite|MI_FlowerYellow|MI_FlowerOrange|MI_FlowerCream", screen=(1.0, 0.15, 0.04),
       notes="Small flowers at wall bases, 25 cm.")
def wallflowers(): return [build_wallflowers(i) for i in range(3)]

def build_leaves(lod):
    m = Mesh(); rng = random.Random(97)
    for i in range((16, 9, 5)[lod]):
        a = rng.uniform(0, 6.28); r = rng.uniform(0, 34) ** 1.0
        base = (math.cos(a) * r, math.sin(a) * r, rng.uniform(0.3, 1.8))
        yaw = rng.uniform(0, 6.28)
        up = (math.cos(yaw), math.sin(yaw), rng.uniform(0.0, 0.12))
        side = norm(cross(up, (0, 0, 1)))
        card(m, "leaf", base, norm(up), side, rng.uniform(8, 14), rng.uniform(5, 9), rows=1, cols=1, n_bent=lambda p: (0, 0, 1), bent_amt=0.7, phase=rng.random(), wind=(0, 0), ao_fn=lambda p: 1.0, flip_normal=False)
    return m
@piece("FallenLeaves", "Nature", ["nature", "floor"], {"leaf": "MI_DryLeaf"}, screen=(1.0, 0.12, 0.03), shadow=False, notes="Flat patch of fallen leaves, 70 cm.")
def fallen(): return [build_leaves(i) for i in range(3)]
