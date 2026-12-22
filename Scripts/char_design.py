# char_design.py - the two team designs (attackers: light, hooded half helmet; defenders: heavy, full helmet). Returns GMesh in mannequin mesh space.
# Materials: 1 neutral armour / straps / leather, 2 team paint (large areas, recoloured per viewer), 3 visor glass.
from char_body import *
M_ARM, M_TEAM, M_GLASS = 1, 2, 3

def side_env(E, nm, sd): return E[nm + "_" + sd]

def torso_ring(m, E, z0, z1, off, th, mat, bevel=0.5, var=0.5, phis=(-180, 180), **kw):
    env_patch(m, E["torso"], phis, (z0, z1), off=off, th=th, bevel=bevel, mat=mat, closed=(phis == (-180, 180)), var=var, **kw)

def boots(m, E, sd):
    sg = 1 if sd == "l" else -1
    ca = E["calf_" + sd]
    m.cur = [("calf_" + sd, 1.0)]
    # shaft: lower calf wrap
    env_patch(m, ca, (-180, 180), (ca.s1 - 24, ca.s1 + 1), off=0.5, th=1.2, bevel=0.8, mat=M_ARM, closed=True, var=0.15)
    env_patch(m, ca, (-180, 180), (ca.s1 - 26, ca.s1 - 22), off=0.9, th=0.8, bevel=0.5, mat=M_ARM, closed=True, var=0.35)   # cuff
    # foot: sole + upper
    ft = bp("foot_" + sd); ba = bp("ball_" + sd)
    m.cur = [("foot_" + sd, 1.0)]
    ax = sub(ba, ft)
    xbox(m, (ft[0], ft[1] + 5.5, 3.6), (10.0, 29.5, 4.2), r=1.4, mat=M_ARM, var=0.05)                     # sole
    xbox(m, (ft[0], ft[1] + 7.0, 7.2), (8.6, 24.0, 6.8), r=2.4, mat=M_ARM, var=0.25)                      # upper
    xbox(m, (ft[0], ft[1] + 18.0, 6.2), (8.2, 9.0, 5.4), r=2.4, mat=M_ARM, var=0.30)                      # toe cap
    xbox(m, (ft[0], ft[1] - 3.0, 9.0), (8.8, 7.0, 8.0), r=2.5, mat=M_ARM, var=0.25)                       # heel counter
    for k in range(3): xbox(m, (ft[0], ft[1] + 4.0 + k * 3.2, 10.6 - k * 0.3), (8.2, 0.9, 0.7), r=0.25, mat=M_ARM, var=0.9)  # laces

def gloves(m, E, sd, heavy):
    sg = 1 if sd == "l" else -1
    h = bp("hand_" + sd); fa = E["farm_" + sd]
    m.cur = [("hand_" + sd, 1.0)]
    # cuff on forearm end
    m.cur = [("lowerarm_" + sd, 1.0)]
    env_patch(m, fa, (-180, 180), (fa.s1 - 7, fa.s1 + 0.5), off=0.5, th=1.0, bevel=0.5, mat=M_ARM, closed=True, var=0.1)
    m.cur = [("hand_" + sd, 1.0)]
    # back of hand plate
    d = norm(sub(add(bp("middle_01_" + sd), (0, 0, 0)), h))
    ctr = add(h, mul(d, 5.5))
    up = (0.0, 0.0, 1.0)
    side = norm(cross(d, up))
    xcyl(m, add(ctr, (0, 0, 0)), d, 3.6, 10.5, seg=10, r=1.0, mat=M_ARM, var=0.05)
    xbox(m, add(ctr, (0, 0, 2.2)), (6.2, 8.5, 1.0), R=IDENT, r=0.4, mat=M_ARM if not heavy else M_TEAM, var=0.5)

def build_attack(E):
    m = GMesh()
    # ---------------- helmet: skull cap (team) with face mask and visor
    m.cur = [("head", 1.0)]
    hc = (0.0, 4.0, 169.0)
    m.cur = [("head", 1.0)]
    grid_patch(m, ellipsoid_F((0, 4.7, 168.3), 9.9, 11.2, 12.6, -180, 180, -18, 90), 70.0, 28.0, off=0.2, th=1.2, bevel=0.0, mat=M_TEAM, closed=True, var=0.2, skirt=0)
    # brow band + visor (wraps the eyes), dark glass slightly proud
    grid_patch(m, ellipsoid_F((0, 4.7, 168.3), 9.9, 11.2, 12.6, -100, 100, -14, 14, n=2.4), 40.0, 7.0, off=1.2, th=0.8, bevel=0.8, mat=M_GLASS, var=0.2)
    grid_patch(m, ellipsoid_F((0, 4.7, 168.3), 9.9, 11.2, 12.6, -112, 112, 14, 22), 50.0, 3.0, off=0.9, th=0.9, bevel=0.5, mat=M_ARM, var=0.1)      # brow
    grid_patch(m, ellipsoid_F((0, 4.7, 168.3), 9.9, 11.2, 12.6, -112, 112, -20, -14), 50.0, 3.0, off=0.9, th=0.9, bevel=0.5, mat=M_ARM, var=0.1)    # lower rim
    # lower face: mask / breather
    grid_patch(m, ellipsoid_F((0, 5.2, 164.0), 8.6, 10.6, 9.0, -95, 95, -72, -18), 40.0, 11.0, off=0.6, th=1.4, bevel=1.0, mat=M_ARM, var=0.35)
    xbox(m, (0, 15.4, 163.2), (6.0, 3.2, 4.2), r=1.1, mat=M_ARM, var=0.9)    # breather canister
    # side ear guards / antenna
    for sg in (1, -1):
        xbox(m, (sg * 9.5, 1.5, 168.0), (2.4, 9.0, 8.0), r=1.0, mat=M_ARM, var=0.5)
        xcyl(m, (sg * 9.6, -2.0, 176.0), (0, -0.3, 1), 0.5, 11.0, seg=6, r=0.2, mat=M_ARM, var=0.9) if sg == -1 else None
    # hood tail: soft folded cloth at the neck back
    m.cur = [("neck_01", 1.0)]
    env_patch(m, E["neck"], (-180, 180), (151, 160), off=0.5, th=1.0, bevel=0.5, mat=M_ARM, closed=True, var=0.45)       # neck gaiter
    m.cur = [("spine_05", 1.0)]
    env_patch(m, E["torso"], (130, 230), (128, 150), off=0.9, th=1.2, bevel=0.8, mat=M_ARM, var=0.7)                     # hood rolled on the back
    # ---------------- chest: harness and team plate
    m.cur = [("spine_04", 1.0)]
    env_patch(m, E["torso"], (-52, 52), (124, 143), off=0.7, th=1.8, bevel=1.1, mat=M_TEAM, var=0.3, hfun=lambda u, v: 0.9 * math.sin(math.pi * u) * 0.0 + 0.8 * math.exp(-((u - 0.5) * 7) ** 2))   # chest plate with ridge
    for sg in (1, -1):
        env_patch(m, E["torso"], (sg * 14, sg * 56), (120, 134), off=0.5, th=0.7, bevel=0.5, mat=M_ARM, var=0.1, shape=lambda u, v, sg=sg: (sg * (14 + 42 * u) , 120 + 14 * v + (0 if True else 0)))   # side panel
    for sg in (1, -1):   # shoulder straps over the shoulders to the back
        env_patch(m, E["torso"], (sg * 38, sg * 54), (112, 150), off=0.4, th=0.7, bevel=0.4, mat=M_ARM, var=0.15)
    env_patch(m, E["torso"], (-70, 70), (113, 117), off=0.5, th=0.7, bevel=0.4, mat=M_ARM, var=0.15)                      # chest strap
    m.cur = [("spine_03", 1.0)]
    for i, ph in enumerate((-30, 0, 30)):
        obox(m, E["torso"], ph, 105.0, (9.0, 4.2, 10.0), r=0.9, lift=0.3, mat=M_ARM, var=0.30 + 0.1 * i)               # mag pouches
        obox(m, E["torso"], ph, 109.5, (9.4, 1.0, 1.4), r=0.3, lift=4.1, mat=M_ARM, var=0.9)                          # flap buckle
    m.cur = [("spine_02", 1.0)]
    torso_ring(m, E, 99, 104, 0.4, 1.6, M_ARM, var=0.1)                                                               # belt
    obox(m, E["torso"], 0, 101.5, (5.0, 1.0, 4.0), r=0.4, lift=1.5, mat=M_ARM, var=0.95)                              # buckle
    m.cur = [("pelvis", 1.0)]
    torso_ring(m, E, 91, 99, 0.3, 0.8, M_ARM, var=0.2)
    obox(m, E["torso"], 90, 96, (4.0, 3.2, 9.0), r=0.8, lift=0.8, mat=M_ARM, var=0.4)                                 # hip pouch right of belt
    # ---------------- back: bag, rolled mat, scarf / short cape
    m.cur = [("spine_04", 1.0)]
    obox(m, E["torso"], 180, 118, (22.0, 8.0, 24.0), r=2.0, lift=0.2, mat=M_ARM, var=0.4, seg=2)                        # bag
    obox(m, E["torso"], 180, 118, (17.0, 2.0, 18.0), r=0.6, lift=8.0, mat=M_ARM, var=0.5)                              # bag front panel (team)
    obox(m, E["torso"], 180, 131.5, (24.0, 7.0, 7.0), r=3.2, lift=0.6, mat=M_ARM, var=0.65)                              # rolled mat
    m.cur = [("spine_05", 1.0)]
    # scarf: soft cape piece hanging from the upper back (blends to spine_04 lower down)
    def wcape(p): 
        t = clamp((146.0 - p[2]) / 36.0); return [("spine_05", 1.0 - t), ("spine_03", t)]
    m.curf = wcape
    def capeF(u, v):
        ph = 180 + (-1 + 2 * u) * (46 - 6 * v)
        z = 146 - 34 * v
        p, n, _, _ = E["torso"].frame(ph, max(z, 112))
        out = 1.5 + 5.0 * v * v + 0.6 * math.sin(u * 14) * v
        return add(p, mul(n, out * 0 )), n
    # (cape dropped: scarf = neck gaiter + hood roll, bag stays)
    m.curf = None
    env_patch(m, E['torso'], (-180, 180), (109, 124), off=0.9, th=1.7, bevel=1.0, mat=M_ARM, closed=True, var=0.3, hfun=lambda u, v: 0.6 * math.sin(v * math.pi))   # vest lower part
    # ---------------- shoulders: asymmetric, big layered plate on the left, light pad on the right
    for sd, big in (("l", True), ("r", False)):
        ua = E["uarm_" + sd]; m.cur = [("upperarm_" + sd, 1.0)]
        if big:
            env_patch(m, ua, (-110, 110), (-3, 9), off=1.0, th=2.2, bevel=1.4, mat=M_TEAM, var=0.25)
            env_patch(m, ua, (-95, 95), (6, 15), off=2.2, th=1.3, bevel=1.0, mat=M_ARM, var=0.30)
            env_patch(m, ua, (-80, 80), (13, 21), off=3.4, th=1.0, bevel=0.8, mat=M_ARM, var=0.35)
            xbox(m, add(ua.A, (0, 0, 0)) if False else ua.pos(0, 1.0, 3.6), (1.6, 1.6, 1.6), r=0.5, mat=M_ARM, var=0.95)
        else:
            env_patch(m, ua, (-100, 100), (-2, 7), off=0.8, th=1.3, bevel=1.0, mat=M_ARM, var=0.30)
        # upper arm band + elbow pad + forearm bracer
        env_patch(m, ua, (-180, 180), (ua.s1 - 13, ua.s1 - 9), off=0.4, th=1.0, bevel=0.4, mat=M_ARM, closed=True, var=0.1)
        fa = E["farm_" + sd]; m.cur = [("lowerarm_" + sd, 1.0)]
        env_patch(m, fa, (-110, 110), (1, 12), off=0.4, th=1.0, bevel=0.8, mat=M_ARM, var=0.25)
        env_patch(m, fa, (-100, 100), (12, fa.s1 - 8), off=0.5, th=1.5, bevel=1.0, mat=M_ARM, var=0.3)
    # ---------------- legs: holster thigh, knee pads, shins
    for sd in ("l", "r"):
        sg = 1 if sd == "l" else -1
        th = E["thigh_" + sd]; m.cur = [("thigh_" + sd, 1.0)]
        env_patch(m, th, (-180, 180), (3, 10), off=0.3, th=0.8, bevel=0.4, mat=M_ARM, closed=True, var=0.12)
        env_patch(m, th, (-40, 40), (th.s1 - 27, th.s1 - 5), off=0.4, th=1.2, bevel=1.0, mat=M_ARM, var=0.3)
        if sd == "r":
            obox(m, th, -75, 24, (7.0, 5.0, 17.0), r=1.5, lift=0.3, mat=M_ARM, var=0.5)       # holster
            obox(m, th, -75, 33, (6.0, 1.0, 5.0), r=0.4, lift=5.0, mat=M_ARM, var=0.9)
        else:
            obox(m, th, 80, 26, (6.0, 5.0, 13.0), r=1.3, lift=0.3, mat=M_ARM, var=0.45)       # utility pouch
        ca = E["calf_" + sd]; m.cur = [("calf_" + sd, 1.0)]
        env_patch(m, ca, (-50, 50), (-1, 11), off=0.7, th=2.2, bevel=1.4, mat=M_ARM, var=0.25)                    # knee pad
        env_patch(m, ca, (-50, 50), (11, 14), off=0.7, th=1.1, bevel=0.5, mat=M_ARM, var=0.4)
        env_patch(m, ca, (-70, 70), (14, ca.s1 - 28), off=0.5, th=1.0, bevel=0.9, mat=M_ARM, var=0.35)           # shin guard
        m.cur = [("thigh_" + sd, 1.0)]
        env_patch(m, th, (-180, 180), (10, th.s1 - 6), off=1.1, th=1.3, bevel=0.8, mat=M_ARM, closed=True, var=0.2, hfun=lambda u, v: 0.5 * math.sin(v * 22 + u * 6) * (1 - v))   # trousers with folds
        m.cur = [("calf_" + sd, 1.0)]
        env_patch(m, ca, (-180, 180), (14, ca.s1 - 6), off=0.9, th=1.2, bevel=0.8, mat=M_ARM, closed=True, var=0.2, hfun=lambda u, v: 0.4 * math.sin(v * 20))
        boots(m, E, sd); gloves(m, E, sd, False)
    return m

def build_defend(E):
    m = GMesh()
    # ---------------- full helmet: big shell, wide visor slit, chin guard, crest
    m.cur = [("head", 1.0)]
    C = (0, 4.4, 168.0)
    grid_patch(m, ellipsoid_F(C, 11.2, 12.4, 14.4, -180, 180, -10, 90, n=2.6), 80.0, 33.0, off=0.2, th=1.6, bevel=0.0, mat=M_TEAM, closed=True, var=0.15, skirt=0)
    grid_patch(m, ellipsoid_F(C, 11.2, 12.4, 14.4, -180, 180, -48, -10, n=2.6), 80.0, 18.0, off=0.2, th=1.2, bevel=0.0, mat=M_ARM, closed=True, var=0.2, skirt=0)   # jaw / neck guard
    grid_patch(m, ellipsoid_F(C, 11.2, 12.4, 14.4, -102, 102, -12, 12, n=2.6), 48.0, 7.0, off=1.8, th=0.9, bevel=1.0, mat=M_GLASS, var=0.2)                          # visor
    grid_patch(m, ellipsoid_F(C, 11.2, 12.4, 14.4, -112, 112, 12, 20, n=2.6), 54.0, 3.0, off=1.6, th=1.2, bevel=0.6, mat=M_ARM, var=0.1)
    grid_patch(m, ellipsoid_F(C, 11.2, 12.4, 14.4, -112, 112, -20, -12, n=2.6), 54.0, 3.0, off=1.6, th=1.2, bevel=0.6, mat=M_ARM, var=0.1)
    env_patch(m, E["head"], (-4, 4), (175, 183), off=3.0, th=3.0, bevel=0.5, mat=M_ARM, var=0.5, shape=lambda u, v: (-180 + 360 * v * 0.0 + (-1 + 2 * u) * 4, 156 + 0 * v)) if False else None
    # crest ridge over the top
    grid_patch(m, ellipsoid_F((0, 3.0, 168.0), 1.0, 13.6, 14.4, -4, 4, 5, 88, n=2.6), 4.0, 27.0, off=1.4, th=1.8, bevel=0.8, mat=M_ARM, var=0.45)
    for sg in (1, -1):
        xbox(m, (sg * 11.4, 2.0, 168.5), (3.4, 10.0, 9.0), r=1.3, mat=M_ARM, var=0.45)        # ear cups
        xcyl(m, (sg * 11.7, 2.0, 168.5), (1, 0, 0), 3.0, 1.0, seg=12, r=0.2, mat=M_TEAM, var=0.5)
    xbox(m, (0, 17.0, 160.0), (7.0, 4.0, 5.5), r=1.2, mat=M_ARM, var=0.85)                       # respirator
    # ---------------- high collar
    m.cur = [("neck_01", 1.0)]
    env_patch(m, E["neck"], (-180, 180), (149, 161), off=0.8, th=2.6, bevel=1.0, mat=M_ARM, closed=True, var=0.3)
    m.cur = [("spine_05", 1.0)]
    env_patch(m, E["torso"], (-180, 180), (141, 151), off=1.0, th=3.2, bevel=1.4, mat=M_ARM, closed=True, var=0.25)
    # ---------------- torso: broad chest plate (team), side panels, back plate (team), abdomen lames, belt
    m.cur = [("spine_04", 1.0)]
    env_patch(m, E["torso"], (-70, 70), (120, 146), off=1.0, th=2.6, bevel=1.5, mat=M_TEAM, var=0.2, hfun=lambda u, v: 1.1 * math.exp(-((u - 0.5) * 6) ** 2) + 0.5 * v)
    env_patch(m, E["torso"], (-44, 44), (111, 121), off=0.9, th=1.8, bevel=1.1, mat=M_ARM, var=0.3)
    for sg in (1, -1):
        env_patch(m, E["torso"], (sg * 68, sg * 112), (116, 142), off=0.8, th=1.6, bevel=1.0, mat=M_ARM, var=0.3)
    env_patch(m, E["torso"], (112, 248), (112, 146), off=1.0, th=2.6, bevel=1.5, mat=M_ARM, var=0.25)                    # back plate
    obox(m, E["torso"], 180, 126, (7.0, 3.0, 22.0), r=1.0, lift=3.4, mat=M_ARM, var=0.5)                                   # spine rail
    m.cur = [("spine_02", 1.0)]
    for i, z in enumerate((101, 106, 111)):
        env_patch(m, E["torso"], (-62, 62), (z - 0.2, z + 5.0), off=0.5 + 0.3 * i, th=1.3, bevel=0.8, mat=M_ARM, var=0.25 + 0.1 * i)   # lames
    torso_ring(m, E, 96, 101, 0.4, 1.8, M_ARM, var=0.1)
    m.cur = [("pelvis", 1.0)]
    obox(m, E["torso"], 0, 98.5, (6.0, 1.0, 4.5), r=0.4, lift=2.0, mat=M_ARM, var=0.95)
    for sg in (1, -1):
        obox(m, E["torso"], sg * 62, 93, (9.0, 5.0, 11.0), r=1.4, lift=0.3, mat=M_ARM, var=0.45)      # hip pouches
    env_patch(m, E["torso"], (-180, 180), (89, 96), off=0.3, th=1.0, bevel=0.6, mat=M_ARM, closed=True, var=0.2)
    # ---------------- shoulders: two big layered plates (team), upper arm guards
    for sd in ("l", "r"):
        ua = E["uarm_" + sd]; m.cur = [("upperarm_" + sd, 1.0)]
        env_patch(m, ua, (-125, 125), (-5, 10), off=1.2, th=2.8, bevel=1.6, mat=M_TEAM, var=0.2)
        env_patch(m, ua, (-110, 110), (8, 17), off=2.6, th=1.6, bevel=1.1, mat=M_ARM, var=0.25)
        env_patch(m, ua, (-95, 95), (15, 23), off=3.9, th=1.2, bevel=0.9, mat=M_ARM, var=0.35)
        env_patch(m, ua, (-180, 180), (ua.s1 - 12, ua.s1 - 8), off=0.4, th=1.0, bevel=0.4, mat=M_ARM, closed=True, var=0.1)
        fa = E["farm_" + sd]; m.cur = [("lowerarm_" + sd, 1.0)]
        env_patch(m, fa, (-125, 125), (0, 8), off=0.6, th=2.4, bevel=1.4, mat=M_ARM, var=0.25)               # elbow cop
        env_patch(m, fa, (-125, 125), (8, fa.s1 - 8), off=0.5, th=2.0, bevel=1.2, mat=M_ARM, var=0.3)
        env_patch(m, fa, (-40, 40), (10, fa.s1 - 10), off=2.4, th=1.0, bevel=0.6, mat=M_ARM, var=0.5)
    # ---------------- legs: thigh plates, heavy knees, shins
    for sd in ("l", "r"):
        th = E["thigh_" + sd]; m.cur = [("thigh_" + sd, 1.0)]
        env_patch(m, th, (-180, 180), (2, 8), off=0.3, th=1.2, bevel=0.5, mat=M_ARM, closed=True, var=0.15)
        env_patch(m, th, (-65, 65), (th.s1 - 36, th.s1 - 8), off=0.6, th=2.2, bevel=1.4, mat=M_ARM, var=0.3, hfun=lambda u, v: 0.0)
        env_patch(m, th, (-30, 30), (th.s1 - 33, th.s1 - 11), off=2.6, th=1.0, bevel=0.6, mat=M_ARM, var=0.5)
        ca = E["calf_" + sd]; m.cur = [("calf_" + sd, 1.0)]
        env_patch(m, ca, (-65, 65), (-3, 12), off=0.8, th=3.2, bevel=1.8, mat=M_ARM, var=0.25)
        env_patch(m, ca, (-70, 70), (13, ca.s1 - 28), off=0.6, th=1.8, bevel=1.2, mat=M_ARM, var=0.3)
        env_patch(m, ca, (-180, 180), (14, ca.s1 - 6), off=0.9, th=1.3, bevel=0.8, mat=M_ARM, closed=True, var=0.2, hfun=lambda u, v: 0.4 * math.sin(v * 20))
        m.cur = [("thigh_" + sd, 1.0)]
        env_patch(m, th, (-180, 180), (10, th.s1 - 6), off=1.0, th=1.4, bevel=0.8, mat=M_ARM, closed=True, var=0.2, hfun=lambda u, v: 0.5 * math.sin(v * 22 + u * 6) * (1 - v))
        boots(m, E, sd); gloves(m, E, sd, True)
    return m
