"""Skyline pieces: everything outside the playable area. Merged meshes around the origin (map centre), no shadows, material M_Far (unlit, painted sun/shade, haze).
Layout (cm): houses from r = 38 m, hills / terraces up to r = 320 m, the sea sector towards +X (shore at r ~ 105-140 m), church mound at (46, 47) m, ridges at 420-480 m.
Scale the instance (1.2-1.8) for bigger maps. Terrain is flat at z = 0 near the map and 6 cm below the map floor inside r < 20 m."""
import math, random
from nature_geo import *
import nature_geo as G
from kit_registry import piece

def lin3(c): return (c[0] ** 2.2, c[1] ** 2.2, c[2] ** 2.2)
def colv(c, tint=0.0, seed=0.0): return (c[0] ** 2.2, c[1] ** 2.2, c[2] ** 2.2, 1.0)

GARDENS = []
R0 = 6500.0            # town starts here; flat ground (the playable map) inside
TH_CH = math.radians(140.0)
CHURCH = (math.cos(TH_CH) * 19500.0, math.sin(TH_CH) * 19500.0)

def nz(x, y):
    return 0.5 + 0.5 * (math.sin(x * 0.00031 + 1.7) * math.cos(y * 0.00027 + 0.4) * 0.6 + math.sin((x + y) * 0.00071 + 0.3) * 0.4)

def terrace(h, step=420.0):
    t = h / step; f = math.floor(t)
    return (f + smoothstep(0.55, 1.0, t - f)) * step

def H0(x, y):
    r = math.hypot(x, y); th = math.atan2(y, x)
    sea = smoothstep(0.35, 0.85, math.cos(th))                      # +X: the slope opens to the harbour
    t = smoothstep(R0 - 200.0, R0 + 1500.0, r)
    slope = 0.74 * (1.0 - 0.55 * sea) * (0.9 + 0.2 * nz(x * 0.8, y * 0.8))
    h = slope * max(r - R0, 0.0) * t
    h = min(h, 17000.0 + 0.12 * max(r - 29000.0, 0.0))
    h = terrace(h) * (0.97 + 0.06 * nz(x * 2.1, y * 2.1))
    h = lerp(h, -900.0, sea * smoothstep(19000.0, 31000.0, r))
    return h - 6.0 * (1 - t)

def H(x, y):
    h = H0(x, y)
    d = math.hypot(x - CHURCH[0], y - CHURCH[1])
    if d < 3400.0:
        hc = H0(*CHURCH)
        h = lerp(hc, h, smoothstep(2000.0, 3400.0, d))
    return h

def ground_color(x, y, h, slope, rng):
    r = math.hypot(x, y)
    n1 = nz(x * 0.7 + 4000, y * 0.7); n2 = nz(x * 2.2, y * 2.2 + 900)
    if r > 9000.0 and h < 380.0: base = (0.84, 0.78, 0.62)   # beach
    elif r < 28500.0:                                  # town zone: stone, dust, alleys (never lawn)
        base = (0.60, 0.52, 0.43) if n1 > 0.5 else (0.66, 0.57, 0.46)
        if slope > 0.5: base = (0.74, 0.66, 0.54)
    elif slope > 0.55: base = (0.78, 0.70, 0.56)
    elif h < 22000.0: base = (0.58, 0.66, 0.38) if n2 > 0.5 else ((0.70, 0.64, 0.40) if n1 > 0.5 else (0.48, 0.60, 0.35))
    else: base = (0.66, 0.60, 0.46) if n2 > 0.45 else (0.52, 0.58, 0.40)
    k = 0.94 + 0.12 * rng.random()
    return colv((base[0] * k, base[1] * k, base[2] * k))

# ---------------------------------------------------------------- house construction
class HB:
    """builds houses into mesh m / slot; world position (cx, cy, z0 = ground level at the house), yaw in degrees"""
    def __init__(self, m, slot, cx, cy, z0, yaw, tint, seed):
        self.m = m; self.slot = slot; self.o = (cx, cy, z0); self.yaw = yaw; self.tint = tint; self.seed = seed; self.hm = 9.0
    def W(self, x, y, z): return add(rot_z((x, y, z), self.yaw), self.o)
    def Nw(self, n): return rot_z(n, self.yaw)
    def wall(self, x0, y0, x1, y1, za, zb, outward):
        """wall quad from (x0,y0) to (x1,y1), z za..zb; outward = local unit normal"""
        L = math.hypot(x1 - x0, y1 - y0) / 100.0
        n = self.Nw(outward)
        c = (1.0, min(self.hm, 39.0) / 40.0, self.seed, 1.0)
        a = self.m.vert(self.W(x0, y0, za), n, (0.0, za / 100.0), c); b = self.m.vert(self.W(x1, y1, za), n, (L, za / 100.0), c)
        d = self.m.vert(self.W(x1, y1, zb), n, (L, zb / 100.0), c); e = self.m.vert(self.W(x0, y0, zb), n, (0.0, zb / 100.0), c)
        self.m.quad(self.slot, a, b, d, e)
    def walls_box(self, x0, y0, x1, y1, za, zb):
        self.wall(x0, y0, x1, y0, za, zb, (0, -1, 0)); self.wall(x1, y0, x1, y1, za, zb, (1, 0, 0))
        self.wall(x1, y1, x0, y1, za, zb, (0, 1, 0)); self.wall(x0, y1, x0, y0, za, zb, (-1, 0, 0))
    def roof_quad(self, p0, p1, p2, p3, n, uvs):
        c = (0.0, min(self.hm, 39.0) / 40.0, self.seed, 1.0)
        v = [self.m.vert(self.W(*p), self.Nw(n), uv, c) for p, uv in zip((p0, p1, p2, p3), uvs)]
        self.m.quad(self.slot, *v)
    def top(self, x0, y0, x1, y1, z):
        c = (1.0, min(self.hm, 39.0) / 40.0, self.seed, 1.0)
        v = [self.m.vert(self.W(x, y, z), self.Nw((0, 0, 1)), (0.3, 0.5), c) for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))]
        self.m.quad(self.slot, v[0], v[3], v[2], v[1])
    def gable(self, x0, y0, x1, y1, ze, rise, axis="y", over=45.0):
        """gable roof over the rectangle; axis = ridge direction"""
        if axis == "y":
            xm = (x0 + x1) / 2
            L = (y1 - y0 + 2 * over) / 100.0; S = math.hypot((x1 - x0) / 2 + over, rise) / 100.0
            k = rise / ((x1 - x0) / 2 + over)
            xa, xb = x0 - over, x1 + over; ya, yb = y0 - over, y1 + over; zr = ze + rise
            zl = ze - over * k
            nl = norm((-rise, 0, (x1 - x0) / 2 + over)); nr = (-nl[0], 0, nl[2])
            self.roof_quad((xa, ya, zl), (xa, yb, zl), (xm, yb, zr), (xm, ya, zr), nl, ((0, 0), (L, 0), (L, S), (0, S)))
            self.roof_quad((xb, yb, zl), (xb, ya, zl), (xm, ya, zr), (xm, yb, zr), nr, ((0, 0), (L, 0), (L, S), (0, S)))
            self.tri_gable((x0, y0), (x1, y0), xm, ze, zr, (0, -1, 0)); self.tri_gable((x1, y1), (x0, y1), xm, ze, zr, (0, 1, 0))
        else:
            ym = (y0 + y1) / 2
            L = (x1 - x0 + 2 * over) / 100.0; S = math.hypot((y1 - y0) / 2 + over, rise) / 100.0
            k = rise / ((y1 - y0) / 2 + over)
            xa, xb = x0 - over, x1 + over; ya, yb = y0 - over, y1 + over; zr = ze + rise; zl = ze - over * k
            nl = norm((0, -rise, (y1 - y0) / 2 + over)); nr = (0, -nl[1], nl[2])
            self.roof_quad((xb, ya, zl), (xa, ya, zl), (xa, ym, zr), (xb, ym, zr), nl, ((0, 0), (L, 0), (L, S), (0, S)))
            self.roof_quad((xa, yb, zl), (xb, yb, zl), (xb, ym, zr), (xa, ym, zr), nr, ((0, 0), (L, 0), (L, S), (0, S)))
            self.tri_gable_x((x1, y0), (x1, y1), ym, ze, zr, (1, 0, 0)); self.tri_gable_x((x0, y1), (x0, y0), ym, ze, zr, (-1, 0, 0))
    def tri_gable(self, a, b, xm, ze, zr, n):
        c = (1.0, min(self.hm, 39.0) / 40.0, self.seed, 1.0)
        L = abs(b[0] - a[0]) / 100.0
        p0 = self.m.vert(self.W(a[0], a[1], ze), self.Nw(n), (0, ze / 100.0), c); p1 = self.m.vert(self.W(b[0], b[1], ze), self.Nw(n), (L, ze / 100.0), c)
        p2 = self.m.vert(self.W(xm, a[1], zr), self.Nw(n), (L / 2, zr / 100.0), c)
        self.m.tri(self.slot, p0, p1, p2)
    def tri_gable_x(self, a, b, ym, ze, zr, n):
        c = (1.0, min(self.hm, 39.0) / 40.0, self.seed, 1.0)
        L = abs(b[1] - a[1]) / 100.0
        p0 = self.m.vert(self.W(a[0], a[1], ze), self.Nw(n), (0, ze / 100.0), c); p1 = self.m.vert(self.W(b[0], b[1], ze), self.Nw(n), (L, ze / 100.0), c)
        p2 = self.m.vert(self.W(a[0], ym, zr), self.Nw(n), (L / 2, zr / 100.0), c)
        self.m.tri(self.slot, p0, p1, p2)
    def hip(self, x0, y0, x1, y1, ze, rise, over=40.0, ridge=0.35):
        xa, xb, ya, yb = x0 - over, x1 + over, y0 - over, y1 + over
        cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
        hx, hy = (x1 - x0) / 2 * ridge, (y1 - y0) / 2 * ridge
        zr = ze + rise; zl = ze - over * rise / ((x1 - x0) / 2)
        r = [(cx - hx, cy - hy, zr), (cx + hx, cy - hy, zr), (cx + hx, cy + hy, zr), (cx - hx, cy + hy, zr)]
        e = [(xa, ya, zl), (xb, ya, zl), (xb, yb, zl), (xa, yb, zl)]
        L = (xb - xa) / 100.0; S = rise / 70.0
        for i in range(4):
            j = (i + 1) % 4
            mid = norm(add(sub(add(r[i], r[j]), (0, 0, 0)), (0, 0, 0)))
            nrm = norm(cross(sub(e[j], e[i]), sub(r[i], e[i])))
            if nrm[2] < 0: nrm = mul(nrm, -1)
            self.roof_quad(e[i], e[j], r[j], r[i], nrm, ((0, 0), (L, 0), (L * 0.6, S), (L * 0.4, S)))
        self.top(r[0][0], r[0][1], r[2][0], r[2][1], zr)
    def chimney(self, x, y, ze, h=160.0, w=45.0):
        c = (1.0, min(self.hm, 39.0) / 40.0, self.seed, 1.0)
        for dx, dy, nrm in ((0, -1, (0, -1, 0)), (1, 0, (1, 0, 0)), (0, 1, (0, 1, 0)), (-1, 0, (-1, 0, 0))):
            px = x + dx * w / 2; py = y + dy * w / 2
            tx, ty = -dy * w / 2, dx * w / 2
            a = self.m.vert(self.W(px - tx, py - ty, ze), self.Nw(nrm), (0, 0.5), c); b = self.m.vert(self.W(px + tx, py + ty, ze), self.Nw(nrm), (0.5, 0.5), c)
            d = self.m.vert(self.W(px + tx, py + ty, ze + h), self.Nw(nrm), (0.5, 0.5), c); e = self.m.vert(self.W(px - tx, py - ty, ze + h), self.Nw(nrm), (0, 0.5), c)
            self.m.quad(self.slot, a, b, d, e)
        self.top(x - w / 2, y - w / 2, x + w / 2, y + w / 2, ze + h)
        return self.W(x, y, ze + h)

def house(m, slot, kind, cx, cy, z0, yaw, rng, tint, seed, chim, wmax=1000.0):
    h = HB(m, slot, cx, cy, z0, yaw, tint, seed)
    fl = lambda n: 310.0 * n + 40.0
    if kind == 0:     # gable house
        w, d = wmax * rng.uniform(0.85, 1.0), rng.uniform(750, 1000); z = fl(rng.choice([2, 3, 3, 4])); h.hm = z / 100
        h.walls_box(-w / 2, -d / 2, w / 2, d / 2, -900, z); h.gable(-w / 2, -d / 2, w / 2, d / 2, z, rng.uniform(250, 340), rng.choice(["y", "x"]), 35)
        chim.append(h.chimney(w * 0.2, d * 0.15, z + 220, 150))
    elif kind == 1:   # hip roof, tall
        w, d = wmax * rng.uniform(0.85, 1.0), rng.uniform(800, 950); z = fl(rng.choice([3, 4])); h.hm = z / 100
        h.walls_box(-w / 2, -d / 2, w / 2, d / 2, -900, z); h.hip(-w / 2, -d / 2, w / 2, d / 2, z, rng.uniform(250, 340), 35)
    elif kind == 2:   # flat roof with parapet and a roof house
        w, d = wmax * rng.uniform(0.85, 1.0), rng.uniform(750, 950); z = fl(rng.choice([2, 3, 4])); h.hm = z / 100 + 0.9
        h.walls_box(-w / 2, -d / 2, w / 2, d / 2, -900, z + 90); h.top(-w / 2, -d / 2, w / 2, d / 2, z + 90)
        sw, sd = w * 0.35, d * 0.4
        h.walls_box(-w / 2 + 60, -sd / 2, -w / 2 + 60 + sw, sd / 2, z + 90, z + 330); h.top(-w / 2 + 60, -sd / 2, -w / 2 + 60 + sw, sd / 2, z + 330)
    elif kind == 3:   # L shape, two gables
        w1, d1 = wmax, rng.uniform(600, 700); w2, d2 = rng.uniform(450, 600), rng.uniform(300, 450); z = fl(3); h.hm = z / 100
        h.walls_box(-w1 / 2, -d1 / 2, w1 / 2, d1 / 2, -900, z); h.gable(-w1 / 2, -d1 / 2, w1 / 2, d1 / 2, z, 260, "x", 35)
        h.walls_box(w1 / 2 - w2, d1 / 2, w1 / 2, d1 / 2 + d2, -900, z - 60); h.gable(w1 / 2 - w2, d1 / 2, w1 / 2, d1 / 2 + d2, z - 60, 220, "y", 30)
        chim.append(h.chimney(-w1 * 0.25, 0, z + 200, 160))
    elif kind == 4:   # tower house with a pyramid roof + a low wing
        w = rng.uniform(520, 620); z = fl(5); h.hm = z / 100
        h.walls_box(-w / 2, -w / 2, w / 2, w / 2, -900, z); h.hip(-w / 2, -w / 2, w / 2, w / 2, z, 420, 45, 0.05)
        h.walls_box(w / 2, -250, w / 2 + 450, 250, -900, 380); h.gable(w / 2, -250, w / 2 + 450, 250, 380, 190, "x", 30)
    elif kind == 5:   # mono-pitch shed roof house
        w, d = wmax * rng.uniform(0.85, 1.0), rng.uniform(600, 750); z = fl(3); h.hm = (z + 120) / 100
        h.walls_box(-w / 2, -d / 2, w / 2, d / 2, -900, z + 120)
        h.roof_quad((-w / 2 - 35, -d / 2 - 35, z), (w / 2 + 35, -d / 2 - 35, z), (w / 2 + 35, d / 2 + 35, z + 260), (-w / 2 - 35, d / 2 + 35, z + 260), norm((0, -260, d)), ((0, 0), (w / 100, 0), (w / 100, d / 100), (0, d / 100)))
    elif kind == 6:   # tall narrow house, gable to the street
        w, d = wmax * rng.uniform(0.6, 0.75), rng.uniform(900, 1000); z = fl(4); h.hm = z / 100
        h.walls_box(-w / 2, -d / 2, w / 2, d / 2, -900, z); h.gable(-w / 2, -d / 2, w / 2, d / 2, z, 330, "y", 30)
        chim.append(h.chimney(0, d * 0.2, z + 260, 170))
    else:             # terrace of three narrow houses of different heights
        wid = wmax / 3.0 * 0.98
        for k in range(3):
            z = fl(rng.choice([2, 3, 4]))
            x0 = (k - 1.5) * wid; x1 = x0 + wid - 8
            h2 = HB(m, slot, cx, cy, z0, yaw, (tint + 0.3 * k) % 1.0, (seed + k * 0.173) % 1.0); h2.hm = z / 100
            d = 850
            h2.walls_box(x0, -d / 2, x1, d / 2, -900, z); h2.gable(x0, -d / 2, x1, d / 2, z, 210, "y", 20)

def sample_ground(x, y, w):
    return min(H(x + dx * w, y + dy * w) for dx in (-1, 0, 1) for dy in (-1, 0, 1))

def build_town():
    del GARDENS[:]
    m = Mesh(); rng = random.Random(404)
    chim = []
    count = 0
    pitch_r = 1080.0
    k = 0
    r = 5200.0
    while r < 26800.0:
        n = int(2 * math.pi * r / 1010.0)
        pitch = 2 * math.pi * r / n
        for i in range(n):
            th = (i + 0.5 + rng.uniform(-0.08, 0.08)) / n * 2 * math.pi + k * 0.37
            R2 = r + rng.uniform(-60, 60)
            x, y = math.cos(th) * R2, math.sin(th) * R2
            if math.hypot(x - CHURCH[0], y - CHURCH[1]) < 3300: continue
            if abs(x) < 6200.0 and abs(y) < 5600.0: continue          # inside the playable map + its walls (map 112 x 100 m)
            if H(x, y) < 120.0 and r > 9000.0: continue
            if rng.random() < 0.07:                                         # garden: the land adds trees here
                GARDENS.append((x, y)); continue
            g = sample_ground(x, y, 480)
            house(m, "h%d" % rng.randrange(4), rng.choice([0, 0, 0, 1, 1, 2, 3, 3, 4, 5, 6, 7]), x, y, g, math.degrees(th) + 90 + rng.choice([0, 0, 0, 180]) * 0 + rng.uniform(-3, 3), rng,
                  rng.random(), rng.random(), chim, wmax=pitch * 0.95)
            count += 1
        r += pitch_r; k += 1
    church(m)
    return m, chim, count

def church(m):
    cx, cy = CHURCH
    g = H(cx, cy) - 0
    yaw = math.degrees(TH_CH) + 90.0
    h = HB(m, "stone", cx, cy, g, yaw, 0.0, 0.31)
    # nave 1400 x 3000, roof, apse, transept dome, tower
    h.walls_box(-700, -1500, 700, 1500, -1500, 1250)
    h.gable(-700, -1500, 700, 1500, 1250, 520, "y", 60)
    # apse
    seg = 10
    for i in range(seg):
        a0 = math.pi * i / seg; a1 = math.pi * (i + 1) / seg
        p0 = (math.cos(a0) * 700, -1500 - math.sin(a0) * 700); p1 = (math.cos(a1) * 700, -1500 - math.sin(a1) * 700)
        nrm = (math.cos((a0 + a1) / 2), -math.sin((a0 + a1) / 2), 0)
        h.wall(p0[0], p0[1], p1[0], p1[1], -700, 1250, nrm)
    # cone roof over the apse
    ring = [(math.cos(math.pi * i / seg) * 760, -1500 - math.sin(math.pi * i / seg) * 760, 1190) for i in range(seg + 1)]
    for i in range(seg):
        p0, p1 = ring[i], ring[i + 1]
        n = norm((((p0[0] + p1[0]) / 2), ((p0[1] + p1[1]) / 2 + 1500), 600))
        a = m.vert(h.W(*p0), h.Nw(n), (0, 0), (0, 0, 0.31, 1)); b = m.vert(h.W(*p1), h.Nw(n), (1, 0), (0, 0, 0.31, 1)); c = m.vert(h.W(0, -1500, 1550), h.Nw(n), (0.5, 1), (0, 0, 0.31, 1))
        m.tri("roofred", a, c, b)
    # dome over the crossing (octagonal drum + dome)
    drum = [(0.01 + 600, 1250), (600, 1900), (640, 1930)]
    from_ = G.lathe(m, "stone", [(600, 1180), (600, 1950), (640, 1990)], 8, h.W(0, 0, 0), (1, 0.5, 0.31, 1), 100.0)
    dome_prof = [(640, 1990)] + [(640 * math.cos(math.radians(a)), 1990 + 640 * 1.0 * math.sin(math.radians(a))) for a in range(15, 91, 15)]
    dome_prof[-1] = (0.01, dome_prof[-1][1])
    G.lathe(m, "dome", dome_prof, 12, h.W(0, 0, 0), (1, 0.5, 0.31, 1), 100.0)
    G.lathe(m, "stone", [(70, 2630), (70, 2800), (100, 2840), (0.01, 3000)], 6, h.W(0, 0, 0), (1, 0.5, 0.31, 1), 100.0)
    # bell tower at the facade corner: 520 x 520, belfry, pyramid spire
    tx, ty = 700 + 280, 1500 - 200
    h.walls_box(tx - 260, ty - 260, tx + 260, ty + 260, -1500, 3600)
    h.walls_box(tx - 230, ty - 230, tx + 230, ty + 230, 3600, 4400)
    for sd in range(4):                       # belfry openings: dark arches on all four faces
        a = math.radians(90 * sd)
        nrm = (math.cos(a), math.sin(a), 0); tg = (-math.sin(a), math.cos(a), 0)
        base = (tx + nrm[0] * 231, ty + nrm[1] * 231, 3780)
        quad = [add(base, add(mul(tg, -80), (0, 0, 0))), add(base, mul(tg, 80)), add(add(base, mul(tg, 80)), (0, 0, 340)), add(add(base, mul(tg, -80)), (0, 0, 340))]
        v = [m.vert(h.W(*q), h.Nw(nrm), (0, 0), (0, 0, 0.31, 1)) for q in quad]
        m.quad("glass", v[0], v[1], v[2], v[3])
    spire = [(300, 4400), (280, 4440), (0.01, 5900)]
    G.lathe(m, "dome", spire, 4, h.W(tx, ty, 0), (1, 0.5, 0.31, 1), 100.0)
    # facade windows / door
    for wx in (-380, 0, 380):
        v = [m.vert(h.W(wx + dx, 1500.2, 1000 + dz), h.Nw((0, 1, 0)), (0, 0), (0, 0, 0.31, 1)) for dx, dz in ((-70, 0), (70, 0), (70, 380), (-70, 380))]
        m.quad("glass", v[0], v[1], v[2], v[3])
    for sd in (-1, 1):
        for wy in (-900, -300, 300, 900):
            v = [m.vert(h.W(sd * 700.2, wy + dy, 700 + dz), h.Nw((sd, 0, 0)), (0, 0), (0, 0, 0.31, 1)) for dy, dz in ((-60, 0), (60, 0), (60, 380), (-60, 380))]
            m.quad("glass", v[0], v[1], v[2], v[3]) if sd > 0 else m.quad("glass", v[1], v[0], v[3], v[2])

def build_land():
    m = Mesh(); rng = random.Random(77)
    NR, NA = 64, 180
    r0, r1 = 3000.0, 46000.0
    rings = []
    for i in range(NR + 1):
        r = r0 * (r1 / r0) ** (i / NR)
        ring = []
        for j in range(NA + 1):
            th = 2 * math.pi * j / NA
            x, y = math.cos(th) * r, math.sin(th) * r
            ring.append((x, y, H(x, y)))
        rings.append(ring)
    vid = []
    for i in range(NR + 1):
        row = []
        for j in range(NA + 1):
            x, y, h = rings[i][j]
            jn = rings[i][min(j + 1, NA)]; jp = rings[i][max(j - 1, 0)]; inn = rings[min(i + 1, NR)][j]; ip = rings[max(i - 1, 0)][j]
            nv = norm(cross(sub(jn, jp), sub(inn, ip)))
            if nv[2] < 0: nv = mul(nv, -1)
            slope = 1 - nv[2]
            row.append(m.vert((x, y, h), nv, (0, 0), ground_color(x, y, h, slope * 1.4, rng)))
        vid.append(row)
    for i in range(NR):
        for j in range(NA):
            m.quad("hill", vid[i][j], vid[i][j + 1], vid[i + 1][j + 1], vid[i + 1][j])
    # trees: gardens inside the town, groves above it
    trng = random.Random(5)
    if not GARDENS: build_town()
    spots = []
    for (gx0, gy0) in GARDENS:
        for _ in range(trng.randint(3, 6)):
            spots.append((gx0 + trng.uniform(-450, 450), gy0 + trng.uniform(-450, 450), 0.55))
    sp = 1500.0
    gx = -46000.0
    while gx < 46000.0:
        gy = -46000.0
        while gy < 46000.0:
            x = gx + trng.uniform(-sp * 0.45, sp * 0.45); y = gy + trng.uniform(-sp * 0.45, sp * 0.45)
            gy += sp
            r = math.hypot(x, y)
            if r < 27900 or r > 44000: continue
            grove = nz(x * 1.9 + 100, y * 1.7)
            if grove < 0.42 or trng.random() < 0.2: continue
            spots.append((x, y, 1.0))
        gx += sp
    ntree = 0
    for (x, y, sc_) in spots:
        h = H(x, y)
        if h < -100: continue
        kind = trng.random()
        if kind < 0.45:       # cypress
            hh = trng.uniform(900, 1500) * sc_ ** 0.3; rr = hh * 0.12
            col = colv((0.14 + 0.05 * trng.random(), 0.30 + 0.06 * trng.random(), 0.20))
            G.lathe(m, "hill", [(rr, 0), (rr * 0.95, hh * 0.25), (rr * 0.6, hh * 0.7), (0.01, hh)], 5, (x, y, h - 30), col)
        elif kind < 0.78:     # umbrella pine
            hh = trng.uniform(1000, 1600); cr = hh * 0.34
            G.lathe(m, "hill", [(26, 0), (20, hh * 0.7)], 4, (x, y, h - 30), colv((0.36, 0.30, 0.24)))
            col = colv((0.26 + 0.08 * trng.random(), 0.42 + 0.06 * trng.random(), 0.24))
            G.lathe(m, "hill", [(cr * 0.5, hh * 0.62), (cr, hh * 0.72), (cr * 0.85, hh * 0.86), (cr * 0.4, hh * 0.95), (0.01, hh * 0.97)], 7, (x, y, h - 30), col)
        else:                 # olive / round tree
            hh = trng.uniform(500, 800); cr = hh * 0.55
            col = colv((0.40 + 0.08 * trng.random(), 0.52 + 0.06 * trng.random(), 0.34))
            G.lathe(m, "hill", [(cr * 0.4, hh * 0.2), (cr, hh * 0.55), (cr * 0.7, hh * 0.9), (0.01, hh)], 6, (x, y, h - 30), col)
        ntree += 1
    # city wall with towers
    wrng = random.Random(9)
    seg = 70
    th0 = math.radians(-20.0)
    for i in range(seg):
        th = th0 + 2 * math.pi * 0.62 * i / seg + math.radians(40.0)
        th2 = th0 + 2 * math.pi * 0.62 * (i + 1) / seg + math.radians(40.0)
        if math.cos(th) > 0.3: continue
        if (i % 17) in (5, 6): continue            # gaps
        R = 27600.0 + 300 * math.sin(th * 3)
        p0 = (math.cos(th) * R, math.sin(th) * R); p1 = (math.cos(th2) * R, math.sin(th2) * R)
        z0 = min(H(*p0), H(*p1)) - 200.0
        zt0 = H(*p0) + 900.0; zt1 = H(*p1) + 900.0
        nrm = norm((math.cos(th), math.sin(th), 0))
        a = m.vert((p0[0], p0[1], z0), nrm, (0, 0), colv((0.80, 0.72, 0.58))); b = m.vert((p1[0], p1[1], z0), nrm, (0, 0), colv((0.80, 0.72, 0.58)))
        c = m.vert((p1[0], p1[1], zt1), nrm, (0, 0), colv((0.88, 0.80, 0.66))); d = m.vert((p0[0], p0[1], zt0), nrm, (0, 0), colv((0.88, 0.80, 0.66)))
        m.quad("hill", a, b, c, d)
        # crenellations
        for k in range(3):
            t0 = (k + 0.1) / 3; t1 = (k + 0.55) / 3
            q0 = lerp3((p0[0], p0[1], zt0), (p1[0], p1[1], zt1), t0); q1 = lerp3((p0[0], p0[1], zt0), (p1[0], p1[1], zt1), t1)
            e = m.vert(q0, nrm, (0, 0), colv((0.88, 0.80, 0.66))); f = m.vert(q1, nrm, (0, 0), colv((0.88, 0.80, 0.66)))
            g = m.vert((q1[0], q1[1], q1[2] + 130), nrm, (0, 0), colv((0.92, 0.84, 0.70))); hh = m.vert((q0[0], q0[1], q0[2] + 130), nrm, (0, 0), colv((0.92, 0.84, 0.70)))
            m.quad("hill", e, f, g, hh)
        if i % 8 == 0:
            tx, ty = p0
            tz = H(tx, ty)
            G.lathe(m, "hill", [(460, tz - 600), (460, tz + 1500), (540, tz + 1600)], 8, (tx, ty, 0), colv((0.85, 0.77, 0.62)))
            G.lathe(m, "hill", [(600, tz + 1600), (0.01, tz + 2500)], 8, (tx, ty, 0), colv((0.72, 0.42, 0.30)))
    print("PY: land trees=%d" % ntree)
    return m

def build_ridges():
    m = Mesh(); rng = random.Random(12)
    for layer, (R, hmax, col) in enumerate(((52000.0, 22000.0, (0.62, 0.72, 0.80)), (60000.0, 30000.0, (0.72, 0.80, 0.90)))):
        NA = 160
        top = []; bot = []
        for j in range(NA + 1):
            th = 2 * math.pi * j / NA
            sea = smoothstep(0.55, 0.95, math.cos(th))
            hh = hmax * (0.35 + 0.65 * nz(math.cos(th) * 9000 + layer * 5000, math.sin(th) * 9000)) * (1 - 0.8 * sea) + 300
            x, y = math.cos(th) * R, math.sin(th) * R
            top.append(m.vert((x, y, hh), (-math.cos(th), -math.sin(th), 0.2), (0, 0), colv(col)))
            bot.append(m.vert((x, y, -1500.0), (-math.cos(th), -math.sin(th), 0.2), (0, 0), colv(col)))
        for j in range(NA):
            m.quad("hill", bot[j], bot[j + 1], top[j + 1], top[j])
    return m

def build_sea():
    m = Mesh()
    R = 58000.0
    z = -520.0
    NA = 24
    c = m.vert((0, 0, z), (0, 0, 1), (0, 0), (0, 0, 0, 1))
    ring = [m.vert((math.cos(2 * math.pi * i / NA) * R, math.sin(2 * math.pi * i / NA) * R, z), (0, 0, 1), (0, 0), (0, 0, 0, 1)) for i in range(NA + 1)]
    for i in range(NA):
        m.tri("sea", c, ring[i], ring[i + 1]) if False else m.tri("sea", c, ring[i + 1], ring[i])
    rng = random.Random(31)
    for k in range(8):
        a = rng.uniform(-0.8, 0.8); r = rng.uniform(15000, 40000)
        x, y = math.cos(a) * r, math.sin(a) * r
        sc = rng.uniform(0.7, 1.3)
        sl = "sail" if k % 3 else "sail2"
        yaw = rng.uniform(0, 6.28)
        d = (math.cos(yaw), math.sin(yaw), 0); nd = (-d[1], d[0], 0)
        def P(u, v, zz): return (x + d[0] * u * sc + nd[0] * v * sc, y + d[1] * u * sc + nd[1] * v * sc, z + zz * sc + 20)
        hull = [m.vert(P(-420, 0, 80), nd, (0, 0), (0, 0, 0, 1)), m.vert(P(420, 0, 80), nd, (0, 0), (0, 0, 0, 1)), m.vert(P(300, 0, 0), nd, (0, 0), (0, 0, 0, 1)), m.vert(P(-300, 0, 0), nd, (0, 0), (0, 0, 0, 1))]
        m.quad("hullm", *hull); m.quad("hullm", hull[3], hull[2], hull[1], hull[0])
        for sx, sw, sh in ((-40, 330, 1000), (140, 250, 760)):
            s = [m.vert(P(sx, 0, 90), nd, (0, 0), (0, 0, 0, 1)), m.vert(P(sx + sw, 0, 90), nd, (0, 0), (0, 0, 0, 1)), m.vert(P(sx, 0, 90 + sh), nd, (0, 0), (0, 0, 0, 1))]
            m.tri(sl, *s); m.tri(sl, s[0], s[2], s[1])
    return m

@piece("Sky_Town", "Skyline", ["skyline", "far"], {"h0": "MI_FarHouse0", "h1": "MI_FarHouse1", "h2": "MI_FarHouse2", "h3": "MI_FarHouse3", "stone": "MI_FarStone", "dome": "MI_FarDome", "roofred": "MI_FarRoofRed", "glass": "MI_FarGlass"},
       screen=(1.0,), shadow=False, notes="Town ring: ~120 houses of 8 types (gable, hip, flat + roof house, L shape, tower house, shed roof, narrow gable, terrace of three), r 43-122 m; church with dome + bell tower on a mound at (46, 47) m as landmark. One draw call per palette.")
def sky_town():
    m, chim, count = build_town()
    print("PY: town houses=%d chimneys=%s" % (count, [(round(c[0]), round(c[1]), round(c[2])) for c in chim[:6]]))
    return m

@piece("Sky_Land", "Skyline", ["skyline", "far"], {"hill": "MI_FarHill"}, screen=(1.0,), shadow=False,
       notes="Terrain ring r 12-340 m: terraced hills, groves, ~700 low poly cypress / pine / olive trees, a crenellated city wall with round towers, shore on the +X side. Flat at z = 0 near the map.")
def sky_land(): return build_land()

@piece("Sky_Ridges", "Skyline", ["skyline", "far"], {"hill": "MI_FarHill"}, screen=(1.0,), shadow=False, notes="Two hazy mountain ridge layers at 430 and 480 m, open towards the sea (+X).")
def sky_ridges(): return build_ridges()

@piece("Sky_Sea", "Skyline", ["skyline", "far"], {"sea": "MI_FarSea", "hullm": "MI_FarWall", "sail": "MI_FarSail", "sail2": "MI_FarSailTeal"}, screen=(1.0,), shadow=False,
       notes="Sea disc (r 580 m, z = -5.2 m) with 8 sailing boats; the shader gives the gradient, glitter and horizon haze.")
def sky_sea(): return build_sea()
