# make_break_kit.py - whole shapes of the breakable walls and boxes: SM_bk_k (100 cm box) and SM_bk_w<metres> (25 cm thick, 4 m high walls, along X).
# Run: bash Scripts/kitrun_py.sh Scripts/make_break_kit.py (materials first: make_cover_materials.py). AOPBreakable shows them and cuts the removed 25 cm blocks out in the material.
# One material slot. Vertex colour: R = 1 - wear, G = baked shade, B = (part * 32 + tone) / 255. Parts: 0 painted board, 2 dark timber, 3 iron, 4 sign (UV = -1..1), 5 gold, 7 raw timber.
# Outer planes = the box of the collision (studs and rings stand out 0.6 cm); the layout is the one of M_Breakable.
import os, sys, math
os.environ["KIT_ONLY"] = "__none__"
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
exec(compile(open(os.path.join(HERE, "make_kit.py"), encoding="utf-8").read(), "make_kit.py", "exec"), globals())
from cover_lib import *
BOARD, DARK, IRON, SIGN, GOLD, RAW = 0, 2, 3, 4, 5, 7

def bk_face(f, hu, hv, h, i, posts):
    """one side of a wall or box: x -hu..hu, z 0..hv, the outer plane at y = h"""
    wall = hv > 200; fr = 10.0; n = int(round(hu * 2 / 20.0)); bays = max(1, int(hu * 2 / 200.0 + 0.5)); bw = hu * 2.0 / bays
    for k in range(n):
        x0, x1 = max(-hu + k * 20.0, -hu + fr - 1), min(-hu + (k + 1) * 20.0, hu - fr + 1)
        if x1 - x0 < 3: continue
        slab(f, (x0 + x1) / 2, hv / 2, hv - 2 * fr + 2, x1 - x0 - 0.5, h - 3.0, h - 1.9 + 0.6 * hash01(k, i, int(hu)), BOARD, k * 3 + i, ang=90, ch=0.9, n=5 if wall else 3, crown=0.04)
    if posts:
        for s in (-1, 1): slab(f, 0, hv / 2 + s * (hv / 2 - fr / 2), hu * 2 - 2 * fr + 0.6, fr, h - 3.0, h - 0.2, DARK, 40 + s + i, ch=1.2, n=max(2, int(hu / 50)))
    for b in range(1, bays): slab(f, -hu + b * bw, hv / 2, hv - 2 * fr, fr, h - 3.0, h - 0.35, DARK, 50 + b + i, ang=90, ch=1.2, n=6)
    for z in ((86.0, 330.0) if wall else (hv * 0.2, hv * 0.8)):                                              # iron bands with domed rivets
        w = 10.0 if wall else 7.0
        slab(f, 0, z, hu * 2 - 2 * fr + 0.4, w, h - 3.0, h - 0.1, IRON, 7, ch=0.7, wood=False, n=max(2, int(hu / 50)), var=0.5)
        for k in range(int(hu * 2 / 25)):
            x = -hu + 12.5 + 25 * k
            if abs(x) < hu - fr - 2: stud(f, x, z, h - 0.15, 1.7, 0.75, IRON, seg=7)
    for sx in (-1, 1):                                                                                      # corner plates
        for z, d in ((0.0, 1), (hv, -1)):
            L = 24.0 if wall else 19.0
            relief(f, [(sx * (hu - x), z + d * q) for x, q in fillet([(0.3, 0.3), (L, 0.3), (L * 0.62, L * 0.42), (L * 0.42, L * 0.62), (0.3, L)], [0, 1.5, 3, 3, 1.5], 4)], h - 0.1, 0.5, IRON, bev=0.4)
            for x, q in ((5, 5), (L * 0.68, 4.2), (4.2, L * 0.68)): stud(f, sx * (hu - x), z + d * q, h + 0.35, 1.25, 0.55, IRON, seg=7)
    R = min(46.0, bw * 0.5 - 18.0, hv * 0.27); zc = 151.0 if wall else hv * 0.51                              # festival sign on a round board with a gold rim
    if R > 8 and hu > 30:
        for b in range(bays):
            x = -hu + (b + 0.5) * bw; seg = 56; y = h - 0.75
            c = f.v((x, y, zc), (0, 1, 0), (0, 0), (1.0, 1.0, 0.5, 1.0)); ids = []
            for k in range(seg):
                t = 2 * math.pi * k / seg; cs, sn = math.cos(t), math.sin(t); ids.append(f.v((x + cs * R, y, zc + sn * R), (0, 1, 0), (cs, sn), (1.0, 1.0, 0.5, 1.0)))
            for k in range(seg): f.tri(c, ids[k], ids[(k + 1) % seg], SIGN)
            ribbon(f, circ(x, zc, R * 1.05, seg), R * 0.15, h - 0.9, 1.4, GOLD, closed=True)
            lathe_y(f, [(R * 1.16, -2.0), (R * 1.16, 0.0), (R * 1.10, 0.35), (R * 1.0, 0.35)], x, h - 1.0, zc, seg, DARK, wear=0.6)

def bk_wall(L):
    m = Mesh(); hu, hv, h = L * 50.0, 400.0, 12.5
    m.box((0, 0, hv / 2), (hu * 2 - 6, h * 2 - 6, hv - 6), r=0, mat=RAW, var=0.2)
    for s in (-1, 1): m.box((s * (hu - 5), 0, hv / 2), (10, h * 2, hv), r=1.4, seg=1, mat=DARK, var=0.4 + 0.2 * s, cuts={2: [-120, -40, 40, 120]})
    for s in (-1, 1): m.box((0, 0, hv / 2 + s * (hv / 2 - 5)), (hu * 2 - 19.4, h * 2 - 0.4, 10), r=1.2, seg=1, mat=DARK, var=0.5 + 0.2 * s, faces="yYzZ", cuts={0: [-hu * 0.5, 0, hu * 0.5]})
    for i in range(2):
        f = Mesh(); bk_face(f, hu, hv, h, i, False); m.add(f, R=rot_z(180 * i))
    return m

def bk_box():
    m = Mesh(); m.box((0, 0, 50), (94, 94, 94), r=0, mat=RAW, var=0.2)
    for sx in (-1, 1):
        for sy in (-1, 1): m.box((sx * 44.85, sy * 44.85, 50), (9.7, 9.7, 100), r=1.5, seg=1, mat=DARK, var=hash01(sx, sy), faces="xXyYzZ")
    for i in range(4):
        f = Mesh(); bk_face(f, 50.0, 100.0, 50.0, i, True); m.add(f, R=rot_z(90 * i))
    for k in range(5): timber(m, (-40 + k * 20, 0, 97.6), (19.4, 81.2 - 0.6 * hash01(k, 3), 4.6 - 0.9 * hash01(k, 5)), DARK, 60 + k, r=1.0, faces="xXyYZ", n=2)     # lid boards inside the frame
    for s in (-1, 1): m.box((0, s * 45, 97.5), (80.4, 10, 4.9), r=1.0, mat=DARK, var=0.5, faces="yYZ"); m.box((s * 45, 0, 97.5), (10, 80.4, 4.9), r=1.0, mat=DARK, var=0.6, faces="xXZ")
    return m

def bk_finish(m):
    part = {}
    for (a, b, c), t in zip(m.T, m.M):
        for k in (a, b, c): part[k] = t
    grainy = []
    bake_ao(m, cell=2.0, reach=9.0, low=0.5)
    for i in range(len(m.P)):
        c = m.C[i]; p = part.get(i, 0); m.C[i] = (c[0], c[1], (p * 32 + 2 + int(27 * clamp(c[2]))) / 255.0, 1.0)
        if p in (DARK, RAW) and c[3] > 0.75:                                                               # beams without their own grain: along the longest direction, up on posts, across on rails
            q, nn = m.P[i], m.N[i]; m.UV[i] = ((q[0] + q[1]) * 0.01, q[2] * 0.01)
    m.M = [0] * len(m.M)
    return m

if __name__ == "__main__" and not globals().get("BK_DRY"):
    import unreal
    mat = unreal.load_asset(MAT_PATH + "/M_BreakShell") if "MAT_PATH" in globals() else unreal.load_asset("/Game/Kit/Materials/M_BreakShell")
    for nm, fn in [("k", bk_box)] + [("w%d" % L, (lambda L=L: bk_wall(L))) for L in range(2, 13)]:
        if os.environ.get("BK_ONLY") and nm not in os.environ["BK_ONLY"].split(","): continue
        m = bk_finish(fn()); print("OK: bk_%s tris %s" % (nm, save_static_mesh("/Game/Kit/Meshes", "SM_bk_" + nm, m, [mat], lod_ratios=(1.0, 0.45, 0.18), screens=(1.0, 0.11 if nm == "k" else 0.30, 0.045 if nm == "k" else 0.13))))
