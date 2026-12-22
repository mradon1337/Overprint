"""Pure-python mesh helpers for the nature / life / skyline kit (no unreal import, units = cm, Z up).

Vertex colour convention (all kit meshes):
  R = wind weight, low frequency sway (0 at the anchor, 1 at the free tip)
  G = flutter weight, high frequency (leaf / cloth edge)
  B = random phase 0..1 per card / piece part
  A = baked ambient occlusion / tint seed, 1 = open, 0 = deep inside
UV0: u across, v along the card (0..1). Materials draw the leaf shape from it.
"""
import math, random

def add(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def mul(a, k): return (a[0] * k, a[1] * k, a[2] * k)
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def length(a): return math.sqrt(dot(a, a))
def norm(a, fallback=(0.0, 0.0, 1.0)):
    l = length(a)
    return (a[0] / l, a[1] / l, a[2] / l) if l > 1e-9 else fallback
def lerp(a, b, t): return a + (b - a) * t
def lerp3(a, b, t): return (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t)
def clamp(x, a=0.0, b=1.0): return a if x < a else (b if x > b else x)
def smoothstep(a, b, x):
    t = clamp((x - a) / (b - a)) if b != a else 0.0
    return t * t * (3 - 2 * t)

def perp_frame(axis):
    """two unit vectors orthogonal to axis"""
    a = norm(axis)
    ref = (0.0, 0.0, 1.0) if abs(a[2]) < 0.95 else (1.0, 0.0, 0.0)
    u = norm(cross(ref, a))
    v = cross(a, u)
    return u, v

def rot_z(p, deg):
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    return (p[0] * c - p[1] * s, p[0] * s + p[1] * c, p[2])

def rot_axis(p, axis, deg):
    k = norm(axis); c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    return add(add(mul(p, c), mul(cross(k, p), s)), mul(k, dot(k, p) * (1 - c)))


class Mesh:
    def __init__(self):
        self.P = []; self.N = []; self.UV = []; self.C = []
        self.UV1 = []        # optional (x, y, z) triple per vertex (written to UV1 / UV2.x), used by shader-animated pieces
        self.use_uv1 = False
        self.sec = {}   # slot name -> list of (a, b, c)

    def vert(self, p, n, uv=(0.0, 0.0), c=(0.0, 0.0, 0.0, 1.0), uv1=None):
        self.P.append(p); self.N.append(norm(n)); self.UV.append(uv); self.C.append(c)
        if uv1 is not None: self.use_uv1 = True
        self.UV1.append(uv1 if uv1 is not None else (0.0, 0.0, 0.0))
        return len(self.P) - 1

    def tri(self, slot, a, b, c):
        self.sec.setdefault(slot, []).append((a, b, c))

    def quad(self, slot, a, b, c, d):
        self.tri(slot, a, b, c); self.tri(slot, a, c, d)

    def tri_count(self):
        return sum(len(v) for v in self.sec.values())

    def append(self, o, move=(0, 0, 0), yaw=0.0, scale=1.0, slot_map=None):
        base = len(self.P)
        for p, n, uv, c, u1 in zip(o.P, o.N, o.UV, o.C, o.UV1):
            p2 = rot_z(mul(p, scale), yaw); n2 = rot_z(n, yaw)
            self.vert(add(p2, move), n2, uv, c, u1 if o.use_uv1 else None)
        for slot, tris in o.sec.items():
            s = slot_map.get(slot, slot) if slot_map else slot
            for a, b, c in tris:
                self.tri(s, a + base, b + base, c + base)

    def bounds(self):
        xs = [p[0] for p in self.P]; ys = [p[1] for p in self.P]; zs = [p[2] for p in self.P]
        return (min(xs), min(ys), min(zs)), (max(xs), max(ys), max(zs))

    def recolor_a(self, fn):
        """replace alpha (AO) of every vertex by fn(position, normal, old_a)"""
        for i, p in enumerate(self.P):
            c = self.C[i]
            self.C[i] = (c[0], c[1], c[2], clamp(fn(p, self.N[i], c[3])))


# ---------------------------------------------------------------- solid primitives
def box(m, slot, center, size, yaw=0.0, color=(0, 0, 0, 1), uv_scale=100.0, rot_x=0.0):
    sx, sy, sz = size[0] / 2, size[1] / 2, size[2] / 2
    faces = [((1, 0, 0), (0, 1, 0), (0, 0, 1)), ((-1, 0, 0), (0, -1, 0), (0, 0, 1)),
             ((0, 1, 0), (-1, 0, 0), (0, 0, 1)), ((0, -1, 0), (1, 0, 0), (0, 0, 1)),
             ((0, 0, 1), (1, 0, 0), (0, 1, 0)), ((0, 0, -1), (1, 0, 0), (0, -1, 0))]
    ext = (sx, sy, sz)
    for n, u, v in faces:
        corners = []
        for su, sv in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            hn = abs(n[0]) * sx + abs(n[1]) * sy + abs(n[2]) * sz
            hu = abs(u[0]) * sx + abs(u[1]) * sy + abs(u[2]) * sz
            hv = abs(v[0]) * sx + abs(v[1]) * sy + abs(v[2]) * sz
            pos = (n[0] * hn + u[0] * su * hu + v[0] * sv * hv, n[1] * hn + u[1] * su * hu + v[1] * sv * hv, n[2] * hn + u[2] * su * hu + v[2] * sv * hv)
            if rot_x:
                pos = rot_axis(pos, (1, 0, 0), rot_x)
            pos = add(rot_z(pos, yaw), center)
            nn = rot_z(rot_axis(n, (1, 0, 0), rot_x) if rot_x else n, yaw)
            corners.append(m.vert(pos, nn, ((su * hu + hu) / uv_scale, (sv * hv + hv) / uv_scale), color))
        m.quad(slot, *corners)


def lathe(m, slot, profile, segs=12, center=(0, 0, 0), color=(0, 0, 0, 1), uv_scale=100.0, sharp=False, color_fn=None):
    """profile = [(r, z), ...] from bottom to top, revolved around Z. Smooth normals from the profile slope."""
    n = len(profile)
    rings = []
    for i, (r, z) in enumerate(profile):
        if i == 0: dr, dz = profile[1][0] - r, profile[1][1] - z
        elif i == n - 1: dr, dz = r - profile[i - 1][0], z - profile[i - 1][1]
        else: dr, dz = profile[i + 1][0] - profile[i - 1][0], profile[i + 1][1] - profile[i - 1][1]
        nr, nz = dz, -dr          # outward normal in (r, z)
        l = math.hypot(nr, nz) or 1.0
        nr, nz = nr / l, nz / l
        ring = []
        for s in range(segs + 1):
            a = 2 * math.pi * s / segs
            ca, sa = math.cos(a), math.sin(a)
            col = color_fn(i, s, r, z) if color_fn else color
            ring.append(m.vert((center[0] + ca * r, center[1] + sa * r, center[2] + z), (ca * nr, sa * nr, nz), (s / segs * (2 * math.pi * max(r, 1.0)) / uv_scale, z / uv_scale), col))
        rings.append(ring)
    for i in range(n - 1):
        for s in range(segs):
            m.quad(slot, rings[i][s], rings[i][s + 1], rings[i + 1][s + 1], rings[i + 1][s])
    return rings


def tube(m, slot, pts, radii, segs=6, color_fn=None, uv_scale=100.0, cap_end=False, normal_bias=None):
    """round tube along a polyline with parallel-transport frames. color_fn(t) -> RGBA. normal_bias(p) -> extra normal direction blended in (bent normals)."""
    n = len(pts)
    tang = []
    for i in range(n):
        a = pts[max(i - 1, 0)]; b = pts[min(i + 1, n - 1)]
        tang.append(norm(sub(b, a)))
    u, v = perp_frame(tang[0])
    rings = []; acc = 0.0
    for i in range(n):
        if i > 0:
            acc += length(sub(pts[i], pts[i - 1]))
            # parallel transport
            axis = cross(tang[i - 1], tang[i])
            if length(axis) > 1e-6:
                ang = math.degrees(math.asin(clamp(length(axis), -1, 1)))
                u = norm(rot_axis(u, axis, ang)); v = norm(rot_axis(v, axis, ang))
            u = norm(sub(u, mul(tang[i], dot(u, tang[i])))); v = cross(tang[i], u)
        t = i / max(n - 1, 1)
        col = color_fn(t) if color_fn else (t, 0, 0, 1)
        ring = []
        for s in range(segs + 1):
            a = 2 * math.pi * s / segs
            d = add(mul(u, math.cos(a)), mul(v, math.sin(a)))
            nn = d
            if normal_bias:
                nn = norm(add(mul(d, 0.65), mul(norm(normal_bias(pts[i])), 0.35)))
            ring.append(m.vert(add(pts[i], mul(d, radii[i])), nn, (s / segs * 0.5, acc / uv_scale), col))
        rings.append(ring)
    for i in range(n - 1):
        for s in range(segs):
            m.quad(slot, rings[i][s], rings[i + 1][s], rings[i + 1][s + 1], rings[i][s + 1])
    if cap_end:
        c = m.vert(pts[-1], tang[-1], (0.25, acc / uv_scale), color_fn(1.0) if color_fn else (1, 0, 0, 1))
        for s in range(segs):
            m.tri(slot, rings[-1][s], rings[-1][s + 1], c)
    return rings


def cone(m, slot, base, height, radius, segs=8, color=(0, 0, 0, 1)):
    return lathe(m, slot, [(radius, 0.0), (radius * 0.01, height)], segs, base, color)


# ---------------------------------------------------------------- cards (foliage, cloth)
def card(m, slot, base, up, side, length_, width, droop=0.0, rows=2, cols=1, bend=0.0,
         n_bent=None, bent_amt=0.8, color_a=1.0, phase=0.0, wind=(0.3, 1.0), uv_rect=(0, 0, 1, 1), taper=1.0, ao_fn=None, flip_normal=False):
    """A curved card. base: attach point, up: direction along the card, side: across.
    droop: bends the tip toward -Z (fraction of length). bend: cup across (fraction of width).
    n_bent(p) -> unit direction the normal is bent toward (soft crown shading) blended by bent_amt.
    wind = (R at base, R at tip). Returns vertex index grid."""
    up = norm(up); side = norm(sub(side, mul(up, dot(side, up))))
    face = norm(cross(side, up))
    if flip_normal: face = mul(face, -1)
    idx = []
    for r in range(rows + 1):
        v = r / rows
        row = []
        c0 = base
        # curved spine
        sp = add(c0, mul(up, v * length_))
        sp = add(sp, (0, 0, -droop * length_ * v * v))
        w = width * lerp(1.0, taper, v)
        for c in range(cols + 1):
            uu = c / cols
            x = (uu - 0.5) * w
            p = add(sp, mul(side, x))
            p = add(p, mul(face, bend * width * (abs(uu - 0.5) * 2) ** 2 * 0.5))
            nrm = face
            if n_bent:
                nb = norm(n_bent(p))
                nrm = norm(add(mul(face, 1 - bent_amt), mul(nb, bent_amt)))
                if dot(nrm, face) < 0 and bent_amt < 1: nrm = nb
            ao = ao_fn(p) if ao_fn else color_a
            colr = (lerp(wind[0], wind[1], v), v, phase, ao)
            uvx = lerp(uv_rect[0], uv_rect[2], uu); uvy = lerp(uv_rect[1], uv_rect[3], v)
            row.append(m.vert(p, nrm, (uvx, uvy), colr))
        idx.append(row)
    for r in range(rows):
        for c in range(cols):
            m.quad(slot, idx[r][c], idx[r][c + 1], idx[r + 1][c + 1], idx[r + 1][c])
    return idx


def ellipsoid_dirs(rng, n, squash=1.0):
    """n well spread unit directions (fibonacci), with random jitter"""
    out = []
    off = rng.random() * 6.28
    for i in range(n):
        y = 1 - 2 * (i + 0.5) / n
        r = math.sqrt(max(0.0, 1 - y * y))
        th = i * 2.399963 + off
        d = (math.cos(th) * r, math.sin(th) * r, y * squash)
        out.append(norm(d))
    return out
