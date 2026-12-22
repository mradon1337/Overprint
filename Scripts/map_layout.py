#!/usr/bin/env python
"""Overprint big map - layout source of truth (stage 1, blockout).

Run:  python Scripts/map_layout.py            (writes OPMapConst.h, OPMapLayout.inc, Scripts/map_layout.json, Saved/Shots/plan.png, prints metrics)
Axes: x grows east (attack spawn in the west, defence in the east), y grows south (site A north = small y, site B south).
One cell = 1 m.  Heights in cm.  Everything C++ needs is generated; no map literals live in C++.
"""
import json, math, os, struct, sys, zlib, heapq, random

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
GW, GH = 112, 100
CELL = 100.0
RUN_CMS = 560.0          # rifle run speed from the OPWeapon table (cm/s)
STEP_UP = 35.0           # max climb between neighbouring cells (cm); CMC MaxStepHeight is 45
DROP_MAX = 180.0         # max one-way drop (cm)
WALL_H = 400.0

# terrain chars
#  '#' wall  '.' floor  'T' attack spawn room (buy zone)  'D' defence spawn room (buy zone)  'A' 'B' site floor
#  'c' crate 1 m  'C' crate 2 m  'F' fountain 1.2 m  'w' breakable wall (4 m)  'k' breakable crate (1 m)
SOLID = set('#cCFwkY')
BREAK = set('wk')
LOSBLOCK = set('#CwkY')

ZN = {  # zone ids -> name
    0: 'atk_spawn', 1: 'def_spawn', 2: 'A_lobby', 3: 'A_main', 4: 'A_site', 5: 'B_lobby', 6: 'B_main', 7: 'B_site',
    8: 'mid', 9: 'defence', 10: 'A_side', 11: 'B_side', 12: 'mid_link'}
MIRZ = {2: 5, 5: 2, 3: 6, 6: 3, 4: 7, 7: 4, 10: 11, 11: 10}


class Map:
    def __init__(s):
        s.ch = [['#'] * GW for _ in range(GH)]
        s.h = [[0.0] * GW for _ in range(GH)]
        s.zone = [[8] * GW for _ in range(GH)]
        s.ramps = []        # dict(x0,y0,x1,y1,dir,h0,h1)
        s.rid = [[-1] * GW for _ in range(GH)]
        s.points = {}       # name -> (x,y) cell coords (floats allowed)
        s.cams = []         # name, x, y, yaw, pitch
        s.spawns = {'T': [], 'D': []}
        s.notes = []
        s.breaks = []       # (kind, x0,y0,x1,y1)

    # ---- primitives (inclusive cell rects)
    def put(s, x0, y0, x1, y1, ch='.', h=None, zone=None):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                if 0 < x < GW - 1 and 0 < y < GH - 1:
                    s.ch[y][x] = ch; s.rid[y][x] = -1
                    if h is not None: s.h[y][x] = float(h)
                    if zone is not None: s.zone[y][x] = zone

    def ramp(s, x0, y0, x1, y1, d, h0, h1, zone=None, ch='.'):
        """d = direction of ascent: E/W/N/S. h0 at the low-index start edge in the direction of travel, h1 at the end edge."""
        n = {'E': x1 - x0 + 1, 'W': x1 - x0 + 1, 'N': y1 - y0 + 1, 'S': y1 - y0 + 1}[d]
        idx = len(s.ramps)
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                i = {'E': x - x0, 'W': x1 - x, 'S': y - y0, 'N': y1 - y}[d]
                t = (i + 0.5) / n
                s.ch[y][x] = ch; s.rid[y][x] = idx
                s.h[y][x] = h0 + (h1 - h0) * t
                if zone is not None: s.zone[y][x] = zone
        s.ramps.append(dict(x0=x0, y0=y0, x1=x1, y1=y1, dir=d, h0=h0, h1=h1))

    def mput(s, x0, y0, x1, y1, ch='.', h=None, zone=None):
        s.put(x0, y0, x1, y1, ch, h, zone)
        m = {'A': 'B', 'B': 'A'}.get(ch, ch)
        s.put(x0, GH - 1 - y1, x1, GH - 1 - y0, m, h, MIRZ.get(zone, zone))

    def mramp(s, x0, y0, x1, y1, d, h0, h1, zone=None, ch='.'):
        s.ramp(x0, y0, x1, y1, d, h0, h1, zone, ch)
        md = {'N': 'S', 'S': 'N'}.get(d, d)
        s.ramp(x0, GH - 1 - y1, x1, GH - 1 - y0, md, h0, h1, MIRZ.get(zone, zone), ch)

    def pt(s, name, x, y): s.points[name] = (x, y)
    def mpt(s, name, x, y):
        s.points['A' + name] = (x, y); s.points['B' + name] = (x, GH - 1 - y)

    def brk(s, kind, x0, y0, x1, y1):
        ch = 'w' if kind == 'w' else 'k'
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                if s.ch[y][x] in '#.cC' or True:
                    s.ch[y][x] = ch
        s.breaks.append((kind, x0, y0, x1, y1))

    def mbrk(s, kind, x0, y0, x1, y1):
        s.brk(kind, x0, y0, x1, y1); s.brk(kind, x0, GH - 1 - y1, x1, GH - 1 - y0)


# ------------------------------------------------------------------------------------------------ the layout
def layout():
    m = Map()
    P, RP = m.put, m.ramp
    MP, MRP = m.mput, m.mramp
    HL, HS, HD, HM = 60, 150, 90, 0
    my = lambda y: GH - 1 - y

    # ---------------- spawns
    P(2, 40, 17, 59, 'T', HL, 0)
    P(95, 40, 108, 59, 'D', HD, 1)

    # ---------------- attack side: stems, lobbies, main, courtyard, tunnel
    MP(18, 28, 22, 43, '.', HL, 2)             # stem from the spawn
    MP(18, 14, 34, 27, '.', HL, 2)             # lobby
    MP(35, 19, 59, 24, '.', HL, 3)             # main, long line
    MP(52, 12, 62, 24, '.', HL, 3)             # courtyard before the site
    MRP(63, 11, 73, 14, 'E', HL, HS, 3)        # tunnel ramp into the site (4 wide)
    MP(74, 11, 94, 29, 'A', HS, 4)             # site
    # garden: second narrow way, parallel to the tunnel, separated by a 1 cell wall
    MP(54, 4, 58, 11, '.', HL, 10)
    MP(59, 4, 62, 9, '.', HL, 10)
    MRP(63, 4, 73, 9, 'E', HL, HS, 10)
    MP(74, 4, 80, 9, '.', HS, 10)
    MP(77, 10, 80, 10, '.', HS, 10)
    # A short: ramp from the east end of mid up into the site
    MRP(74, 30, 77, 40, 'N', HM, HS, 12)
    MP(36, 12, 44, 17, '.', HL, 2)             # side room off the lobby
    MP(35, 14, 35, 17, '.', HL, 2)
    MP(24, 32, 33, 39, '.', HL, 2)             # closed room between stem and mid, only through breakables

    # ---------------- mid (one plaza, sunken)
    RP(18, 47, 30, 52, 'E', HL, HM, 8)
    P(31, 41, 66, 58, '.', HM, 8)
    P(67, 41, 77, 58, '.', HM, 8)
    P(34, 44, 36, 55, '#')                     # mid divider: no line from the spawn to the plaza
    P(61, 47, 66, 52, '#')                     # island that stops the long line
    P(70, 43, 72, 52, '#')
    P(74, 49, 77, 51, '#')                     # breaks the north-south line along the shorts                     # building that hides the defence corridor mouth
    RP(78, 45, 94, 48, 'E', HM, HD, 12)        # defence mid corridor

    # ---------------- defence side
    MP(100, 27, 108, 39, '.', HD, 9)           # yard
    P(95, 40, 104, 40, 'D', HD, 1)
    P(100, 39, 104, 39, '#'); P(100, 60, 104, 60, '#')   # spawn exits into the yards only at the east end
    P(98, 44, 108, 55, '#')                    # building in the defence spawn: the rotation route bends around it
    MRP(95, 26, 99, 29, 'W', HD, HS, 9)        # link ramp into the site (east door)

    # ---------------- B overrides: sunken courtyard, different second way
    RP(46, my(24), 51, my(19), 'E', HL, 0, 6)
    P(52, my(24), 62, my(12), '.', 0, 6)
    RP(63, my(14), 73, my(11), 'E', 0, HS, 6)
    P(54, my(11), 58, my(4), '.', 0, 11)
    P(59, my(9), 62, my(4), '.', 0, 11)
    RP(63, my(9), 73, my(4), 'E', 0, HS, 11)
    # A heaven platform with stairs
    P(85, 11, 94, 16, 'A', 270, 4)
    for i, yy in enumerate(range(22, 17, -1)):
        P(90, yy, 93, yy, 'A', 170 + 20 * i, 4)
    P(90, 17, 93, 17, 'A', 270, 4)
    # ---------------- props
    MP(18, 35, 20, 35, 'C')                    # container pile in the stem: breaks the long line spawn - lobby
    P(24, 19, 26, 21, 'F', 0, 2)               # A lobby fountain (3x3)
    P(25, my(21), 26, my(20), '#', 0, 5)       # B lobby tree trunk 2x2
    for (x, y, c) in [(30, 16, 'c'), (31, 16, 'c'), (20, 24, 'C'), (31, 25, 'c'), (30, 25, 'c'),
                      (42, 21, 'c'), (43, 22, 'c'), (44, 20, 'C'), (44, 23, 'C'), (55, 22, 'c'), (56, 22, 'c'),
                      (57, 15, 'C'), (57, 16, 'C'), (60, 20, 'c'), (54, 14, 'c')]:
        P(x, y, x, y, c); P(x, my(y), x, my(y), c)
    for (x, y, c) in [(80, 19, 'C'), (80, 20, 'C'), (79, 19, 'c'), (78, 14, 'c'), (78, 15, 'c'), (84, 12, 'C'), (86, 26, 'C'), (87, 26, 'C'),
                      (82, 25, 'c'), (92, 26, 'c'), (84, 23, 'c'), (88, 19, 'c'), (86, 11, 'c'), (94, 24, 'c')]:
        P(x, y, x, y, c)
    for (x, y, c) in [(80, 78, 'C'), (81, 78, 'C'), (79, 76, 'c'), (84, 72, 'C'), (84, 73, 'c'), (88, 75, 'c'), (88, 80, 'C'), (89, 80, 'C'),
                      (78, 83, 'c'), (83, 85, 'c'), (92, 84, 'c'), (92, 83, 'c'), (90, 71, 'c'), (86, 84, 'C')]:
        P(x, y, x, y, c)
    P(83, 79, 84, 80, '#', 0, 7)               # B pillar in the middle
    P(44, 53, 46, 55, 'F', 0, 8)               # mid fountain
    for (x, y, c) in [(56, 41, 'C'), (56, 42, 'C'), (56, 56, 'C'), (56, 57, 'C'), (56, 58, 'C'), (36, 44, 'c'), (37, 44, 'c'), (50, 43, 'C'), (50, 44, 'C'), (52, 56, 'c'), (53, 56, 'c'), (40, 52, 'C'), (56, 48, 'c'), (36, 55, 'c'),
                      (64, 43, 'c'), (64, 56, 'c'), (47, 47, 'C')]:
        P(x, y, x, y, c)
    for (x, y, c) in [(104, 31, 'c'), (103, 31, 'c')]:
        P(x, y, x, y, c); P(x, my(y), x, my(y), c)
    for (x, y) in [(12, 44), (12, 55)]:
        P(x, y, x, y, 'c')

    # ---------------- breakables
    for mir in (0, 1):
        f = (lambda y: my(y)) if mir else (lambda y: y)
        def bw(x0, y0, x1, y1, k='w'):
            ya, yb = sorted((f(y0), f(y1))); m.brk(k, x0, ya, x1, yb)
        bw(64, 10, 70, 10)                       # garden / tunnel divider
        bw(38, 18, 41, 18)                       # side room <-> main
        bw(23, 33, 23, 36)                       # stem <-> closed room
        bw(26, 40, 29, 40)                       # closed room <-> mid
    for (x, y) in [(94, 12), (93, 25), (79, 28), (94, 27), (76, 12), (90, 29), (77, 4), (40, 24), (40, 19), (62, 18), (37, 15)]:
        m.brk('k', x, y, x, y)
    for (x, y) in [(94, 87), (93, 74), (79, 71), (94, 72), (76, 87), (90, 70), (77, 95), (40, 75), (40, 80), (62, 81), (37, 84)]:
        m.brk('k', x, y, x, y)

    # ---------------- spawn slots (cell coords + yaw)
    for r in range(4):
        for c in range(6):
            m.spawns['T'].append((4.5 + c * 2.0, 43.5 + r * 4.0, 0))
            pass
    for c in range(12):
        m.spawns['D'].append((96.5 + c * 1.0, 41.5, 180)); m.spawns['D'].append((96.5 + c * 1.0, 57.5, 180))

    # ---------------- named points
    m.pt('PlantA', 88, 25); m.pt('PlantB', 88, 74)
    m.pt('gateA', 51, 22); m.pt('gateM', 60, 45); m.pt('gateB', 51, 77)
    m.pt('A_main', 74, 12); m.pt('A_garden', 78, 10); m.pt('A_short', 75, 30); m.pt('A_link', 96, 27)
    m.pt('B_main', 74, 87); m.pt('B_garden', 78, 89); m.pt('B_short', 75, 69); m.pt('B_link', 96, 72)
    m.pt('T', 9, 50); m.pt('D', 101, 42); m.pt('D2', 101, 57)
    m.pt('HV', 89, 13)
    m.chokes = {
        'A_main': (74, 11, 74, 14), 'A_garden': (77, 10, 80, 10), 'A_short': (74, 30, 77, 30), 'A_link': (95, 26, 95, 29),
        'B_main': (74, 85, 74, 88), 'B_garden': (77, 89, 80, 89), 'B_short': (74, 69, 77, 69), 'B_link': (95, 70, 95, 73)}
    m.cams = [('spawnT', 9.5, 50, 0, -2), ('spawnD', 101, 50, 180, -2), ('Amain', 36, 21.5, 0, -1), ('mid', 32.5, 42.5, 0, -2),
              ('siteA', 76, 14, 20, -3), ('siteB', 76, 85, -20, -3), ('Alink', 104, 33, 180, -2), ('Aheaven', 90, 14, 180, -4)]
    return m


# ------------------------------------------------------------------------------------------------ analysis
def walkable(m, x, y):
    return 0 <= x < GW and 0 <= y < GH and m.ch[y][x] not in SOLID

def edge_ok(m, x, y, nx, ny, closed=True):
    """Same rule C++ A* uses. Returns None (no), 'flat', or 'drop'."""
    if not walkable(m, nx, ny) or not walkable(m, x, y): return None
    d = m.h[ny][nx] - m.h[y][x]
    if abs(d) <= STEP_UP: return 'flat'
    if -d > STEP_UP and -d <= DROP_MAX: return 'drop'
    return None

NB = [(1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)]

def dijkstra(m, src, srcs=None):
    dist = {}
    pq = []
    for s in ([src] if srcs is None else srcs):
        dist[s] = 0.0; heapq.heappush(pq, (0.0, s))
    while pq:
        d, (x, y) = heapq.heappop(pq)
        if d > dist.get((x, y), 1e18): continue
        for i, (dx, dy) in enumerate(NB):
            nx, ny = x + dx, y + dy
            e = edge_ok(m, x, y, nx, ny)
            if not e: continue
            if i >= 4 and not (edge_ok(m, x, y, x + dx, y) and edge_ok(m, x, y, x, y + dy)
                               and edge_ok(m, x + dx, y, nx, ny) and edge_ok(m, x, y + dy, nx, ny)): continue
            c = d + (1.41421356 if i >= 4 else 1.0) + (4.0 if e == 'drop' else 0.0)
            if c < dist.get((nx, ny), 1e18):
                dist[(nx, ny)] = c; heapq.heappush(pq, (c, (nx, ny)))
    return dist


def los(m, a, b, blockers=LOSBLOCK):
    (x0, y0), (x1, y1) = a, b
    dx, dy = x1 - x0, y1 - y0
    n = int(max(abs(dx), abs(dy)) * 2) + 1
    for i in range(1, n):
        t = i / n
        x = int(math.floor(x0 + 0.5 + dx * t)); y = int(math.floor(y0 + 0.5 + dy * t))
        if not (0 <= x < GW and 0 <= y < GH): return False
        if m.ch[y][x] in blockers: return False
    return True


def region(m, ch_set):
    return [(x, y) for y in range(GH) for x in range(GW) if m.ch[y][x] in ch_set]


def longest_lines(m, step=2, angles=36):
    """longest free straight line starting in a walkable cell (cells, ~metres); returns top list with positions"""
    best = []
    cells = [(x, y) for y in range(0, GH, step) for x in range(0, GW, step) if walkable(m, x, y)]
    for (x, y) in cells:
        for k in range(angles):
            a = math.pi * 2 * k / angles
            dx, dy = math.cos(a), math.sin(a)
            r = 0.0
            while r < 90:
                r += 0.5
                cx = int(math.floor(x + 0.5 + dx * r)); cy = int(math.floor(y + 0.5 + dy * r))
                if not (0 <= cx < GW and 0 <= cy < GH) or m.ch[cy][cx] in LOSBLOCK: break
            best.append((r, x, y, k * 360 / angles))
    best.sort(reverse=True)
    return best


# ------------------------------------------------------------------------------------------------ png
FONT = {
 'A': '010101111101101', 'B': '110101110101110', 'C': '011100100100011', 'D': '110101101101110', 'E': '111100110100111',
 'F': '111100110100100', 'G': '011100101101011', 'H': '101101111101101', 'I': '111010010010111', 'J': '001001001101010',
 'K': '101101110101101', 'L': '100100100100111', 'M': '101111111101101', 'N': '110101101101101', 'O': '010101101101010',
 'P': '110101110100100', 'Q': '010101101111011', 'R': '110101110101101', 'S': '011100010001110', 'T': '111010010010010',
 'U': '101101101101111', 'V': '101101101101010', 'W': '101101111111101', 'X': '101101010101101', 'Y': '101101010010010',
 'Z': '111001010100111', '0': '111101101101111', '1': '010110010010111', '2': '110001010100111', '3': '110001010001110',
 '4': '101101111001001', '5': '111100110001110', '6': '011100111101111', '7': '111001010010010', '8': '111101111101111',
 '9': '111101111001110', '-': '000000111000000', '.': '000000000000010', ' ': '0' * 15, '>': '100010001010100'}

class Img:
    def __init__(s, w, h, bg=(255, 255, 255)):
        s.w, s.h = w, h; s.p = bytearray(bytes(bg) * (w * h))
    def px(s, x, y, c):
        if 0 <= x < s.w and 0 <= y < s.h:
            i = (y * s.w + x) * 3; s.p[i:i + 3] = bytes(c)
    def rect(s, x0, y0, x1, y1, c):
        for y in range(max(0, y0), min(s.h, y1)):
            row = bytes(c) * max(0, min(s.w, x1) - max(0, x0))
            i = (y * s.w + max(0, x0)) * 3; s.p[i:i + len(row)] = row
    def text(s, x, y, t, c, sc=2):
        for chn in t.upper():
            g = FONT.get(chn, FONT[' '])
            for r in range(5):
                for q in range(3):
                    if g[r * 3 + q] == '1': s.rect(x + q * sc, y + r * sc, x + q * sc + sc, y + r * sc + sc, c)
            x += 4 * sc
    def save(s, path):
        raw = b''.join(b'\x00' + bytes(s.p[y * s.w * 3:(y + 1) * s.w * 3]) for y in range(s.h))
        def chunk(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', s.w, s.h, 8, 2, 0, 0, 0)) +
                               chunk(b'IDAT', zlib.compress(raw, 6)) + chunk(b'IEND', b''))

def hcolor(hh):
    t = max(0.0, min(1.0, hh / 300.0))
    # blue (low) -> cyan -> green -> yellow -> red (high)
    stops = [(0.0, (70, 90, 200)), (0.25, (60, 170, 210)), (0.5, (120, 200, 110)), (0.75, (235, 215, 90)), (1.0, (225, 90, 70))]
    for i in range(len(stops) - 1):
        a, b = stops[i], stops[i + 1]
        if t <= b[0]:
            u = (t - a[0]) / (b[0] - a[0])
            return tuple(int(a[1][k] + (b[1][k] - a[1][k]) * u) for k in range(3))
    return stops[-1][1]

def render_plan(m, path, paths=None):
    S = 9
    mg = 4
    img = Img(GW * S + 2 * mg + 190, GH * S + 2 * mg, (245, 244, 240))
    for y in range(GH):
        for x in range(GW):
            c = m.ch[y][x]
            X, Y = mg + x * S, mg + y * S
            if c == '#': col = (45, 48, 56)
            elif c in 'wk': col = (245, 140, 30)
            elif c in 'cCF': col = (150, 105, 70)
            else:
                col = hcolor(m.h[y][x])
                if c in 'TD': col = tuple(int(v * 0.8 + 255 * 0.0) for v in col)
            img.rect(X, Y, X + S, Y + S, col)
            if c in 'AB' and ((x + y) % 2 == 0): img.rect(X + 3, Y + 3, X + 5, Y + 5, (255, 255, 255))
            if c == 'C': img.rect(X + 2, Y + 2, X + S - 2, Y + S - 2, (110, 70, 40))
            if c == 'F': img.rect(X + 2, Y + 2, X + S - 2, Y + S - 2, (70, 120, 200))
    # grid hint every 10 cells
    for i in range(0, GW, 10): img.rect(mg + i * S, mg, mg + i * S + 1, mg + GH * S, (0, 0, 0, ) if False else (255, 255, 255)) if False else None
    if paths:
        for pth, col in paths:
            for (x, y) in pth: img.rect(mg + int(x * S + S / 2) - 1, mg + int(y * S + S / 2) - 1, mg + int(x * S + S / 2) + 2, mg + int(y * S + S / 2) + 2, col)
    for name, (x, y) in m.points.items():
        lab = name if len(name) <= 3 else name[:3]
        img.text(mg + int(x * S), mg + int(y * S) - 4, lab, (255, 255, 255), 1)
    for k in ('T', 'D'):
        for (x, y, _) in m.spawns[k]:
            img.rect(mg + int(x * S) + 2, mg + int(y * S) + 2, mg + int(x * S) + 6, mg + int(y * S) + 6, (20, 200, 20) if k == 'T' else (20, 60, 230))
    for txt, (x, y), sc in (('A', (84, 19), 10), ('B', (84, 80), 10), ('ATTACK', (3, 47), 3), ('DEFENCE', (96, 47), 3), ('MID', (44, 49), 5),
                            ('A MAIN', (36, 21), 2), ('B MAIN', (36, 78), 2), ('GARDEN', (62, 5), 2), ('SHORT', (70, 35), 2), ('LINK', (101, 31), 2), ('HEAVEN', (86, 12), 2)):
        img.text(mg + int(x * S), mg + int(y * S), txt, (20, 20, 20), sc)
    # legend
    lx = mg * 2 + GW * S
    img.text(lx, 8, 'HEIGHT CM', (0, 0, 0), 2)
    for i in range(0, 301, 20):
        yy = 30 + i // 20 * 14
        img.rect(lx, yy, lx + 24, yy + 12, hcolor(i)); img.text(lx + 30, yy + 1, str(i), (0, 0, 0), 2)
    img.rect(lx, 360, lx + 24, 372, (245, 140, 30)); img.text(lx + 30, 361, 'BREAKABLE', (0, 0, 0), 2)
    img.rect(lx, 380, lx + 24, 392, (150, 105, 70)); img.text(lx + 30, 381, 'COVER', (0, 0, 0), 2)
    img.rect(lx, 400, lx + 24, 412, (45, 48, 56)); img.text(lx + 30, 401, 'WALL', (0, 0, 0), 2)
    img.rect(lx, 420, lx + 24, 432, (70, 120, 200)); img.text(lx + 30, 421, 'FOUNTAIN', (0, 0, 0), 2)
    img.text(lx, 450, 'GRID 10 M', (0, 0, 0), 2)
    img.save(path)


def analyse(m, verbose=True):
    out = {}
    sp = 1.0
    d0 = dijkstra(m, (int(m.points['T'][0]), int(m.points['T'][1])))
    d1 = dijkstra(m, (int(m.points['D'][0]), int(m.points['D'][1])))
    sec = lambda d: d / (RUN_CMS / 100.0)
    rows = []
    def T(name, dist, key, lo, hi):
        pt = m.points[key]; v = dist.get((int(pt[0]), int(pt[1])))
        t = None if v is None else sec(v)
        rows.append((name, lo, hi, t, None if v is None else v))
    for k in ('gateA', 'gateM', 'gateB'): T('atk->gate ' + k, d0, k, 9, 12)
    for k in ('A_main', 'A_garden', 'A_short', 'B_main', 'B_garden', 'B_short'): T('atk->entrance ' + k, d0, k, 14, 17)
    d2 = dijkstra(m, (int(m.points['D2'][0]), int(m.points['D2'][1])))
    T('def(north)->site AS', d1, 'PlantA', 5, 7); T('def(south)->site BS', d2, 'PlantB', 5, 7)
    T('def(south)->site AS (far)', d2, 'PlantA', 5, 99); T('def(north)->site BS (far)', d1, 'PlantB', 5, 99)
    # rotation
    def blocked(zs):
        mm = Map(); mm.ch = [r[:] for r in m.ch]; mm.h = m.h; mm.zone = m.zone
        for y in range(GH):
            for x in range(GW):
                if m.zone[y][x] in zs and m.ch[y][x] not in 'AB': mm.ch[y][x] = '#'
        return mm
    a = (int(m.points['PlantA'][0]), int(m.points['PlantA'][1])); b = (int(m.points['PlantB'][0]), int(m.points['PlantB'][1]))
    da = dijkstra(blocked({8, 12}), a); rows.append(('rot A<->B via defence', 13, 17, sec(da.get(b, 1e9)), da.get(b)))
    dm = dijkstra(blocked({9, 1}), a); rows.append(('rot A<->B via mid', 10, 13, sec(dm.get(b, 1e9)), dm.get(b)))
    out['times'] = rows
    # chokes
    cw = {}
    for n, (x0, y0, x1, y1) in m.chokes.items():
        cw[n] = sum(1 for y in range(y0, y1 + 1) for x in range(x0, x1 + 1) if walkable(m, x, y))
    out['chokes'] = cw
    # reachability
    reach = [(x, y) for y in range(GH) for x in range(GW) if walkable(m, x, y) and (x, y) not in d0]
    out['unreach'] = len(reach); out['unreach_cells'] = reach[:20]
    tot = sum(1 for y in range(GH) for x in range(GW) if walkable(m, x, y))
    out['walkable'] = tot
    # step audit
    cliffs = []; drops = 0
    for y in range(GH):
        for x in range(GW):
            if not walkable(m, x, y): continue
            for dx, dy in ((1, 0), (0, 1)):
                nx, ny = x + dx, y + dy
                if walkable(m, nx, ny):
                    dd = abs(m.h[ny][nx] - m.h[y][x])
                    if dd > DROP_MAX: cliffs.append((x, y, nx, ny, dd))
                    elif dd > STEP_UP: drops += 1
    out['cliffs'] = cliffs; out['drops'] = drops
    # spawn exposure
    Tc = [(x, y) for (x, y) in region(m, 'T') if (x + y) % 2 == 0]
    Dc = [(x, y) for (x, y) in region(m, 'D') if (x + y) % 2 == 0]
    targets = {}
    for k in ('gateA', 'gateM', 'gateB', 'A_main', 'A_garden', 'A_short', 'A_link', 'B_main', 'B_garden', 'B_short', 'B_link'): targets[k] = m.points[k]
    for n, (x0, y0, x1, y1) in m.chokes.items():
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1): targets[n + '@%d,%d' % (x, y)] = (x, y)
    expo = {}
    for nm, (tx, ty) in targets.items():
        for tag, cells in (('T', Tc), ('D', Dc)):
            if tag == 'D' and nm in ('gateA', 'gateM', 'gateB'): continue   # gates are attack contact points
            for (x, y) in cells:
                if los(m, (x, y), (int(tx), int(ty))): expo.setdefault(tag + '>' + nm.split('@')[0], 0); expo[tag + '>' + nm.split('@')[0]] += 1
    out['expo'] = expo
    ts = 0
    for (x, y) in Tc[::3]:
        for (x2, y2) in Dc[::3]:
            if los(m, (x, y), (x2, y2)): ts += 1
    out['spawn2spawn'] = ts
    ll = longest_lines(m, step=3, angles=24)
    out['lines'] = ll[:400]
    return out


def report(m, out):
    print('--- times (run %.1f m/s)' % (RUN_CMS / 100))
    for (n, lo, hi, t, d) in out['times']:
        ok = t is not None and lo - 0.5 <= t <= hi + 0.5
        print('%-26s target %2d-%2d s  got %s  (%s m) %s' % (n, lo, hi, '%.1f' % t if t else 'NONE', '%.0f' % d if d else '-', 'ok' if ok else '<<< MISS'))
    print('chokes', out['chokes'])
    print('walkable %d, unreachable (breakables closed) %d %s' % (out['walkable'], out['unreach'], out['unreach_cells'][:6]))
    print('cliffs (>180 adjacent walkable):', len(out['cliffs']), out['cliffs'][:6], ' one-way drops:', out['drops'])
    print('spawn exposure:', out['expo'], ' spawn<->spawn LOS pairs:', out['spawn2spawn'])
    seen = []
    for (r, x, y, a) in out['lines']:
        if any(abs(x - sx) < 14 and abs(y - sy) < 14 for (_, sx, sy, _) in seen): continue
        seen.append((r, x, y, a))
        if len(seen) >= 8: break
    print('longest sight lines (m, from x,y, angle):', [(round(r), x, y, int(a)) for (r, x, y, a) in seen])


def final_ramps(m):
    out = []
    for i, r in enumerate(m.ramps):
        cells = [(x, y) for y in range(r['y0'], r['y1'] + 1) for x in range(r['x0'], r['x1'] + 1)]
        own = sum(1 for (x, y) in cells if m.rid[y][x] == i)
        if own == len(cells): out.append(r)
        elif own > 0: print('WARN ramp %d partly overwritten (%d/%d): %s' % (i, own, len(cells), r))
    return out


def emit(m):
    ramps = final_ramps(m)
    # make cells of dropped ramps flat at their own height (they stay as written)
    zs = ''.join(chr(48 + z) for z in range(0, 13))
    L = []
    L.append('// GENERATED by Scripts/map_layout.py - do not edit by hand.')
    L.append('static const char* const GTerrain[GH] = {')
    for y in range(GH): L.append('\t"' + ''.join(m.ch[y]) + '",')
    L.append('};')
    L.append('static const char* const GZone[GH] = {')
    for y in range(GH): L.append('\t"' + ''.join(chr(48 + m.zone[y][x]) for x in range(GW)) + '",')
    L.append('};')
    L.append('static const int16 GHeight[GW * GH] = {')
    for y in range(GH): L.append('\t' + ','.join(str(int(round(m.h[y][x]))) for x in range(GW)) + ',')
    L.append('};')
    L.append('static const FRampDef GRamps[] = {')
    for r in ramps: L.append('\t{ %d, %d, %d, %d, \'%s\', %d, %d },' % (r['x0'], r['y0'], r['x1'], r['y1'], r['dir'], r['h0'], r['h1']))
    L.append('};')
    L.append('static const FPointDef GPoints[] = {')
    for n, (x, y) in m.points.items(): L.append('\t{ "%s", %.2ff, %.2ff },' % (n, x + 0.5, y + 0.5))
    L.append('};')
    L.append('static const FChokeDef GChokes[] = {')
    for n, (x0, y0, x1, y1) in m.chokes.items(): L.append('\t{ "%s", %d, %d, %d, %d },' % (n, x0, y0, x1, y1))
    L.append('};')
    for k in ('T', 'D'):
        L.append('static const FSpawnDef GSpawn%s[] = {' % k)
        for (x, y, yaw) in m.spawns[k]: L.append('\t{ %.2ff, %.2ff, %.1ff },' % (x, y, yaw))
        L.append('};')
    L.append('static const FCamDef GCams[] = {')
    for (n, x, y, yaw, pit) in m.cams: L.append('\t{ "%s", %.2ff, %.2ff, %.1ff, %.1ff },' % (n, x, y, yaw, pit))
    L.append('};')
    L.append('static const char* const GZoneNames[] = { ' + ', '.join('"%s"' % ZN[i] for i in range(13)) + ' };')
    open(os.path.join(ROOT, 'Source', 'Overprint', 'OPMapLayout.inc'), 'w', encoding='utf8', newline='\n').write('\n'.join(L) + '\n')
    open(os.path.join(ROOT, 'Source', 'Overprint', 'OPMapConst.h'), 'w', encoding='utf8', newline='\n').write(
        '// GENERATED by Scripts/map_layout.py - map size constants shared by all code.\n#pragma once\n#include "CoreMinimal.h"\n'
        'namespace OPMapData\n{\n\tconstexpr int32 GW = %d;\n\tconstexpr int32 GH = %d;\n\tconstexpr float CellCm = %.1ff;\n\tconstexpr int32 ZoneCount = 13;\n\tconstexpr float RunSpeedCmS = %.1ff;\n}\n' % (GW, GH, CELL, RUN_CMS))
    js = dict(gw=GW, gh=GH, cell_cm=CELL, terrain=[''.join(r) for r in m.ch], zone=m.zone, height_cm=[[int(round(v)) for v in r] for r in m.h],
              ramps=ramps, points={k: [v[0] + .5, v[1] + .5] for k, v in m.points.items()}, chokes=m.chokes, spawns=m.spawns, cams=m.cams,
              breakables=m.breaks, zone_names=ZN)
    json.dump(js, open(os.path.join(ROOT, 'Scripts', 'map_layout.json'), 'w'))


def main():
    m = layout()
    render_plan(m, os.path.join(ROOT, 'Saved', 'Shots', 'plan.png'))
    emit(m)
    out = analyse(m)
    report(m, out)

if __name__ == '__main__':
    main()
