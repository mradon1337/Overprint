"""Overprint big map - the hand design (stage 1b). Imported by map_layout.py, which owns analysis and generated files.

Everything here is explicit: A and B are NOT mirrored.  Axes: x east, y south, one cell = 1 m, heights in cm.
A half (north) : open, long lines, raised site with heaven, wide A long.
B half (south) : close quarters, arcade main entrance, crooked alley, sunken well site with balcony.
"""

# (display name, ascii key)
AREAS = [
    ('Baza', 'baza'), ('Pasaż A', 'pasaz_a'), ('Targ', 'targ'), ('Kantor', 'kantor'), ('Piwnica', 'piwnica'), ('A long', 'a_long'),
    ('Dziedziniec', 'dziedziniec'), ('Tunel A', 'tunel_a'), ('Ogród', 'ogrod'), ('Site A', 'site_a'), ('Heaven', 'heaven'), ('A short', 'a_short'),
    ('Podwórze A', 'podworze_a'), ('Brama A', 'brama_a'), ('Zjazd', 'zjazd'), ('Rynek', 'rynek'), ('Zaułek', 'zaulek'), ('Okno', 'okno'),
    ('Plac', 'plac'), ('Nisza', 'nisza'), ('Przejazd', 'przejazd'), ('Garaż', 'garaz'), ('Pasaż B', 'pasaz_b'), ('Skład', 'sklad'),
    ('Szewska', 'szewska'), ('Kolanko', 'kolanko'), ('Rzeźnicza', 'rzeznicza'), ('Arkady', 'arkady'), ('Kręta', 'kreta'), ('Sklep', 'sklep'),
    ('Magazyn', 'magazyn'), ('Site B', 'site_b'), ('Studnia', 'studnia'), ('Balkon', 'balkon'), ('B short', 'b_short'), ('Podwórze B', 'podworze_b'),
    ('Brama B', 'brama_b'),
    ('Schodki', 'schodki'), ('Przesmyk', 'przesmyk'), ('Warsztat', 'warsztat'), ('Taras', 'taras'),
]
# ---- layout version 2 (24.12.2026): the map grew by about 50 % of area.  Streets and squares were lengthened by inserting columns / rows;
# doors, crates, people and heights keep their size.  build() below is still written in layout 1 coordinates and goes through NX / NY;
# extend() adds the new places in layout 2 coordinates.  (p, n): n new columns (rows) between old p-1 and p; they repeat old column (row) p-1.
import os
STRETCH = os.environ.get('OP_LAYOUT', '2') != '1'     # OP_LAYOUT=1: the old 112 x 100 map, for comparisons only
INS_X = [(24, 2), (40, 3), (48, 2), (57, 3), (68, 4), (82, 4), (89, 3), (103, 1)]
INS_Y = [(17, 1), (26, 3), (35, 3), (50, 2), (54, 2), (61, 3), (68, 1), (81, 4), (95, 1)]   # the last row keeps the height even: code snaps to cells with GH / 2
LAYOUT_VERSION = 2
OLD_GW, OLD_GH = 112, 100
def _n(v, ins, jump):
    return v + (sum(n for (p, n) in ins if v >= p - jump) if STRETCH else 0)
def NX(x): return _n(x, INS_X, 0)           # cell indices and cell edges
def NY(y): return _n(y, INS_Y, 0)
# free positions (dressing, cameras, saved edits): the jump sits in the middle of the repeated cell, so a thing keeps its distance to the nearer wall
def FX(x): return _n(x, INS_X, 0.499)
def FY(y): return _n(y, INS_Y, 0.499)
def size(): return (NX(OLD_GW), NY(OLD_GH))
KEY2ID = {k: i + 1 for i, (_, k) in enumerate(AREAS)}

PROP_CH = {'crate': 'c', 'crate2': 'C', 'barrel': 'c', 'barrels': 'C', 'stall': 'c', 'cart': 'c', 'planter': 'c', 'fountain': 'F', 'well': 'F',
           'tent': 'C'}

LOW_AREAS = {'ogrod', 'podworze_a', 'podworze_b', 'brama_a', 'brama_b', 'nisza'}   # 4 m garden / yard walls

HL, HS, HD, HM, HB = 60, 150, 90, 0, 60


def build(m):
    def P(x0, y0, x1, y1, *a): m.put(NX(x0), NY(y0), NX(x1 + 1) - 1, NY(y1 + 1) - 1, *a)
    def RP(x0, y0, x1, y1, *a): m.ramp(NX(x0), NY(y0), NX(x1 + 1) - 1, NY(y1 + 1) - 1, *a)
    def area(k, x0, y0, x1, y1): m.paint(k, NX(x0), NY(y0), NX(x1 + 1) - 1, NY(y1 + 1) - 1)
    def brk(kind, x0, y0, x1, y1): m.brk(kind, NX(x0), NY(y0), NX(x1 + 1) - 1 if x1 > x0 else NX(x0), NY(y1 + 1) - 1 if y1 > y0 else NY(y0))
    def pt(n, x, y): m.pt(n, NX(x), NY(y))

    def prop(x, y, t, w=1, h=1):
        if STRETCH and (x, y) in DROP: return
        x, y = NX(x), NY(y)
        ch = PROP_CH[t]
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                m.ch[yy][xx] = ch
        m.props.append((x, y, w, h, t))

    # ================================================================ spawns
    P(2, 40, 17, 59, 'T', HL, 0)                      # attack room
    P(95, 45, 108, 54, 'D', HD, 1)                    # defence room "Garaz": short and wide, yards A (north) and B (south) hang off it

    # ================================================================ A HALF (north): open, long
    P(18, 28, 22, 43, '.', HL, 2)                     # stem
    P(18, 14, 34, 27, '.', HL, 2)                     # lobby
    P(35, 19, 59, 24, '.', HL, 3)                     # A long
    P(52, 12, 62, 24, '.', HL, 3)                     # courtyard
    RP(63, 11, 73, 14, 'E', HL, HS, 3)                # tunnel ramp
    P(74, 11, 94, 29, 'A', HS, 4)                     # site A
    P(54, 4, 58, 11, '.', HL, 10); P(59, 4, 62, 9, '.', HL, 10)   # garden
    RP(63, 4, 73, 9, 'E', HL, HS, 10)
    P(74, 4, 80, 9, '.', HS, 10); P(77, 10, 80, 10, '.', HS, 10)
    RP(74, 30, 77, 40, 'N', HM, HS, 12)               # A short
    P(36, 12, 44, 17, '.', HL, 2); P(35, 14, 35, 17, '.', HL, 2)  # side room off the lobby
    P(24, 32, 33, 39, '.', HL, 2)                     # closed room between stem and mid
    # heaven
    P(85, 11, 94, 16, 'A', 270, 4)
    for i, yy in enumerate(range(22, 17, -1)):
        P(90, yy, 93, yy, 'A', 170 + 20 * i, 4)
    P(90, 17, 93, 17, 'A', 270, 4)
    # A yard and link (defence side)
    P(100, 27, 104, 44, '.', HD, 9)                   # yard A (open, 5 wide)
    RP(95, 26, 99, 29, 'W', HD, HS, 9)

    # ================================================================ MID: Rynek (south) + Zaulek (north) split by a row of houses
    RP(18, 47, 30, 52, 'E', HL, HM, 8)                # ramp down from the attack room
    P(31, 41, 77, 58, '.', HM, 8)                     # basin
    P(34, 44, 36, 55, '#')                            # vestibule divider (no line spawn -> mid)
    # alley: +40 cm, 5 wide, entered by a ramp from the north lane, left by a ramp to the plaza
    RP(37, 41, 39, 45, 'E', HM, 40, 8)
    P(40, 41, 63, 45, '.', 40, 8)
    RP(64, 41, 66, 45, 'E', 40, HM, 8)
    P(37, 46, 66, 49, '#')                            # the houses between alley and market
    P(50, 46, 53, 46, '.', 40, 8)                     # window alcove on the alley side
    P(50, 48, 53, 49, '.', HM, 8)                     # window alcove on the market side
    brk('w', 50, 47, 53, 47)                        # the window: breakable boards
    P(75, 49, 77, 51, '#')                            # house at the east end (breaks the north-south line along the shorts)
    P(69, 44, 72, 52, '#')                            # kiosk: hides the defence corridor from the alley line
    # pockets (safe nooks)
    P(45, 39, 46, 40, '.', 40, 8); P(57, 39, 58, 40, '.', 40, 8)          # north of the alley
    P(47, 59, 49, 60, '.', HM, 8); P(60, 59, 62, 60, '.', HM, 8)          # south of the market
    # defence corridor into the mid plaza
    RP(78, 45, 94, 48, 'E', HM, HD, 12)

    # ================================================================ B HALF (south): close quarters
    P(18, 56, 21, 69, '.', HL, 5)                     # stem, 4 wide
    P(18, 70, 30, 83, '.', HL, 5)                     # Sklad (lobby)
    P(31, 74, 42, 79, '.', HL, 6)                     # Szewska street
    P(43, 68, 48, 79, '.', HL, 6)                     # Kolanko (the offset between the two streets)
    P(49, 68, 60, 73, '.', HL, 6)                     # Rzeznicza (upper street)
    P(61, 70, 74, 73, '.', HB, 6)                     # Arkady (covered, 4 wide)
    # arcade bays (pockets), staggered
    P(63, 68, 64, 69, '.', HB, 6); P(68, 68, 69, 69, '.', HB, 6)
    P(65, 74, 66, 75, '.', HB, 6); P(70, 74, 71, 75, '.', HB, 6)
    # Kreta: crooked alley (4 wide, four turns)
    P(31, 82, 40, 85, '.', HL, 11)
    P(37, 86, 40, 90, '.', HL, 11)
    P(41, 87, 52, 90, '.', HL, 11)
    P(49, 82, 52, 86, '.', HL, 11)
    P(53, 82, 74, 85, '.', HB, 11)
    # B side room (Sklep) and closed room (Magazyn)
    P(33, 66, 40, 72, '.', HL, 11); P(35, 73, 37, 73, '.', HL, 11)
    P(23, 61, 30, 66, '.', HL, 11)
    brk('w', 22, 62, 22, 64)
    # B site: 17 x 22, lower, sunken well, balcony on the east
    P(75, 68, 91, 89, 'B', HB, 7)
    P(77, 75, 77, 78, 'B', 40, 7); P(78, 75, 78, 78, 'B', 20, 7)             # steps down to the well (west)
    P(79, 73, 84, 80, 'B', 0, 7)                                              # sunken well court
    P(85, 74, 85, 77, 'B', 20, 7); P(86, 74, 86, 77, 'B', 40, 7)             # steps (east)
    P(88, 78, 91, 78, 'B', 90, 7); P(88, 79, 91, 79, 'B', 120, 7)             # stairs to the balcony
    P(87, 80, 91, 89, 'B', 150, 7)                                            # balcony
    # B short: ramp from the plaza, then a corridor with two turns into the site
    RP(74, 59, 77, 62, 'S', HM, HB, 12)
    P(74, 63, 85, 66, '.', HB, 12)
    P(82, 67, 85, 67, '.', HB, 12)
    # B yard (L-shaped) and link
    P(105, 55, 108, 62, '.', HD, 9); P(100, 63, 108, 74, '.', HD, 9)   # yard B: east strip, then a wide corner
    RP(92, 68, 99, 71, 'W', HD, HB, 9)

    # ================================================================ props (type decides char)
    # --- stem / A lobby / A long (kept)
    prop(18, 35, 'crate2', 3, 1)
    prop(18, 64, 'crate2', 3, 1)                       # container pile in the B stem: breaks the line lobby - spawn
    for (x, y, t) in [(30, 16, 'stall'), (31, 16, 'stall'), (20, 24, 'crate2'), (31, 25, 'crate'), (30, 25, 'crate'),
                      (42, 21, 'crate'), (43, 22, 'crate'), (44, 20, 'crate2'), (44, 23, 'crate2'), (55, 22, 'crate'), (56, 22, 'crate'),
                      (57, 15, 'crate2'), (57, 16, 'crate2'), (60, 20, 'crate'), (54, 14, 'crate'), (24, 20, 'stall'), (26, 18, 'planter'), (27, 24, 'planter'), (52, 20, 'crate'), (48, 22, 'crate'), (51, 24, 'barrel'), (49, 19, 'barrel')]:
        prop(x, y, t)
    # --- A site, cover on the approach and inside (see tuning in mapa.md)
    for (x, y, t) in [(80, 19, 'crate2'), (80, 20, 'crate2'), (79, 19, 'crate'), (78, 14, 'crate'), (78, 15, 'crate'), (84, 12, 'crate2'), (86, 26, 'crate2'), (87, 26, 'crate2'),
                      (82, 25, 'crate'), (92, 26, 'crate'), (84, 23, 'crate'), (88, 19, 'crate'), (86, 11, 'crate'), (94, 24, 'crate'),
                      (66, 12, 'crate'), (70, 13, 'crate'), (77, 12, 'crate2'), (77, 13, 'crate2')]:
        prop(x, y, t)
    # --- mid
    prop(44, 50, 'tent', 2, 2); prop(52, 52, 'tent', 2, 2); prop(60, 54, 'tent', 2, 2)   # tents stagger across the market: every row north of the lane is cut
    prop(76, 56, 'tent', 1, 3)                         # stall block at the east end closes the sniper lane (y 56-58) at 44 m
    for (x, y, t) in [(40, 53, 'stall'), (41, 53, 'stall'), (48, 57, 'stall'), (65, 56, 'stall'), (56, 50, 'barrel'), (57, 50, 'barrel'), (63, 50, 'stall'),
                      (68, 54, 'planter'), (68, 57, 'planter'), (38, 58, 'crate')]:
        prop(x, y, t)
    prop(47, 41, 'crate2', 1, 3)                        # chicane in the alley: breaks the line, stays passable
    prop(49, 43, 'crate2', 1, 3)
    prop(60, 43, 'barrel'); prop(42, 44, 'barrel'); prop(55, 41, 'planter')
    prop(68, 42, 'crate'); prop(74, 42, 'crate'); prop(69, 50, 'crate')
    # --- B lobby / streets / arcade
    for (x, y, t) in [(24, 72, 'crate2'), (24, 73, 'crate2'), (20, 78, 'crate'), (21, 78, 'crate'), (28, 80, 'barrel'), (28, 81, 'barrel'), (26, 76, 'cart'),
                      (19, 71, 'barrel'), (40, 77, 'stall'), (45, 74, 'crate2'), (45, 75, 'crate2'), (47, 77, 'barrel'),
                      (53, 69, 'crate'), (51, 72, 'barrel'), (46, 72, 'planter'), (50, 70, 'crate'), (59, 72, 'cart'), (60, 69, 'barrel'), (62, 72, 'barrel'),
                      (34, 83, 'barrel'), (44, 88, 'crate'), (45, 89, 'crate'), (51, 83, 'barrel'), (58, 83, 'crate'), (59, 84, 'crate'), (67, 83, 'planter'),
                      (79, 65, 'crate'), (81, 64, 'barrel'), (36, 68, 'crate'), (38, 69, 'barrel'), (27, 63, 'crate2'), (36, 76, 'stall')]:
        prop(x, y, t)
    # --- B site: small covers, planters and barrels (rhythm every 3-4 m), well in the middle of the sunken court
    for (x, y, t) in [(77, 70, 'planter'), (77, 71, 'planter'), (76, 80, 'crate2'), (76, 81, 'crate2'), (80, 69, 'barrel'), (83, 69, 'barrel'),
                      (80, 87, 'planter'), (81, 87, 'planter'), (84, 86, 'crate'), (79, 87, 'crate'), (90, 74, 'planter'), (89, 76, 'barrel'), (86, 84, 'crate2'),
                      (88, 88, 'crate'), (90, 82, 'crate'), (84, 71, 'crate'), (78, 85, 'crate'), (84, 79, 'barrel'), (86, 83, 'barrel')]:
        prop(x, y, t)
    prop(81, 76, 'well', 2, 2)
    prop(89, 70, 'crate2', 1, 2)                         # container pair: cuts the link/arcade line through the site
    prop(79, 84, 'crate2', 1, 2); prop(82, 82, 'crate2', 1, 2)
    prop(34, 75, 'crate2', 1, 3)                       # crate stack in Szewska: no diagonal from the upper street into the lobby
    prop(55, 68, 'crate2', 1, 3); prop(57, 71, 'crate2', 1, 3)   # S-bend in the upper street
    # --- yards
    for (x, y, t) in [(104, 31, 'crate'), (103, 31, 'crate'), (102, 36, 'planter'), (101, 29, 'barrel'),
                      (103, 66, 'crate2'), (106, 70, 'barrel'), (101, 72, 'planter'), (107, 58, 'crate')]:
        prop(x, y, t)
    for (x, y) in [(12, 44), (12, 55)]:
        prop(x, y, 'crate')

    # ================================================================ breakables
    for (x0, y0, x1, y1) in [(64, 10, 70, 10), (38, 18, 41, 18), (23, 33, 23, 36), (31, 40, 33, 40)]:
        brk('w', x0, y0, x1, y1)
    for (x, y) in [(94, 12), (93, 25), (79, 28), (94, 27), (76, 12), (90, 29), (77, 4), (40, 24), (40, 19), (62, 18), (37, 15),
                   (91, 84), (90, 76), (79, 76), (60, 83), (46, 88), (43, 71), (38, 77), (36, 83)]:
        if m.ch[NY(y)][NX(x)] in '.ABcC':
            brk('k', x, y, x, y)

    # ================================================================ points, chokes, cams
    pt('PlantA', 88, 25); pt('PlantB', 87, 76)
    pt('gateA', 51, 22); pt('gateM', 60, 44); pt('gateB', 53, 71)
    pt('A_main', 74, 12); pt('A_garden', 78, 10); pt('A_short', 75, 30); pt('A_link', 96, 27)
    pt('B_main', 75, 71); pt('B_garden', 75, 83); pt('B_short', 83, 67); pt('B_link', 96, 69)
    pt('T', 9, 50); pt('D', 104, 47); pt('D2', 104, 52)
    pt('HV', 89, 13)
    m.chokes = {
        'A_main': (74, 11, 74, 14), 'A_garden': (77, 10, 80, 10), 'A_short': (74, 30, 77, 30), 'A_link': (95, 26, 95, 29),
        'B_main': (74, 70, 74, 73), 'B_garden': (74, 82, 74, 85), 'B_short': (82, 67, 85, 67), 'B_link': (93, 68, 93, 71)}
    m.cams = [('spawnT', 9.5, 50, 0, -2), ('spawnD', 106, 49.5, 180, -2), ('A_long', 36, 21.5, 0, -1), ('Rynek', 33, 57, 0, -2),
              ('Zaulek', 38, 43, 0, -2), ('siteA', 76, 14, 20, -3), ('Heaven', 90, 14, 180, -4), ('Arkady', 62, 71.5, 0, -2),
              ('siteB_from_arcade', 74, 71.5, 25, -4), ('Studnia_balkon', 90, 84, 215, -6), ('Kreta', 41, 88.5, 0, -2),
              ('Szewska', 32, 75.5, 0, -2), ('B_short', 76.5, 64.5, 0, -2), ('Garaz_exit', 102, 53, 270, -2)]

    # ================================================================ areas (painted over open cells, later paints win)
    A = area
    A('baza', 2, 40, 17, 59); A('pasaz_a', 18, 28, 22, 43); A('targ', 18, 14, 34, 27); A('kantor', 35, 12, 44, 17)
    A('piwnica', 24, 32, 33, 39); A('a_long', 35, 19, 51, 24); A('dziedziniec', 52, 12, 62, 24); A('tunel_a', 63, 11, 73, 14)
    A('ogrod', 54, 4, 80, 10); A('site_a', 74, 11, 94, 29); A('heaven', 85, 11, 94, 16); A('heaven', 90, 17, 93, 22)
    A('a_short', 74, 30, 77, 40); A('podworze_a', 100, 27, 104, 44); A('brama_a', 95, 26, 99, 29)
    A('zjazd', 18, 47, 30, 52); A('zjazd', 31, 41, 36, 58)
    A('zaulek', 37, 41, 66, 45); A('rynek', 37, 50, 66, 58); A('okno', 50, 46, 53, 46); A('okno', 50, 48, 53, 49)
    A('plac', 67, 41, 77, 58); A('nisza', 45, 39, 46, 40); A('nisza', 57, 39, 58, 40); A('nisza', 47, 59, 49, 60); A('nisza', 60, 59, 62, 60)
    A('przejazd', 78, 45, 95, 48); A('garaz', 95, 45, 108, 54)
    A('pasaz_b', 18, 56, 21, 69); A('sklad', 18, 70, 30, 83); A('szewska', 31, 74, 42, 79); A('kolanko', 43, 68, 48, 79)
    A('rzeznicza', 49, 68, 60, 73); A('arkady', 61, 68, 74, 75); A('kreta', 31, 82, 74, 90)
    A('sklep', 33, 66, 40, 73); A('magazyn', 23, 61, 30, 66)
    A('site_b', 75, 68, 91, 89); A('studnia', 77, 73, 85, 80); A('balkon', 87, 78, 91, 89)
    A('b_short', 74, 59, 85, 67); A('podworze_b', 100, 55, 108, 74); A('brama_b', 92, 68, 99, 71)

    # ================================================================ landmarks (one per area) and dressing hints
    m.landmarks = {
        'baza': (9, 45, 'flag_pole'), 'pasaz_a': (20, 31, 'lantern'), 'targ': (24, 20, 'market_sign'), 'kantor': (40, 14, 'chimney'),
        'piwnica': (28, 35, 'barrel_rack'), 'a_long': (42, 20, 'clock_tower'), 'dziedziniec': (57, 18, 'big_tree'), 'tunel_a': (68, 12, 'arch_gate'),
        'ogrod': (60, 6, 'trellis'), 'site_a': (88, 24, 'monument'), 'heaven': (90, 13, 'dovecote'), 'a_short': (75, 35, 'steps_sign'),
        'podworze_a': (104, 33, 'woodpile'), 'brama_a': (97, 27, 'gate_post'), 'zjazd': (24, 49, 'ramp_banner'), 'rynek': (48, 56, 'market_fountain'),
        'zaulek': (40, 43, 'drain_pipe'), 'okno': (51, 46, 'shutters'), 'plac': (72, 56, 'water_tower'), 'nisza': (46, 40, 'shrine'),
        'przejazd': (86, 46, 'lamp_row'), 'garaz': (101, 46, 'shutter_door'),
        'pasaz_b': (19, 62, 'laundry'), 'sklad': (24, 78, 'crane'), 'szewska': (37, 74, 'shop_sign'), 'kolanko': (46, 74, 'corner_tower'),
        'rzeznicza': (53, 72, 'butcher_sign'), 'arkady': (68, 71, 'colonnade'), 'kreta': (45, 88, 'lanterns'), 'sklep': (36, 69, 'awning_shop'),
        'magazyn': (26, 64, 'crates_stack'), 'site_b': (80, 87, 'big_tree'), 'studnia': (81, 76, 'well'), 'balkon': (90, 85, 'balcony_rail'),
        'b_short': (78, 64, 'stair_arch'), 'podworze_b': (104, 67, 'cart_wreck'), 'brama_b': (96, 69, 'gate_post')}
    m.trees = [(55, 13), (60, 22), (58, 5), (21, 16), (33, 26), (29, 80), (22, 74), (49, 74), (45, 77), (89, 87), (76, 88), (90, 69), (106, 36), (104, 72)]
    m.arches = [  # x, y, span(cells), axis ('x' = lane runs east-west)
        (63, 12, 4, 'x'), (67, 12, 4, 'x'), (71, 12, 4, 'x'), (66, 6, 6, 'x'), (71, 6, 6, 'x'), (62, 71, 4, 'x'), (66, 71, 4, 'x'), (70, 71, 4, 'x'), (74, 71, 4, 'x'),
        (62, 83, 4, 'x'), (74, 83, 4, 'x'), (38, 43, 5, 'x'), (64, 43, 5, 'x'), (32, 77, 6, 'x'), (43, 76, 6, 'x'), (48, 70, 6, 'x'),
        (19, 33, 5, 'y'), (46, 56, 3, 'x'), (80, 46, 4, 'x'), (95, 27, 4, 'y'), (75, 36, 4, 'y'), (75, 60, 4, 'y')]
    m.doors = [  # side rooms, closed rooms, spawn exits (x, y, facing)
        (36, 17, 'S', 'kantor'), (35, 15, 'W', 'kantor'), (26, 39, 'S', 'piwnica'), (36, 72, 'N', 'sklep'), (22, 63, 'W', 'magazyn'),
        (102, 44, 'N', 'garaz'), (106, 55, 'S', 'garaz'), (95, 46, 'W', 'garaz')]
    remap(m)
    if STRETCH: extend(m)
    return m


def remap(m):
    m.chokes = {k: (NX(a), NY(b), NX(c + 1) - 1 if c > a else NX(a), NY(d + 1) - 1 if d > b else NY(b)) for k, (a, b, c, d) in m.chokes.items()}
    m.cams = [(n, FX(x), FY(y), a, p) for (n, x, y, a, p) in m.cams]
    m.landmarks = {k: (NX(x), NY(y), t) for k, (x, y, t) in m.landmarks.items()}
    m.trees = [(NX(x), NY(y)) for (x, y) in m.trees]
    m.arches = [(NX(x), NY(y), sp, ax) for (x, y, sp, ax) in m.arches]
    m.doors = [(NX(x), NY(y), f, k) for (x, y, f, k) in m.doors]


# layout 1 props that are replaced in extend()
DROP = {(76, 56), (69, 50), (68, 57), (102, 36), (12, 55)}


def extend(m):
    """new places and cover, layout 2 coordinates"""
    P, RP, A = m.put, m.ramp, m.paint
    def prop(x, y, t, w=1, h=1):
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                if m.ch[yy][xx] not in '.TDAB': print('WARN prop on', m.ch[yy][xx], x, y, t); return
                m.ch[yy][xx] = PROP_CH[t]
        m.props.append((x, y, w, h, t))

    # ---- corrections of stretched details
    P(85, 51, 86, 61, '.', HM, 8); P(88, 59, 91, 61, '#')  # kiosk 2 wide, house 4 wide: the passage between them is 3 wide and hides A short from B short
    P(89, 56, 91, 58, '.', HM, 8)                     # the house at the east end of the plaza keeps its old length (passage 5 wide again)
    P(52, 73, 56, 74, '#'); P(70, 73, 72, 74, '#')    # market nooks stay 3 deep

    # ---- Schodki: second way between mid and the courtyard (loop A long - alley), two turns around a small square
    P(66, 26, 69, 32, '.', HL, 3); P(59, 32, 69, 37, '.', HL, 3)
    RP(59, 38, 62, 47, 'N', 40, HL, 8)
    A('schodki', 59, 26, 69, 47)
    # ---- Przesmyk: from the market down into the shop (the shop was a dead end)
    RP(41, 70, 44, 79, 'S', HM, HL, 11)
    A('przesmyk', 41, 70, 44, 79)
    # ---- Warsztat: yard south of the crooked alley; its back lane ends at boards into site B
    P(65, 105, 76, 110, '.', HB, 11); P(77, 107, 87, 109, '.', HB, 11)
    m.brk('w', 88, 107, 88, 109)
    A('warsztat', 65, 105, 88, 110)
    # ---- Taras: back stairs of the defence from yard A up to heaven
    P(121, 30, 124, 30, '.', HD, 9); RP(121, 16, 124, 29, 'N', HD, 270, 9); P(121, 12, 124, 15, '.', 270, 9); P(116, 12, 120, 15, '.', 270, 9)
    A('taras', 116, 12, 124, 30)

    # ---- cover in the longer streets and larger squares
    for (x, y, t) in [
            # Targ, A long, courtyard, tunnel, garden
            (23, 17, 'stall'), (24, 17, 'stall'), (31, 23, 'cart'), (30, 29, 'crate2'), (23, 30, 'planter'), (35, 20, 'planter'),
            (54, 22, 'crate2'), (53, 25, 'barrel'), (70, 17, 'planter'), (61, 18, 'barrel'),
            (68, 6, 'planter'), (74, 9, 'planter'), (79, 5, 'crate'), (86, 8, 'planter'), (64, 9, 'crate'), (64, 13, 'crate'),
            # site A
            (99, 17, 'crate'), (99, 18, 'crate'), (91, 25, 'planter'), (91, 26, 'planter'), (97, 25, 'crate'), (98, 25, 'crate'),
            (105, 22, 'crate'), (101, 29, 'crate'), (94, 23, 'crate'), (95, 23, 'crate'), (94, 30, 'planter'), (109, 31, 'crate'), (108, 16, 'barrel'), (113, 27, 'barrels'), (89, 30, 'barrel'),
            # Taras, yard A
            (13, 64, 'crate'), (122, 14, 'planter'), (124, 22, 'crate'), (121, 35, 'crate2'), (121, 34, 'crate2'), (121, 47, 'barrel'),
            # Schodki
            (66, 34, 'crate2'), (62, 36, 'cart'), (60, 33, 'planter'), (69, 29, 'barrel'), (59, 42, 'barrel'),
            # mid
            (62, 50, 'cart'), (74, 48, 'barrels'), (34, 60, 'crate'), (44, 65, 'stall'), (45, 65, 'stall'), (55, 64, 'stall'), (56, 64, 'stall'),
            (66, 60, 'crate2'), (74, 62, 'cart'), (60, 67, 'planter'), (79, 65, 'crate2'), (59, 57, 'crate'), (88, 37, 'crate'),
            (110, 52, 'barrel'), (99, 55, 'crate'), (82, 57, 'crate2'),
            # Przesmyk, Sklad, Szewska, Rzeznicza, Arkady
            (44, 74, 'crate'), (41, 78, 'barrel'), (29, 94, 'crate2'), (21, 98, 'cart'), (24, 90, 'planter'), (67, 84, 'crate'),
            (86, 88, 'barrel'),
            # Kreta, Warsztat
            (37, 102, 'crate'), (60, 104, 'barrel'), (76, 104, 'crate'), (82, 101, 'planter'), (55, 106, 'barrel'),
            (68, 107, 'crate2'), (69, 107, 'crate2'), (73, 109, 'cart'), (66, 110, 'barrel'), (81, 107, 'crate'),
            # site B, B short, yard B
            (91, 74, 'crate'), (88, 70, 'barrel'), (96, 77, 'crate'), (97, 97, 'crate'), (98, 97, 'crate'), (102, 95, 'barrel'), (103, 104, 'planter'), (99, 108, 'barrels'),
            (92, 101, 'crate'), (108, 87, 'crate'), (107, 104, 'crate'), (127, 73, 'barrel'), (125, 84, 'crate'), (122, 79, 'crate')]:
        prop(x, y, t)
    # tall stacks that cut lines across areas (checked with map_lines.py)
    for (x, y, w, h) in [(121, 41, 3, 1), (124, 45, 3, 1),        # yard A: chicane, 3 wide on both sides
                         (90, 40, 2, 1), (88, 44, 2, 1),          # A short
                         (97, 13, 1, 3), (99, 11, 1, 1), (117, 12, 1, 2), (111, 28, 2, 1),
                         (75, 88, 2, 1), (82, 85, 2, 1), (70, 104, 1, 1),
                         (34, 24, 2, 2), (41, 87, 1, 1), (46, 68, 1, 2), (122, 81, 1, 2),
                         (69, 63, 1, 2), (70, 85, 1, 1), (66, 23, 1, 3), (91, 51, 1, 3), (88, 54, 1, 2), (85, 104, 1, 1), (127, 67, 1, 1),
                         (57, 20, 1, 1), (88, 19, 1, 2), (36, 22, 1, 1), (126, 49, 1, 2), (24, 27, 1, 1), (45, 89, 2, 1), (51, 65, 1, 1), (72, 101, 2, 1)]:
        prop(x, y, 'crate2', w, h)
    # inside the sites: chest high, so the holders see the way in and the plant (tall ones let the attack plant 90 % of the time)
    for (x, y, w, h) in [(93, 15, 1, 1), (106, 14, 1, 1), (97, 86, 1, 2), (94, 100, 1, 3), (100, 84, 1, 2), (107, 90, 1, 2), (104, 89, 1, 1)]:
        prop(x, y, 'crate', w, h)
    prop(82, 67, 'tent', 1, 3)                         # stall block that closes the sniper lane of the market
    prop(117, 52, 'crate2', 1, 2)                       # garage gate: cuts the line plaza - garage

    m.landmarks.update({'schodki': (64, 34, 'shrine'), 'przesmyk': (42, 75, 'lanterns'), 'warsztat': (71, 106, 'crane'), 'taras': (122, 13, 'balcony_rail')})
    m.trees += [(60, 36), (75, 110), (124, 13)]
    m.arches += [(67, 27, 4, 'y'), (60, 46, 4, 'y'), (42, 71, 4, 'y'), (79, 108, 3, 'x'), (122, 29, 4, 'y')]
    m.doors += [(42, 79, 'S', 'przesmyk')]
    m.cams += [('Schodki', 67.5, 27, 90, -4), ('Przesmyk', 42.5, 71, 90, -2), ('Warsztat', 66, 106, 25, -3), ('Taras', 122.5, 29, 270, 4)]
