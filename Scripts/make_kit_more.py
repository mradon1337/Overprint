# make_kit_more.py - second batch of kit pieces (floor trims, signs, medallions, props, towers, bridges, frieze, shop front).
# exec'd inside make_kit.py's namespace (piece, Mesh, helpers are available). Names are new; nothing here changes the first batch.
# Local frames as in make_kit.py: wall pieces X along the wall, Y=0 on the wall face, +Y out, Z up; floor/props: origin at the bottom centre.

def _flat_ring(m, r0, r1, z0, h, seg, mat, var=0.5, rad=0.8):
    o = Mesh(); o.revolve(fillet(rect(r0, 0, r1, h), rad, 1), seg=seg, closed=True, mat=mat, var=var, crease=50, wear=0.6)
    m.add(o, t=(0, 0, z0))

# ================================================================= floor trims
@piece("kerb_stone_100", "arch", ["trim", "floor"], ["Stone"], note="stone kerb 100 long, 20 wide, 18 high; floor trim, origin bottom centre of the front (y 0 .. 20)")
def p_kerb():
    m = Mesh(); ao = gao(0.6, 18)
    m.box((0, 10, 9), (99.2, 20, 18), r=2.2, seg=1, mat=0, var=0.4, faces="xXyYZz", jit=0.3, seed=4, ao=ao)
    return m

@piece("step_edge_100", "arch", ["trim", "floor", "stairs"], ["Stone"], note="stone step nosing 100 x 32 x 8, anti-slip grooves; y 0 is the riser line")
def p_step_edge():
    m = Mesh()
    m.extrude(fillet([(0, 0), (30, 0), (32, 2), (32, 5), (29.5, 8), (0, 8)], [0, 0.6, 1.5, 1.5, 2.2, 0], 2), -49.6, 49.6, mat=0, crease=40, wear=1.0)
    for k in range(3): m.box((0, 22 + k * 3.2, 8.05), (96, 1.0, 0.4), r=0, mat=0, faces="Z", var=0.1)
    return m

@piece("doorstep_120", "arch", ["trim", "floor", "door"], ["Stone", "StoneDark"], note="doorstep 120 x 45 x 12: two stone steps worn in the middle")
def p_doorstep():
    m = Mesh(); ao = gao(0.6, 12)
    m.box((0, 22.5, 3), (120, 45, 6), r=1.6, mat=0, var=0.3, faces="xXyYZz", ao=ao)
    m.box((0, 17, 9), (116, 34, 6), r=1.8, seg=1, mat=0, var=0.6, faces="xXyYZz", ao=ao)
    m.box((0, 24, 12.05), (48, 18, 0.5), r=0.3, mat=1, faces="Z", var=0.5)
    return m

@piece("drain_cover_100", "arch", ["trim", "floor"], ["Iron", "Soil"], note="cast iron drain grate 100 x 40 x 4, flush with the floor")
def p_drain():
    m = Mesh()
    m.box((0, 0, 1), (99, 38, 2), r=0, mat=1, faces="Z", var=0.1)
    for sy in (-1, 1): m.box((0, sy * 18, 2), (100, 4, 4), r=0, mat=0, faces="XxYyZ", var=0.5)
    for sx in (-1, 1): m.box((sx * 48, 0, 2), (4, 32, 4), r=0, mat=0, faces="XxYyZ", var=0.5)
    for k in range(14): m.box((-43.5 + k * 6.7, 0, 2.2), (2.6, 32, 3.4), r=0, mat=0, faces="XxYyZ", var=hash01(k, 2))
    return m

@piece("canal_cover_100", "arch", ["trim", "floor"], ["Stone", "Iron", "Soil"], note="stone canal cover slab 100 x 40 x 6 with three slots and an iron lifting ring, flush with the floor")
def p_canal():
    m = Mesh()
    m.box((0, 0, 3), (99.4, 39.4, 6), r=1.2, mat=0, var=0.4, faces="xXyYZz")
    for k in (-1, 0, 1): m.box((k * 26, 0, 6.05), (14, 3.4, 0.6), r=0, mat=2, faces="Z", var=0.5)
    rg = Mesh(); rg.sweep(circle(0.9, 5), [(math.cos(t) * 4.2, 0, math.sin(t) * 4.2) for t in [2 * math.pi * k / 10 for k in range(10)]], up=(0, 1, 0), closed_path=True, mat=1, crease=60)
    rg.xform(R=rot_x(90)); m.add(rg, t=(0, 0, 6.8))
    return m

@piece("floor_medallion_400", "arch", ["trim", "floor", "landmark"], ["Stone", "StoneDark", "Trim", "PaintTeal"], note="round floor inlay D 400, 5 high: rings of stone and an eight-point star; origin centre")
def p_medallion():
    m = Mesh()
    _flat_ring(m, 0, 40, 0, 4.6, 28, 2, 0.5); _flat_ring(m, 40, 62, 0, 4.2, 28, 1, 0.5)
    _flat_ring(m, 62, 112, 0, 4.0, 32, 0, 0.4); _flat_ring(m, 112, 132, 0, 4.4, 32, 3, 0.5)
    _flat_ring(m, 132, 168, 0, 4.0, 32, 0, 0.6); _flat_ring(m, 168, 188, 0, 4.4, 32, 1, 0.5); _flat_ring(m, 188, 200, 0, 3.6, 32, 0, 0.3)
    for k in range(8):
        pt = Mesh(); pt.box((0, 0, 0), (50, 14, 4.8), r=0, mat=1 if k % 2 else 3, faces="Zz", var=0.5); pt.xform(R=rot_z(45 * k)); m.add(pt, t=(math.cos(math.radians(45 * k)) * 85, math.sin(math.radians(45 * k)) * 85, 2.4))
    for k in range(16):
        pt = Mesh(); pt.box((0, 0, 0), (16, 16, 4.6), r=0, mat=2 if k % 2 else 1, faces="Zz", var=0.5); pt.xform(R=rot_z(45 + 22.5 * k)); m.add(pt, t=(math.cos(math.radians(22.5 * k)) * 150, math.sin(math.radians(22.5 * k)) * 150, 2.3))
    return m

@piece("floor_border_100", "arch", ["trim", "floor"], ["Stone", "StoneDark", "PaintTeal"], note="floor border strip 100 x 30 x 3 with a row of diamond inlays")
def p_border():
    m = Mesh()
    m.box((0, 0, 1.5), (99.4, 29.4, 3), r=0.4, mat=0, var=0.0, faces="xXyYZz")
    for k in range(4):   # an even number, so that the colours keep alternating across the joint
        d = Mesh(); d.box((0, 0, 0), (13, 13, 3.4), r=0.8, mat=2 if k % 2 else 1, faces="Zz", var=0.0); d.xform(R=rot_z(45)); m.add(d, t=(-37.5 + k * 25, 0, 1.9))
    for sy in (-1, 1): m.box((0, sy * 12.2, 3.1), (99.4, 2.0, 0.5), r=0, mat=1, faces="Z", var=0.0)
    return m

# ================================================================= props: bollard, well, statue, tent
@piece("bollard_a", "arch", ["prop", "cover"], ["Stone", "Iron"], coll=[(0, 0, 35, 15, 15, 35)], note="stone bollard 30 x 70 with iron band")
def p_bollard():
    m = Mesh()
    o = Mesh(); o.revolve(fillet([(0, 0), (16, 0), (16, 8), (14, 10), (14, 56), (16, 60), (15.4, 66), (11, 70), (0, 70.5)], [0, 1, 1, 1, 1, 1, 1.5, 3, 0], 1), seg=14, closed=True, mat=0, crease=55, ao=gao(0.55, 50)); m.add(o)
    b = Mesh(); b.revolve(fillet(rect(14, 0, 16.2, 5), 0.5, 1), seg=14, closed=True, mat=1, crease=60); m.add(b, t=(0, 0, 40))
    return m

@piece("well_a", "arch", ["prop", "cover", "landmark"], ["Stone", "StoneDark", "Wood", "WoodDark", "Iron", "Water", "Terracotta"], coll=[(0, 0, 45, 62, 62, 45)], note="village well D 124 x 90 with timber frame, windlass and a little tiled roof from 2.6 m (frame posts are thin)")
def p_well():
    m = Mesh(); ao = gao(0.5, 90)
    ring = Mesh(); ring.revolve(fillet([(44, 0), (62, 0), (62, 80), (65, 84), (65, 90), (44, 90)], [0, 1, 1, 2, 1, 1], 1), seg=22, closed=True, mat=0, crease=60, ao=ao, wear=1.0); m.add(ring)
    for k in range(11):
        a = math.radians(360 * k / 11 + 8); st = Mesh(); st.box((0, 0, 0), (2, 16, 22), r=0, mat=1, faces="Yy", var=0.5); st.xform(R=rot_z(math.degrees(a) + 90)); m.add(st, t=(math.cos(a) * 62.4, math.sin(a) * 62.4, 36 + 0))
    wt = Mesh(); wt.revolve([(0, 0), (43, 0), (43, 1), (0, 1)], seg=22, closed=True, mat=5); m.add(wt, t=(0, 0, 40))
    for sx in (-1, 1):
        m.box((sx * 66, 0, 135), (8, 8, 270), r=1.2, mat=2, faces="xXyYZ", var=0.5, ao=ao)
        m.box((sx * 66, 0, 258), (12, 12, 10), r=0.8, mat=3, faces="xXyYZz", var=0.5)
    m.box((0, 0, 266), (146, 7, 8), r=1.2, mat=2, faces="xXyYZz", var=0.4)
    wl = Mesh(); wl.revolve(fillet(rect(0, -62, 8, 62), 1.0, 1), seg=8, closed=True, mat=3, crease=60); wl.xform(R=rot_y(90)); m.add(wl, t=(0, 0, 238))
    rp = Mesh(); rp.sweep(circle(1.1, 4), [(0, 0, 238), (0, 6, 208), (0, 5, 160), (0, 0, 130)], up=(1, 0, 0), mat=4, crease=60); m.add(rp)
    bk = Mesh(); bk.revolve(fillet([(0, 0), (9, 0), (11, 16), (0, 16)], 0.8, 1), seg=8, closed=True, mat=3, crease=60); m.add(bk, t=(0, 0, 112))
    for sy in (-1, 1):
        rb = Mesh(); rb.box((0, 0, 0), (150, 40, 3), r=0.8, mat=3, faces="XxYyZz", var=0.5); rb.xform(R=rot_x(-sy * 26)); m.add(rb, t=(0, sy * 17.5, 281))
        tl = Mesh(); tl.box((0, 0, 0), (156, 42, 2), r=0.6, mat=6, faces="Zz", var=0.5); tl.xform(R=rot_x(-sy * 26)); m.add(tl, t=(0, sy * 17.5 + sy * 1.4, 283.2))
    return m

@piece("statue_pedestal", "arch", ["prop", "cover", "landmark"], ["Stone", "StoneDark", "Trim", "Lemon"], coll=[(0, 0, 82, 90, 90, 82), (0, 0, 282, 28, 28, 118)], note="statue on a stepped pedestal, 400 high: a robed figure raising a torch (stylised, no text)")
def p_statue():
    m = Mesh(); ao = gao(0.5, 150)
    m.box((0, 0, 10), (180, 180, 20), r=2.2, mat=1, var=0.3, faces="xXyYZz"); m.box((0, 0, 30), (150, 150, 20), r=2.2, mat=1, var=0.5, faces="xXyYZz")
    m.box((0, 0, 95), (110, 110, 110), r=2.0, mat=0, var=0.4, faces="xXyYZ", ao=ao)
    for k in range(4):
        pn = Mesh(); pn.box((0, 56, 0), (70, 3, 70), r=1.4, mat=2, faces="Yy", var=0.5); pn.xform(R=rot_z(90 * k)); m.add(pn, t=(0, 0, 95))
    m.box((0, 0, 157), (132, 132, 14), r=2.0, mat=0, var=0.7, faces="xXyYZz"); m.box((0, 0, 168), (116, 116, 8), r=1.4, mat=0, var=0.5, faces="xXyYZz")
    # figure from z=172
    fg = Mesh()
    rb = Mesh(); rb.revolve(fillet([(0, 0), (30, 0), (32, 6), (27, 55), (21, 100), (22, 122), (17, 144), (10, 156), (0, 158)], [0, 1.4, 1.5, 3, 3, 3, 4, 3, 0], 1), seg=12, closed=True, mat=2, crease=60, ao=None, wear=0.8); fg.add(rb)
    hd = Mesh(); hd.revolve([(0, -13), (8, -11), (12.5, -5), (13.5, 0), (12.5, 6), (8, 11.5), (0, 13.5)], seg=10, closed=True, mat=2, crease=70); fg.add(hd, t=(0, 0, 172))
    nk = Mesh(); nk.box((0, 0, 0), (9, 9, 10), r=1.8, mat=2, faces="xXyYZz", var=0.5); fg.add(nk, t=(0, 0, 157))
    ar = Mesh(); ar.sweep(circle(7.0, 6), [(18, 0, 144), (34, 4, 160), (40, 8, 188), (42, 8, 208)], up=(0, 1, 0), mat=2, crease=60); fg.add(ar)
    ar2 = Mesh(); ar2.sweep(circle(6.5, 6), [(-18, 0, 144), (-30, 6, 116), (-24, 16, 104)], up=(0, 1, 0), mat=2, crease=60); fg.add(ar2)
    tr = Mesh(); tr.cyl((0, 0, 0), 3.4, 36, 8, r=0.6, mat=2); fg.add(tr, t=(42, 8, 206))
    fl = Mesh(); fl.revolve([(0, 0), (8, 3), (9, 12), (4, 24), (0, 32)], seg=8, closed=True, mat=3, crease=70); fg.add(fl, t=(42, 8, 240))
    cl = Mesh(); cl.box((0, 0, 0), (46, 6, 112), r=2.0, seg=1, mat=1, faces="xXyYZz", var=0.5); cl.xform(R=rot_x(-8)); fg.add(cl, t=(0, -17, 100))
    m.add(fg, t=(0, 0, 172 - 0.0))
    return m

@piece("market_tent_300", "arch", ["prop", "awning", "life"], ["Fabric", "WoodH", "Iron", "FabricSand"], coll=[(-146, -146, 128, 4, 4, 128), (146, -146, 128, 4, 4, 128), (-146, 146, 128, 4, 4, 128), (146, 146, 128, 4, 4, 128)], note="market tent 300 x 300: four poles, striped pyramid canopy whose lower edge stays at 2.5 m; nothing below hides a player")
def p_tent():
    m = Mesh()
    for sx in (-1, 1):
        for sy in (-1, 1): m.box((sx * 146, sy * 146, 128), (7, 7, 256), r=1.2, mat=1, faces="xXyYZz", var=hash01(sx, sy, 5), ao=gao(0.6, 120))
    zb, zt, hw = 252.0, 335.0, 150.0
    def quad_double(p0, p1, p2, p3, mat, uv0=0):
        for off, flip in ((0.0, False), (-1.6, True)):
            pts = [(p[0], p[1], p[2] + off) for p in (p0, p1, p2, p3)]
            n = cross(sub(pts[1], pts[0]), sub(pts[3], pts[0])); n = norm(n)
            if flip: n = mul(n, -1)
            ids = [m.v(pt, n, (pt[0] * 0.01, pt[1] * 0.01), (1, 1, 0.5, 1)) for pt in pts]
            m.quad(*ids, mat)
    ap = (0, 0, zt)
    corners = [(-hw, -hw, zb), (hw, -hw, zb), (hw, hw, zb), (-hw, hw, zb)]
    # eight slices (two per side) so the stripes follow the slope
    for i in range(4):
        a, b = corners[i], corners[(i + 1) % 4]
        mid = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, zb)
        for (p, q) in ((a, mid), (mid, b)):
            quad_double(p, q, ap, ap, 0)
    # valance with scallops
    for i in range(4):
        a, b = corners[i], corners[(i + 1) % 4]
        for k in range(6):
            t0, t1 = k / 6.0, (k + 1) / 6.0
            p0 = (a[0] + (b[0] - a[0]) * t0, a[1] + (b[1] - a[1]) * t0, zb); p1 = (a[0] + (b[0] - a[0]) * t1, a[1] + (b[1] - a[1]) * t1, zb)
            d = -2.0 if False else -1.0
            q0 = (p0[0], p0[1], zb - 0.0 - 0.0);
            mm = ((p0[0] + p1[0]) / 2, (p0[1] + p1[1]) / 2, zb - 0.0)
            quad_double(p0, p1, (p1[0], p1[1], zb - 0.1), (p0[0], p0[1], zb - 0.1), 0) if False else None
    ring = Mesh()
    for i in range(4):
        a, b = corners[i], corners[(i + 1) % 4]
        L = hw * 2
        rr = Mesh(); rr.box((0, 0, 0), (L + 3, 3, 3), r=0.8, mat=2, faces="XxYyZz", var=0.5)
        ang = math.degrees(math.atan2(b[1] - a[1], b[0] - a[0])); rr.xform(R=rot_z(ang)); m.add(rr, t=((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, zb - 1.0))
    sp = Mesh(); sp.cyl((0, 0, 0), 2.2, 26, 6, r=0.5, mat=2); m.add(sp, t=(0, 0, zt - 2))
    bl = Mesh(); bl.revolve([(0, -5), (4, -3), (5, 0), (4, 3), (0, 5)], seg=8, closed=True, mat=3, crease=70); m.add(bl, t=(0, 0, zt + 26))
    return m

# ================================================================= wall signs (icons, no text)
def sign_frame(m, bw=46, bh=46):
    """iron bracket from the wall carrying a hanging plate; returns the plate front y"""
    arm = Mesh(); arm.sweep(circle(1.5, 5), [(0, 0, 0), (0, 14, 1), (0, 34, 0), (0, 44, -1)], up=(1, 0, 0), mat=1, crease=60); m.add(arm, t=(0, 0, 0))
    sc = Mesh(); sc.sweep(circle(1.1, 5), [(0, 3, -1), (0, 10, -13), (0, 22, -3), (0, 4, 0)], up=(1, 0, 0), mat=1, crease=60) if False else None
    m.box((0, 2, 0), (6, 4, 18), r=1.0, mat=1, faces="YxXZz", var=0.5)
    pl = Mesh(); pl.revolve(fillet([(0, 0), (bw / 2, 0), (bw / 2, 4), (0, 4)], 1.4, 1), seg=18, closed=True, mat=0, crease=50, wear=1.0)
    pl.xform(R=rot_x(90)); m.add(pl, t=(0, 41 + 4.0, -bh / 2 - 8))
    m.box((0, 43, -0.6), (24, 2.6, 2.6), r=0.5, mat=1, faces="xXyYzZ", var=0.5)                      # crossbar at the end of the arm with two straps: the disc hung in the air 8 cm below it
    for sx in (-1, 1): m.box((sx * 9.5, 43, -6.4), (1.8, 1.8, 12.4), r=0.3, mat=1, faces="xXyY", var=0.5)
    return 45.0

def _icon_poly(m, pts, mat, y, z0, th=2.6, var=0.5):
    e = Mesh(); e.extrude(fillet(pts, 0.8, 1), -1, 1, mat=mat, wear=1.0, var=var)   # profile (y,z) -> we need (x,z): extrude along Y instead
    return e

def _outline(m, pts, mat, cy, cz, th=2.6, var=0.5):
    """extrude an (x,z) polygon along Y by th at depth cy; built by lofting with frames along +Y"""
    o = Mesh()
    o.loft([(p[0], p[1]) for p in pts], [((0, cy, cz), (1, 0, 0), (0, 0, 1)), ((0, cy + th, cz), (1, 0, 0), (0, 0, 1))], mat=mat, wear=1.0, var=var, crease=40)
    m.add(o)

def sign_piece(name, kind, note):
    @piece(name, "arch", ["wall", "trim", "sign"], ["Trim", "Iron", "Clay" if kind == "bread" else "Lemon", "PaintTeal", "WoodDark"], note=note)
    def f():
        m = Mesh(); py = sign_frame(m); zc = -8 - 23; cy = 45.2; cz = zc
        if kind == "bread":
            pts = [(18.0 * math.copysign(abs(math.cos(t)) ** 0.55, math.cos(t)), 8.5 * math.copysign(abs(math.sin(t)) ** 0.7, math.sin(t))) for t in [2 * math.pi * k / 20 for k in range(20)]]
            _outline(m, [(x_ * 1.0, z_) for (x_, z_) in pts], 2, cy, cz + 2, 4.0, 0.5)
            for k in (-1, 0, 1):
                sl = Mesh(); sl.box((0, 0, 0), (2.4, 1.0, 11), r=0, mat=4, faces="Yy", var=0.5); sl.xform(R=rot_y(-55)); m.add(sl, t=(k * 8.0, cy + 4.4, cz + 2.5))
            m.box((-13, cy + 4.3, cz + 5), (3, 0.8, 1.6), r=0, mat=4, faces="Yy", var=0.5) if False else None
        elif kind == "fish":
            _outline(m, [(-15, 0), (-9, 6), (0, 8), (9, 5), (13, 0), (20, 7), (20, -7), (13, 0), (9, -5), (0, -8), (-9, -6)][:5] + [(20, 7), (17, 0), (20, -7)] + [(9, -5), (0, -8), (-9, -6)], 3, cy, cz, 3.0)
            m.box((-9, cy + 3.4, cz + 2), (2.4, 0.8, 2.4), r=0, mat=1, faces="Yy", var=0.5)
            for k in range(3): m.box((-1 + k * 5, cy + 3.3, cz), (1.0, 0.7, 7), r=0, mat=4, faces="Yy", var=0.5)
        elif kind == "key":
            rg = Mesh(); rg.revolve(fillet(rect(5, 0, 9.5, 3.2), 0.6, 1), seg=14, closed=True, mat=2, crease=60); rg.xform(R=rot_x(-90)); m.add(rg, t=(0, cy + 0.0, cz + 11))
            m.box((0, cy + 1.6, cz - 3), (3.8, 3.2, 26), r=0.8, mat=2, faces="xXyYZz", var=0.5)
            for k, (w_, dz) in enumerate(((9, -12), (6, -7), (8, -2))): m.box((w_ / 2 + 1.6, cy + 1.6, cz + dz), (w_, 3.2, 3.2), r=0.6, mat=2, faces="xXyYZz", var=0.5)
        else:  # scissors
            for sg in (-1, 1):
                bl = Mesh(); bl.box((0, 0, 0), (3.0, 2.6, 30), r=0.6, mat=2, faces="xXyYZz", var=0.5); bl.xform(R=rot_y(sg * 14)); m.add(bl, t=(0, cy + 1.4, cz + 7))
                hd = Mesh(); hd.revolve(fillet(rect(3.6, 0, 6.8, 2.6), 0.5, 1), seg=12, closed=True, mat=2, crease=60); hd.xform(R=rot_x(-90)); m.add(hd, t=(-sg * 7.2, cy, cz - 14))
            m.box((0, cy + 2.8, cz + 3), (2.2, 1.0, 2.2), r=0, mat=1, faces="Yy", var=0.5)
        return m
sign_piece("sign_bread", "bread", "hanging shop sign with a loaf of bread (no text), bracket 45 proud; place at z about 280")
sign_piece("sign_fish", "fish", "hanging shop sign with a fish (no text)")
sign_piece("sign_key", "key", "hanging shop sign with a key (no text)")
sign_piece("sign_scissors", "scissors", "hanging shop sign with scissors (no text)")

# ================================================================= wall letters A / B (enamel medallions, 200 cm)
def letter_medallion(kind):
    m = Mesh()
    d = Mesh(); d.revolve(fillet([(0, 0), (100, 0), (100, 5), (96, 7.5), (0, 7.5)], [0, 1, 1.5, 2, 0], 2), seg=48, closed=True, mat=1, crease=55, wear=0.8); d.xform(R=rot_x(-90)); m.add(d, t=(0, 0, 100))
    n = 28                                              # one even mosaic ring of enamel tiles, long side tangential
    for k in range(n):
        a = 2 * math.pi * k / n; t = Mesh()
        t.box((0, 0, 0), (18.2, 4.0, 11.6), r=0.5, seg=1, mat=0 if k % 2 else 2, faces="YxXZz", var=hash01(k, 7)); t.xform(R=rot_y(math.degrees(a)))
        m.add(t, t=(math.sin(a) * 86, 9.2, 100 + math.cos(a) * 86))
    th = 6.5; y0 = 10.0
    def poly(pts, mt=3, dth=0.0):
        # viewer looks from local +Y at a wall piece placed with yaw 180, so local +X is the viewer's left: mirror x. dth lowers overlapping strokes (no coplanar fronts)
        _outline(m, [(x_ * 0.88, z_ * 0.88 + 100) for (x_, z_) in pts], mt, y0, 0, th - dth, 0.5)
    if kind == "A":
        poly([(-44, -70), (-26, -70), (0, 52), (0, 70), (-12, 70)]); poly([(0, 52), (26, -70), (44, -70), (12, 70), (0, 70)])
        poly([(-25, -34), (25, -34), (25, -20), (-25, -20)], dth=0.5)
    else:
        poly([(-29, -70), (-11, -70), (-11, 70), (-29, 70)])
        def bowl(cx, cz, ro, ri, sx=1.14, n_=20):
            outer = [(cx + sx * ro * math.cos(math.radians(-90 + 180 * k / n_)), cz + ro * math.sin(math.radians(-90 + 180 * k / n_))) for k in range(n_ + 1)]
            inner = [(cx + sx * ri * math.cos(math.radians(90 - 180 * k / n_)), cz + ri * math.sin(math.radians(90 - 180 * k / n_))) for k in range(n_ + 1)]
            return outer + inner
        poly(bowl(-14, 35, 35, 18), dth=0.25); poly(bowl(-14, -34, 36, 19), dth=0.5)
    return m
for _n, _k in (("wall_letter_A_200", "A"), ("wall_letter_B_200", "B")):
    def _mk(k=_k): return letter_medallion(k)
    piece(_n, "arch", ["wall", "landmark", "sign"], ["EnamelCream", "EnamelCreamB", "EnamelTeal", "EnamelBlue"], note="enamel wall medallion D 200 with a big block letter %s (tile ring, not text); centre at z 100, 14 proud; place at z about 200" % _k)(_mk)

# ================================================================= niche, vent, electric box, frieze, shop front
@piece("wall_niche_a", "arch", ["wall", "trim"], ["Stone", "StoneDark", "Clay"], note="arched wall niche 70 x 120 with a stone surround, shelf and a clay jar; 12 proud, the recess is painted inset")
def p_niche():
    m = Mesh(); W = 70; H = 120
    for sx in (-1, 1):
        z = 0.0; i = 0
        while z < H - 35 - 1:
            sh = min(30 if i % 2 == 0 else 24, H - 35 - z)
            m.box((sx * (W / 2 + 6), 5.5, z + sh / 2), (12 - 0.8, 11, sh - 0.8), r=1.3, mat=0, var=hash01(i, sx, 3), jit=0.3, seed=i + sx, faces="YZxXz"); z += sh; i += 1
    a = Mesh(); Ri = W / 2
    for i in range(7):
        t0 = math.radians(180 - 180 * i / 7 - 0.8); t1 = math.radians(180 - 180 * (i + 1) / 7 + 0.8)
        a.loft(fillet(rect(Ri, 0, Ri + 12 + (3 if i == 3 else 0), 11 + (2 if i == 3 else 0)), 1.0, 1), [((0, 0, 0), (math.cos(t0), 0, math.sin(t0)), (0, 1, 0)), ((0, 0, 0), (math.cos(t1), 0, math.sin(t1)), (0, 1, 0))], mat=0, var=hash01(i, 6), jit=0.3, seed=i)
    m.add(a, t=(0, 0, H - 35))
    m.box((0, 6, -3.5), (W + 34, 12, 7), r=1.3, mat=0, faces="xXYzZ", var=0.5)   # sill: the jambs stand on it
    back = Mesh(); back.box((0, 2.2, (H - 35) / 2), (W, 3, H - 35), r=0, mat=1, faces="Y", var=0.3); m.add(back)
    bk = Mesh(); bk.revolve([(0, 0), (Ri, 0), (Ri, 1.0), (0, 1.0)], seg=14, a0=0, a1=180, closed=True, mat=1); bk.xform(R=rot_x(90)); m.add(bk, t=(0, 3.7, H - 35))   # the dark back stands just in front of the plaster (3 cm proud): place the piece at the wall face, not behind it
    m.box((0, 5.5, 40), (W, 9, 4), r=1.0, mat=0, faces="XxYyZz", var=0.5)
    jar = Mesh(); jar.revolve(fillet([(0, 0), (6, 0), (9, 8), (10, 14), (5, 20), (4, 24), (6, 26), (0, 26)], [0, 1, 2, 2, 2, 1, 1, 0], 1), seg=10, closed=True, mat=2, crease=60); m.add(jar, t=(0, 4.6, 42))
    return m

@piece("vent_grille_a", "arch", ["wall", "trim"], ["Iron", "Stone", "StoneDark"], note="ventilation grille 60 x 40 in a stone frame, 6 proud")
def p_vent():
    m = Mesh()
    for sx in (-1, 1): m.box((sx * 29, 3.9, 20), (6, 7.8, 40), r=1.0, mat=1, faces="xXyYZz", var=0.4)
    for sz in (-1, 1): m.box((0, 3.9, 20 + sz * 17), (52, 7.8, 6), r=1.0, mat=1, faces="xXyYZz", var=0.6)
    m.box((0, 2.7, 20), (52, 2, 28), r=0, mat=2, faces="Y", var=0.2)
    for k in range(6): m.box((0, 5.4, 8 + k * 4.8), (50, 2.4, 1.8), r=0, mat=0, faces="XxYyZz", var=0.5)
    return m

@piece("electric_box_a", "arch", ["wall", "life"], ["Iron", "PaintGreen", "StoneDark"], note="utility electric box 50 x 22 x 70 with conduit and two sagging cables; mount at z 140, cables span 200 to the right")
def p_elbox():
    m = Mesh()
    m.box((0, 11, 35), (50, 22, 70), r=2.0, seg=1, mat=1, var=0.4, faces="xXyYZz", ao=gao(0.6, 70))
    m.box((0, 22.4, 36), (42, 1.2, 62), r=0.6, mat=2, faces="Yy", var=0.5)
    m.box((14, 23.6, 38), (3, 2.4, 14), r=0.6, mat=0, faces="xXyYZz", var=0.5)
    m.box((0, 11, 72), (56, 26, 4), r=1.0, mat=0, faces="xXyYZz", var=0.5)
    cd = Mesh(); cd.sweep(circle(2.4, 6), [(-14, 4, 72), (-14, 4, 100), (-14, 3, 130)], up=(1, 0, 0), mat=0, crease=60); m.add(cd)
    for k, (dz, sag) in enumerate(((0, 14), (6, 22))):
        pts = []
        for i in range(13):
            t = i / 12.0; pts.append((-14 + 200 * t, 4 + 1.0 * k, 130 + dz - 4 * math.sin(math.pi * t) * 0 - sag * 4 * t * (1 - t) * 1.0 + 0.0))
        cb = Mesh(); cb.sweep(circle(1.0, 4), pts, up=(0, 1, 0), mat=0, crease=70); m.add(cb)
    for k in range(3): m.box((-14 + 40 * (k + 1), 3.0, 128 + 3 * k), (3, 5, 5), r=0.5, mat=0, faces="xXyYZz", var=0.5)
    return m

def frieze(kind):
    m = Mesh()
    m.box((0, 1.2, 10), (99.4, 2.4, 20), r=0.5, mat=0, faces="xXYZz", var=0.2)
    if kind == 0:
        for k in range(6):
            t = Mesh(); t.box((0, 0, 0), (9.5, 1.4, 9.5), r=0.6, mat=1 if k % 2 else 2, faces="Y", var=hash01(k, 3)); t.xform(R=rot_y(45)); m.add(t, t=(-41.7 + k * 16.7, 2.8, 10))
        for k in range(5):
            s_ = Mesh(); s_.box((0, 0, 0), (4.4, 1.4, 4.4), r=0.4, mat=3, faces="Y", var=0.5); s_.xform(R=rot_y(45)); m.add(s_, t=(-33.4 + k * 16.7, 2.8, 10))
    elif kind == 1:
        pth = [(-48 + 96 * t / 40.0, 2.8, 10 + 4.8 * math.sin(2 * math.pi * 3 * t / 40.0)) for t in range(41)]
        w = Mesh(); w.sweep(circle(1.1, 5), pth, up=(0, 1, 0), mat=1, crease=70); m.add(w)
        for k in range(6): m.box((-41.7 + k * 16.7, 2.6, 10 + (4.8 if k % 2 == 0 else -4.8) * 0.0), (3.0, 1.2, 3.0), r=0.5, mat=3, faces="Y", var=0.5)
        for sz in (-1, 1): m.box((0, 2.4, 10 + sz * 8.4), (98, 1.2, 1.4), r=0.3, mat=2, faces="Y", var=0.5)
    else:
        for k in range(12):
            for r_ in range(2):
                if (k + r_) % 2 == 0: m.box((-45.8 + k * 8.33, 2.6, 6.6 + r_ * 6.8), (8.0, 1.2, 6.4), r=0.4, mat=1 if r_ else 3, faces="Y", var=hash01(k, r_, 4))
        m.box((0, 2.4, 19), (98, 1.2, 1.4), r=0.3, mat=2, faces="Y", var=0.5)
    return m
for _i, _nm in enumerate(("frieze_tile_a", "frieze_wave_b", "frieze_check_c")):
    def _mkf(i=_i): return frieze(i)
    piece(_nm, "arch", ["wall", "trim"], ["Trim", "EnamelCream", "EnamelTeal", "EnamelGold"] if _i != 1 else ["Trim", "EnamelTeal", "EnamelCream", "EnamelGold"], note="frieze strip 100 x 20 x 3, tile/chalk pattern %d of 3, flat on the wall (mount at z >= 250 or as a band at 100)" % (_i + 1))(_mkf)

@piece("shopfront_300", "arch", ["wall", "window", "door", "life"], ["Stone", "WoodH", "PaintTeal", "Glass", "Iron", "Trim"], note="shop front 300 wide, 340 high: big window 200 x 170 in a timber frame, hinged stall board 200 x 45 at 100, blank sign board above; 12 proud at the apron")
def p_shop():
    m = Mesh(); ao = gao(0.55, 100)
    for sx in (-1, 1):
        z = 0.0; i = 0
        while z < 300 - 1:
            sh = min(40 if i % 2 == 0 else 28, 300 - z); wd = 30 + (6 if i % 2 == 0 else 0)
            m.box((sx * (150 - wd / 2 - 8), 7, z + sh / 2), (wd - 0.8, 14, sh - 0.8), r=1.6, mat=0, var=hash01(i, sx, 2), jit=0.4, seed=i + sx * 7, faces="YZxXz"); z += sh; i += 1
    m.box((0, 7, 312), (300, 14, 30), r=2.0, mat=0, faces="YZxXz", var=0.4, ao=None)
    m.box((0, 6, 60), (206, 12, 112), r=1.6, mat=1, faces="YZxXz", var=0.6, ao=ao)           # timber apron under the window
    for k in range(5): m.box((-80 + k * 40, 12.5, 60), (32, 1.8, 96), r=1.0, mat=2, faces="Yy", var=hash01(k, 4))
    m.box((0, 4.2, 200), (194, 1.4, 176), r=0, mat=3, faces="Y")                              # glass
    for c, sz in (((0, 7, 114), (210, 12, 10)), ((0, 7, 292), (210, 12, 10)), ((-102, 7, 203), (10, 12, 190)), ((102, 7, 203), (10, 12, 190)), ((0, 8, 203), (6, 6, 180))):
        m.box(c, sz, r=1.3, mat=1, faces="YZzxXy", var=0.5)
    for k in (-1, 1): m.box((k * 50, 7.8, 203), (4, 4.5, 176), r=0.8, mat=1, faces="YxXZz", var=0.5)
    m.box((0, 7.8, 232), (190, 4.5, 4), r=0.8, mat=1, faces="YZzxX", var=0.5)
    # stall board folded down at 100, on two iron stays
    m.box((0, 26, 103), (200, 45, 6), r=1.8, seg=1, mat=1, faces="xXyYZz", var=0.4)
    for sx in (-1, 1):
        stay = Mesh(); stay.box((0, 0, 0), (3.0, 3.0, 48), r=0.6, mat=4, faces="xXyYZz", var=0.5); stay.xform(R=rot_x(-30)); m.add(stay, t=(sx * 80, 22, 82))
        m.box((sx * 80, 6, 100), (4, 10, 4), r=0.6, mat=4, faces="xXyYZz", var=0.5)
    m.box((0, 7.5, 328), (212, 5, 24), r=1.4, mat=2, faces="YZzxX", var=0.5)                 # blank sign board
    return m

# ================================================================= bridge archways with a room above (lanes 300 .. 600)
def light_window(W=90, H=140):
    w = Mesh()
    for sx in (-1, 1): w.box((sx * (W / 2 + 7), 4, H / 2 + 7), (14, 8, H + 14), r=0, mat=0, faces="xXyYZz", var=0.5 + 0.1 * sx)
    w.box((0, 4, H + 11), (W + 28, 8, 14), r=0, mat=0, faces="xXyYZz", var=0.6); w.box((0, 6, -1), (W + 36, 14, 8), r=0, mat=0, faces="xXyYZz", var=0.4)
    w.box((0, 2.0, H / 2 + 7), (W, 1.4, H), r=0, mat=4, faces="Y")
    w.box((0, 4.4, H / 2 + 7), (3.4, 4, H), r=0, mat=3, faces="YxX", var=0.5); w.box((0, 4.4, H * 0.58 + 7), (W, 4, 3.4), r=0, mat=3, faces="YzZ", var=0.5)
    for sx in (-1, 1): w.box((sx * (W / 2 - 2), 4.4, H / 2 + 7), (4, 4, H), r=0, mat=3, faces="YxX", var=0.5)
    return w

def bridge_arch(W, spring, rise, name):
    @piece(name, "arch", ["wall", "arch", "bridge"], ["Stone", "Plaster", "Terracotta", "PaintCream", "Glass", "Iron"], coll=[(0, 0, 590, (W + 68) / 2, 46, 190)], note="archway with a room above for a %d cm lane: the arch module of arch_%d plus a closed upper storey z 400-760 with windows on both faces and a flat tiled terrace roof; depth 92, Y not scalable" % (W, W))
    def f():
        m = arch_mesh(W, spring, rise, 104, n=9 if W < 450 else 11)
        Wt = W + 68
        m.box((0, 0, 409), (Wt + 8, 112, 18), r=1.0, mat=0, faces="xXyYZz", var=0.4)
        m.box((0, 0, 585), (Wt, 92, 342), r=0, mat=1, faces="xXyYZz", var=0.5)
        m.box((0, 0, 764), (Wt + 8, 112, 18), r=1.0, mat=0, faces="xXyYZz", var=0.6)
        m.box((0, 0, 777), (Wt - 6, 80, 10), r=0, mat=2, faces="xXyYZ", var=0.5)
        n = max(1, int(W // 200)); win = light_window()
        for k in range(n):
            x = (k - (n - 1) / 2.0) * (Wt / n)
            m.add(win, t=(x, 46, 475))
            m.add(win, R=rot_z(180), t=(x, -46, 475))
        for sx in (-1, 1):
            for z in (440, 520, 600, 680):
                m.box((sx * (Wt / 2 - 10), 0, z), (14, 94, 2.6), r=0, mat=0, faces="Zz", var=0.5) if False else None
        return m
bridge_arch(300, 190, 150, "bridge_arch_300")
bridge_arch(400, 150, 190, "bridge_arch_400")
bridge_arch(500, 255, 90, "bridge_arch_500")
bridge_arch(600, 235, 105, "bridge_arch_600")

# ================================================================= landmarks: clock tower and dome tower (about 1200 high, seen from the map)
@piece("tower_clock_1200", "arch", ["prop", "landmark", "tower"], ["Stone", "Plaster", "Terracotta", "Trim", "Iron", "Glass", "Lemon"], coll=[(0, 0, 600, 160, 160, 600)], note="clock tower 320 x 320 x 1200: stone base, plaster shaft with quoins and slit windows, four clock faces, open belfry, pyramid roof with finial; the whole body is solid cover")
def p_clock():
    m = Mesh(); ao = gao(0.5, 300)
    m.box((0, 0, 30), (320, 320, 60), r=3.0, mat=0, var=0.3, faces="xXyYZz")
    m.box((0, 0, 380), (270, 270, 640), r=0, mat=1, faces="xXyYZ", ao=ao)
    for sx in (-1, 1):
        for sy in (-1, 1):
            z = 60.0; i = 0
            while z < 700 - 1:
                sh = min(40 if i % 2 == 0 else 30, 700 - z); lw = 34 if i % 2 == 0 else 22
                m.box((sx * (135 - lw / 2 + 4), sy * (135 + 3 - 17 + 4 if False else (135 - 17 + 4)), z + sh / 2), (lw if i % 2 == 0 else 22, 34 if i % 2 else 22, sh - 1), r=0, mat=0, faces="xXyYZ", var=hash01(i, sx, sy)); z += sh; i += 1
    for z in (330, 700):
        m.box((0, 0, z), (292, 292, 18), r=2.0, mat=0, faces="xXyYZz", var=0.5)
    for k in range(4):
        side = Mesh()
        for zc in (170, 460):
            side.box((0, 135.0, zc), (38, 4, 92), r=1.2, mat=0, faces="Yy", var=0.5); side.box((0, 136.6, zc), (24, 3, 78), r=0, mat=5, faces="Y", var=0.5)
        m.add(side, R=rot_z(90 * k))
    m.box((0, 0, 800), (250, 250, 180), r=0, mat=1, faces="xXyYZ", var=0.6)
    for k in range(4):
        side = Mesh()
        f = Mesh(); f.revolve(fillet([(0, 0), (66, 0), (66, 4.0), (0, 4.0)], 0.8, 1), seg=24, closed=True, mat=3, crease=50); f.xform(R=rot_x(-90)); side.add(f, t=(0, 125, 800))
        rg = Mesh(); rg.revolve(fillet(rect(66, 0, 76, 7), 1.2, 1), seg=24, closed=True, mat=0, crease=50); rg.xform(R=rot_x(-90)); side.add(rg, t=(0, 125, 800))
        for h in range(12):
            a = math.radians(30 * h); big = h % 3 == 0
            tk = Mesh(); tk.box((0, 0, 0), (3.2 if big else 2.0, 1.2, 11.0 if big else 6.0), r=0, mat=4, faces="Yy", var=0.5); tk.xform(R=rot_y(-30 * h)); side.add(tk, t=(math.sin(a) * 56, 129.6, 800 + math.cos(a) * 56))
        mh = Mesh(); mh.box((0, 0, 20), (4.0, 1.4, 44), r=0, mat=4, faces="Yy", var=0.5); mh.xform(R=rot_y(-120)); side.add(mh, t=(0, 130.4, 800))
        hh = Mesh(); hh.box((0, 0, 14), (3.2, 1.4, 30), r=0, mat=4, faces="Yy", var=0.5); hh.xform(R=rot_y(20)); side.add(hh, t=(0, 131.2, 800))
        m.add(side, R=rot_z(90 * k))
    m.box((0, 0, 905), (280, 280, 16), r=2.0, mat=0, faces="xXyYZz", var=0.5)
    m.box((0, 0, 960), (230, 230, 96), r=0, mat=4, faces="xXyYZ", var=0.2)
    for sx in (-1, 1):
        for sy in (-1, 1): m.box((sx * 106, sy * 106, 960), (34, 34, 104), r=1.4, mat=0, faces="xXyYZz", var=hash01(sx, sy, 8), ao=gao(0.6, 40))
    for k in range(4):
        side = Mesh()
        for sx in (-1, 0, 1): side.box((sx * 50, 123, 960), (10, 8, 100), r=1.0, mat=0, faces="YxXZ", var=0.5) if sx != 0 else None
        m.add(side, R=rot_z(90 * k))
    bl = Mesh(); bl.revolve(fillet([(0, 0), (20, 0), (26, 24), (24, 44), (0, 48)], 2, 1), seg=10, closed=True, mat=4, crease=60); m.add(bl, t=(0, 0, 930))
    m.box((0, 0, 1020), (290, 290, 14), r=2.0, mat=0, faces="xXyYZz", var=0.6)
    rf = Mesh(); rf.revolve([(0, 0), (214, 0), (0, 150)], seg=4, closed=True, mat=2, crease=30); rf.xform(R=rot_z(45)); m.add(rf, t=(0, 0, 1026))
    fb = Mesh(); fb.revolve([(0, -12), (8, -8), (12, 0), (8, 8), (0, 12)], seg=8, closed=True, mat=6, crease=70); m.add(fb, t=(0, 0, 1190))
    sp = Mesh(); sp.cyl((0, 0, 0), 2.2, 22, 6, r=0.4, mat=4); m.add(sp, t=(0, 0, 1176))
    return m

@piece("tower_dome_1200", "arch", ["prop", "landmark", "tower"], ["Stone", "Plaster", "PaintGreen", "Trim", "Iron", "Glass", "Lemon"], coll=[(0, 0, 600, 190, 190, 600)], note="dome tower D 380 x 1200: round shaft with string courses, balcony ring, windowed drum, patina-green ribbed dome, lantern and gilt ball; solid cover")
def p_dome():
    m = Mesh(); ao = gao(0.5, 300)
    base = Mesh(); base.revolve(fillet([(0, 0), (190, 0), (190, 30), (176, 40), (168, 40), (168, 610), (176, 614), (178, 640), (0, 640)], [0, 1, 1, 1, 0.6, 0.6, 1.5, 2, 0], 1), seg=28, closed=True, mat=1, crease=50, ao=ao); m.add(base)
    for z in (180, 360, 540): _flat_ring(m, 168, 176, z, 10, 28, 0, 0.5, 1.2)
    for k in range(5):                                    # slit windows along the shaft, facing out
        for f in range(4):
            a = math.radians(90 * f + 45 * (k % 2)); s_ = Mesh(); s_.box((0, 0, 0), (26, 4, 74), r=1.2, mat=0, faces="Yy", var=0.5); s_.box((0, 1.6, 0), (16, 3, 62), r=0, mat=5, faces="Y", var=0.5)
            s_.xform(R=rot_z(math.degrees(a) - 90)); m.add(s_, t=(math.cos(a) * 168.5, math.sin(a) * 168.5, 120 + k * 0 + (k % 3) * 160 + 40)) if k < 3 else None
    _flat_ring(m, 0, 224, 614, 18, 32, 0, 0.5, 2.0)
    for k in range(24):
        a = math.radians(15 * k); p_ = Mesh(); p_.box((0, 0, 0), (3, 3, 70), r=0, mat=4, faces="xXyYZ", var=0.5); m.add(p_, t=(math.cos(a) * 214, math.sin(a) * 214, 667))
    _flat_ring(m, 205, 224, 702, 6, 32, 0, 0.5, 1.2)
    dr = Mesh(); dr.revolve(fillet([(0, 0), (148, 0), (148, 200), (156, 206), (156, 218), (0, 218)], [0, 0, 0, 1.5, 1.2, 0], 1), seg=24, closed=True, mat=1, crease=50); m.add(dr, t=(0, 0, 640))
    for k in range(8):
        a = math.radians(45 * k + 22.5); w_ = Mesh(); w_.box((0, 0, 0), (46, 5, 100), r=1.4, mat=0, faces="Yy", var=0.5); w_.box((0, 2, 4), (32, 4, 84), r=0, mat=5, faces="Y", var=0.5)
        w_.xform(R=rot_z(math.degrees(a) - 90)); m.add(w_, t=(math.cos(a) * 148.5, math.sin(a) * 148.5, 700))
        pl = Mesh(); pl.box((0, 0, 0), (14, 8, 190), r=1.0, mat=0, faces="Yy", var=0.5); pl.xform(R=rot_z(math.degrees(a) - 90 + 22.5)); m.add(pl, t=(math.cos(a + math.radians(22.5)) * 149, math.sin(a + math.radians(22.5)) * 149, 735))
    _flat_ring(m, 0, 166, 858, 12, 28, 3, 0.4, 1.6)
    dm = Mesh(); dm.revolve([(158, 0), (156, 22), (146, 62), (124, 110), (92, 148), (56, 176), (26, 192), (0, 198)], seg=28, closed=True, mat=2, crease=40); m.add(dm, t=(0, 0, 868))
    for k in range(12):
        a = math.radians(30 * k); rib = Mesh(); pth = [(math.cos(a) * (r_ + 1.4), math.sin(a) * (r_ + 1.4), 868 + z_) for (r_, z_) in ((157, 6), (150, 44), (132, 90), (104, 132), (70, 164), (36, 187), (6, 197))]
        rib.sweep(circle(2.2, 4), pth, up=(0, 0, 1) if False else (-math.sin(a), math.cos(a), 0), mat=3, crease=60); m.add(rib)
    _flat_ring(m, 0, 40, 1062, 8, 14, 3, 0.4, 1.0)
    for k in range(8):
        a = math.radians(45 * k); cc = Mesh(); cc.box((0, 0, 0), (5, 5, 56), r=0.6, mat=3, faces="xXyYZz", var=0.5); m.add(cc, t=(math.cos(a) * 30, math.sin(a) * 30, 1070))
    for k in range(8):
        a = math.radians(45 * k + 22.5); gw = Mesh(); gw.box((0, 0, 0), (20, 1.6, 44), r=0, mat=5, faces="Yy", var=0.5); gw.xform(R=rot_z(math.degrees(a) - 90)); m.add(gw, t=(math.cos(a) * 30, math.sin(a) * 30, 1074))
    lc = Mesh(); lc.revolve([(0, 0), (40, 0), (32, 6), (0, 52)], seg=16, closed=True, mat=2, crease=40); m.add(lc, t=(0, 0, 1118))
    fb = Mesh(); fb.revolve([(0, -13), (9, -9), (13, 0), (9, 9), (0, 13)], seg=10, closed=True, mat=6, crease=70); m.add(fb, t=(0, 0, 1182))
    return m

# ================================================================= lantern night: festival pieces
# Hanging pieces have their origin at the hang point (they extend down, z < 0). Slot 1 is always the paper, so the game can swap its colour per group.
def _tassel(m, z, mat, paper_mat=0):
    m.box((0, 0, z - 2), (2.4, 2.4, 4), r=0.6, mat=mat, faces="xXyYZz")
    for i in range(6):
        a = i * math.pi / 3
        m.box((math.cos(a) * 1.3, math.sin(a) * 1.3, z - 8), (0.7, 0.7, 9), r=0, mat=paper_mat, faces="xXyY", var=hash01(i, 3))

def _paper(m, prof, seg, z, mat=1):
    o = Mesh(); o.revolve(prof, seg=seg, closed=False, mat=mat, crease=65, wear=0.0); m.add(o, t=(0, 0, z))

def lan_round_mesh(r=23.0, h=38.0, detail=True):
    m = Mesh()
    m.box((0, 0, -5), (1.0, 1.0, 10), r=0, mat=0, faces="xXyY")
    n = 12
    prof = [(r * 0.42 + (r * 0.58) * math.sin(math.pi * i / n), h * i / n) for i in range(n + 1)]
    _paper(m, prof, 36, -10 - h)
    for zz, rr in ((-10 - h - 3, r * 0.44), (-12, r * 0.44)):
        c = Mesh(); c.revolve([(0, 0), (rr, 0), (rr + 0.8, 1.5), (rr, 4), (0, 4.6)], seg=24, closed=True, mat=0, crease=55); m.add(c, t=(0, 0, zz))
    if detail: _tassel(m, -13 - h, 0)
    return m

@piece("lan_round", "arch", ["lamp", "life"], ["WoodDark", "PaperAmber"], note="round paper lantern d46, hangs from its origin, 66 long with tassel")
def p_lan_round(): return lan_round_mesh()

@piece("lan_tall", "arch", ["lamp", "life"], ["WoodDark", "PaperOrange"], note="tall ribbed cylinder lantern d30, 80 long")
def p_lan_tall():
    m = Mesh()
    m.box((0, 0, -5), (1.0, 1.0, 10), r=0, mat=0, faces="xXyY")
    _paper(m, smooth_prof([(8, 0), (12.6, 4), (15, 14), (15.4, 27), (15, 40), (12.6, 50), (8, 54)]), 32, -66)
    for zz, rr, hh in ((-70, 10, 5), (-13, 11, 4), (-9, 7, 3)):
        c = Mesh(); c.revolve([(0, 0), (rr, 0), (rr, hh), (0, hh)], seg=20, closed=True, mat=0, crease=55); m.add(c, t=(0, 0, zz))
    for k in range(4):
        a = math.radians(k * 90 + 45)
        m.box((math.cos(a) * 15.2, math.sin(a) * 15.2, -39), (1.0, 1.0, 28), r=0, mat=0, faces="xXyY")
    _tassel(m, -70, 0)
    return m

@piece("lan_box", "arch", ["lamp", "life"], ["WoodDark", "PaperCream"], note="square frame lantern 34 x 34 x 52 with a little hipped roof")
def p_lan_box():
    m = Mesh()
    m.box((0, 0, -5), (1.0, 1.0, 10), r=0, mat=0, faces="xXyY")
    roof = Mesh(); roof.revolve([(0, 9), (5, 7), (16, 2), (26, 0), (26, -2), (0, -2)], seg=4, closed=True, mat=0, crease=40); roof.xform(R=rot_z(45)); m.add(roof, t=(0, 0, -17))
    m.box((0, 0, -37), (27, 27, 34), r=0.6, mat=1, faces="xXyY", var=0.5)
    for sx in (-1, 1):
        for sy in (-1, 1): m.box((sx * 14.2, sy * 14.2, -37), (2.6, 2.6, 36), r=0.4, mat=0, faces="xXyY")
    for zz in (-20, -55):
        for sy in (-1, 1): m.box((0, sy * 14.2, zz), (30, 2.4, 2.4), r=0.4, mat=0, faces="xXyYZz")
        for sx in (-1, 1): m.box((sx * 14.2, 0, zz), (2.4, 28, 2.4), r=0.4, mat=0, faces="xXyYZz")
    for sy in (-1, 1): m.box((0, sy * 13.9, -37), (1.4, 0.8, 34), r=0, mat=0, faces="yY")
    for sx in (-1, 1): m.box((sx * 13.9, 0, -37), (0.8, 1.4, 34), r=0, mat=0, faces="xX")
    m.box((0, 0, -57.5), (31, 31, 3), r=0.8, mat=0, faces="xXyYZz")
    _tassel(m, -59, 0)
    return m

@piece("lan_string", "arch", ["lamp", "life"], ["Iron", "PaperAmber"], note="200 cm sagging cord with six small paper lanterns, ends at z 0 (x -100 / +100)")
def p_lan_string():
    m = Mesh()
    def sag(x): return -16.0 * (1.0 - (x / 100.0) ** 2)
    m.sweep(circle(0.6, 4), [(-100 + 20 * i, 0, sag(-100 + 20 * i)) for i in range(11)], up=(0, 1, 0), mat=0, crease=60)
    for i in range(6):
        x = -82 + i * 33; z = sag(x)
        o = Mesh(); o.revolve([(2.0, 0), (5.6, 3), (6.4, 6.5), (5.6, 10), (2.0, 13)], seg=8, closed=False, mat=1, crease=65, wear=0.0)
        m.add(o, t=(x, 0, z - 15))
        m.box((x, 0, z - 1.5), (3.4, 3.4, 2.4), r=0, mat=0, faces="xXyYz")
    return m

@piece("lan_bracket", "arch", ["wall", "lamp"], ["Iron", "WoodDark"], note="wall bracket for a hanging lantern: hook at y 48, z 0; plate on the wall")
def p_lan_bracket():
    m = Mesh()
    m.box((0, 1.4, -10), (9, 2.8, 36), r=1.0, mat=1, faces="YZzxX", var=0.5)
    m.box((0, 25, 2), (3.0, 48, 3.0), r=0.8, mat=0, faces="xXyYZz")
    m.sweep(circle(1.1, 6), [(0, 3, -24), (0, 12, -20), (0, 24, -10), (0, 36, -3), (0, 42, 1)], up=(1, 0, 0), mat=0, crease=60)
    m.sweep(circle(0.9, 6), [(0, 42, 1), (0, 45, -4), (0, 41, -8), (0, 37, -5), (0, 39, -2)], up=(1, 0, 0), mat=0, crease=60)
    m.box((0, 49, 1), (4.0, 4.0, 5.0), r=1.4, mat=0, faces="xXyYZz")
    return m

@piece("lan_post", "arch", ["prop", "lamp", "life"], ["WoodDark", "Wood", "Iron"], note="festival post 330 high with a crossbar arm towards +Y (hook at y 45, z 300); stands against a wall")
def p_lan_post():
    m = Mesh(); ao = gao(0.6, 60)
    m.box((0, 0, 6), (24, 24, 12), r=2.0, mat=1, faces="xXyYZz", ao=ao)
    m.box((0, 0, 170), (10, 10, 320), r=1.6, mat=0, faces="xXyYZz", ao=ao, var=0.6)
    m.box((0, 22, 304), (7, 54, 7), r=1.2, mat=0, faces="xXyYZz")
    m.sweep(circle(1.4, 6), [(0, 4, 268), (0, 22, 286), (0, 36, 300)], up=(1, 0, 0), mat=2, crease=60)
    cap = Mesh(); cap.revolve([(0, 10), (3, 8), (9, 0), (0, 0)], seg=4, closed=True, mat=1, crease=40); cap.xform(R=rot_z(45)); m.add(cap, t=(0, 0, 330))
    return m

@piece("candles", "arch", ["prop", "lamp", "life"], ["PaintCream", "Flame", "Iron"], note="cluster of floor candles on a tray, 34 x 24 x 26")
def p_candles():
    m = Mesh()
    m.box((0, 0, 1), (34, 22, 2), r=0.8, mat=2, faces="xXyYZ")
    for k, (x, y, h) in enumerate(((-10, -3, 17), (-1, 4, 12), (8, -4, 21), (11, 5, 9), (-5, 6, 7))):
        c = Mesh(); c.revolve([(0, 0), (3.4, 0), (3.4, h - 0.8), (2.6, h), (0, h - 1.0)], seg=8, closed=True, mat=0, crease=60, var=hash01(k, 2)); m.add(c, t=(x, y, 2))
        f = Mesh(); f.revolve([(0, 0), (1.3, 1.2), (1.5, 2.6), (0.7, 4.6), (0, 6.6)], seg=6, closed=True, mat=1, crease=80, wear=0.0); m.add(f, t=(x, y, h + 2.4))
    return m

@piece("banner_fest", "arch", ["wall", "life"], ["WoodDark", "Banner", "EnamelGold"], note="hanging cloth banner 62 x 220 with a moon emblem; origin at the rod, on the wall (y 0..6)")
def p_banner():
    m = Mesh()
    m.box((0, 4, 0), (76, 4, 4), r=1.4, mat=0, faces="xXyYZz")
    for sx in (-1, 1): m.box((sx * 40, 4, 0), (5, 6, 6), r=2.0, mat=0, faces="xXyYZz")
    n = 6
    for i in range(n):
        z0 = -2 - i * 34; yw = 3.6 + 1.4 * math.sin(i * 1.3)
        m.box((0, yw, z0 - 17), (62, 0.8, 34.4), r=0, mat=1, faces="Yy", var=0.5)
    for sx in (-1, 1):
        m.box((sx * 16, 4.0, -214), (26, 0.8, 16), r=0, mat=1, faces="Yy")
    m.box((0, 4, -206), (64, 3, 3), r=1.0, mat=0, faces="xXyYZz")
    disc = Mesh(); disc.revolve([(0, 0), (19, 0), (19, 0.6), (0, 0.6)], seg=20, closed=True, mat=2, crease=40, wear=0.0); disc.xform(R=rot_x(-90))
    m.add(disc, t=(0, 5.4, -70))
    for i in range(3): m.box((0, 5.6, -112 - i * 22), (30 - i * 4, 0.6, 5), r=0, mat=2, faces="Y")
    return m

@piece("crate_cloth", "arch", ["life"], ["EnamelGold", "Banner"], note="cloth thrown over a 100 cm crate: top and two hemmed flaps (origin at the crate's bottom centre); covers no more than the crate does")
def p_crate_cloth():
    m = Mesh()
    m.box((0, 0, 100.7), (101.0, 68.0, 1.4), r=0.5, mat=1, faces="xXyYZ")
    for sx in (-1, 1):
        m.box((sx * 50.9, 0, 81), (0.9, 68.0, 40), r=0, mat=1, faces="xXz", var=0.5)
        m.box((sx * 51.2, 0, 63.5), (1.0, 68.6, 3.0), r=0, mat=0, faces="xXyYZz")
    return m

@piece("crate_seal", "arch", ["life"], ["PaintCream", "EnamelGold"], note="paper festival seal pasted on the +Y and -Y faces of a 100 cm crate, with a short garland")
def p_crate_seal():
    m = Mesh()
    import cover_lib as cl
    for i in range(2):                                              # a nailed board with a bevel and a raised sun: it lies on the braces like a real plate, not like paper across a gap
        f = Mesh(); cl.relief(f, [(0, 34.8), (21.2, 56), (0, 77.2), (-21.2, 56)], 47.6, 2.4, 0, bev=1.2)
        cl.ribbon(f, [(0, 38.4), (17.6, 56), (0, 73.6), (-17.6, 56)], 1.1, 49.95, 0.35, 1, closed=True)
        cl.relief(f, cl.circ(0, 56, 9.6, 36), 49.9, 0.8, 1, bev=0.6)
        for x, z in ((0, 36.9), (0, 75.1), (19.1, 56), (-19.1, 56)): cl.stud(f, x, z, 49.9, 0.9, 0.6, 1, seg=6)
        m.add(f, R=rot_z(180 * i))
    return m

@piece("sky_lantern", "arch", ["life"], ["WoodDark", "PaperAmber"], note="flying sky lantern, far away only")
def p_sky_lantern():
    m = Mesh()
    _paper(m, [(14, 0), (20, 20), (22, 38), (16, 50), (0, 54)], 8, 0)
    m.box((0, 0, 0), (20, 20, 1.5), r=0, mat=0, faces="Zz")
    return m
