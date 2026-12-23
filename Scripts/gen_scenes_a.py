# gen_scenes_a.py - composes the north half of the festival map (side A) and writes Source/Overprint/OPDressScenes_A.inc and OPLanterns_A.inc.
# The composition is written by hand, wall by wall, below; the script only turns it into table lines. Run: python Scripts/gen_scenes_a.py
import os, math
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCN = []   # table lines
LAN = []   # C++ lines of HandA

import json
# lanterns and banners that would cover a window, shutter or sign: key "B|A x y" -> new position along the wall (null = leave it out).
# Made from a dump of the placed facade pieces.
NUDGE = json.load(open(os.path.join(ROOT, "Scripts", "scenes_a_nudge.json")))
def nudged(s, t, u):
    """-> the position to use, or None"""
    x, y = s.xy(u); k = "%s %.2f %.2f" % (t, x, y)
    return NUDGE[k] if k in NUDGE else u
def q(s): return 'TEXT("%s")' % s
def f(v): return ("%.2ff" % v)

class Wall:
    """one wall face: N/S walls have y fixed and u = x, W/E walls x fixed and u = y. face = yaw of the outward normal."""
    def __init__(s, axis, fixed, face):
        s.axis, s.fixed, s.face = axis, fixed, face
        a = math.radians(face); s.n = (round(math.cos(a)), round(math.sin(a)))
    def xy(s, u, out=0.0):
        x, y = (u, s.fixed) if s.axis == "x" else (s.fixed, u)
        return (x + s.n[0] * out, y + s.n[1] * out)
    def nv(s): return "FVector(%d, %d, 0)" % s.n
    # table lines (protected pieces and depth are checked by the game)
    def k(s, piece, u, z, sx=1.0, sy=1.0, sz=1.0, tint="", cls=0, note="", op="K"):
        x, y = s.xy(u)
        SCN.append('{ %s, %s, %s, %s, %s, %s, 0.f, %s, %s, %s, %s, %d, %s },' % (q(op), q(piece), f(x), f(y), f(s.face), f(z), f(sx), f(sy), f(sz), q(tint), cls, q(note or piece)))
    def nat(s, piece, u, z, sc=1.0, sy=None, cls=1):
        x, y = s.xy(u)
        SCN.append('{ TEXT("N"), %s, %s, %s, %s, %s, 0.f, %s, %s, %s, TEXT(""), %d, %s },' % (q(piece), f(x), f(y), f(s.face), f(z), f(sc), f(sc if sy is None else sy), f(sc), cls, q(piece)))
    def course(s, u0, u1, z=300.0):
        u = u0 + 0.5
        while u < u1: s.k("string_course", u, z, cls=1); u += 1.0
    def shutters(s, u, sill, box=True):
        s.k("shutters_open", u, sill + 7, note="shutters over", cls=1)
        if box and sill >= 300: s.nat("FlowerBox", u, sill - 14, 0.9)
    def balcony(s, u, z=336.0, plants=True):
        s.k("balcony_a", u, z, note="balcony over")
        if plants: s.nat("FlowerBox", u, z + 46, 0.9)
    def awning(s, u, sx, tint, z=345.0): s.k("awning_b", u, z, sx, 1.2, 1.0, tint, note="awning over")
    def noren(s, u, z=250.0): s.k("na_noren", u, z, note="shop curtain over", cls=1)
    def mon(s, u, z, sc=1.0): s.k("na_mon", u, z, sc, 1.0, sc, note="crest over", cls=0)
    def bay(s, u, kind, z=0.0, high=True):
        """one of six different bays of a long wall; low parts stay within 15 cm"""
        if kind == 0:     # shuttered window, flower box under an upper one
            s.k("window_a", u, 130 + z, 0.9, 0.8, 0.9, note="bay window over", cls=1); s.k("shutters_closed", u, 137 + z, 0.9, 1.0, 0.9, note="bay shutters over", cls=1)
            if high: s.k("window_c", u, 360 + z, 1.0, 0.8, 1.0, note="bay small window over", cls=1)
        elif kind == 1:   # plank door with a little canopy and a lamp niche
            s.k("door_plank_b", u, z, 0.85, 1.0, 1.0, note="bay door over", cls=1); s.noren(u, 298.0 + z)
        elif kind == 2:   # posters and a tile picture
            s.k("poster_b", u - 0.35, 100 + z, note="bay poster", cls=1); s.k("poster_b", u + 0.35, 135 + z, 0.85, 1.0, 0.85, note="bay poster", cls=1)
            s.k("tile_pic_b", u, 270 + z, 1.6, 1.0, 1.6, note="bay tile", cls=1)
            if high: s.k("shutters_open", u, 330 + z, 0.85, 1.0, 0.85, note="bay open shutters over", cls=1); s.k("window_a", u, 323 + z, 0.85, 0.8, 0.85, note="bay window over", cls=1)
        elif kind == 3:   # drain pipe and ivy
            s.k("drain_pipe", u + 0.5, z, 1.0, 0.55, 1.0, note="bay pipe", cls=1); s.k("vent_grille_a", u - 0.4, 40 + z, note="bay vent", cls=1)
            s.nat("IvyWall", u - 0.3, z, 0.55, 0.35)
        elif kind == 4:   # barred window and a balcony above
            s.k("window_c", u, 170 + z, 1.0, 0.75, 1.0, note="bay barred window over", cls=1); s.k("bars_a", u, 165 + z, 0.8, 1.0, 0.6, note="bay bars over", cls=1)
            if high: s.balcony(u, 336.0 + z)
        else:             # round window high, plaque and a pipe run
            s.k("window_e", u, 300 + z, note="bay round window", cls=1); s.k("plaque_a", u, 150 + z, 1.4, 1.0, 1.4, note="bay plaque", cls=1)
            s.k("pipe_h_a", u, 240 + z, note="bay pipe run", cls=1)
    def rhythm(s, us, kinds, high=True):
        for u, kd in zip(us, kinds): s.bay(u, kd, 0.0, high)
        for i in range(len(us) - 1):
            m = (us[i] + us[i + 1]) * 0.5
            if high:     # upper storey between the bays: alternating lit window, shutters or a flower balcony
                if (i + len(us)) % 3 == 0: s.balcony(m, 420.0)
                elif (i + len(us)) % 3 == 1: s.k("window_a", m, 405.0, 0.9, 0.8, 0.9, note="upper window over", cls=1); s.k("shutters_open", m, 411.0, 0.9, 1.0, 0.9, note="upper shutters over", cls=1); s.nat("FlowerBox", m, 388.0, 0.9)
                else: s.k("window_e", m, 420.0, 1.2, 1.0, 1.2, note="upper round window", cls=1)
    # lantern layer (baked light)
    def bracket(s, u, kind, power=2.4, z=285.0):
        u = nudged(s, "B", u)
        if u is None: return
        x, y = s.xy(u)
        LAN.append("M.Bracket(M.W(%s, %s, %s), %s, %d, %s);" % (f(x), f(y), f(z), s.nv(), kind, f(power)))
    def banner(s, u, z, warm):
        u = nudged(s, "A", u)
        if u is None: return
        x, y = s.xy(u)
        LAN.append("M.Banner(M.W(%s, %s, %s), %s, %s);" % (f(x), f(y), f(z), s.nv(), "true" if warm else "false"))
    def candles(s, u):
        x, y = s.xy(u, 0.18)
        LAN.append("M.Candles(M.W(%s, %s, 0.f), %s);" % (f(x), f(y), f(s.face - 90.0)))

def N(y): return Wall("x", y, 90.0)     # wall on the north side of a street (faces +Y)
def S(y): return Wall("x", y, -90.0)    # wall on the south side (faces -Y)
def Wst(x): return Wall("y", x, 0.0)    # wall on the west side (faces +X)
def Est(x): return Wall("y", x, 180.0)  # wall on the east side (faces -X)

def lan(line): LAN.append(line)
def string(x0, y0, z0, x1, y1, z1, sag, step, seed, nl, power=1.5, radius=6.0):
    lan("M.String(M.W(%s, %s, %s), M.W(%s, %s, %s), %s, %s, %d, %d, %s, %s);" % (f(x0), f(y0), f(z0), f(x1), f(y1), f(z1), f(sag), f(step), seed, nl, f(power), f(radius)))
def item(piece, x, y, z, yaw=0.0, sc=1.0, paper=None, extra=False):
    lan("M.Item(TEXT(\"%s\"), M.W(%s, %s, %s), %s, %s, %s, %s);" % (piece, f(x), f(y), f(z), f(yaw), f(sc), ('FName(TEXT("%s"))' % paper) if paper else "NAME_None", "true" if extra else "false"))
def cord(x0, y0, z0, x1, y1, z1):
    lan("M.L.Cords.Add({ M.W(%s, %s, %s), M.W(%s, %s, %s) });" % (f(x0), f(y0), f(z0), f(x1), f(y1), f(z1)))
def lamp(x, y, z, col, power, radius):
    lan("M.Lamp(M.W(%s, %s, %s), %s, %s, %s);" % (f(x), f(y), f(z), col, f(power), f(radius)))
def comment(t): LAN.append("// " + t); SCN.append("// " + t)

# =====================================================================================================================
# SITE A - "festival square": the Great Lantern over the middle, a festival gate on the Heaven wall, shop row and balconies around
comment("SITE A: the Great Lantern (landmark) with strings radiating to the walls")
# rope from the lantern top to the walls; z is above the floor of the cell of each end (the site floor is 1.2 m below Heaven)
GX, GY = 84.5, 20.0
for i, (ex, ey, ez) in enumerate(((74.06, 15.3, 540), (74.06, 27.6, 560), (82.6, 11.06, 540), (94.94, 13.0, 430), (94.94, 24.6, 560), (89.6, 29.94, 560), (80.2, 29.94, 540))):
    lan("Radiate(M, %s, %s, 930.f, %s, %s, %s, %d);" % (f(GX), f(GY), f(ex), f(ey), f(ez), 300 + i))
item("na_great_lantern", GX, GY, 930.0, 0.0, 1.0, "PaperAmber")
cord(GX, GY, 930.0, GX, GY, 960.0)
lamp(GX, GY, 660.0, "LAmber", 3.2, 13.0)
lamp(GX, GY, 420.0, "LOrange", 1.4, 8.0)
# floor lantern posts in the two corners nobody walks through
comment("Heaven wall (east): the festival gate and its banners")
e = Est(95.0)
e.k("na_fest_gate", 14.5, 0.0, note="festival gate over")
e.bracket(12.3, 0, 2.6); e.bracket(16.9, 0, 2.6)

e.banner(17.9, 470.0, True)
lamp(93.6, 14.5, 260.0, "LAmber", 2.0, 7.0)
comment("east wall below Heaven")
e.k("string_course", 17.5, 300.0, cls=1); e.course(18, 26, 300.0)
e.shutters(18.5, 120, False); e.awning(18.5, 0.75, "teal", 345.0)
e.banner(20.0, 500.0, False)
e.mon(20.55, 600.0, 0.7)
e.balcony(22.5, 336.0)
e.noren(22.5, 268.0) if False else None
e.bracket(20.5, 1); e.bracket(24.2, 2)
e.k("sign_fish", 25.6, 340.0, note="sign", cls=1)
e.candles(17.4); e.candles(21.0); e.candles(25.7)
comment("west wall: shop row (seen by the defenders)")
w = Wst(74.0)
w.course(15, 30)
w.shutters(16.5, 120, False); w.awning(16.5, 0.8, "navy")
w.noren(19.5); w.awning(19.5, 1.0, "teal")
w.shutters(22.5, 120, False); w.balcony(22.5)
w.noren(25.5); w.awning(25.5, 1.0, "navy")
w.k("sign_bread", 18.2, 345.0, note="sign", cls=1)
w.k("sign_key", 24.1, 345.0, note="sign", cls=1)
w.banner(18.0, 500.0, True); w.banner(29.1, 480.0, True)
w.bracket(17.9, 0); w.bracket(21.0, 1); w.bracket(24.0, 0); w.bracket(28.0, 2)
w.k("poster_b", 27.6, 120.0, note="poster", cls=1)
w.candles(15.4); w.candles(21.0); w.candles(29.4)
comment("south wall: balconies and awnings, the long side of the square")
s = S(30.0)
s.course(78, 95)
s.balcony(80.5, 336.0); s.awning(85.5, 1.0, "teal"); s.shutters(85.5, 120, False)
s.noren(88.5); s.awning(88.5, 1.1, "navy"); s.balcony(92.5, 336.0)
s.k("sign_scissors", 87.0, 345.0, note="sign", cls=1)
s.banner(82.6, 500.0, False); s.mon(87.0, 540.0, 1.35); s.banner(90.4, 500.0, True); 
s.balcony(83.5, 420.0, False) if False else None
s.bracket(79.3, 0); s.bracket(83.2, 1); s.bracket(90.3, 0); s.bracket(94.0, 2)
s.k("window_e", 82.9, 330.0, note="round window", cls=1)
s.nat("BougainWall", 94.6, 0.0, 0.8, 0.5); s.nat("BougainWall", 94.6, 150.0, 0.8, 0.5)
s.candles(79.0); s.candles(86.9); s.candles(94.3)
comment("north wall: banners and crests each side of the garden entrance")
n = N(11.0)
n.course(74, 77); n.course(81, 85)
n.banner(75.0, 520.0, True); n.mon(83.0, 440.0, 0.75); n.banner(84.4, 500.0, True)
n.bracket(75.8, 2); n.bracket(82.0, 0); n.bracket(84.6, 1)
n.k("window_e", 82.9, 330.0, note="round window", cls=1)
n.candles(74.6); n.candles(84.4)
comment("north wall of Heaven")
h = N(11.0)
h.mon(88.0, 440.0, 1.0); h.banner(91.0, 420.0, True)
h.shutters(86.5, 120, False); h.shutters(92.5, 120, False)
h.noren(89.5); h.awning(89.5, 0.9, "teal", 325.0)
h.bracket(85.6, 1, 2.0, 270.0); h.bracket(94.0, 0, 2.0, 270.0)
h.candles(85.4); h.candles(94.6); h.candles(88.2); h.candles(91.4)
lamp(89.5, 14.5, 260.0, "LAmber", 1.4, 6.5)
Est(95.0).candles(11.6)
# the front of Heaven: the two retaining faces get crests, candles along the foot and a warm light each (nothing above the deck)
hf, hw = N(17.0), Est(85.0)
for u in (86.4, 88.6): hf.mon(u, 62.0, 0.8)
for u in (12.6, 15.4): hw.mon(u, 62.0, 0.8)
hf.candles(85.5); hf.candles(87.5); hf.candles(89.4); hw.candles(11.6); hw.candles(14.0); hw.candles(16.5)
lamp(87.5, 17.9, 110.0, "LAmber", 1.7, 5.0); lamp(84.1, 14.0, 110.0, "LAmber", 1.7, 5.0); lamp(84.1, 17.4, 140.0, "LCream", 1.0, 4.5)

# =====================================================================================================================
# A SHORT - "umbrella passage": paper parasols over the ramp, lanterns alternating, crests
comment("A SHORT: parasols over the ramp")
PAPERS = ("PaperAmber", "PaperOrange", "PaperCream", "PaperOrange")
for i, y in enumerate((31.8, 33.9, 36.0, 38.1, 40.2)):
    off = (-0.55, 0.65, 0.0, -0.7, 0.55)[i]; z = (455, 500, 470, 505, 465)[i]
    cord(74.02, y, z + 8, 77.98, y, z + 8)
    item("na_parasol", 76.0 + off, y, z + 4, i * 37.0, 1.0, PAPERS[i % 4])
    item("na_parasol", 76.0 - off * 1.4 - 0.2, y + 0.55, z - 20 + (i % 2) * 36, i * 53.0, 0.72, PAPERS[(i + 2) % 4], True)
    lamp(76.0 + off, y, z - 75, "LOrange" if i % 2 else "LAmber", 1.0, 4.6)
wl, el = Wst(74.0), Est(78.0)
for i, y in enumerate((32.5, 35.2, 37.9, 40.4)):
    (wl if i % 2 == 0 else el).bracket(y, i, 2.0, 285.0)
for i, y in enumerate((31.5, 34.0, 36.5, 39.0)):
    (el if i % 2 == 0 else wl).banner(y, 440.0, i % 3 != 1)
el.mon(33.0, 440.0, 0.7)
wl.k("sign_key", 31.4, 345.0, note="sign", cls=1); el.k("sign_fish", 40.6, 345.0, note="sign", cls=1)

wl.rhythm((32.2, 35.4, 38.6), (0, 2, 1))
el.rhythm((31.6, 34.6, 37.8, 40.6), (3, 4, 0, 5))

# =====================================================================================================================
# ZAULEK - "tailors' lane": bolts of cloth hung high across the lane, shop signs, curtains in the doorways
comment("ZAULEK: cloths across the tailors' lane")
CL = (None, "BannerWarm", "FabricSand")
i = 0
for x, z, pat in ((39.2, 455, (0, 2)), (43.6, 470, (1,)), (47.8, 450, (2, 0, 1)), (52.2, 480, (1, 2)), (56.8, 455, (0, 1, 0)), (61.2, 468, (2, 0)), (64.8, 450, (1,))):
    fz = z
    cord(x, 41.02, fz + 4, x, 45.98, fz + 4)
    span = {1: (43.5,), 2: (42.3, 44.4), 3: (41.9, 43.5, 45.1)}[len(pat)]
    for j, p in enumerate(pat):
        item("na_drape", x, span[j], fz - 0, 90.0, 0.92 if len(pat) == 3 else 1.0, CL[p])
    i += 1
nz, sz = N(41.0), S(46.0)
for u, kd in ((38.0, 0), (45.8, 1), (54.5, 0), (63.0, 2)): nz.bracket(u, kd, 2.3)
for u, kd in ((42.2, 2), (50.0, 0), (60.8, 1), (66.0, 0)): sz.bracket(u, kd, 2.3)
nz.shutters(41.5, 120, False); nz.awning(41.5, 0.8, "navy", 325.0); nz.shutters(49.5, 120, False); nz.noren(52.5); nz.awning(52.5, 0.9, "teal", 325.0); nz.shutters(61.5, 120, False)
nz.k("sign_scissors", 51.0, 345.0, note="sign", cls=1); nz.k("sign_scissors", 60.0, 345.0, note="sign", cls=1)
nz.mon(46.8, 330.0, 0.8); nz.banner(44.3, 470.0, True); nz.banner(55.3, 470.0, False); nz.banner(64.0, 470.0, True)
nz.k("poster_b", 43.3, 110.0, note="poster", cls=1); nz.k("poster_b", 55.6, 90.0, note="poster", cls=1)
nz.k("window_e", 38.6, 300.0, note="round window", cls=1); nz.k("window_e", 62.9, 300.0, note="round window", cls=1)
nz.course(40, 66, 318.0)
sz.shutters(41.5, 120, False); sz.noren(44.5); sz.awning(44.5, 1.0, "teal", 325.0); sz.shutters(47.5, 120, False); sz.shutters(56.5, 120, False); sz.noren(59.5); sz.awning(59.5, 1.0, "navy", 325.0)
sz.k("sign_scissors", 45.9, 345.0, note="sign", cls=1); sz.k("sign_key", 58.0, 345.0, note="sign", cls=1)
sz.mon(39.0, 330.0, 0.8); sz.banner(46.3, 480.0, False); sz.banner(61.6, 480.0, True); sz.banner(66.0, 450.0, False)
sz.course(37, 49, 318.0); sz.course(55, 67, 318.0)
nz.candles(40.2); nz.candles(53.8); sz.candles(48.8); sz.candles(62.5)

# =====================================================================================================================
# ATTACK SPAWN - "boathouse yard": rowing boats hung high, oars and nets on the walls, warm doorways
comment("SPAWN: the boathouse yard")
bw, bn, bs, be = Wst(2.0), N(40.0), S(60.0), Est(18.0)
bw.k("na_boat", 45.0, 360.0, note="boat"); bw.k("na_boat", 55.3, 380.0, note="boat")
bw.k("na_oars", 50.1, 430.0, note="oars over"); bw.mon(50.1, 560.0, 1.2)
bw.k("na_net", 42.2, 290.0, note="net", cls=1); bw.k("na_net", 58.0, 300.0, note="net", cls=1)
bw.banner(47.6, 520.0, True); bw.banner(52.6, 520.0, False)
for u, kd in ((41.0, 0), (47.8, 1), (52.4, 0), (59.0, 2)): bw.bracket(u, kd, 2.6)
bn.k("na_boat", 7.0, 380.0, note="boat"); bn.k("na_oars", 11.0, 420.0, note="oars over"); bn.k("na_net", 14.6, 420.0, 0.9, 1.0, 1.0, note="net", cls=1)
bn.banner(3.6, 500.0, False); bn.banner(16.8, 480.0, True)
for u, kd in ((4.6, 2), (9.6, 0), (13.0, 1), (16.8, 0)): bn.bracket(u, kd, 2.4)
bs.k("na_boat", 12.6, 370.0, note="boat"); bs.k("na_net", 6.0, 410.0, note="net", cls=1); bs.k("na_oars", 17.0, 400.0, note="oars over")
bs.banner(9.2, 500.0, True); bs.banner(3.5, 480.0, False)
for u, kd in ((3.8, 0), (9.0, 1), (15.6, 0)): bs.bracket(u, kd, 2.4)
be.k("na_net", 45.4, 330.0, note="net", cls=1); be.k("na_oars", 56.3, 420.0, note="oars over")
be.bracket(44.4, 0, 2.4); be.bracket(46.2, 1, 2.0); be.bracket(53.8, 1, 2.0); be.bracket(56.2, 0, 2.4)
be.banner(42.3, 480.0, True); be.banner(57.6, 480.0, False)
for w_, u in ((bw, 43.6), (bw, 56.6), (bn, 8.4), (bn, 15.4), (bs, 7.5), (bs, 14.0), (be, 45.6)): w_.candles(u)
string(2.05, 43.0, 520.0, 17.95, 45.6, 500.0, 90.0, 185.0, 401, 3, 1.5, 6.5)
string(2.05, 56.6, 500.0, 17.95, 54.4, 520.0, 90.0, 185.0, 402, 3, 1.5, 6.5)
string(2.05, 49.0, 560.0, 8.0, 40.05, 520.0, 60.0, 190.0, 403, 2, 1.3, 6.0)

# =====================================================================================================================
# ZJAZD - the way down from the yard to mid: lanterns in a rhythm, crests over the wall
comment("ZJAZD")
zn, zs = N(47.0), S(53.0)
for i, x in enumerate((20.0, 23.6, 27.2, 30.3)):
    string(x, 47.05, 470.0, x + 0.6, 52.95, 450.0, 55.0, 170.0, 420 + i, 2, 1.4, 6.0)
for i, x in enumerate((21.8, 25.4, 29.0)):
    (zn if i % 2 == 0 else zs).bracket(x, i, 2.2)
    (zs if i % 2 == 0 else zn).banner(x, 500.0, i % 2 == 0)
    (zn if i % 2 else zs).mon(x + 1.6, 520.0, 0.8) if i == 1 else None
zn.rhythm((19.6, 22.8, 26.0, 29.4), (1, 0, 2, 4))
zs.rhythm((20.6, 23.9, 27.2, 30.2), (0, 3, 1, 2))

# =====================================================================================================================
# PASAZ A - "fishmongers' passage": nets, fish signs, curtains
comment("PASAZ A")
pw, pe = Wst(18.0), Est(23.0)
pw.noren(32.5); pw.awning(32.5, 0.9, "teal", 325.0); pw.shutters(29.5, 120, False); pw.shutters(36.5, 120, False)
pw.k("na_net", 34.6, 360.0, note="net", cls=1); pw.k("poster_b", 39.2, 110.0, note="poster", cls=1)
pw.k("sign_fish", 30.8, 345.0, note="sign", cls=1); pw.banner(28.6, 470.0, True); pw.banner(38.2, 500.0, False); pw.mon(35.2, 520.0, 0.9)
pe.shutters(29.5, 120, False); pe.awning(29.5, 0.8, "navy", 325.0); pe.k("na_oars", 31.6, 380.0, note="oars over"); pe.k("window_e", 40.6, 330.0, note="round window", cls=1)
pe.shutters(38.5, 120, False); pe.awning(38.5, 0.8, "teal", 325.0); pe.k("sign_fish", 42.2, 345.0, note="sign", cls=1); pe.banner(31.2, 500.0, False); 
pw.course(28, 40, 300.0); pe.course(28, 33, 300.0); pe.course(38, 43, 300.0)
for u, kd in ((30.0, 0), (35.0, 1), (39.6, 0)): pw.bracket(u, kd, 2.3)
for u, kd in ((32.6, 2), (37.4, 0), (42.6, 1)): pe.bracket(u, kd, 2.3)
for i, y in enumerate((31.2, 36.2, 41.4)):
    string(18.05, y, 470.0, 22.95, y + 0.5, 455.0, 45.0, 165.0, 440 + i, 1, 1.3, 5.5)
pw.candles(33.8); pe.candles(36.6); pw.candles(28.6)

# =====================================================================================================================
# TARG - "night market": curtains, shop signs, balconies, baskets of light (Lane() already strings the air)
comment("TARG")
tn, ts, tw, te = N(14.0), S(28.0), Wst(18.0), Est(35.0)
tn.noren(25.5); tn.noren(32.5); tn.shutters(19.5, 120, False); tn.shutters(22.5, 120, False); tn.shutters(29.5, 120, False)
tn.balcony(22.5, 336.0); tn.balcony(29.0, 420.0, False) if False else None
tn.k("sign_bread", 27.0, 345.0, note="sign", cls=1); tn.k("sign_fish", 20.8, 345.0, note="sign", cls=1); tn.k("sign_key", 34.2, 345.0, note="sign", cls=1)
tn.mon(27.6, 520.0, 1.0); 
ts.noren(28.5); ts.shutters(25.5, 120, False); ts.shutters(31.5, 120, False); ts.balcony(25.5, 336.0); ts.balcony(32.8, 336.0) if False else None
ts.k("sign_scissors", 27.0, 345.0, note="sign", cls=1); ts.k("sign_fish", 33.0, 345.0, note="sign", cls=1); ts.mon(31.2, 520.0, 1.0); ts.banner(23.2, 480.0, True); ts.banner(34.4, 480.0, False)
ts.k("na_oars", 34.6, 420.0, note="oars over")
tw.noren(18.5); tw.shutters(15.5, 120, False); tw.shutters(21.5, 120, False); tw.shutters(25.5, 120, False); tw.balcony(21.5, 336.0); tw.balcony(15.5, 336.0)
tw.k("sign_bread", 17.0, 345.0, note="sign", cls=1); tw.mon(23.6, 520.0, 1.0); tw.banner(17.0, 500.0, True); tw.banner(20.0, 500.0, False)
te.shutters(26.5, 120, False); te.banner(25.4, 500.0, True)
tn.course(18, 35, 318.0); ts.course(24, 35, 318.0); tw.course(19, 24, 318.0)
for u, kd in ((21.0, 0), (27.6, 1), (34.2, 0)): tn.bracket(u, kd, 2.2)
for u, kd in ((24.4, 2), (33.6, 0)): ts.bracket(u, kd, 2.2)
tn.candles(23.8); tn.candles(33.8); ts.candles(26.8); tw.candles(23.0)

# =====================================================================================================================
# A LONG - "lamp-makers' street": curtains, signs and balconies; the air already carries Lane() strings
comment("A LONG")
ln, ls = N(19.0), S(25.0)
ln.course(36, 52, 318.0); ls.course(36, 52, 318.0)
ln.shutters(43.5, 120, False); ln.shutters(43.5, 420, True)
ln.k("sign_key", 37.5, 345.0, note="sign", cls=1); ln.mon(39.6, 440.0, 1.0); ln.banner(41.4, 520.0, True); ln.banner(50.2, 440.0, False)
ln.bay(46.4, 2, 0.0, True); ln.bay(49.2, 0, 0.0, True)
ls.shutters(37.5, 120, False); ls.noren(40.5); ls.noren(46.5); ls.shutters(43.5, 120, False); ls.shutters(50.5, 120, False)
ls.balcony(43.5, 336.0); ls.k("sign_bread", 38.9, 345.0, note="sign", cls=1); ls.k("sign_scissors", 48.3, 345.0, note="sign", cls=1); ls.banner(36.2, 480.0, True); ls.banner(45.0, 520.0, False)
for u, kd in ((48.0, 0), (51.2, 1)): ln.bracket(u, kd, 2.3)
for u, kd in ((45.0, 2), (49.0, 0)): ls.bracket(u, kd, 2.3)
ln.candles(46.6); ls.candles(42.0); ls.candles(51.4)

# =====================================================================================================================
# TUNNEL A - warm lantern gates climbing to the site
comment("TUNNEL A")
tnn, tss = N(11.0), S(15.0)
for i, x in enumerate((65.3, 69.6, 73.2)):
    string(x, 11.05, 420.0, x, 14.95, 420.0, 40.0, 150.0, 460 + i, 1, 1.5, 5.5)
tss.bracket(64.4, 0, 2.2); tnn.bracket(72.4, 1, 2.2); tss.bracket(68.4, 2, 2.0)
tss.banner(66.0, 440.0, True); tss.banner(70.8, 440.0, False); tss.mon(72.6, 330.0, 0.8); 
tss.k("poster_b", 67.0, 110.0, note="poster", cls=1)

# =====================================================================================================================
# GARDEN - flowers and ivy on the low walls, lanterns over the path
comment("OGROD")
gn, gs, gw = N(4.0), S(10.0), Wst(54.0)
for u in (56.0, 61.2, 66.6, 72.2):
    gn.nat("BougainWall", u, 0.0, 0.75, 0.5); gn.nat("BougainWall", u, 150.0, 0.7, 0.45)
for u in (58.6, 63.8, 69.4): gn.nat("IvyWall", u, 0.0, 0.8, 0.4)
gs.nat("IvyWall", 60.5, 0.0, 0.8, 0.4); gs.nat("BougainWall", 72.4, 0.0, 0.7, 0.5)
gw.nat("IvyWall", 6.0, 0.0, 0.9, 0.5)
for i, x in enumerate((57.5, 62.5, 69.0, 75.5)):
    if x < 63: string(x, 4.05, 390.0, x + 0.6, 9.95, 380.0, 50.0, 170.0, 480 + i, 2, 1.3, 6.0)
    else: string(x, 4.05, 390.0, x + 0.4, 9.9, 380.0, 50.0, 170.0, 480 + i, 2, 1.3, 6.0)
gn.bracket(59.8, 0, 2.0); gn.bracket(65.0, 1, 2.0); gn.bracket(71.0, 0, 2.0); gs.bracket(58.0, 2, 2.0)
gn.candles(55.2); gn.candles(70.4)

# =====================================================================================================================
# PODWORZE A and BRAMA A - "flower yard": green walls, a few warm lamps
comment("PODWORZE A")
yw, ye = Wst(100.0), Est(105.0)
for u in (29.5, 34.0, 38.6): yw.nat("BougainWall", u, 0.0, 0.7, 0.45); yw.nat("BougainWall", u, 140.0, 0.6, 0.4)
for u in (31.6, 36.2, 41.6): ye.nat("IvyWall", u, 0.0, 0.8, 0.4)
ye.nat("BougainWall", 29.0, 0.0, 0.7, 0.45)
yw.mon(31.8, 300.0, 0.8)
yw.bay(31.8, 2, 0.0, False); yw.bay(36.4, 0, 0.0, False); yw.bay(41.0, 1, 0.0, False)
ye.bay(29.8, 1, 0.0, False); ye.bay(34.0, 4, 0.0, False); ye.bay(38.8, 0, 0.0, False); ye.bay(43.2, 5, 0.0, False)
yw.course(27, 45, 300.0); ye.course(27, 45, 300.0)
for u, kd in ((28.6, 0), (33.0, 1), (37.8, 0), (43.4, 2)): yw.bracket(u, kd, 2.3, 270.0)
for u, kd in ((30.8, 2), (35.6, 0), (40.6, 1)): ye.bracket(u, kd, 2.3, 270.0)
for i, y in enumerate((30.0, 35.0, 40.0)):
    string(100.05, y, 370.0, 104.95, y + 0.8, 370.0, 35.0, 165.0, 500 + i, 1, 1.3, 5.5)
bk_n, bk_s = N(26.0), S(30.0)
bk_n.bracket(98.2, 1, 2.0, 270.0); bk_s.bracket(96.6, 0, 2.0, 270.0)
yw.candles(32.6); ye.candles(38.0)

# =====================================================================================================================
# KANTOR (money changer's room) and PIWNICA (cellar)
comment("KANTOR and PIWNICA")
kn, kw, ke = N(12.0), Wst(36.0), Est(45.0)
kn.noren(40.5); kn.k("sign_key", 39.0, 345.0, note="sign", cls=1); kn.mon(42.0, 340.0, 0.9); kn.banner(38.8, 520.0, True); kn.banner(42.2, 520.0, False)
ke.banner(16.0, 440.0, True); ke.k("poster_b", 15.0, 110.0, note="poster", cls=1)
for wl_, u, kd in ((kn, 37.0, 0), (kn, 44.2, 1), (ke, 17.0, 0), (kw, 12.6, 2)): wl_.bracket(u, kd, 2.2)
# the long bare east wall of the room: a shuttered window, a round window over the banner, a plank door, one more lamp
ke.bay(13.5, 0, 0.0, True); ke.k("window_e", 16.0, 620.0, 1.2, 1.0, 1.2, note="kantor high round window", cls=1)
ke.bay(17.3, 1, 0.0, False); ke.bracket(14.8, 1, 2.4)
lamp(43.6, 15.0, 300.0, "LAmber", 1.6, 6.0)
kn.candles(36.6); ke.candles(12.6)
pws, pn = Wst(24.0), N(33.0)
pws.bracket(33.8, 0, 1.8); pws.bracket(37.6, 2, 1.8); pws.candles(35.4)
S(40.0).bracket(27.6, 1, 1.8); S(40.0).k("sign_bread", 31.6, 345.0, note="sign", cls=1)

# =====================================================================================================================
def write():
    # lines the game would skip anyway (they overlap a window, door or sign): not written
    drop = set(open(os.path.join(ROOT, "Scripts", "scenes_a_drop.txt")).read().split("\n"))
    SCN[:] = [l for l in SCN if l not in drop]
    head = ["// Scene lines of the north half of the map (cell y < 50) and the attack base. Same format as OPDressScenes.inc; included inside its table.",
            "// GENERATED by Scripts/gen_scenes_a.py (the composition is written by hand there, wall by wall) - edit the script, then run it."]
    open(os.path.join(ROOT, "Source", "Overprint", "OPDressScenes_A.inc"), "w", encoding="utf-8", newline="\n").write("\n".join(head + ["\t" + l for l in SCN]) + "\n")
    cpp = ["// Hand-made lantern layout of the north half of the map (cell y < 50) and the attack base. Included by OPLanterns.cpp after FMaker.",
           "// GENERATED by Scripts/gen_scenes_a.py - edit the script, then run it. InHandA: cells composed by hand (the general rules skip them).",
           "bool InHandA(float X, float Y)",
           "{",
           "\tstruct FR { float X0, Y0, X1, Y1; };",
           "\tstatic const FR R[] = { {74,11,95,30}, {74,30,78,41}, {36,41,68,46}, {2,40,18,60}, {18,47,31,53}, {18,28,23,44}, {18,14,35,28}, {35,19,52,25}, {63,11,74,15}, {54,4,80,11},",
           "\t\t{95,26,100,30}, {100,26,105,45}, {35,12,45,19}, {24,32,34,40} };",
           "\tfor (const FR& A : R) if (X >= A.X0 && X < A.X1 && Y >= A.Y0 && Y < A.Y1) return true;",
           "\treturn false;",
           "}",
           "// rope from the top of the great lantern to a wall anchor, with a few small lanterns on the way",
           "void Radiate(FMaker& M, float X0, float Y0, float Z0, float X1, float Y1, float Z1, uint32 Seed)",
           "{",
           "\tconst FVector A = M.W(X0, Y0, Z0), B = M.W(X1, Y1, Z1); const int32 NSeg = 10; const float Sag = 70.f;",
           "\tauto At = [&](float T) { return A + (B - A) * T - FVector(0, 0, Sag * 4.f * T * (1.f - T)); };",
           "\tfor (int32 i = 0; i < NSeg; ++i) M.L.Cords.Add({ At((float)i / NSeg), At((float)(i + 1) / NSeg) });",
           "\tconst float Len = FVector::Dist(A, B); const int32 N = FMath::Max(2, FMath::FloorToInt(Len / 260.f));",
           "\tfor (int32 i = 1; i <= N; ++i)",
           "\t{",
           "\t\tconst float T = 0.16f + 0.80f * (i - 0.5f) / N, S = T * NSeg; const int32 I0 = FMath::Min((int32)S, NSeg - 1);",
           "\t\tM.Hang(FMath::Lerp(At((float)I0 / NSeg), At((float)(I0 + 1) / NSeg), S - I0), (Hs(Seed, i) % 4 == 3) ? 1 : 0, 0.8f, (float)(Hs(Seed, i) % 360));",
           "\t}",
           "\tM.Lamp(At(0.6f) - FVector(0, 0, 60.f), LAmber, 1.0f, 5.5f);",
           "}",
           "void HandA(FMaker& M)",
           "{"]
    open(os.path.join(ROOT, "Source", "Overprint", "OPLanterns_A.inc"), "w", encoding="utf-8", newline="\n").write("\n".join(cpp + ["\t" + l for l in LAN] + ["}"]) + "\n")
    print("scene lines", sum(1 for l in SCN if l.startswith("{")), "lantern lines", len(LAN))
write()
