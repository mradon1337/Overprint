# cover_lib.py - parts for crates and cover: boards with chamfers and uneven ends, straps, studs, raised painted signs on smooth curves, baked occlusion.
# Everything is built on a face looking to +Y (x = across, z = up, y = depth) and turned round with around() in make_cover_kit.py.
# Wood written here carries vertex alpha 0.5: the wood styles of make_kit_materials.py then take the grain from the UV (u across, v along the board, metres) and draw no seams of their own.
import math
from kit_lib import *

WOOD_A = 0.5

def slab(m, x, z, L, W, y0, y1, mat, seed=0, ang=0.0, ch=1.0, ragged=0.0, n=2, wood=True, var=None, ends=True, crown=0.0, wear=1.0):
    """board on a +Y face: centre (x, z), length L along ang (0 = x axis, 90 = up), width W, from depth y0 to y1; ch = chamfer, ragged = cm of uneven saw cut, crown = rounds the front."""
    ca, sa = math.cos(math.radians(ang)), math.sin(math.radians(ang)); hw = W / 2.0; ch = min(ch, hw * 0.45, abs(y1 - y0) * 0.9)
    var = hash01(seed, 17, int(L * 7), int(x * 3 + z * 5)) if var is None else var; al = WOOD_A if wood else 1.0
    e = [ragged * (hash01(seed, k, 5, int(x * 3), int(z * 3))) for k in range(4)]                          # end cuts, corner by corner
    def end(s, w):                                                                                       # along-coordinate of the end s at across w (-1..1)
        a, b = (e[0], e[1]) if s < 0 else (e[2], e[3]); return s * (L / 2.0 - lerp(a, b, (w + 1) / 2.0))
    def P(a, w, y): return (x + ca * a - sa * w, y, z + sa * a + ca * w)
    def D(a, y, w): return (ca * a - sa * w, y, sa * a + ca * w)
    prof = [(-hw, y0, (0, -1), 0.0), (-hw, y1 - ch, (0, -1), 0.0), (-hw, y1 - ch, (0.7, -0.7), 0.9), (-hw + ch, y1, (0.7, -0.7), 0.35), (-hw + ch, y1, (1.0, -crown), 0.12)]
    if crown: prof.append((0.0, y1 + crown * hw * 0.35, (1.0, 0.0), 0.0))
    prof += [(hw - ch, y1, (1.0, crown), 0.12), (hw - ch, y1, (0.7, 0.7), 0.35), (hw, y1 - ch, (0.7, 0.7), 0.9), (hw, y1 - ch, (0, 1), 0.0), (hw, y0, (0, 1), 0.0)]
    cuts = [0.0, 1.0] if n < 2 else [0.0, min(0.16, 7.0 / L)] + [k / float(n) for k in range(1, n) if 7.0 / L + 0.08 < k / float(n) < 0.92 - 7.0 / L] + [1.0 - min(0.16, 7.0 / L), 1.0]
    rows = []
    for ti, t in enumerate(cuts):
        row = []; last = ti in (0, len(cuts) - 1)
        for w, y, nn, wr in prof:
            lo, hi = end(-1, w / hw), end(1, w / hw); a = lerp(lo, hi, t)
            if last and ends: a -= (1 if t > 0.5 else -1) * ch * (1.0 if y > y1 - ch * 0.5 else 0.0)
            row.append(m.v(P(a, w, y), D(0, nn[0], nn[1]), (w * 0.01, a * 0.01), (1.0 - wr * wear, 1.0, var, al)))
        rows.append(row)
    pairs = [(i, i + 1) for i in range(len(prof) - 1) if abs(prof[i][0] - prof[i + 1][0]) + abs(prof[i][1] - prof[i + 1][1]) > 1e-6]
    for r0, r1 in zip(rows, rows[1:]):
        for i, j in pairs: m.quad(r0[i], r0[j], r1[j], r1[i], mat)
    if ends:
        for s in (-1, 1):
            q = []
            for w, y, k in ((-hw, y0, 0), (hw, y0, 0), (hw, y1 - ch, 0), (-hw, y1 - ch, 0)):
                q.append(m.v(P(end(s, w / hw), w, y), D(s, 0, 0), (w * 0.01, y * 0.004), (1.0, 0.8, var, al)))
            m.quad(q[0], q[1], q[2], q[3], mat)
            q = [m.v(P(end(s, w / hw) - s * d, w, y), D(s * 0.7, 0.7, 0), (w * 0.01, y * 0.004), (1.0 - wr * wear, 1.0, var, al)) for w, y, d, wr in ((-hw, y1 - ch, 0, 0.9), (hw, y1 - ch, 0, 0.9), (hw - ch, y1, ch, 0.35), (-hw + ch, y1, ch, 0.35))]
            m.quad(q[0], q[1], q[2], q[3], mat)
    return m

def post(m, x, y, z0, z1, w, d, mat, seed=0, r=1.4, faces="xXyYZ", n=3, wear=1.0):
    """upright timber with rounded arrises; grain along Z"""
    a = len(m.P); h = z1 - z0
    m.box((x, y, (z0 + z1) / 2), (w, d, h), r=r, seg=1, mat=mat, faces=faces, var=hash01(seed, int(x), int(y), 3), wear=wear, cuts={2: [h * (k / n - 0.5) for k in range(1, n)]} if n > 1 else None)
    return grain(m, a, 2, (x, y, (z0 + z1) / 2))

def timber(m, c, size, mat, seed=0, r=1.4, faces="xXyYzZ", n=1, wear=1.0, var=None):
    """rounded beam or board; the grain follows its longest side"""
    a = len(m.P); ax = max(range(3), key=lambda k: size[k]); L = size[ax]
    m.box(c, size, r=r, seg=1, mat=mat, faces=faces, var=hash01(seed, int(c[0] * 3), int(c[1] * 3), int(c[2] * 3)) if var is None else var, wear=wear, cuts={ax: [L * (k / n - 0.5) for k in range(1, n)]} if n > 1 else None)
    return grain(m, a, ax, c)

def grain(m, start, ax, c=(0, 0, 0)):
    """rewrites UV and vertex alpha of everything added since start: v along the axis ax"""
    for i in range(start, len(m.P)):
        p, n = m.P[i], m.N[i]; an = [abs(k) for k in n]; o = [k for k in range(3) if k != ax]
        u = o[0] if an[o[1]] >= an[o[0]] else o[1]
        v = (p[ax] - c[ax]) * 0.01 if an[ax] < 0.8 else (p[o[0]] + p[o[1]] - c[o[0]] - c[o[1]]) * 0.002
        m.UV[i] = ((p[u] - c[u]) * 0.01, v); k = m.C[i]; m.C[i] = (k[0], k[1], k[2], WOOD_A)
    return m

def stud(m, x, z, y, r, h, mat, seg=8, var=0.5):
    """domed nail head"""
    top = m.v((x, y + h, z), (0, 1, 0), (0, 0), (0.75, 1.0, var, 1.0)); A = []; B = []
    for i in range(seg):
        t = 2 * math.pi * i / seg; c, s = math.cos(t), math.sin(t)
        A.append(m.v((x + c * r * 0.68, y + h * 0.72, z + s * r * 0.68), (c * 0.5, 0.8, s * 0.5), (c, s), (0.85, 1.0, var, 1.0)))
        B.append(m.v((x + c * r, y - 0.1, z + s * r), (c, 0.15, s), (c, s), (1.0, 0.6, var, 1.0)))
    for i in range(seg):
        j = (i + 1) % seg; m.tri(top, A[i], A[j], mat); m.quad(A[i], B[i], B[j], A[j], mat)
    return m

def relief(m, pts, y, h, mat, bev=0.8, var=0.5, wear=0.8):
    """painted sign cut from a thin board: outline pts (x, z) on the face y, raised by h, with a bevelled edge."""
    pts = list(pts)
    if area2(pts) < 0: pts.reverse()
    n = len(pts); en = []
    for i in range(n):
        a, b = pts[i], pts[(i + 1) % n]; l = math.hypot(b[0] - a[0], b[1] - a[1]) or 1.0; en.append(((b[1] - a[1]) / l, -(b[0] - a[0]) / l))
    ins = []; vn = []
    for i in range(n):
        p, q = en[i - 1], en[i]; k = 1.0 + p[0] * q[0] + p[1] * q[1]; s = (p[0] + q[0], p[1] + q[1]); k = max(k, 0.35)
        ins.append((pts[i][0] - s[0] / k * bev, pts[i][1] - s[1] / k * bev)); l = math.hypot(*s) or 1.0; vn.append((s[0] / l, s[1] / l))
    ids = [m.v((p[0], y + h, p[1]), (0, 1, 0), (p[0] * 0.01, p[1] * 0.01), (1.0, 1.0, var, 1.0)) for p in ins]
    for a, b, c in ear_clip(ins): m.tri(ids[a], ids[b], ids[c], mat)
    for i in range(n):
        j = (i + 1) % n; sharp = en[i - 1][0] * en[i][0] + en[i - 1][1] * en[i][1] < 0.75; sj = en[i][0] * en[j][0] + en[i][1] * en[j][1] < 0.75
        ni, nj = (en[i] if sharp else vn[i]), (en[i] if sj else vn[j])
        q = [m.v((ins[i][0], y + h, ins[i][1]), (ni[0] * 0.7, 0.7, ni[1] * 0.7), (0, 0), (1.0 - wear * 0.6, 1.0, var, 1.0)), m.v((pts[i][0], y - 0.2, pts[i][1]), (ni[0], 0.35, ni[1]), (0, 0), (1.0, 0.55, var, 1.0)),
             m.v((pts[j][0], y - 0.2, pts[j][1]), (nj[0], 0.35, nj[1]), (0, 0), (1.0, 0.55, var, 1.0)), m.v((ins[j][0], y + h, ins[j][1]), (nj[0] * 0.7, 0.7, nj[1] * 0.7), (0, 0), (1.0 - wear * 0.6, 1.0, var, 1.0))]
        m.quad(q[0], q[1], q[2], q[3], mat)
    return m

def ribbon(m, path, width, y, h, mat, closed=False, var=0.5, wear=0.8):
    """rounded raised band along a smooth path of (x, z); width is a number or one value per point"""
    n = len(path); W = width if isinstance(width, (list, tuple)) else [width] * n; rows = []
    for i in range(n):
        a = path[(i - 1) % n if closed else max(i - 1, 0)]; b = path[(i + 1) % n if closed else min(i + 1, n - 1)]
        dx, dz = b[0] - a[0], b[1] - a[1]; l = math.hypot(dx, dz) or 1.0; sx, sz = -dz / l, dx / l; w = W[i] / 2.0; row = []
        for k, d, nn, g, wr in ((-1.0, -0.2, -0.95, 0.55, 0.0), (-0.72, 0.85, -0.55, 0.95, 0.5), (0.0, 1.0, 0.0, 1.0, 0.0), (0.72, 0.85, 0.55, 0.95, 0.5), (1.0, -0.2, 0.95, 0.55, 0.0)):
            row.append(m.v((path[i][0] + sx * w * k, y + h * d, path[i][1] + sz * w * k), (sx * nn, math.sqrt(1 - nn * nn), sz * nn), (0, 0), (1.0 - wr * wear, g, var, 1.0)))
        rows.append(row)
    for i in range(n if closed else n - 1):
        a, b = rows[i], rows[(i + 1) % n]
        for k in range(4): m.quad(a[k], a[k + 1], b[k + 1], b[k], mat)
    return m

def arc(cx, cz, r, a0, a1, n, rz=None):
    return [(cx + math.cos(math.radians(a0 + (a1 - a0) * i / n)) * r, cz + math.sin(math.radians(a0 + (a1 - a0) * i / n)) * (rz or r)) for i in range(n + 1)]
def circ(cx, cz, r, n=40, rz=None): return arc(cx, cz, r, 0, 360, n, rz)[:-1]
def spline(P, sub=6, closed=False):
    """Catmull-Rom through the points"""
    out = []; n = len(P); g = (lambda i: P[i % n]) if closed else (lambda i: P[min(max(i, 0), n - 1)])
    for i in range(n if closed else n - 1):
        a, b, c, d = g(i - 1), g(i), g(i + 1), g(i + 2)
        for k in range(sub):
            t = k / float(sub); out.append(tuple(0.5 * (2 * b[j] + (c[j] - a[j]) * t + (2 * a[j] - 5 * b[j] + 4 * c[j] - d[j]) * t * t + (3 * b[j] - a[j] - 3 * c[j] + d[j]) * t ** 3) for j in range(len(b))))
    return out if closed else out + [tuple(P[-1])]
def swirl(m, cx, cz, R, y, h, mat, n=14, var=0.5):
    """three commas of the festival sign, smooth outlines"""
    for k in range(3):
        a0 = 2 * math.pi * k / 3 + 0.5; o = []; q = []
        for i in range(n + 1):
            t = i / float(n); a = a0 + t * 1.95; w = R * 0.62 * (1 - t) ** 0.8
            o.append((cx + math.cos(a) * R, cz + math.sin(a) * R)); q.append((cx + math.cos(a) * (R - w), cz + math.sin(a) * (R - w)))
        c = [(cx + math.cos(a0) * R * 0.69 + math.cos(a0 + math.pi + s) * R * 0.31, cz + math.sin(a0) * R * 0.69 + math.sin(a0 + math.pi + s) * R * 0.31) for s in [math.pi * (i / 8.0) for i in range(1, 8)]]
        relief(m, o + q[::-1][1:] + c, y, h, mat, bev=0.5, var=var)
    return m

def lathe_y(m, prof, x, y, z, seg, mat, var=0.5, wear=0.0, a0=0.0, a1=360.0, crease=40, ao=None):
    """turned part whose axis points to +Y: prof (radius, depth)"""
    o = Mesh(); o.revolve(prof, seg=seg, a0=a0, a1=a1, mat=mat, wear=wear, var=var, crease=crease, ao=ao); o.xform(R=rot_x(-90)); o.xform(t=(x, y, z)); m.add(o); return m

def rope(m, path, r, mat, var=0.5, seg=6, twist=0.0, closed=False, up=(0, 1, 0)):
    """rope along a 3D path; the lay is painted into the vertex shade"""
    a = len(m.P); m.sweep([(math.cos(2 * math.pi * i / seg) * r, math.sin(2 * math.pi * i / seg) * r) for i in range(seg)], path, up=up, mat=mat, crease=70, wear=0.0, var=var, closed_path=closed, caps=not closed)
    return m

def bake_ao(m, cell=2.0, reach=11.0, low=0.42):
    """painted shade: darkens every vertex by what stands around it (rays through a voxel copy of the mesh), strongest in the joints and under ledges."""
    occ = set(); inv = 1.0 / cell
    for a, b, c in m.T:
        A, B, C = m.P[a], m.P[b], m.P[c]; l = max(length(sub(B, A)), length(sub(C, A)), length(sub(C, B))); k = max(1, int(l / (cell * 0.8)))
        for i in range(k + 1):
            for j in range(k + 1 - i):
                u, v = i / float(k), j / float(k); w = 1 - u - v
                occ.add((int((A[0] * w + B[0] * u + C[0] * v) * inv + 1000), int((A[1] * w + B[1] * u + C[1] * v) * inv + 1000), int((A[2] * w + B[2] * u + C[2] * v) * inv + 1000)))
    dirs = []
    for i in range(20):
        z = 1 - (i + 0.5) / 10.0; r = math.sqrt(max(0.0, 1 - z * z)); a = i * 2.399963; dirs.append((r * math.cos(a), r * math.sin(a), z))
    memo = {}
    for i, (p, n) in enumerate(zip(m.P, m.N)):
        key = (round(p[0]), round(p[1]), round(p[2]), round(n[0] * 2), round(n[1] * 2), round(n[2] * 2)); g = memo.get(key)
        if g is None:
            s = 0.0; tot = 0.0
            for d in dirs:
                c = dot(d, n)
                if c < 0.15: continue
                tot += c; t = cell * 1.7
                while t < reach:
                    q = (p[0] + n[0] * cell * 0.9 + d[0] * t, p[1] + n[1] * cell * 0.9 + d[1] * t, p[2] + n[2] * cell * 0.9 + d[2] * t)
                    if q[2] < 0 or (int(q[0] * inv + 1000), int(q[1] * inv + 1000), int(q[2] * inv + 1000)) in occ: s += c * (1.0 - t / reach * 0.6); break
                    t += cell
            g = lerp(1.0, low, clamp(s / max(tot, 1e-6) * 1.25)); memo[key] = g
        k = m.C[i]; m.C[i] = (k[0], k[1] * g, k[2], k[3])
    return m
