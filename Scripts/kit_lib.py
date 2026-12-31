# kit_lib.py - procedural mesh generator for the Overprint environment kit (cm, Z up, UE left-handed).
# Pure python mesh building (bevels, lofts, lathes, sweeps) -> GeometryScript DynamicMesh -> StaticMesh asset with LODs.
#
# Vertex colour convention (white = neutral, so engine primitives work with the same material):
#   R = 1 - edge wear (0 on worn/exposed edges and corners)   G = ambient occlusion / dirt (1 clean, 0 dark)
#   B = variation id per part (0..1)                          A = aux (1 default; wind weight in nature materials)
# Profiles for lathe/loft are lists of (a, b) points; closed profiles are turned CCW automatically, open ones run along
# the OUTER surface keeping the outside on the right-hand side (lathe: bottom -> top, outside = +r).
import math, random

def add(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def mul(a, s): return (a[0] * s, a[1] * s, a[2] * s)
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def length(a): return math.sqrt(dot(a, a))
def norm(a):
    l = length(a)
    return (a[0] / l, a[1] / l, a[2] / l) if l > 1e-12 else (0.0, 0.0, 1.0)
def lerp(a, b, t): return a + (b - a) * t
def clamp(x, lo=0.0, hi=1.0): return lo if x < lo else (hi if x > hi else x)

def hash01(*a):
    h = 2166136261
    for v in a:
        h = ((h ^ (int(v) & 0xFFFFFFFF)) * 16777619) & 0xFFFFFFFF
        h ^= h >> 13
    h = (h * 0x5bd1e995) & 0xFFFFFFFF
    h ^= h >> 15
    return (h & 0xFFFFFF) / 16777216.0

# ---------------------------------------------------------------- transforms (rotation matrix rows + translation)
def rot_x(d):
    c, s = math.cos(math.radians(d)), math.sin(math.radians(d)); return ((1, 0, 0), (0, c, -s), (0, s, c))
def rot_y(d):
    c, s = math.cos(math.radians(d)), math.sin(math.radians(d)); return ((c, 0, s), (0, 1, 0), (-s, 0, c))
def rot_z(d):
    c, s = math.cos(math.radians(d)), math.sin(math.radians(d)); return ((c, -s, 0), (s, c, 0), (0, 0, 1))
def mat_mul(A, B): return tuple(tuple(sum(A[i][k] * B[k][j] for k in range(3)) for j in range(3)) for i in range(3))
def mat_vec(R, v): return (dot(R[0], v), dot(R[1], v), dot(R[2], v))
IDENT = ((1, 0, 0), (0, 1, 0), (0, 0, 1))
def rot(rx=0, ry=0, rz=0): return mat_mul(rot_z(rz), mat_mul(rot_y(ry), rot_x(rx)))

# ---------------------------------------------------------------- 2D helpers
def area2(pts): return 0.5 * sum(pts[i][0] * pts[(i + 1) % len(pts)][1] - pts[(i + 1) % len(pts)][0] * pts[i][1] for i in range(len(pts)))

def fillet(pts, rad, seg=3, closed=True):
    """Round the corners of a 2D polyline. rad: float or list per point."""
    n = len(pts); out = []
    for i in range(n):
        r = rad[i] if isinstance(rad, (list, tuple)) else rad
        if (not closed and (i == 0 or i == n - 1)) or r <= 1e-4:
            out.append(pts[i]); continue
        a, b, c = pts[(i - 1) % n], pts[i], pts[(i + 1) % n]
        u1 = (a[0] - b[0], a[1] - b[1]); u2 = (c[0] - b[0], c[1] - b[1])
        l1, l2 = math.hypot(*u1), math.hypot(*u2)
        if l1 < 1e-6 or l2 < 1e-6: out.append(b); continue
        u1 = (u1[0] / l1, u1[1] / l1); u2 = (u2[0] / l2, u2[1] / l2)
        cosang = clamp(u1[0] * u2[0] + u1[1] * u2[1], -1, 1)
        ang = math.acos(cosang)
        if ang < 1e-3 or ang > math.pi - 1e-3: out.append(b); continue
        t = r / math.tan(ang / 2)
        t = min(t, l1 * 0.5, l2 * 0.5); r2 = t * math.tan(ang / 2)
        bis = (u1[0] + u2[0], u1[1] + u2[1]); bl = math.hypot(*bis); bis = (bis[0] / bl, bis[1] / bl)
        ctr = (b[0] + bis[0] * r2 / math.sin(ang / 2), b[1] + bis[1] * r2 / math.sin(ang / 2))
        t1 = (b[0] + u1[0] * t, b[1] + u1[1] * t); t2 = (b[0] + u2[0] * t, b[1] + u2[1] * t)
        a1 = math.atan2(t1[1] - ctr[1], t1[0] - ctr[0]); a2 = math.atan2(t2[1] - ctr[1], t2[0] - ctr[0])
        d = a2 - a1
        while d > math.pi: d -= 2 * math.pi
        while d < -math.pi: d += 2 * math.pi
        for k in range(seg + 1):
            aa = a1 + d * k / seg
            out.append((ctr[0] + math.cos(aa) * r2, ctr[1] + math.sin(aa) * r2))
    return out

def ear_clip(poly):
    """poly: CCW list of 2D points -> list of index triples."""
    idx = list(range(len(poly))); tris = []
    def inside(p, a, b, c):
        d1 = (p[0] - b[0]) * (a[1] - b[1]) - (a[0] - b[0]) * (p[1] - b[1])
        d2 = (p[0] - c[0]) * (b[1] - c[1]) - (b[0] - c[0]) * (p[1] - c[1])
        d3 = (p[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (p[1] - a[1])
        return not ((d1 < 0 or d2 < 0 or d3 < 0) and (d1 > 0 or d2 > 0 or d3 > 0))
    guard = 0
    while len(idx) > 3 and guard < 5000:
        guard += 1; clipped = False
        for k in range(len(idx)):
            i0, i1, i2 = idx[k - 1], idx[k], idx[(k + 1) % len(idx)]
            a, b, c = poly[i0], poly[i1], poly[i2]
            if (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]) <= 1e-9: continue
            if any(inside(poly[j], a, b, c) for j in idx if j not in (i0, i1, i2)): continue
            tris.append((i0, i1, i2)); idx.pop(k); clipped = True; break
        if not clipped: break
    if len(idx) == 3: tris.append((idx[0], idx[1], idx[2]))
    return tris

# ---------------------------------------------------------------- mesh
def smooth_prof(p, sub=3):
    """Catmull-Rom through the points of a lathe profile: round paper lanterns without corners in the outline."""
    out = []
    for i in range(len(p) - 1):
        a, b, c, d = p[max(i - 1, 0)], p[i], p[i + 1], p[min(i + 2, len(p) - 1)]
        for k in range(sub):
            t = k / sub
            out.append(tuple(0.5 * (2 * b[j] + (c[j] - a[j]) * t + (2 * a[j] - 5 * b[j] + 4 * c[j] - d[j]) * t * t + (3 * b[j] - a[j] - 3 * c[j] + d[j]) * t ** 3) for j in range(2)))
    return out + [tuple(p[-1])]

class Mesh:
    def __init__(s):
        s.P = []; s.N = []; s.UV = []; s.C = []; s.T = []; s.M = []

    def v(s, p, n, uv=(0, 0), c=(1, 1, 1, 1)):
        s.P.append((float(p[0]), float(p[1]), float(p[2]))); s.N.append(norm(n)); s.UV.append(uv); s.C.append(c)
        return len(s.P) - 1

    def tri(s, a, b, c, m=0):
        nn = cross(sub(s.P[b], s.P[a]), sub(s.P[c], s.P[a]))
        if length(nn) < 1e-7: return
        avg = add(add(s.N[a], s.N[b]), s.N[c])
        if dot(nn, avg) > 0: b, c = c, b      # UE wants the numeric normal of (b-a)x(c-a) pointing INTO the solid (checked in render)
        s.T.append((a, b, c)); s.M.append(m)

    def quad(s, a, b, c, d, m=0):
        s.tri(a, b, c, m); s.tri(a, c, d, m)

    def tris(s): return len(s.T)

    # ---- combine / transform
    def xform(s, R=IDENT, t=(0, 0, 0), sc=1.0):
        s.P = [add(mul(mat_vec(R, p), sc), t) for p in s.P]
        s.N = [norm(mat_vec(R, n)) for n in s.N]
        return s

    def copy(s):
        o = Mesh(); o.P = list(s.P); o.N = list(s.N); o.UV = list(s.UV); o.C = list(s.C); o.T = list(s.T); o.M = list(s.M); return o

    def add(s, o, R=IDENT, t=(0, 0, 0), sc=1.0, mat=None, mirror_x=False, matmap=None):
        base = len(s.P)
        for p, n, uv, c in zip(o.P, o.N, o.UV, o.C):
            if mirror_x: p = (-p[0], p[1], p[2]); n = (-n[0], n[1], n[2])
            s.P.append(add(mul(mat_vec(R, p), sc), t)); s.N.append(norm(mat_vec(R, n))); s.UV.append(uv); s.C.append(c)
        for (a, b, c), m in zip(o.T, o.M):
            if mirror_x: b, c = c, b
            s.T.append((a + base, b + base, c + base)); s.M.append((matmap.get(m, m) if matmap else m) if mat is None else mat)
        return s

    def smooth_normals(s):
        acc = {}
        for (a, b, c) in s.T:
            n = cross(sub(s.P[b], s.P[a]), sub(s.P[c], s.P[a]))
            for v in (a, b, c):
                k = (round(s.P[v][0], 2), round(s.P[v][1], 2), round(s.P[v][2], 2)); acc[k] = add(acc.get(k, (0, 0, 0)), n)
        for i, p in enumerate(s.P):
            k = (round(p[0], 2), round(p[1], 2), round(p[2], 2)); n = norm(acc[k])
            if dot(n, s.N[i]) < 0: n = mul(n, -1)
            s.N[i] = n
        return s

    def bounds(s):
        xs = [p[0] for p in s.P]; ys = [p[1] for p in s.P]; zs = [p[2] for p in s.P]
        return (min(xs), min(ys), min(zs)), (max(xs), max(ys), max(zs))

    # ---- loft: profile swept through frames (origin, ax, ay); profile point (a,b) -> o + ax*a + ay*b
    def loft(s, profile, frames, closed=True, loop=False, crease=38.0, mat=0, caps=True, wear=1.0, var=0.5,
             ao=None, uv_scale=0.01, flip=False, jit=0.0, seed=0):
        pts = list(profile)
        # a closed profile must be swept along ax x ay, or its end caps face inwards (culled: an open stone end was seen instead).
        # The way is measured at the middle of the profile: the stones of an arch turn about one shared origin
        if closed and not loop and len(frames) > 1:
            cx = sum(q[0] for q in pts) / len(pts); cy = sum(q[1] for q in pts) / len(pts)
            mid = [add(f[0], add(mul(f[1], cx), mul(f[2], cy))) for f in frames[:2]]
            way = dot(cross(frames[0][1], frames[0][2]), sub(mid[1], mid[0]))
            if abs(way) > 1e-6 and (way < 0) != bool(flip): frames = list(frames)[::-1]
        if closed and area2(pts) < 0: pts.reverse()
        if flip: pts.reverse()
        n = len(pts)
        ne = n if closed else n - 1
        # 2D edge normals (outside = right of travel direction)
        en = []
        for e in range(ne):
            a, b = pts[e], pts[(e + 1) % n]; dx, dy = b[0] - a[0], b[1] - a[1]; l = math.hypot(dx, dy) or 1.0
            en.append((dy / l, -dx / l))
        cr = math.cos(math.radians(crease))
        # per point: normal for edge starting here (nxt) and edge ending here (prv), plus convexity wear
        pn_prev = []; pn_next = []; pwear = []
        for j in range(n):
            e_prev = (j - 1) % ne if (closed or j > 0) else None
            e_next = j if (closed or j < ne) else None
            np_ = en[e_prev] if e_prev is not None else en[e_next]
            nn_ = en[e_next] if e_next is not None else en[e_prev]
            d = np_[0] * nn_[0] + np_[1] * nn_[1]
            turn = 0.0
            if e_prev is not None and e_next is not None:
                cz = np_[0] * nn_[1] - np_[1] * nn_[0]   # >0 : turning left (convex for CCW)
                turn = math.atan2(cz, d)
            if d >= cr:
                m_ = norm((np_[0] + nn_[0], np_[1] + nn_[1], 0)); pn_prev.append((m_[0], m_[1])); pn_next.append((m_[0], m_[1]))
            else:
                pn_prev.append(np_); pn_next.append(nn_)
            pwear.append(clamp(turn / (math.pi * 0.5)) * wear)
        # cumulative profile length for v
        plen = [0.0]
        for e in range(ne):
            a, b = pts[e], pts[(e + 1) % n]; plen.append(plen[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
        # cumulative path length for u
        ulen = [0.0]
        for i in range(1, len(frames)): ulen.append(ulen[-1] + length(sub(frames[i][0], frames[i - 1][0])))
        R = len(frames)
        def place(i, j, nrm):
            o, ax, ay = frames[i]
            p = add(o, add(mul(ax, pts[j][0]), mul(ay, pts[j][1])))
            nw = add(mul(ax, nrm[0]), mul(ay, nrm[1]))
            if jit > 0:
                k = (round(p[0] * 2), round(p[1] * 2), round(p[2] * 2), seed)
                p = add(p, (jit * (hash01(*k, 1) - 0.5), jit * (hash01(*k, 2) - 0.5), jit * (hash01(*k, 3) - 0.5)))
            return p, nw
        def color(p, j):
            a = ao(p) if ao else 1.0
            return (1.0 - clamp(pwear[j]), a, var, 1.0)
        # ring vertex tables: for edge e: start vertex (j=e, next normal) and end vertex (j=e+1, prev normal)
        ring_s = []; ring_e = []
        for i in range(R):
            rs = []; re_ = []
            for e in range(ne):
                j0, j1 = e, (e + 1) % n
                p0, n0 = place(i, j0, pn_next[j0]); p1, n1 = place(i, j1, pn_prev[j1])
                rs.append(s.v(p0, n0, (ulen[i] * uv_scale, plen[e] * uv_scale), color(p0, j0)))
                re_.append(s.v(p1, n1, (ulen[i] * uv_scale, plen[e + 1] * uv_scale), color(p1, j1)))
            ring_s.append(rs); ring_e.append(re_)
        last = R - 1 if not loop else R
        for i in range(last):
            i2 = (i + 1) % R
            for e in range(ne):
                s.quad(ring_s[i][e], ring_e[i][e], ring_e[i2][e], ring_s[i2][e], mat)
        if caps and closed and not loop:
            poly = pts
            tr = ear_clip(poly)
            for (ri, sgn) in ((0, -1), (R - 1, 1)):
                o, ax, ay = frames[ri]
                nrm = norm(cross(ax, ay)); nrm = mul(nrm, sgn)
                ids = []
                for j in range(n):
                    p, _ = place(ri, j, (0, 0)); ids.append(s.v(p, nrm, (pts[j][0] * uv_scale, pts[j][1] * uv_scale), (1.0 - clamp(pwear[j] * 0.6), ao(p) if ao else 1.0, var, 1.0)))
                for (a, b, c) in tr: s.tri(ids[a], ids[b], ids[c], mat)
        return s

    def extrude(s, profile, x0, x1, mat=0, **kw):
        """profile points (y, z); swept along +X from x0 to x1."""
        fr = [((x0, 0, 0), (0, 1, 0), (0, 0, 1)), ((x1, 0, 0), (0, 1, 0), (0, 0, 1))]
        return s.loft(profile, fr, mat=mat, **kw)

    def sweep(s, profile, path, up=(0, 0, 1), scales=None, mat=0, closed_path=False, **kw):
        """profile (a,b) swept along 3D path; frame: ay ~ up, ax = ay x T."""
        fr = []; n = len(path)
        for i in range(n):
            if closed_path: T = sub(path[(i + 1) % n], path[(i - 1) % n])
            else: T = sub(path[min(i + 1, n - 1)], path[max(i - 1, 0)])
            T = norm(T); ay = norm(sub(up, mul(T, dot(T, up)))); ax = cross(ay, T)
            sc = scales[i] if scales else 1.0
            fr.append((path[i], mul(ax, sc), mul(ay, sc)))
        return s.loft(profile, fr, mat=mat, loop=closed_path, **kw)

    def revolve(s, profile, seg=20, a0=0.0, a1=360.0, mat=0, closed=False, ring_scale=None, **kw):
        """Lathe around Z. profile (r, z). Full turn is welded; partial turns get caps when closed."""
        full = abs(a1 - a0) >= 359.9
        cnt = seg if full else seg + 1
        fr = []
        for i in range(cnt):
            t = math.radians(a0 + (a1 - a0) * i / seg)
            rad = (math.cos(t), math.sin(t), 0.0)
            fr.append(((0, 0, 0), rad, (0, 0, 1)))
        return s.loft(profile, fr, closed=closed, loop=full, mat=mat, **kw)

    # ---- bevelled box (rounded corners with analytic normals)
    def box(s, c, size, r=0.0, seg=1, mat=0, var=0.5, jit=0.0, seed=0, ao=None, cuts=None, wear=1.0, faces="xXyYzZ", rotz=0.0):
        hx, hy, hz = size[0] / 2.0, size[1] / 2.0, size[2] / 2.0; h = (hx, hy, hz)
        r = min(r, min(h) * 0.98); k = [x - r for x in h]
        cuts = cuts or {}
        def bps(ax):
            if r < 0.02:
                return [-h[ax]] + [c_ for c_ in cuts.get(ax, [])] + [h[ax]]
            out = [-h[ax] - 0.0]
            sh = [k[ax] + r * math.tan(math.radians(45.0 * i / seg)) for i in range(seg, 0, -1)]
            out = [-x for x in sh] + [-k[ax]] + list(cuts.get(ax, [])) + [k[ax]] + [x for x in reversed(sh)]
            return out
        B = [bps(0), bps(1), bps(2)]
        Rz = rot_z(rotz)
        def place(p, axis_=(0,)):
            if r < 0.02: return p, None, 0.0
            q = (clamp(p[0], -k[0], k[0]), clamp(p[1], -k[1], k[1]), clamp(p[2], -k[2], k[2]))
            d = sub(p, q); l = length(d)
            n = mul(d, 1.0 / l) if l > 1e-9 else (0, 0, 1)
            dt = list(d); dt[axis_[0]] = 0.0
            return add(q, mul(n, r)), n, clamp(length(tuple(dt)) / r)
        face_def = {"x": (0, -1), "X": (0, 1), "y": (1, -1), "Y": (1, 1), "z": (2, -1), "Z": (2, 1)}
        for f in faces:
            ax, sg = face_def[f]; a1, a2 = [i for i in range(3) if i != ax]
            nrm = [0, 0, 0]; nrm[ax] = sg
            grid = []
            for ib, u in enumerate(B[a1]):
                row = []
                for jb, w in enumerate(B[a2]):
                    p = [0, 0, 0]; p[ax] = sg * h[ax]; p[a1] = u; p[a2] = w
                    p = tuple(p)
                    pos, n, ef = place(p, (ax,))
                    if n is None: n = tuple(nrm); ef = 0.0
                    if jit > 0:
                        kk = (round(p[0] * 2), round(p[1] * 2), round(p[2] * 2), seed)
                        pos = add(pos, (jit * (hash01(*kk, 1) - 0.5), jit * (hash01(*kk, 2) - 0.5), jit * (hash01(*kk, 3) - 0.5)))
                    wp = add(c, mat_vec(Rz, pos)); wn = mat_vec(Rz, n)
                    uvu, uvv = pos[a1] * 0.01, pos[a2] * 0.01
                    col = (1.0 - ef * wear * (0.0 if r < 0.02 else 1.0) * (1.0 if ef > 0.0 else 0.0), ao(wp) if ao else 1.0, var, 1.0)
                    row.append(s.v(wp, wn, (uvu, uvv), col))
                grid.append(row)
            for i in range(len(grid) - 1):
                for j in range(len(grid[0]) - 1):
                    s.quad(grid[i][j], grid[i + 1][j], grid[i + 1][j + 1], grid[i][j + 1], mat)
        return s

    def cyl(s, c, rad, hgt, seg=16, r=0.0, mat=0, var=0.5, ao=None, taper=1.0, wear=1.0, rscale=None):
        """Upright cylinder with bevelled rims, centre c is the bottom centre."""
        r = min(r, rad * 0.45, hgt * 0.45)
        prof = [(0, 0), (rad - r, 0)]
        if r > 0.01:
            for i in range(1, 3): a = math.radians(90.0 * i / 3 - 90.0); prof.append((rad - r + r * math.cos(a) * 1.0, r + r * math.sin(a)))
            prof.append((rad, r))
            prof.append((rad * taper, hgt - r))
            for i in range(1, 3): a = math.radians(90.0 * i / 3); prof.append((rad * taper - r + r * math.cos(a), hgt - r + r * math.sin(a)))
            prof.append(((rad * taper - r), hgt))
        else:
            prof += [(rad, 0), (rad * taper, hgt)]
        prof += [(0, hgt)]
        o = Mesh(); o.revolve(prof, seg=seg, closed=True, mat=mat, var=var, ao=ao, crease=50, wear=wear)
        s.add(o, t=c); return s

# ---------------------------------------------------------------- export to UE assets
def to_dynamic_mesh(m):
    import unreal
    dm = unreal.DynamicMesh()
    mats = sorted(set(m.M))
    for mid in mats:
        idx = [i for i, mm in enumerate(m.M) if mm == mid]
        used = {}; verts = []; nrm = []; uvs = []; cols = []; tris = []
        for ti in idx:
            tri = []
            for vi in m.T[ti]:
                if vi not in used:
                    used[vi] = len(verts); p = m.P[vi]; verts.append(unreal.Vector(p[0], p[1], p[2]))
                    n = m.N[vi]; nrm.append(unreal.Vector(n[0], n[1], n[2])); uv = m.UV[vi]; uvs.append(unreal.Vector2D(uv[0], uv[1]))
                    c = m.C[vi]; cols.append(unreal.LinearColor(c[0], c[1], c[2], c[3]))
                tri.append(used[vi])
            tris.append(unreal.IntVector(tri[0], tri[1], tri[2]))
        b = unreal.GeometryScriptSimpleMeshBuffers()
        b.set_editor_property("vertices", verts); b.set_editor_property("normals", nrm); b.set_editor_property("uv0", uvs)
        b.set_editor_property("vertex_colors", cols); b.set_editor_property("triangles", tris)
        unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(dm, b, mid)
    return dm, mats

def save_static_mesh(path, name, m, materials, lod_ratios=(1.0, 0.4, 0.15), min_tris=24, screens=None):
    """materials: list of unreal.MaterialInterface by slot id. Recreates the asset. Returns triangle counts per LOD."""
    import unreal
    full = path + "/" + name
    # material ids may have gaps (e.g. 0 and 2); compact them to 0..n-1 so that static-mesh slot i is exactly material i of the sorted list
    used_ids = sorted(set(m.M)); remap = {mid: i for i, mid in enumerate(used_ids)}
    m = m.copy(); m.M = [remap[x] for x in m.M]
    materials = [materials[mid] for mid in used_ids]
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        unreal.EditorAssetLibrary.delete_asset(full)
    dms = []; counts = []; mats0 = None
    for li, ratio in enumerate(lod_ratios):
        dm, mats = to_dynamic_mesh(m)
        if li == 0: mats0 = mats
        else:
            target = max(min_tris, int(len(m.T) * ratio))
            if target >= counts[-1] * 0.8: break
            unreal.GeometryScript_MeshSimplification.apply_simplify_to_triangle_count(dm, target, unreal.GeometryScriptSimplifyMeshOptions())
        counts.append(dm.get_triangle_count() if hasattr(dm, "get_triangle_count") else len(m.T))
        dms.append(dm)
    opt = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
    opt.set_editor_property("enable_recompute_normals", False)
    opt.set_editor_property("enable_recompute_tangents", False)
    opt.set_editor_property("enable_collision", False)
    sm, outcome = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh_lods(dms, full, opt)
    if sm is None: raise RuntimeError("create failed " + name)
    for i, mid in enumerate(mats0):
        sm.set_material(i, materials[mid])
    sm.set_editor_property("allow_cpu_access", True)   # OPLightContact reads the triangles at load time, also in the packaged game
    if screens:   # fixed switch distances (share of the screen) instead of the computed ones
        es = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.get_default_object(unreal.StaticMeshEditorSubsystem)   # a commandlet has no editor subsystems
        if not es.set_lod_screen_sizes(sm, list(screens[:len(counts)])): print("Error: screen sizes not set " + name)
        if name.endswith("chest"): print("OK: screen sizes " + str(list(es.get_lod_screen_sizes(sm))))
    unreal.EditorAssetLibrary.save_asset(full)
    return counts


def arch_plank(m, x0, x1, y0, y1, spring, r, mat=0, var=0.5, ao=None, bottom=2.0, n=5):
    """One upright board of a round-headed door leaf: its top follows the arch (a board cut square left steps against the stones).
    r a little over the clear radius: the end of the board goes behind the ring."""
    pts = [(x0, bottom), (x1, bottom)]
    for k in range(n + 1):
        x = x1 + (x0 - x1) * k / n
        pts.append((x, spring + math.sqrt(max(0.0, r * r - x * x))))
    bd = Mesh(); bd.extrude(fillet(pts, [0.0, 0.0] + [0.0] * (n + 1), 1), -y1, -y0, mat=mat, var=var, wear=0.6, ao=ao)
    m.add(bd, R=rot_z(-90))
