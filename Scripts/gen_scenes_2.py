# gen_scenes_2.py - scenes and lanterns of layout 2: the four new places (composed by hand below) and the walls that became longer (filled by rule).
# Writes Source/Overprint/OPDressScenes_2.inc and OPLanterns_2.inc. All coordinates here are PRESENT cells (the older tables are in layout 1 cells).
# Run after map_layout.py: python Scripts/gen_scenes_2.py
import os, re, glob, math
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# the wall helpers (Wall, bays, strings...) are shared with side A
src = open(os.path.join(ROOT, "Scripts", "gen_scenes_a.py"), encoding="utf-8").read()
exec(src[:src.index("# =====")])
NUDGE.clear()
import map_layout as L
D = L.design; m = L.layout()

# =====================================================================================================================
# SCHODKI - "lantern steps": the way of small shrines between the alley and the courtyard
comment("SCHODKI: shrines, crests and rows of lanterns over two turns")
a, b = Wst(66.0), Est(70.0)                       # upper lane, y 26..32
a.course(26, 32); b.course(26, 38)
a.k("wa_shrine", 28.6, 112.0, note="arch3", cls=1); a.bracket(27.0, 0, 2.3); a.bracket(30.6, 1, 2.3); a.banner(29.8, 480.0, True)
b.bay(27.6, 0); b.bay(30.8, 4); b.mon(33.6, 430.0, 0.9); b.bay(35.6, 1); b.bracket(29.2, 2, 2.3); b.bracket(34.2, 0, 2.3); b.candles(33.4)
n, s = N(32.0), S(38.0)                           # the small square, x 59..69, y 32..37
n.course(59, 66); s.course(63, 70)
n.shutters(60.6, 120, False); n.awning(60.6, 0.8, "navy", 325.0); n.k("wa_shrine", 62.6, 112.0, note="arch3", cls=1); n.balcony(64.4); n.bracket(61.8, 0, 2.3); n.bracket(65.4, 1, 2.0); n.candles(63.6)
s.noren(64.6); s.awning(64.6, 0.9, "teal", 325.0); s.k("dt_drying", 67.6, 352.0, note="lanterns drying", cls=1); s.k("dt_notice", 67.6, 118.0, note="notice board", cls=1); s.bracket(66.0, 0, 2.3); s.bracket(69.3, 2, 2.0); s.candles(66.4)
w, e = Wst(59.0), Est(63.0)                       # lower lane, y 32..48
w.course(32, 48); e.course(38, 48)
w.rhythm((34.6, 38.6, 41.0), (4, 2, 0)); w.k("mu_moon", 43.7, 95.0, 0.95, 1.0, 0.95, note="mural over");
e.rhythm((39.8, 46.9), (1, 0)); e.k("mu_teapot", 43.4, 100.0, 0.95, 1.0, 0.95, note="mural over"); e.k("window_e", 43.4, 420.0, 1.2, 1.0, 1.2, note="upper round window", cls=1)
w.bracket(36.4, 1, 2.2); w.bracket(46.7, 0, 2.2); e.bracket(41.2, 2, 2.2); e.bracket(45.5, 1, 2.2); w.candles(40.2); e.candles(45.0)
w.banner(37.4, 470.0, True); e.banner(41.4, 470.0, False) if False else None
for i, y in enumerate((27.4, 30.2)): string(66.05, y, 455.0, 69.95, y + 0.5, 440.0, 40.0, 120.0, 700 + i, 1, 1.4, 5.5)
string(59.05, 33.0, 520.0, 69.95, 36.6, 500.0, 80.0, 150.0, 703, 3, 1.5, 6.5); string(59.05, 36.8, 470.0, 66.0, 32.05, 500.0, 60.0, 150.0, 704, 2, 1.4, 6.0)
for i, y in enumerate((39.6, 41.8, 44.0, 46.2)): string(59.05, y, 430.0 + 12 * (i % 2), 62.95, y + 0.4, 440.0, 35.0, 115.0, 706 + i, 1, 1.9, 5.5)

# the two paintings push the lanterns away from the lower half of the ramp: soft light and more candles there instead
lamp(61.0, 46.6, 330.0, "LOrange", 1.7, 6.5); lamp(61.0, 42.6, 330.0, "LAmber", 1.5, 6.0); w.candles(47.2); e.candles(42.0)

# =====================================================================================================================
# PRZESMYK - "dyers' cut": cloth hung across the ramp, laundry above, a lamp at every step of the way down
comment("PRZESMYK: cloth across the ramp")
w, e = Wst(41.0), Est(45.0)
w.course(70, 80); e.course(70, 80)
w.rhythm((71.3, 78.6), (0, 1)); w.k("mu_wave", 74.9, 100.0, 0.95, 1.0, 0.95, note="mural over"); w.k("window_c", 74.9, 400.0, 1.0, 0.8, 1.0, note="bay small window over", cls=1)
e.rhythm((72.2, 75.4, 78.4), (4, 2, 5))
for u, kd in ((72.6, 0), (77.2, 1)): w.bracket(u, kd, 2.3)
for u, kd in ((70.8, 2), (73.8, 0), (77.0, 1)): e.bracket(u, kd, 2.3)
for i, (y, z, p) in enumerate(((71.6, 470, "BannerWarm"), (74.0, 455, "FabricSand"), (76.4, 480, None), (78.6, 460, "BannerWarm"))):
    cord(41.02, y, z + 4, 44.98, y, z + 4)
    item("na_drape", 42.0, y, z, 0.0, 0.92, p); item("na_drape", 44.0, y, z, 0.0, 0.92, (None, "BannerWarm", "FabricSand", None)[i])
    lamp(43.0, y + 1.1, z - 130, "LAmber" if i % 2 else "LOrange", 1.4, 5.0)
for i, y in enumerate((70.9, 73.0, 77.6)): string(41.05, y, 425.0, 44.95, y + 0.2, 435.0, 30.0, 120.0, 708 + 2 * i, 1, 2.0, 6.0)
w.candles(75.6); e.candles(79.2)

# =====================================================================================================================
# WARSZTAT - "the lantern maker's yard": lanterns drying on every wall, one unfinished giant hanging over the yard
comment("WARSZTAT: the lantern maker's yard")
w, s, e = Wst(65.0), S(111.0), Est(77.0)
w.course(105, 111); s.course(65, 77)
w.k("dt_drying", 107.0, 352.0, note="lanterns drying", cls=1); w.k("door_plank_b", 109.4, 0.0, 0.85, note="bay door over", cls=1); w.noren(109.4, 298.0); w.bracket(108.2, 0, 2.4)
s.k("dt_drying", 67.6, 352.0, note="lanterns drying", cls=1); s.k("dt_drying", 71.6, 352.0, note="lanterns drying", cls=1); s.k("wa_ladder", 69.6, 0.0, note="arch3", cls=1); s.k("dt_prices", 67.4, 112.0, note="price board", cls=1)
s.shutters(71.6, 120, False); s.k("na_net", 74.8, 330.0, note="net", cls=1); s.k("dt_notice", 74.8, 118.0, note="notice board", cls=1); s.bracket(66.0, 1, 2.4); s.bracket(73.3, 0, 2.4); s.bracket(76.4, 2, 2.0); s.candles(70.6)
cord(65.05, 107.4, 760.0, 71.0, 107.6, 700.0); cord(76.95, 106.2, 760.0, 71.0, 107.6, 700.0)
item("lan_round", 71.0, 107.6, 700.0, 0.0, 3.0, "PaperAmber"); lamp(71.0, 107.6, 470.0, "LAmber", 2.6, 9.0)
string(65.05, 110.2, 470.0, 76.95, 110.4, 450.0, 60.0, 150.0, 720, 3, 1.4, 6.0)
ln, ls = N(107.0), S(110.0)                       # back lane to the boards, x 77..87
ln.course(77, 88); ls.course(77, 89)
ln.rhythm((78.8, 82.0, 85.4), (3, 0, 2)); ls.rhythm((80.4, 83.6, 86.6), (1, 4, 5))
for u, kd in ((80.4, 0), (87.2, 1)): ln.bracket(u, kd, 2.3)
for u, kd in ((78.6, 2), (82.0, 0), (85.2, 1)): ls.bracket(u, kd, 2.3)
for i, x in enumerate((79.6, 83.0, 86.2)): string(x, 107.05, 430.0, x + 0.3, 109.95, 420.0, 25.0, 95.0, 724 + i, 1, 1.2, 4.5)
ln.candles(83.6)

# =====================================================================================================================
# TARAS - "the bell steps": garden wall in flower, parasols on the landing behind Heaven
comment("TARAS: flowering steps behind Heaven")
w, e, n, s = Wst(121.0), Est(125.0), N(12.0), S(16.0)
w.course(16, 30); e.course(12, 31); n.course(116, 125); s.course(116, 121)
for u in (18.0, 22.4, 26.8): w.nat("BougainWall", u, 0.0, 0.75, 0.45); w.nat("BougainWall", u, 150.0, 0.65, 0.4)
for u in (20.2, 24.6): w.nat("IvyWall", u, 0.0, 0.8, 0.4)
e.rhythm((14.0, 18.4, 22.0, 25.6, 29.0), (0, 4, 2, 0, 5))
n.shutters(118.0, 120, False); n.awning(118.0, 0.8, "teal", 325.0); n.mon(120.4, 420.0, 1.0); n.k("wa_shrine", 122.8, 112.0, note="arch3", cls=1); s.k("na_oars", 118.6, 330.0, note="oars over"); s.k("wa_shrine", 118.6, 112.0, note="arch3", cls=1)
for u, kd in ((19.4, 0), (25.8, 1), (29.4, 2)): w.bracket(u, kd, 2.2)
for u, kd in ((16.2, 1), (20.2, 2), (27.4, 0)): e.bracket(u, kd, 2.2)
n.bracket(116.8, 0, 2.3); n.bracket(121.6, 1, 2.3); s.bracket(120.2, 2, 2.0); n.candles(119.4); s.candles(117.4); e.candles(23.8)
for i, (y, p) in enumerate(((17.6, "PaperCream"), (21.0, "PaperAmber"), (24.4, "PaperOrange"), (27.8, "PaperAmber"))):
    cord(121.02, y, 455.0, 124.98, y, 455.0); item("na_parasol", 123.0 + (0.5 if i % 2 else -0.5), y, 451.0, i * 41.0, 1.0, p); lamp(123.0, y, 375.0, "LAmber" if i % 2 else "LCream", 1.0, 4.6)
string(116.2, 12.05, 440.0, 121.0, 15.95, 430.0, 50.0, 140.0, 740, 2, 1.8, 6.5); string(121.2, 12.05, 450.0, 124.95, 15.6, 440.0, 40.0, 130.0, 741, 2, 1.8, 6.5)
w.mon(20.6, 430.0, 1.0); w.k("window_e", 24.4, 350.0, 1.2, 1.0, 1.2, note="upper round window", cls=1)

def clear(piece, x, y, r, z0=0.0, z1=700.0, note="touches a breakable wall"):
    SCN.append('{ TEXT("R"), TEXT("%s"), %s, %s, 0.f, %s, %s, %s, 1.f, 1.f, TEXT(""), 1, TEXT("%s") },' % (piece, f(x), f(y), f(z0), f(z1), f(r), note))
clear("shutters_half", 46.5, 25.96, 150.0)
for p_ in ("window", "shutters", "bars", "FlowerBox"): clear(p_, 127.0, 45.5, 130.0, 0.0, 300.0, "behind a crate stack"); clear(p_, 85.5, 105.0, 110.0, 0.0, 300.0, "behind a crate stack")
for p_ in ("window", "shutters", "bars", "door", "FlowerBox"): clear(p_, 131.0, 59.0, 330.0, 0.0, 420.0, "clear the gate")

# =====================================================================================================================
# the walls that became longer: whatever stretch of a wall has nothing on it gets a bay
COURSE = {}      # (face, line) -> cells that already have a string course
TAKEN = {}       # (face, line) -> [(u0, u1)] of pieces
HALF = {'awning_b': 1.5, 'string_course': 0, 'shopfront_300': 1.5, 'balcony_a': 1.1, 'balcony_b': 1.1, 'na_fest_gate': 2.2, 'na_boat': 1.8, 'na_net': 1.1, 'na_oars': 1.1, 'dt_drying': 1.2, 'dt_retain': 1.0, 'wa_timber': 1.6, 'IvyWall': 0.9, 'BougainWall': 0.9}
def note_piece(piece, x, y, face, sx):
    face = int(round(face)) % 360; k = (face, round(y if face in (90, 270) else x, 1)); u = x if face in (90, 270) else y
    if piece == 'string_course': COURSE.setdefault(k, set()).add(int(math.floor(u))); return
    if piece.startswith('dt_band') or piece.startswith('dt_tiles'): return
    h = HALF.get(piece, 1.7 if piece.startswith('mu_') else 0.65) * (sx if piece == 'awning_b' else 1.0)
    TAKEN.setdefault(k, []).append((u - h, u + h))
def read_table(text, new):
    for g in re.finditer(r'\{ TEXT\("(K|N)"\), TEXT\("(\w+)"\), (-?[\d.]+)f?, (-?[\d.]+)f?, (-?[\d.]+)f?, (-?[\d.]+)f?, (-?[\d.]+)f?, (-?[\d.]+)f?', text):
        x, y = float(g[3]), float(g[4])
        note_piece(g[2], x if new else D.FX(x), y if new else D.FY(y), float(g[5]), float(g[8]))
for t in ('OPDressScenes.inc', 'OPDressScenes_A.inc', 'OPDressScenes_B.inc', 'OPDressScenes_D.inc'): read_table(open(os.path.join(ROOT, 'Source', 'Overprint', t), encoding='utf-8').read(), False)
read_table('\n'.join(SCN), True)
for t in ('OPLanterns.cpp', 'OPLanterns_A.inc', 'OPLanterns_B.inc'):
    NN = {'PX': 0, 'MX': 180, 'PY': 90, 'MY': 270}
    s_ = open(os.path.join(ROOT, 'Source', 'Overprint', t), encoding='utf-8').read()
    for g in re.finditer(r'M\.(Bracket|Banner)\(M\.W\(([\d.]+)f, ([\d.]+)f, [\d.]+f\), (?:FVector\((-?\d), (-?\d), 0\)|(PX|MX|PY|MY))', s_):
        face = NN[g[6]] if g[6] else int(math.degrees(math.atan2(int(g[5]), int(g[4])))); note_piece('bracket', D.FX(float(g[2])), D.FY(float(g[3])), face, 1.0)
    for g in re.finditer(r'B\.(?:Br|Banner)\(([\d.]+)f, ([\d.]+)f,(?: [\d.]+f,)? B\.(PX|MX|PY|MY)', s_): note_piece('bracket', D.FX(float(g[1])), D.FY(float(g[2])), NN[g[3]], 1.0)
slots = L.make_slots(m)
for sl in slots:
    f0 = int(round(sl['yaw'])) % 360
    if sl['kind'] in ('window', 'door', 'balcony'):
        k = (f0, round(sl['y'] if f0 in (90, 270) else sl['x'], 1)); u = sl['x'] if f0 in (90, 270) else sl['y']; TAKEN.setdefault(k, []).append((u - 0.75, u + 0.75))
comment("walls that became longer")
SKIP = {'baza', 'garaz', 'heaven', 'tunel_a', 'schodki', 'przesmyk', 'warsztat', 'taras'}
STYLE = {   # kinds of bays by part of the town (see Wall.bay); 6 = niche with a pot above, 7 = round window and cable run
    'south': (6, 0, 7, 4, 3, 2), 'north': (0, 2, 4, 1, 3, 5), 'yard': (0, 5, 2)}
SOUTH = {'pasaz_b', 'sklad', 'szewska', 'kolanko', 'rzeznicza', 'arkady', 'kreta', 'sklep', 'magazyn', 'site_b', 'studnia', 'balkon', 'b_short', 'brama_b', 'rynek', 'nisza', 'plac', 'przejazd', 'garaz'}
runs = {}
for y in range(1, L.GH - 1):
    for x in range(1, L.GW - 1):
        if m.ch[y][x] == '#': continue
        for face, (dx, dy) in ((90, (0, -1)), (270, (0, 1)), (0, (-1, 0)), (180, (1, 0))):
            if m.ch[y + dy][x + dx] != '#' or m.cut[y + dy][x + dx] != '0': continue
            line = (y if face == 90 else y + 1) if face in (90, 270) else (x if face == 0 else x + 1); u = x if face in (90, 270) else y
            runs.setdefault((face, float(line)), []).append((u, L.akey(m, x, y), m.bh[y + dy][x + dx], int(m.h[y][x])))
nb = nc = 0; todo = 0.0
for (face, line), cells in sorted(runs.items()):
    cells.sort(); wl = {90: N, 270: S, 0: Wst, 180: Est}[face](line); k = (face, line)
    # string course: repeated cells between two cells that carry one
    have = COURSE.get(k, set()); us = {c[0] for c in cells}
    for (u, ak, bh, fl) in cells:
        if u in have or ak in ('schodki', 'przesmyk', 'warsztat', 'taras') or bh < 5: continue
        lo, hi = any(v in have for v in range(u - 5, u)), any(v in have for v in range(u + 1, u + 6))
        if lo and hi: wl.k("string_course", u + 0.5, 300.0, cls=1); nc += 1
    # empty stretches of one height and one area
    taken = sorted(TAKEN.get(k, []))
    i = 0
    while i < len(cells):
        j = i
        while j + 1 < len(cells) and cells[j + 1][0] == cells[j][0] + 1 and cells[j + 1][1] == cells[i][1] and cells[j + 1][2] == cells[i][2]: j += 1
        u0, u1, ak, bh = cells[i][0], cells[j][0] + 1, cells[i][1], cells[i][2]; i = j + 1
        if ak in SKIP: continue
        at = u0 + 0.25; free = []
        for t0, t1 in taken + [(u1 - 0.25, 999)]:
            if t1 < u0: continue
            if min(t0, u1 - 0.25) - at >= 1.7: free.append((at, min(t0, u1 - 0.25)))
            at = max(at, t1)
            if at >= u1: break
        for f0, f1 in free:
            ln_ = f1 - f0; cnt = max(1, int(ln_ / 3.0)); todo += ln_
            for qi in range(cnt):
                u = f0 + ln_ * (qi + 0.5) / cnt; low = bh < 5
                if low:
                    if (int(u) + int(line)) % 2: wl.nat("BougainWall", u, 0.0, 0.7, 0.45); wl.nat("BougainWall", u, 145.0, 0.6, 0.4)
                    else: wl.bay(u, STYLE['yard'][int(u + line) % 3], 0.0, False)
                    nb += 1; continue
                st = STYLE['south' if ak in SOUTH else 'north']; kd = st[(int(u) * 7 + int(line) * 3 + face // 90) % 6]
                if kd == 1 and ak in ('site_a', 'site_b'): kd = 0
                if kd == 6: wl.k("wall_niche_a", u, 90.0, 1.0, 0.95, 1.0, note="bay niche", cls=1); wl.k("bracket_pot_a", u - 0.45, 345.0, note="bay pot", cls=1); wl.k("window_e", u + 0.4, 350.0, note="bay round window", cls=1)
                elif kd == 7: wl.k("window_e", u, 340.0, note="bay round window", cls=1); wl.k("cable_run_a", u, 270.0, note="bay cable", cls=1); wl.k("tile_pic_b", u, 140.0, 1.4, 1.0, 1.4, note="bay tile", cls=1)
                else: wl.bay(u, kd, 0.0, True)
                nb += 1

head = ["// Scenes of layout 2: Schodki, Przesmyk, Warsztat, Taras and the longer walls. GENERATED by Scripts/gen_scenes_2.py - edit the script, then run it.",
        "// Present cells (MARK_2), not the layout 1 cells of the other tables.", '{ TEXT("MARK_2"), TEXT(""), 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, TEXT(""), 0, TEXT("") },']
open(os.path.join(ROOT, "Source", "Overprint", "OPDressScenes_2.inc"), "w", encoding="utf-8", newline="\n").write("\n".join(["\t" + l if l.startswith('{') else l for l in head] + ["\t" + l for l in SCN]) + "\n")
cpp = ["// Lanterns of the new places of layout 2, in present cells (WN). GENERATED by Scripts/gen_scenes_2.py - edit the script, then run it.", "void Hand2(FMaker& M)", "{"]
open(os.path.join(ROOT, "Source", "Overprint", "OPLanterns_2.inc"), "w", encoding="utf-8", newline="\n").write("\n".join(cpp + ["\t" + re.sub(r"M\.(Bracket|Banner)\(M\.W\(([^()]*)\), (FVector\([^()]*\))", r"M.\1(M.WF(\2, \3), \3", l).replace("M.W(", "M.WN(") for l in LAN] + ["}"]) + "\n")
print("scene lines %d (bays by rule %d on %.0f m of empty wall, string course %d), lantern lines %d" % (sum(1 for l in SCN if l.startswith("{")), nb, todo, nc, len(LAN)))
