# char_lib.py - armour / gear modelling on top of kit_lib.Mesh (pure python, cm, mesh space of the Epic mannequin: Z up, front +Y, character left +X).
# Env: body envelope (polar radius table per slice along an axis) measured from the mannequin vertices; patch(): bevelled shell wrapped around it.
# GMesh keeps per-vertex bone weights ([(bone, weight), ...]) for the skinned export.
import math
from kit_lib import *

class GMesh(Mesh):
    def __init__(s):
        Mesh.__init__(s); s.W = []; s.cur = [("pelvis", 1.0)]; s.curf = None
        s.S = []; s.PT = []; s.sid = 0; s.part = ""; s.E1 = []; s.edge = (9.0, 9.0)      # per vertex: surface number (one per patch / box), garment name (clip_test.py), cm to the patch border
    def v(s, p, n, uv=(0, 0), c=(1, 1, 1, 1)):
        i = Mesh.v(s, p, n, uv, c); s.W.append(s.curf(p) if s.curf else s.cur); s.S.append(s.sid); s.PT.append(s.part); s.E1.append(s.edge); return i
    def surface(s): s.sid += 1; s.edge = (9.0, 9.0)
    def add(s, o, R=IDENT, t=(0, 0, 0), sc=1.0, mat=None, mirror_x=False, matmap=None, bone_map=None):
        Mesh.add(s, o, R=R, t=t, sc=sc, mat=mat, mirror_x=mirror_x, matmap=matmap)
        ow = getattr(o, "W", None)
        if ow is None: ow = [s.cur] * len(o.P)
        if bone_map: ow = [[(bone_map(b), w) for (b, w) in ws] for ws in ow]
        s.W.extend(ow); s.surface(); n = len(o.P); s.S.extend([s.sid] * n); s.PT.extend([s.part] * n); s.E1.extend(getattr(o, "E1", None) or [(9.0, 9.0)] * n); return s

def mirror_bone(b):
    if b.endswith("_l"): return b[:-2] + "_r"
    if b.endswith("_r"): return b[:-2] + "_l"
    return b

def mirrored(o):
    """copy of a GMesh mirrored over X with bones swapped _l/_r (winding fixed by Mesh.add)"""
    r = GMesh(); r.add(o, mirror_x=True, bone_map=mirror_bone); return r

def lerp3(a, b, t): return (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t)
def smooth(x): x = clamp(x); return x * x * (3 - 2 * x)

# ------------------------------------------------------------------------------------------------ envelope
class Env:
    def __init__(s, pts, A, axis, s0, s1, front=(0, 1, 0), side=(1, 0, 0), nphi=40, step=1.2, win=1.5, minpts=5):
        s.A = A; s.a = norm(axis); s.s0 = s0; s.s1 = s1; s.step = step; s.nphi = nphi
        a = s.a
        s.e2 = norm(sub(front, mul(a, dot(front, a))))
        e1 = norm(cross(a, s.e2)); s.e1 = e1 if dot(e1, side) >= 0 else mul(e1, -1)
        loc = []
        for p in pts:
            d = sub(p, A); loc.append((dot(d, a), dot(d, s.e1), dot(d, s.e2)))
        n = int(round((s1 - s0) / step)) + 1
        s.C = []; s.R = []
        for k in range(n):
            sv = s0 + k * step
            sel = [(u, v) for (z, u, v) in loc if abs(z - sv) <= win]
            if len(sel) < minpts:
                s.C.append(None); s.R.append(None); continue
            us = [q[0] for q in sel]; vs = [q[1] for q in sel]
            cu, cv = (min(us) + max(us)) / 2, (min(vs) + max(vs)) / 2
            rb = [0.0] * nphi
            for (u, v) in sel:
                ang = math.atan2(u - cu, v - cv)
                b = int(round(ang / (2 * math.pi) * nphi)) % nphi
                r = math.hypot(u - cu, v - cv)
                if r > rb[b]: rb[b] = r
            s.C.append((cu, cv)); s.R.append(rb)
        # fill missing slices / bins
        last = None
        for k in range(n):
            if s.C[k] is not None: last = k
            elif last is not None: s.C[k] = s.C[last]; s.R[k] = list(s.R[last])
        nxt = None
        for k in range(n - 1, -1, -1):
            if s.C[k] is not None: nxt = k
            elif nxt is not None: s.C[k] = s.C[nxt]; s.R[k] = list(s.R[nxt])
        for k in range(n):
            rb = s.R[k]
            for b in range(nphi):
                if rb[b] <= 0.0:
                    lo = next((q for q in range(1, nphi) if rb[(b - q) % nphi] > 0), None); hi = next((q for q in range(1, nphi) if rb[(b + q) % nphi] > 0), None)
                    if lo is None or hi is None: rb[b] = max(rb) * 0.7 if max(rb) > 0 else 5.0
                    else: rb[b] = (rb[(b - lo) % nphi] * hi + rb[(b + hi) % nphi] * lo) / (lo + hi)
            for _ in range(2):
                rb[:] = [(rb[(b - 1) % nphi] + 2 * rb[b] + rb[(b + 1) % nphi]) / 4 for b in range(nphi)]
        for _ in range(2):
            for k in range(1, n - 1):
                s.R[k] = [(s.R[k - 1][b] + 2 * s.R[k][b] + s.R[k + 1][b]) / 4 for b in range(nphi)]
                s.C[k] = ((s.C[k - 1][0] + 2 * s.C[k][0] + s.C[k + 1][0]) / 4, (s.C[k - 1][1] + 2 * s.C[k][1] + s.C[k + 1][1]) / 4)
        s.n = n

    def radius(s, phi, sv):
        f = clamp((sv - s.s0) / s.step, 0, s.n - 1.0001); k = int(f); t = f - k
        fb = (phi / 360.0 * s.nphi) % s.nphi; b = int(fb) % s.nphi; tb = fb - int(fb); b2 = (b + 1) % s.nphi
        def at(kk): return s.R[kk][b] * (1 - tb) + s.R[kk][b2] * tb
        r = at(k) * (1 - t) + at(k + 1) * t
        c = (s.C[k][0] * (1 - t) + s.C[k + 1][0] * t, s.C[k][1] * (1 - t) + s.C[k + 1][1] * t)
        return r, c

    def pos(s, phi, sv, off=0.0):
        r, c = s.radius(phi, sv); ph = math.radians(phi); r += off
        return add(add(s.A, mul(s.a, sv)), add(mul(s.e1, c[0] + r * math.sin(ph)), mul(s.e2, c[1] + r * math.cos(ph))))

    def frame(s, phi, sv):
        """(position, outward normal, tangent around (increasing phi), tangent along axis)"""
        p = s.pos(phi, sv)
        dp = sub(s.pos(phi + 1.5, sv), s.pos(phi - 1.5, sv)); ds = sub(s.pos(phi, sv + 0.6), s.pos(phi, sv - 0.6))
        n = norm(cross(dp, ds)); ph = math.radians(phi)
        rad = add(mul(s.e1, math.sin(ph)), mul(s.e2, math.cos(ph)))
        if dot(n, rad) < 0: n = mul(n, -1)
        return p, n, norm(dp), norm(ds)

    def F(s, phi0, phi1, s0, s1, shape=None):
        """surface function for grid_patch: (u,v) in the unit square -> (pos, normal)"""
        def f(u, v):
            if shape: ph, sv = shape(u, v)
            else: ph, sv = phi0 + (phi1 - phi0) * u, s0 + (s1 - s0) * v
            p, n, _, _ = s.frame(ph, sv); return p, n
        return f

def fit_env(verts, bones, names, bonelist, A, axis, s0, s1, **kw):
    sel = [verts[i] for i in range(len(verts)) if names[bones[i]] in bonelist]
    return Env(sel, A, axis, s0, s1, **kw)

# ------------------------------------------------------------------------------------------------ patches
def axis_samples(L, bevel, nb, step, hem=0.0):
    """unit-interval samples, dense near both ends (circle quarter arcs), uniform in the middle"""
    b = min(bevel, L / 2.0 - 1e-3) if bevel > 0 else 0.0
    ds = [0.0]
    if b > 0.01:
        for k in range(1, nb + 1): ds.append(b * (1 - math.cos(math.radians(90.0 * k / nb))))
    if hem and L > 6.0: ds += [ds[-1] + x for x in (0.55, 1.1, 1.7)]          # room for the rolled hem
    mid0, mid1 = (ds[-1], L - ds[-1])
    cnt = max(1, int(round((mid1 - mid0) / step)))
    for k in range(1, cnt): ds.append(mid0 + (mid1 - mid0) * k / cnt)
    ends = [L - d for d in reversed(ds)]
    allv = ds + ends
    out = []
    for x in allv:
        if not out or x - out[-1] > 1e-4: out.append(x)
    return [x / L for x in out], b

def grid_patch(m, F, wcm, hcm, off=0.4, th=1.0, bevel=0.8, nb=3, mat=1, step=2.5, closed=False, hfun=None, wear=1.0, var=0.5,
               ao=1.0, skirt=0.5, weights=None, bevel_u=None, bevel_v=None, flip=False, shade=1.0, aux=1.0, step_v=None, hem=0.0, end=True):
    """Shell on a parametric surface F(u,v)->(pos, n): outer face at height off + th*profile, bevelled at the borders, skirt down to the body.
    step_v: finer rows along the part (folds); hem: height of the thick rolled border at both ends (cm); end=False: v = 1 is a pole or hidden, no seam there."""
    m.surface()
    bu = bevel if bevel_u is None else bevel_u; bv = bevel if bevel_v is None else bevel_v
    us, bu = axis_samples(wcm, bu, nb, step) if not closed else ([i / max(2, int(round(wcm / step))) for i in range(max(2, int(round(wcm / step))) + 1)], 0.0)
    vs, bv = axis_samples(hcm, bv, nb, step_v or step, hem)
    nu, nv = len(us), len(vs)
    def prof(d, b): return 1.0 if b <= 0.01 or d >= b else math.sin(math.acos(clamp(1 - d / b)))
    G = []; Pn = []
    for i, u in enumerate(us):
        row = []
        for j, v in enumerate(vs):
            p, n = F(u, v)
            du = min(u, 1 - u) * wcm if not closed else 99.0; dv = min(v, 1 - v) * hcm
            pr = prof(du, bu) * prof(dv, bv)
            h = off + th * pr + (hfun(u, v) if hfun else 0.0)
            if hem: h += hem * math.exp(-((dv - bv - 0.45) / 0.55) ** 2)
            row.append((add(p, mul(n, h)), n, min(du / max(bu, 0.01) if bu > 0.01 else 9.0, dv / max(bv, 0.01) if bv > 0.01 else 9.0), (p, n)))
        G.append(row)
    ids = []
    for i in range(nu):
        row = []
        for j in range(nv):
            pos, n0, e, base = G[i][j]
            ip = (i + 1) % nu if closed else min(i + 1, nu - 1); im = (i - 1) % nu if closed else max(i - 1, 0)
            jp = min(j + 1, nv - 1); jm = max(j - 1, 0)
            if closed and i == nu - 1: ip, im = 1, nu - 2
            if closed and i == 0: ip, im = 1, nu - 2
            du_ = sub(G[ip][j][0], G[im][j][0]); dv_ = sub(G[i][jp][0], G[i][jm][0])
            nn = cross(du_, dv_)
            nn = norm(nn) if length(nn) > 1e-9 else n0
            if dot(nn, n0) < 0: nn = mul(nn, -1)
            wr = clamp(1.0 - e) * wear
            m.edge = (min(us[i], 1 - us[i]) * wcm, (min(vs[j], 1 - vs[j]) if end else vs[j]) * hcm)
            if weights: m.cur = weights(us[i], vs[j]) if callable(weights) else weights
            row.append(m.v(pos, nn, (us[i] * wcm * 0.01, vs[j] * hcm * 0.01), (1.0 - wr, ao * (0.7 + 0.3 * smooth(e)) if ao else 1.0, var, aux)))
        ids.append(row)
    for i in range(nu - 1):
        for j in range(nv - 1):
            if flip: m.quad(ids[i][j], ids[i][j + 1], ids[i + 1][j + 1], ids[i + 1][j], mat)
            else: m.quad(ids[i][j], ids[i + 1][j], ids[i + 1][j + 1], ids[i][j + 1], mat)
    if skirt > 0:
        def sk(i, j):
            pos, n0, e, base = G[i][j]
            if weights: m.cur = weights(us[i], vs[j]) if callable(weights) else weights
            m.edge = (0.0, 0.0)
            return m.v(add(base[0], mul(base[1], -skirt)), n0, (0, 0), (1.0, 0.5, var, aux))
        edges = []
        if not closed:
            edges += [[(0, j) for j in range(nv)], [(nu - 1, j) for j in range(nv)]]
        edges += [[(i, 0) for i in range(nu)], [(i, nv - 1) for i in range(nu)]]
        for E in edges:
            sv = [sk(i, j) for (i, j) in E]
            for k in range(len(E) - 1):
                (i0, j0), (i1, j1) = E[k], E[k + 1]
                m.quad(ids[i0][j0], ids[i1][j1], sv[k + 1], sv[k], mat)
    return m

def env_patch(m, env, phi, s, wcm=None, **kw):
    """patch on an envelope: phi (deg) x s (cm along the axis); wcm/hcm derived from the radius at the middle"""
    r, _ = env.radius((phi[0] + phi[1]) / 2, (s[0] + s[1]) / 2)
    shape = kw.pop("shape", None)
    closed = kw.get("closed", False)
    w = abs(phi[1] - phi[0]) / 360.0 * 2 * math.pi * (r + kw.get("off", 0.4))
    return grid_patch(m, env.F(phi[0], phi[1], s[0], s[1], shape), w, abs(s[1] - s[0]), **kw)

# ------------------------------------------------------------------------------------------------ oriented solids on a surface
def frame_R(t_around, n, t_axis):
    """matrix with columns X=around, Y=outward, Z=axis (rows given as lists, mat_vec convention rows)"""
    return ((t_around[0], n[0], t_axis[0]), (t_around[1], n[1], t_axis[1]), (t_around[2], n[2], t_axis[2]))

def obox(m, env, phi, s, size, r=0.3, lift=0.0, mat=1, var=0.5, wear=1.0, rot=0.0, faces="xXyYzZ", seg=1, dphi=0.0):
    """bevelled box lying on the envelope: size = (around, outward, along-axis); lift = gap between body and the box underside"""
    p, n, ta, ts = env.frame(phi, s)
    Rm = frame_R(ta, n, ts)
    if rot: Rm = mat_mul(Rm, rot_y(rot))
    tmp = GMesh(); tmp.cur = m.cur; tmp.curf = m.curf
    tmp.box((0, 0, 0), (size[0], size[1], size[2]), r=r, seg=seg, mat=mat, var=var, wear=wear, faces=faces)
    c = add(p, mul(n, lift + size[1] / 2.0))
    m.add(tmp, R=Rm, t=c)
    return m

def xbox(m, centre, size, R=IDENT, r=0.3, mat=1, var=0.5, wear=1.0, faces="xXyYzZ", seg=1):
    tmp = GMesh(); tmp.cur = m.cur; tmp.curf = m.curf
    tmp.box((0, 0, 0), size, r=r, seg=seg, mat=mat, var=var, wear=wear, faces=faces)
    m.add(tmp, R=R, t=centre); return m

def xcyl(m, centre, axis, rad, length, seg=14, r=0.2, mat=1, var=0.5, taper=1.0, wear=1.0):
    """cylinder centred at `centre` along unit `axis`"""
    a = norm(axis); tmp = GMesh(); tmp.cur = m.cur; tmp.curf = m.curf
    tmp.cyl((0, 0, -length / 2), rad, length, seg=seg, r=r, mat=mat, var=var, taper=taper, wear=wear)
    up = (0, 0, 1)
    ax = cross(up, a); L = length_(ax)
    if L < 1e-6: Rm = IDENT if a[2] > 0 else rot_x(180)
    else:
        ax = mul(ax, 1 / L); ang = math.acos(clamp(dot(up, a), -1, 1))
        c, s_ = math.cos(ang), math.sin(ang); x, y, z = ax
        Rm = ((c + x * x * (1 - c), x * y * (1 - c) - z * s_, x * z * (1 - c) + y * s_), (y * x * (1 - c) + z * s_, c + y * y * (1 - c), y * z * (1 - c) - x * s_), (z * x * (1 - c) - y * s_, z * y * (1 - c) + x * s_, c + z * z * (1 - c)))
    m.add(tmp, R=Rm, t=centre); return m

def true_normals(F, eps=0.004):
    """surface function with the real normal of the surface instead of a guessed one (trims then lie evenly on it)"""
    def f(u, v):
        p, n0 = F(u, v)
        du = sub(F(min(u + eps, 1.0), v)[0], F(max(u - eps, 0.0), v)[0]); dv = sub(F(u, min(v + eps, 1.0))[0], F(u, max(v - eps, 0.0))[0])
        n = cross(du, dv)
        if length(n) < 1e-7: return p, n0
        n = norm(n); return p, (n if dot(n, n0) > 0 else mul(n, -1))
    return f

def relaxed(F, nu=17, nv=15, rounds=6):
    """the same sheet with its bumps ironed out: sampled on a grid, smoothed along u and v (borders along themselves), read back bilinearly"""
    G = [[list(F(i / (nu - 1.0), j / (nv - 1.0))) for j in range(nv)] for i in range(nu)]
    for _ in range(rounds):
        Q = [[g[0] for g in row] for row in G]
        for i in range(nu):
            for j in range(nv):
                nb = ([Q[i - 1][j], Q[i + 1][j]] if 0 < i < nu - 1 else []) + ([Q[i][j - 1], Q[i][j + 1]] if 0 < j < nv - 1 else [])
                if nb: G[i][j][0] = lerp3(Q[i][j], tuple(sum(q[k] for q in nb) / len(nb) for k in range(3)), 0.5)
    def f(u, v):
        x = clamp(u) * (nu - 1); y = clamp(v) * (nv - 1); i = min(int(x), nu - 2); j = min(int(y), nv - 2); s, t = x - i, y - j
        m = lambda k: lerp3(lerp3(G[i][j][k], G[i + 1][j][k], s), lerp3(G[i][j + 1][k], G[i + 1][j + 1][k], s), t)
        return m(0), norm(m(1))
    return true_normals(f, 0.02)

def length_(a): return math.sqrt(dot(a, a))

def ellipsoid_F(c, rx, ry, rz, phi0, phi1, lat0, lat1, n=2.4, nz=2.0):
    """superellipsoid surface: u -> longitude phi (deg, 0 = +Y front, + toward +X), v -> latitude (deg, -90 bottom .. 90 top)"""
    def pt(u, v):
        ph = math.radians(phi0 + (phi1 - phi0) * u); la = math.radians(lat0 + (lat1 - lat0) * v)
        cl = math.copysign(abs(math.cos(la)) ** (2.0 / nz), math.cos(la)); sl = math.copysign(abs(math.sin(la)) ** (2.0 / nz), math.sin(la))
        sp = math.copysign(abs(math.sin(ph)) ** (2.0 / n), math.sin(ph)); cp = math.copysign(abs(math.cos(ph)) ** (2.0 / n), math.cos(ph))
        return (c[0] + rx * cl * sp, c[1] + ry * cl * cp, c[2] + rz * sl)
    def f(u, v):
        p = pt(u, v)
        du = sub(pt(min(u + 0.004, 1), v), pt(max(u - 0.004, 0), v)); dv = sub(pt(u, min(v + 0.004, 1)), pt(u, max(v - 0.004, 0)))
        nn = cross(du, dv)
        nn = norm(nn) if length(nn) > 1e-9 else (0, 0, 1)
        out = sub(p, c)
        if dot(nn, out) < 0: nn = mul(nn, -1)
        return p, nn
    return f

def ref_weights(*pairs): return list(pairs)
