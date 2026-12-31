# char_design.py - the two faction designs of style 'Noc lampionow' (attackers: lantern-festival raiders - hood, half mask, mantle, sash, tight travel pack;
# defenders: night watch - brimmed helmet, big pauldrons, breastplate crest, tassets). Returns GMesh in mannequin mesh space.
# Materials: 1 gear (vertex colour B picks the finish, see make_char_mat2.py), 2 faction glow panels, 3 faction glow eyes. 2 and 3 are recoloured per viewer.
from char_body import *
M_ARM, M_TEAM, M_GLASS = 1, 2, 3
# finish of slot 1 (vertex colour B), bands of make_char_mat2.py
LEATHER, PLATE, CLOTH, CLOTH2, BRASS, LAMP = 0.08, 0.30, 0.50, 0.68, 0.84, 1.0

def skin(*prefixes, sd=None):
    """weights copied from the body underneath (make_char.py: the nearest body vertices whose main bone has one of these prefixes): cloth moves with what it covers"""
    return [("@" + ",".join(prefixes) + ("|_" + sd if sd else ""), 1.0)]

def side_env(E, nm, sd): return E[nm + "_" + sd]

def torso_ring(m, E, z0, z1, off, th, mat, bevel=0.5, var=0.5, phis=(-180, 180), **kw):
    env_patch(m, E["torso"], phis, (z0, z1), off=off, th=th, bevel=bevel, mat=mat, closed=(phis == (-180, 180)), var=var, **kw)

def boots(m, E, sd):
    sg = 1 if sd == "l" else -1
    ca = E["calf_" + sd]
    m.part = "but"; m.cur = skin("calf", sd=sd)
    # shaft: lower calf wrap
    env_patch(m, ca, (-180, 180), (ca.s1 - 24, ca.s1 + 1), off=1.5, th=1.1, bevel=0.8, mat=M_ARM, closed=True, var=LEATHER)
    env_patch(m, ca, (-180, 180), (ca.s1 - 26, ca.s1 - 22), off=2.1, th=0.9, bevel=0.5, mat=M_ARM, closed=True, var=BRASS)   # cuff
    # foot: a soft shoe that follows the real foot (it bends at the toes with it) on a thick sole
    m.cur = skin("foot", "ball", sd=sd)
    ft = E["foot_" + sd]
    env_patch(m, ft, (-180, 180), (0.6, ft.s1 - 0.4), off=0.7, th=0.9, bevel=1.6, mat=M_ARM, closed=True, var=LEATHER, step=1.8)
    tip = [ft.pos(k * 30.0, ft.s1 - 1.0, 0.9) for k in range(12)]; mid = mul(tuple(sum(q[k] for q in tip) for k in range(3)), 1 / 12.0)
    def cap(u, v): q = ft.pos(-180 + 360 * u, ft.s1 - 1.4, 1.2); q = lerp3(mid, q, math.sin(v * math.pi / 2)); return add(q, mul(ft.a, 1.6 * (1 - v ** 2))), ft.a
    grid_patch(m, cap, 16.0, 5.0, off=0.0, th=0.05, bevel=0.0, mat=M_ARM, closed=True, var=LEATHER, skirt=0, step=2.0)
    def heel(u, v): q = ft.pos(-180 + 360 * u, 1.2, 0.9); c = (ft.A[0] - ft.a[0] * 1.6, ft.A[1] - ft.a[1] * 1.6, 4.4); q2 = lerp3(c, q, math.sin(v * math.pi / 2)); return add(q2, mul(ft.a, -0.6 * (1 - v))), mul(ft.a, -1)
    grid_patch(m, heel, 26.0, 5.0, off=0.0, th=0.05, bevel=0.0, mat=M_ARM, closed=True, var=LEATHER, skirt=0, step=2.0)
    env_patch(m, ft, (-70, 70), (11.5, 14.0), off=1.5, th=0.7, bevel=0.4, mat=M_ARM, var=BRASS)                 # strap over the instep
    env_patch(m, ft, (-100, 100), (ft.s1 - 8.0, ft.s1 - 1.5), off=1.2, th=0.7, bevel=0.6, mat=M_ARM, var=LEATHER)   # toe cap
    def rim(u, v):                                   # outline of the sole: round the foot at the widest place of every slice
        a = u * 2 * math.pi; L = ft.s1 + 0.4; s = L * 0.5 - (L * 0.5 + 1.0) * math.cos(a)
        w = 1.25 * (1 if math.sin(a) >= 0 else -1) * abs(math.sin(a)) ** 0.55
        c = ft.pos(90.0 * (1 if w >= 0 else -1), clamp(s, 1.5, ft.s1 - 1.5), 1.1); q0 = ft.pos(0, clamp(s, 1.5, ft.s1 - 1.5)); core = (ft.A[0] + ft.a[0] * s, ft.A[1] + ft.a[1] * s)
        half = math.hypot(c[0] - q0[0], c[1] - q0[1]); side = ft.e1; k = min(1.0, abs(math.sin(a)) ** 0.55 * 1.12) * (1 if w >= 0 else -1)
        q = (q0[0] + ft.a[0] * (s - clamp(s, 1.5, ft.s1 - 1.5)) + side[0] * half * k, q0[1] + ft.a[1] * (s - clamp(s, 1.5, ft.s1 - 1.5)) + side[1] * half * k, -0.6 + 3.6 * v)
        n = norm((side[0] * math.sin(a) - ft.a[0] * math.cos(a), side[1] * math.sin(a) - ft.a[1] * math.cos(a), 0.0)); return q, n
    grid_patch(m, rim, 74.0, 3.6, off=0.0, th=0.35, bevel=0.5, mat=M_ARM, closed=True, var=LEATHER, skirt=2.0, step=2.4)
    def under(u, v): q, n = rim(u, 0.0); c = (ft.A[0] + ft.a[0] * ft.s1 * 0.5, ft.A[1] + ft.a[1] * ft.s1 * 0.5, -0.6); return lerp3(c, q, v), (0.0, 0.0, -1.0)
    grid_patch(m, under, 74.0, 6.0, off=0.0, th=0.0, bevel=0.0, mat=M_ARM, closed=True, var=LEATHER, skirt=0, step=3.0)

# ---------------------------------------------------------------- shared helpers
HC = (0.0, 4.5, 168.2)      # head centre

def shell(m, E, key, z0, z1, off, var, th=0.7, hfun=None, phis=(-180, 180), mat=M_ARM, bevel=0.5, step=2.0, step_v=None, hem=0.0):
    """a full loose layer of clothing around a body part (covers the mannequin surface)"""
    env_patch(m, E[key], phis, (z0, z1), off=off, th=th, bevel=bevel, mat=mat, closed=(phis == (-180, 180)), var=var, hfun=hfun, wear=0.35, step=step, step_v=step_v, hem=hem)

def folds(at, width, amp, n=3.0, seed=0.0, tuck=0.0):
    """creases of cloth where a joint bends: at = where along the part (0..1), width = how far they reach, n = how many; deeper on one side, never quite level"""
    def f(u, v):
        w = math.exp(-((v - at) / width) ** 2); a = u * 2 * math.pi
        return w * amp * (math.sin((v - at) / width * n * 2.6 + 0.9 * math.sin(a + seed) + 0.4 * math.sin(3 * a + seed * 2)) * (0.65 + 0.35 * math.cos(a - seed)) + tuck)
    return f

def two_sided(m, F, wcm, hcm, var, mat=M_ARM, weights=None, th=0.6, closed=False, step=3.0, end=True):
    """a hanging sheet visible from both sides (cape, flaps, brim)"""
    grid_patch(m, F, wcm, hcm, off=0.25, th=th, bevel=0.4, mat=mat, var=var, weights=weights, closed=closed, skirt=0, step=step, wear=0.4, end=end)
    def Fi(u, v):
        p, n = F(u, v); return add(p, mul(n, 0.05)), mul(n, -1)
    grid_patch(m, Fi, wcm, hcm, off=0.25, th=0.05, bevel=0.0, mat=mat, var=var, weights=weights, closed=closed, skirt=0, step=step, flip=True, wear=0.2, end=end)
    if closed: return
    # the cut edge of the cloth: without it a sheet seen from the side is two thin lines with a slit between them
    nu, nv = max(3, int(wcm / step)), max(3, int(hcm / step)); m.surface(); c, _ = F(0.5, 0.5)
    for line in ([(i / nu, 0.0) for i in range(nu + 1)], [(i / nu, 1.0) for i in range(nu + 1)], [(0.0, j / nv) for j in range(nv + 1)], [(1.0, j / nv) for j in range(nv + 1)]):
        ids = []
        for u, v in line:
            p, n = F(u, v); q, _ = F(u + (0.06 if u == 0 else -0.06 if u == 1 else 0), v) if u in (0.0, 1.0) and len(line) == nv + 1 else F(u, v + (0.06 if v == 0 else -0.06)); side = norm(sub(p, q))
            if weights: m.cur = weights
            ids.append((m.v(add(p, mul(n, 0.27)), side, (u * wcm * 0.01, 0), (0.55, 0.8, var, 1.0)), m.v(add(p, mul(n, -0.22)), side, (u * wcm * 0.01, 0.005), (0.55, 0.7, var, 1.0))))
        for a, b in zip(ids, ids[1:]): m.quad(a[0], b[0], b[1], a[1], mat)

def face_core(m):
    m.cur = [("head", 1.0)]
    grid_patch(m, ellipsoid_F(HC, 9.7, 11.0, 12.6, -180, 180, -60, 90), 64.0, 30.0, off=0.1, th=0.2, bevel=0.0, mat=M_ARM, closed=True, var=LEATHER, skirt=0)

def eyes(m, rx, ry, phi=58.0, lat0=-3.0, lat1=8.0, off=0.9):
    """the glowing eye slit: the head read at distance"""
    m.cur = [("head", 1.0)]
    for sg in (-1, 1):
        a, b = (sg * 7.0, sg * phi) if sg > 0 else (sg * phi, sg * 7.0)
        grid_patch(m, ellipsoid_F(HC, rx, ry, 12.8, a, b, lat0, lat1), 9.0, 2.8, off=off, th=0.7, bevel=0.6, mat=M_GLASS, var=0.2)

def belt(m, E, z=100.0, var=LEATHER):
    m.cur = skin("pelvis", "spine")
    torso_ring(m, E, z - 3, z + 3, 2.0, 1.4, M_ARM, var=var)
    obox(m, E["torso"], 0, z, (6.5, 1.4, 5.0), r=0.6, lift=3.2, mat=M_ARM, var=BRASS)

def hip_lantern(m, E, phi):
    """a small lit paper lantern hanging from the belt"""
    m.cur = [("pelvis", 1.0)]
    obox(m, E["torso"], phi, 99.0, (1.8, 5.6, 1.6), r=0.4, lift=1.6, mat=M_ARM, var=BRASS)       # hook on the belt
    p, n, ta, ts = E["torso"].frame(phi, 98.0)
    c = add(p, mul(n, 6.2)); c = (c[0], c[1], 90.0)
    xcyl(m, c, (0, 0, 1), 3.4, 6.4, seg=12, r=1.6, mat=M_ARM, var=LAMP)
    for dz in (3.6, -3.6): xcyl(m, add(c, (0, 0, dz)), (0, 0, 1), 2.4, 1.1, seg=10, r=0.3, mat=M_ARM, var=BRASS)
    xcyl(m, add(c, (0, 0, 6.0)), (0, 0, 1), 0.35, 4.6, seg=6, r=0.1, mat=M_ARM, var=LEATHER)

def fists(m, E, sd):
    sg = 1 if sd == "l" else -1
    h = bp("hand_" + sd)
    m.part = "rekawica"; m.cur = [("hand_" + sd, 1.0)]
    d = norm(sub(bp("middle_01_" + sd), h))
    xcyl(m, add(h, mul(d, 4.4)), d, 2.9, 4.0, seg=14, r=1.2, mat=M_ARM, var=LEATHER)

def limb_band(m, env, s0, s1, off, mat=M_TEAM, var=0.5, phis=(-180, 180), th=0.8, step=1.8, hfun=None):
    env_patch(m, env, phis, (s0, s1), off=off, th=th, bevel=0.5, mat=mat, closed=(phis == (-180, 180)), var=var, step=step, hfun=hfun)

def torso_path(m, E, path_phi, z0, z1, width_deg, off, th, mat, var=0.5):
    """a band over the torso whose angle follows path_phi(t), t = 0 (bottom) .. 1 (top)"""
    r, _ = E["torso"].radius(0, (z0 + z1) / 2)
    w = width_deg / 360.0 * 2 * math.pi * (r + off)
    def shape(u, v): return path_phi(v) + (u - 0.5) * width_deg, z0 + (z1 - z0) * v
    grid_patch(m, E["torso"].F(0, 1, 0, 1, shape), w, (z1 - z0) * 1.15, off=off, th=th, bevel=0.6, mat=mat, var=var)

def sheet_F(E, phi0, phi1, ztop, zbot, off_top, off_bot, zfloor, wave=0.0, waves=3.0, hem=0.0):
    """hanging cloth: follows the torso down to zfloor, then falls straight and flares out"""
    def f(u, v):                                     # v: 0 = hem, 1 = top
        ph = phi0 + (phi1 - phi0) * u
        z = zbot + (ztop - zbot) * v - hem * (1 - v) * abs(math.sin(u * math.pi * waves))
        zz = max(z, zfloor)
        p, n, _, _ = E["torso"].frame(ph, min(zz, 149.0))
        nh = norm((n[0], n[1], 0.0))
        out = off_top + (off_bot - off_top) * (1 - v) + wave * math.sin(u * math.pi * 2 * waves) * (1 - v)
        q = add(p, mul(nh, out))
        return (q[0], q[1], z), nh
    return f

def over_leg(F, env, gap):
    """keeps a hanging sheet at least gap(along the leg in cm) outside the leg under it"""
    def f(u, v):
        p, n = F(u, v)
        d = sub(p, env.A); sv = dot(d, env.a)
        if sv <= 0: return p, n
        x, y = dot(d, env.e1), dot(d, env.e2); _, c = env.radius(0, sv)
        x -= c[0]; y -= c[1]; rr = math.hypot(x, y) or 1.0
        need = env.radius(math.degrees(math.atan2(x, y)), sv)[0] + gap(sv) * smooth(sv / 8.0)
        if rr < need:
            k = need / rr - 1.0
            p = add(p, add(mul(env.e1, x * k), mul(env.e2, y * k)))
        return p, n
    return f

# ---------------------------------------------------------------- attackers: lantern-festival raiders
def build_attack(E):
    m = GMesh()
    t = E["torso"]
    # ---- head: deep hood with a pointed tip, dark half mask, glowing eyes
    m.part = "kaptur"
    face_core(m); eyes(m, 9.8, 11.2)
    m.cur = [("head", 1.0)]
    def cowl(u, v):                                  # u: round the face opening (chin - top - chin), v: 0 = opening .. 1 = tip behind the head
        a = math.radians((2.0 * u - 1.0) * (146.0 + 36.0 * smooth(v * 1.5)))      # open under the chin, closed at the nape
        k = 1.0 - v ** 4.0                      # full until behind the skull, then closed
        swell = 1.0 + 0.16 * math.sin(math.pi * min(1.0, v * 1.3))
        rx, rz = 11.6 * k * swell, 13.2 * k * swell
        fold = 0.55 * math.sin(a * 7.0) * math.sin(math.pi * v)
        y = 14.0 - 29.0 * v - 2.0 * max(0.0, -math.cos(a)) * (1 - v)
        z = 169.0 - 4.5 * v ** 2.5 + (rz + fold) * math.cos(a) + 2.6 * math.cos(a) ** 8 * (1 - v) * (1 if math.cos(a) > 0 else 0)
        # the peak: the top of the hood rises into a point that leans back (the raider's head is a triangle far away, the watch's a flat bar)
        peak = max(0.0, math.cos(a)) ** 10 * math.sin(math.pi * min(1.0, v * 1.45)) ** 1.0
        pinch = 1.0 - 0.40 * max(0.0, math.cos(a)) ** 4                                   # sides drawn in towards the top: a pointed head without adding height
        return ((rx + fold) * math.sin(a) * pinch, y - 3.0 * peak, z + 2.5 * peak), norm((math.sin(a), 0.6 * v - 0.15, math.cos(a)))
    cowl = true_normals(cowl)
    two_sided(m, cowl, 66.0, 36.0, CLOTH, th=0.9, step=2.2, end=False)
    tip, _ = cowl(0.5, 0.995); xcyl(m, (0.0, tip[1] - 0.3, tip[2]), (0, -1, 0), 1.5, 1.4, seg=12, r=0.5, mat=M_ARM, var=BRASS)      # button that gathers the cloth behind the head
    def lip(u, v): return cowl(u, v * 0.10)
    grid_patch(m, lip, 66.0, 3.6, off=1.3, th=0.8, bevel=0.5, mat=M_TEAM, var=0.5, skirt=0)      # glowing round hood rim: a ring at distance
    def ridge(u, v): return cowl(0.5 + (u - 0.5) * (0.075 + 0.10 * v), 0.10 + 0.80 * v)
    grid_patch(m, ridge, 5.0, 26.0, off=1.45, th=0.7, bevel=0.4, mat=M_TEAM, var=0.5, skirt=0)     # lit seam over the crown and down the back of the hood
    grid_patch(m, ellipsoid_F((0, 5.0, 164.2), 8.8, 11.4, 9.4, -82, 82, -62, -10), 24.0, 9.0, off=0.9, th=1.2, bevel=0.9, mat=M_ARM, var=LEATHER)                   # half mask
    grid_patch(m, ellipsoid_F((0, 5.0, 164.2), 8.8, 11.4, 9.4, -82, 82, -18, -10), 24.0, 1.6, off=1.9, th=0.5, bevel=0.3, mat=M_ARM, var=BRASS)
    m.part = "narzuta"
    # ---- mantle: hood cloth spreading over the shoulders (wide, soft outline)
    m.cur = [("neck_01", 1.0)]
    env_patch(m, E["neck"], (-180, 180), (148, 160), off=1.6, th=1.4, bevel=0.6, mat=M_ARM, closed=True, var=CLOTH)
    m.cur = skin("spine", "clavicle")
    def drape(u, v): return 3.6 * (1 - v) ** 1.5 * (0.6 + 0.4 * abs(math.sin(u * math.pi * 7)))
    env_patch(m, t, (-180, 180), (133, 149.8), off=2.3, th=1.2, bevel=0.3, mat=M_ARM, closed=True, var=LEATHER, hfun=drape, step=2.0)
    env_patch(m, t, (-180, 180), (132.8, 135.0), off=3.0, th=0.7, bevel=0.3, mat=M_ARM, closed=True, var=BRASS, hfun=lambda u, v: drape(u, v * 2.2 / 16.8) + 0.25, step=2.0)   # trim: rides on the same folds
    m.part = "koszula"
    # ---- body: wrapped tunic (two crossed layers), glowing sash from the left shoulder to the right hip, front and back
    m.cur = skin("pelvis", "spine", "clavicle")
    wa = folds(0.30, 0.20, 0.45, n=2.6, seed=1.0)
    shell(m, E, "torso", 88.5, 143, 0.9, CLOTH, hfun=lambda u, v: wa(u, v) + 0.35 * math.sin(v * 17 + 0.8 * math.sin(u * 6.28318)) * (1 - v) ** 2, step_v=1.7)
    torso_path(m, E, lambda v: 46 - 70 * v, 100, 136, 34, 2.0, 0.5, M_ARM, var=CLOTH2)         # crossing flap
    torso_path(m, E, lambda v: -34 + 74 * v, 103, 145, 22, 2.7, 0.9, M_TEAM)                   # sash, front
    torso_path(m, E, lambda v: -48 + 74 * v, 103, 145, 4.0, 3.0, 0.7, M_ARM, var=LEATHER)
    torso_path(m, E, lambda v: -20 + 74 * v, 103, 145, 4.0, 3.0, 0.7, M_ARM, var=LEATHER)
    m.part = "pas"
    belt(m, E, 101.0)
    m.part = "plecak"
    # ---- travel pack: a soft satchel tight against the back with the lit sash running over it, a blanket roll with lit ends under it (all inside the body hit box)
    m.cur = [("spine_03", 1.0)]
    xbox(m, (0.0, -15.6, 126.5), (25.0, 12.0, 26.0), r=4.2, seg=3, mat=M_ARM, var=CLOTH2)
    xbox(m, (0.0, -16.0, 137.0), (26.4, 13.0, 8.4), r=3.4, seg=3, mat=M_ARM, var=LEATHER)        # lid
    for x in (-8.6, 8.6): xbox(m, (x, -22.3, 134.0), (2.2, 0.9, 3.0), r=0.3, mat=M_ARM, var=BRASS)
    xbox(m, (0.0, -21.9, 124.6), (8.0, 1.3, 27.0), R=rot_y(38.0), r=0.5, mat=M_TEAM, var=0.5)    # sash over the pack
    for x in (-12.6, 12.6): xbox(m, (x, -16.0, 124.5), (1.2, 6.5, 17.0), r=0.4, mat=M_TEAM, var=0.5)   # lit side seams
    xcyl(m, (0.0, -14.6, 107.2), (1, 0, 0), 6.2, 33.0, seg=18, r=1.6, mat=M_ARM, var=CLOTH)
    for x in (-10.0, 10.0): xcyl(m, (x, -14.6, 107.2), (1, 0, 0), 6.8, 4.6, seg=18, r=0.3, mat=M_TEAM, var=0.5)
    for sg in (-1, 1): xcyl(m, (sg * 16.7, -14.6, 107.2), (1, 0, 0), 4.6, 1.0, seg=18, r=0.3, mat=M_TEAM, var=0.5)
    m.part = "pas"
    hip_lantern(m, E, -112)
    m.cur = [("pelvis", 1.0)]
    obox(m, t, 108, 93, (8.0, 4.6, 10.0), r=1.6, lift=2.4, mat=M_ARM, var=LEATHER)               # satchel
    obox(m, t, 108, 95.5, (8.4, 1.4, 1.8), r=0.3, lift=6.0, mat=M_ARM, var=BRASS)
    m.part = "poly tuniki"
    # ---- tunic tails over the hips (follow the thighs), glowing hem
    # split in the middle at the front and the back and at the hips; they end at half of the thigh and carry the weights of the leg under them, so a raised knee takes its panel along
    for sg, a, b in ((1, 4, 86), (1, 94, 174), (-1, -86, -4), (-1, 186, 266)):
        front = -90 < a < 90
        w = skin("pelvis", "thigh", sd="l" if sg > 0 else "r")
        F = sheet_F(E, a, b, 102.5, 71.0 if front else 74.0, 1.7, 5.2, 92.0, wave=0.6, waves=1.0, hem=2.0)
        F = over_leg(F, E["thigh_l" if sg > 0 else "thigh_r"], lambda sv: 3.6 + 0.06 * sv)
        F = relaxed(F); m.cur = w
        two_sided(m, F, 26.0, 30.0, CLOTH2, step=1.8, th=0.9)
        hem = 0.13 if front else 0.19
        def Fh(u, v, F=F, hem=hem): return F(u, v * hem)
        grid_patch(m, Fh, 26.0, 30.0 * hem, off=1.2, th=0.4, bevel=0.3, mat=M_TEAM, var=0.5, skirt=0, step=1.8)
    # ---- arms: loose upper sleeve, wrapped forearm, glowing bands
    for sd in ("l", "r"):
        m.part = "rekaw"
        ua = E["uarm_" + sd]; m.cur = skin("upperarm", "lowerarm", sd=sd)
        shell(m, E, "uarm_" + sd, -2, ua.s1 - 0.5, 0.8, CLOTH2, th=0.8, hfun=folds(0.86, 0.17, 0.42, n=2.2, seed=0.6, tuck=0.35), step=1.7, step_v=1.2, hem=0.35)
        limb_band(m, ua, ua.s1 - 14, ua.s1 - 9, 2.1, mat=M_TEAM, hfun=lambda u, v: 0.25)
        m.part = "przedramie"
        fa = E["farm_" + sd]; m.cur = skin("lowerarm", "upperarm", sd=sd)
        shell(m, E, "farm_" + sd, -1, fa.s1 - 4.6, 0.5, CLOTH, hfun=lambda u, v: 0.32 * abs(math.sin(v * 26 + 0.8 * math.sin(u * 6.28318))) + 0.7 * smooth(1 - v * 5), step=1.7, step_v=1.1)
        limb_band(m, fa, 3.4, 6.4, 1.5, mat=M_ARM, var=LEATHER)
        limb_band(m, fa, fa.s1 - 10.2, fa.s1 - 8.0, 1.2, mat=M_TEAM)
        limb_band(m, fa, fa.s1 - 6.4, fa.s1 - 3.2, 1.5, mat=M_ARM, var=BRASS)
    # ---- legs: baggy trousers, wrapped shins with a glowing strip, soft boots
    for sd in ("l", "r"):
        m.part = "spodnie"
        th = E["thigh_" + sd]; m.cur = skin("thigh", "calf", sd=sd); kf = folds(0.86, 0.14, 0.45, n=2.4, seed=2.2)
        shell(m, E, "thigh_" + sd, 7, th.s1 + 1.0, 1.0, LEATHER, hfun=lambda u, v: 2.6 * math.sin(min(1.0, v * 1.02) * math.pi) * v * (0.55 + 0.45 * math.sin((u - 0.5) * 2 * math.pi)) + kf(u, v), step_v=1.5)
        env_patch(m, th, (90 - 21, 90 + 21), (26, th.s1 - 5), off=4.0, th=0.7, bevel=0.6, mat=M_TEAM, var=0.5, hfun=lambda u, v: 2.4 * math.sin(v * math.pi * 0.9) * v, step=2.0)
        m.part = "nogawka"
        ca = E["calf_" + sd]; m.cur = skin("calf", "thigh", sd=sd)
        shell(m, E, "calf_" + sd, 1.5, ca.s1 - 23, 1.4, CLOTH2, th=0.9, hfun=lambda u, v: 1.7 * smooth(1 - v * 4.0) + 0.28 * abs(math.sin(v * 30 + 0.8 * math.sin(u * 6.28318))), step_v=1.2, hem=0.3)
        env_patch(m, ca, (165 - 24, 165 + 24), (9, ca.s1 - 15), off=2.8, th=0.9, bevel=0.8, mat=M_TEAM, var=0.5)          # behind, for whoever sees him from the back
        env_patch(m, ca, (50 - 24, 50 + 24), (9, ca.s1 - 15), off=2.8, th=0.9, bevel=0.8, mat=M_TEAM, var=0.5)
        limb_band(m, ca, 6.5, 9, 2.6, mat=M_ARM, var=LEATHER)
        limb_band(m, ca, ca.s1 - 13, ca.s1 - 10, 2.1, mat=M_ARM, var=LEATHER)
        boots(m, E, sd)
    return m

# ---------------------------------------------------------------- defenders: night watch
def build_defend(E):
    m = GMesh()
    t = E["torso"]
    # ---- head: brimmed iron hat (wide flat outline), glowing visor slit under it, chin guard
    m.part = "helm"
    face_core(m); eyes(m, 9.9, 11.3, phi=66.0, lat0=-7.0, lat1=7.0, off=1.2)
    m.cur = [("head", 1.0)]
    grid_patch(m, ellipsoid_F((0, 4.0, 172.0), 11.2, 12.2, 11.0, -180, 180, 2, 90, n=2.3), 72.0, 16.0, off=0.3, th=1.3, bevel=0.0, mat=M_ARM, closed=True, var=PLATE, skirt=1.0, end=False)
    def brim(u, v):                                   # v: 0 = outer edge .. 1 = inner
        a = u * 2 * math.pi
        rr = 16.4 - (16.4 - 10.4) * v
        return (rr * math.sin(a), 4.0 + rr * math.cos(a), 171.4 + 3.0 * v), norm((0.45 * math.sin(a), 0.45 * math.cos(a), 1.0))
    two_sided(m, brim, 100.0, 7.6, PLATE, th=1.0, closed=True)
    def brim_edge(u, v):                              # glowing hat edge: a flat level bar at distance
        p, n = brim(u, v * 0.22); return add(p, mul(n, 0.5)), n
    two_sided(m, brim_edge, 108.0, 2.0, 0.5, mat=M_TEAM, th=1.4, closed=True)
    grid_patch(m, ellipsoid_F((0, 4.0, 172.0), 11.4, 12.4, 11.2, -180, 180, 7, 17, n=2.3), 72.0, 2.0, off=1.3, th=0.5, bevel=0.3, mat=M_ARM, closed=True, var=BRASS, skirt=0)   # hat band
    grid_patch(m, ellipsoid_F((0, 2.6, 172.0), 1.0, 12.4, 11.6, -5, 5, 14, 88, n=2.0), 2.0, 16.0, off=0.9, th=1.8, bevel=0.6, mat=M_ARM, var=BRASS)
    grid_patch(m, ellipsoid_F((0, 2.6, 172.0), 1.0, 12.4, 11.6, 175, 185, 14, 88, n=2.0), 2.0, 16.0, off=0.9, th=1.8, bevel=0.6, mat=M_ARM, var=BRASS)                  # ridge
    xcyl(m, (0, 4.0, 184.6), (0, 0, 1), 1.6, 3.0, seg=10, r=0.7, mat=M_ARM, var=BRASS)
    grid_patch(m, ellipsoid_F(HC, 10.2, 11.8, 12.6, -92, 92, -56, -12, n=2.6), 26.0, 9.0, off=0.9, th=1.4, bevel=1.0, mat=M_ARM, var=PLATE)                          # bevor
    grid_patch(m, ellipsoid_F(HC, 10.2, 11.8, 12.6, 80, 280, -52, 26, n=2.4), 38.0, 17.0, off=0.6, th=1.0, bevel=0.7, mat=M_ARM, var=CLOTH)                          # neck curtain
    for z in (-24, -34):
        grid_patch(m, ellipsoid_F(HC, 10.2, 11.8, 12.6, -60, 60, z - 3, z, n=2.6), 20.0, 1.0, off=2.3, th=0.3, bevel=0.2, mat=M_ARM, var=BRASS)
    m.part = "kolnierz"
    # ---- high collar
    m.cur = [("neck_01", 1.0)]
    env_patch(m, E["neck"], (-180, 180), (148, 158), off=1.0, th=1.2, bevel=0.6, mat=M_ARM, closed=True, var=CLOTH)
    m.cur = [("spine_05", 1.0)]
    env_patch(m, t, (-180, 180), (143, 150), off=2.0, th=1.8, bevel=0.9, mat=M_ARM, closed=True, var=PLATE)
    m.part = "napiersnik"
    # ---- torso: coat, breastplate and backplate with a glowing lantern crest (diamond) and side strips
    m.cur = skin("pelvis", "spine", "clavicle")
    shell(m, E, "torso", 88.5, 143, 0.9, CLOTH2, hfun=folds(0.32, 0.18, 0.4, n=2.6, seed=0.4), step_v=1.8)
    for c in (0, 180):
        m.cur = [("spine_04", 1.0)]
        env_patch(m, t, (c - 64, c + 64), (116, 144), off=2.0, th=2.4, bevel=1.6, mat=M_ARM, var=PLATE, hfun=lambda u, v: 1.2 * math.exp(-((u - 0.5) * 4) ** 2))
        def diamond(u, v, c=c):
            z = 119.5 + 22.0 * v; half = 27.0 * (1 - abs(v - 0.5) * 2) + 2.0
            return c + (u - 0.5) * 2 * half, z
        def diamondIn(u, v, c=c):
            z = 123.5 + 14.0 * v; half = 15.0 * (1 - abs(v - 0.5) * 2) + 1.0
            return c + (u - 0.5) * 2 * half, z
        grid_patch(m, t.F(0, 1, 0, 1, diamond), 14.0, 22.0, off=5.2, th=0.6, bevel=0.5, mat=M_TEAM, var=0.5, hfun=lambda u, v: 1.2 * math.exp(-((u - 0.5) * 4) ** 2), step=2.0)
        grid_patch(m, t.F(0, 1, 0, 1, diamondIn), 8.0, 14.0, off=6.3, th=0.5, bevel=0.4, mat=M_ARM, var=BRASS, hfun=lambda u, v: 1.2 * math.exp(-((u - 0.5) * 3) ** 2), step=2.0)
        m.cur = [("spine_02", 1.0)]
        for i, z in enumerate((103, 109.5)):
            env_patch(m, t, (c - 54, c + 54), (z, z + 5.8), off=1.8 + 0.4 * i, th=1.3, bevel=0.8, mat=M_ARM, var=PLATE)
    m.part = "plecak"
    # ---- the watch lantern pack: a square block on the back (inside the body hit box), seen from the side as a flat hump
    m.cur = [("spine_04", 1.0)]
    xbox(m, (0.0, -18.5, 129.0), (23.0, 11.0, 30.0), r=1.5, mat=M_ARM, var=PLATE)
    for z in (113.5, 144.5): xbox(m, (0.0, -18.5, z), (25.0, 12.5, 2.4), r=0.6, mat=M_ARM, var=BRASS)
    for x in (-11.8, 11.8): xbox(m, (x, -20.0, 129.0), (1.2, 7.0, 24.0), r=0.3, mat=M_TEAM, var=0.5)        # side windows
    xbox(m, (0.0, -24.3, 129.0), (13.0, 1.0, 17.0), r=0.3, mat=M_TEAM, var=0.5)                              # back window
    xbox(m, (0.0, -24.6, 129.0), (1.6, 1.2, 18.0), r=0.2, mat=M_ARM, var=BRASS)
    m.part = "pas"
    belt(m, E, 100.0)
    hip_lantern(m, E, 112)
    m.cur = [("pelvis", 1.0)]
    obox(m, t, -108, 93, (8.0, 4.6, 10.0), r=1.4, lift=2.4, mat=M_ARM, var=LEATHER)
    m.part = "fartuch"
    # ---- coat skirt and tassets (follow the thighs)
    def wtail(sg): return skin("pelvis", "thigh", sd="l" if sg > 0 else "r")
    for sg, a, b in ((1, 10, 82), (1, 98, 168), (-1, -82, -10), (-1, 192, 262)):
        F = sheet_F(E, a, b, 99.0, 87.0, 2.2, 3.2, 94.0)
        two_sided(m, F, 24.0, 13.0, CLOTH2, weights=wtail(sg))
        def Fp(u, v, F=F): return F(0.12 + u * 0.76, 0.22 + v * 0.66)
        grid_patch(m, Fp, 18.0, 9.0, off=0.9, th=1.4, bevel=1.0, mat=M_ARM, var=PLATE, weights=wtail(sg), skirt=0.4)
        def Fe(u, v, F=F): return F(u, v * 0.1)
        grid_patch(m, Fe, 24.0, 2.4, off=1.1, th=0.4, bevel=0.3, mat=M_ARM, var=BRASS, weights=wtail(sg), skirt=0)
    # ---- shoulders: two big layered pauldrons with a glowing rim bar
    for sd in ("l", "r"):
        m.part = "naramiennik"
        ua = E["uarm_" + sd]; m.cur = [("upperarm_" + sd, 1.0)]
        m.cur = skin("upperarm", "lowerarm", sd=sd); shell(m, E, "uarm_" + sd, -1, ua.s1 - 0.5, 0.7, CLOTH, hfun=folds(0.86, 0.17, 0.42, n=2.2, seed=0.6, tuck=0.3), step=1.7, step_v=1.2, hem=0.3); m.cur = [("upperarm_" + sd, 1.0)]
        env_patch(m, ua, (-40, 220), (1.5, 8), off=2.4, th=2.4, bevel=1.6, mat=M_ARM, var=PLATE, hfun=lambda u, v: -1.5 * (1 - v) ** 2)
        env_patch(m, ua, (-40, 220), (8, 11.5), off=3.2, th=1.2, bevel=0.7, mat=M_TEAM, var=0.5)
        env_patch(m, ua, (-30, 210), (11.5, 17), off=2.8, th=1.6, bevel=1.0, mat=M_ARM, var=PLATE)
        env_patch(m, ua, (-20, 200), (17, 19.4), off=2.6, th=0.8, bevel=0.5, mat=M_ARM, var=BRASS)
        m.part = "przedramie"
        fa = E["farm_" + sd]; m.cur = [("lowerarm_" + sd, 1.0)]
        m.cur = skin("lowerarm", "upperarm", sd=sd); shell(m, E, "farm_" + sd, -1, fa.s1 - 4.6, 0.5, CLOTH, step=1.8, hfun=lambda u, v: 0.7 * smooth(1 - v * 5)); m.cur = skin("lowerarm", sd=sd)
        env_patch(m, fa, (-180, 180), (1, 8), off=1.2, th=1.6, bevel=1.0, mat=M_ARM, closed=True, var=PLATE)               # elbow cop
        env_patch(m, fa, (-150, 150), (9, fa.s1 - 5.5), off=1.3, th=1.6, bevel=1.2, mat=M_ARM, var=PLATE)                    # gauntlet
        for c in (90, 0):
            env_patch(m, fa, (c - 16, c + 16), (10.5, fa.s1 - 7.5), off=2.9, th=0.6, bevel=0.5, mat=M_TEAM, var=0.5)
        limb_band(m, fa, fa.s1 - 6, fa.s1 - 3, 2.2, mat=M_ARM, var=BRASS)
    m.part = "listwy barkow"
    # square shoulder boards, the far silhouette of the watch is a T: flat, level, wider than the body, with a glowing outer edge
    for sg, sd in ((1, "l"), (-1, "r")):
        def follow(p, sd=sd):                                # the outer end goes up with the arm, or a raised arm pushes its pauldron through the board
            t = 0.6 * smooth((abs(p[0]) - 13.0) / 13.0); return [("clavicle_" + sd, 1.0 - t), ("upperarm_" + sd, t)]
        m.curf = follow
        def board(u, v, sg=sg):                              # u: front to back, v: inner to outer
            return (sg * (10.0 + 17.0 * v), 8.0 - 17.0 * u, 156.4 - 2.6 * v ** 2), (0.0, 0.0, 1.0)
        two_sided(m, board, 17.0, 17.0, PLATE, th=2.0)
        def edge(u, v, sg=sg):                               # outer face, standing up
            return (sg * 27.3, 8.0 - 17.0 * u, 147.5 + 8.4 * v), (float(sg), 0.0, 0.0)
        two_sided(m, edge, 17.0, 10.0, 0.5, mat=M_TEAM, th=1.2)
        for yy, ny in ((8.6, 1.0), (-9.6, -1.0)):            # front and back rim: the level team bar seen face on and from behind
            def lipf(u, v, sg=sg, yy=yy, ny=ny):
                return (sg * (13.0 + 14.0 * u), yy, 149.5 + 5.6 * v), (0.0, ny, 0.0)
            two_sided(m, lipf, 14.0, 5.6, 0.5, mat=M_TEAM, th=1.0)
    m.curf = None
    # ---- legs: cuisses, heavy knees, greaves with glowing strips
    for sd in ("l", "r"):
        m.part = "spodnie"
        th = E["thigh_" + sd]; m.cur = [("thigh_" + sd, 1.0)]
        m.cur = skin("thigh", "calf", sd=sd); shell(m, E, "thigh_" + sd, 2, th.s1 + 1.0, 0.8, CLOTH, hfun=folds(0.84, 0.15, 0.45, n=2.4, seed=2.2), step_v=1.5); m.cur = skin("thigh", sd=sd)
        env_patch(m, th, (-80, 80), (th.s1 - 30, th.s1 - 6), off=1.4, th=1.8, bevel=1.2, mat=M_ARM, var=PLATE)
        env_patch(m, th, (90 - 12, 90 + 12), (20, th.s1 - 8), off=3.4, th=0.7, bevel=0.6, mat=M_TEAM, var=0.5)
        m.part = "nogawka"
        ca = E["calf_" + sd]; m.cur = [("calf_" + sd, 1.0)]
        m.cur = skin("calf", "thigh", sd=sd); shell(m, E, "calf_" + sd, -1, ca.s1 - 8, 0.5, CLOTH, hfun=folds(0.10, 0.12, 0.12, n=2.0, seed=2.2), step_v=1.5); m.cur = [("calf_" + sd, 1.0)]
        env_patch(m, ca, (-90, 90), (-4, 9), off=1.8, th=3.2, bevel=2.0, mat=M_ARM, var=PLATE)                              # knee
        env_patch(m, ca, (-40, 40), (1, 4), off=4.8, th=0.7, bevel=0.5, mat=M_ARM, var=BRASS)
        env_patch(m, ca, (-150, 150), (11, ca.s1 - 10), off=1.4, th=1.8, bevel=1.4, mat=M_ARM, var=PLATE)                   # greave
        for c in (45,):
            env_patch(m, ca, (c - 20, c + 20), (13, ca.s1 - 14), off=3.3, th=0.8, bevel=0.6, mat=M_TEAM, var=0.5)
        boots(m, E, sd)
    return m
