#!/usr/bin/env python
"""Overprint big map - layout source of truth (stage 1, blockout).

Run:  python Scripts/map_layout.py            (writes OPMapConst.h, OPMapLayout.inc, Scripts/map_layout.json, Saved/Shots/plan.png, prints metrics)
Axes: x grows east (attack spawn in the west, defence in the east), y grows south (site A north = small y, site B south).
One cell = 1 m.  Heights in cm.  Everything C++ needs is generated; no map literals live in C++.
"""
import json, math, os, struct, sys, zlib, heapq, random

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
CELL = 100.0
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import map_design as design
GW, GH = design.size()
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
        s.area = [[0] * GW for _ in range(GH)]   # area id per cell (1-based index into D.AREAS, 0 = none)
        s.bh = [[0] * GW for _ in range(GH)]     # building height in metres on wall cells that touch open space
        s.cut = [['0'] * GW for _ in range(GH)]  # 45 degree corner cuts on wall cells: a/b/c/d = wall in NW/NE/SW/SE
        s.props = []; s.landmarks = {}; s.trees = []; s.arches = []; s.doors = []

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

    def paint(s, key, x0, y0, x1, y1):
        import map_design as _D
        i = _D.KEY2ID[key]
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                if 0 < x < GW - 1 and 0 < y < GH - 1 and s.ch[y][x] != '#': s.area[y][x] = i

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
    m = design.build(Map())
    finish(m)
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


# ------------------------------------------------------------------------------------------------ finishing: areas, building heights, cuts, spawns
def solid(m, x, y): return not (0 <= x < GW and 0 <= y < GH) or m.ch[y][x] == '#'
def isopen(m, x, y): return 0 <= x < GW and 0 <= y < GH and m.ch[y][x] != '#'
def akey(m, x, y):
    i = m.area[y][x] if 0 <= x < GW and 0 <= y < GH else 0
    return design.AREAS[i - 1][1] if i else 'none'
def hash01(a, b, c=0):
    h = (a * 73856093) ^ (b * 19349663) ^ (c * 83492791); h &= 0xffffffff
    h ^= h >> 13; h = (h * 0x5bd1e995) & 0xffffffff; h ^= h >> 15
    return (h & 0xffffff) / 16777216.0
DIRV = {'N': (0, -1), 'S': (0, 1), 'E': (1, 0), 'W': (-1, 0)}
YAWOF = {'N': -90.0, 'S': 90.0, 'E': 0.0, 'W': 180.0}


def free_dist(m, x, y, yaw, cap=30.0):
    """metres of free sight from cell centre (x,y) along yaw (degrees, 0 = east, 90 = south)"""
    a = math.radians(yaw); dx, dy = math.cos(a), math.sin(a); r = 0.0
    while r < cap:
        r += 0.5
        cx = int(math.floor(x + dx * r)); cy = int(math.floor(y + dy * r))
        if not (0 <= cx < GW and 0 <= cy < GH) or m.ch[cy][cx] in LOSBLOCK: return r - 0.5
    return cap


def fill_areas(m):
    from collections import deque
    q = deque((x, y) for y in range(GH) for x in range(GW) if m.area[y][x])
    while q:
        x, y = q.popleft()
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            nx, ny = x + dx, y + dy
            if 0 <= nx < GW and 0 <= ny < GH and m.ch[ny][nx] != '#' and not m.area[ny][nx]:
                m.area[ny][nx] = m.area[y][x]; q.append((nx, ny))


def buildings(m):
    towers = [(m.landmarks[k][0], m.landmarks[k][1]) for k in m.landmarks if m.landmarks[k][2] in ('clock_tower', 'corner_tower', 'water_tower', 'chimney', 'crane')]
    for y in range(GH):
        for x in range(GW):
            if m.ch[y][x] != '#': continue
            nb = [(x + dx, y + dy) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1))]
            op = [(a, b) for (a, b) in nb if isopen(m, a, b) and m.area[b][a]]
            if not op: continue
            a, b = op[0]; ak = akey(m, a, b)
            if ak in design.LOW_AREAS: h = 4
            elif ak in ('baza', 'garaz'): h = 6
            else: h = [5, 5, 6, 6, 7, 8][int(hash01(m.area[b][a], x // 7, y // 7) * 6) % 6]
            if any(abs(x - tx) <= 4 and abs(y - ty) <= 4 for (tx, ty) in towers) and ak not in design.LOW_AREAS: h = 9
            m.bh[y][x] = h


def cuts(m):
    chokes = list(m.chokes.values())
    placed = []
    orient = {'a': ((-1, 0), (0, -1), (-1, -1), (1, 0), (0, 1), (1, 1)), 'b': ((1, 0), (0, -1), (1, -1), (-1, 0), (0, 1), (-1, 1)),
              'c': ((-1, 0), (0, 1), (-1, 1), (1, 0), (0, -1), (1, -1)), 'd': ((1, 0), (0, 1), (1, 1), (-1, 0), (0, -1), (-1, -1))}
    skip_areas = {'baza', 'garaz', 'zjazd', 'site_a', 'heaven', 'tunel_a', 'arkady', 'ogrod', 'okno'}
    for y in range(2, GH - 2):
        for x in range(2, GW - 2):
            if m.ch[y][x] != '#' or m.bh[y][x] == 0: continue
            for o, (w1, w2, w3, o1, o2, o3) in orient.items():
                if not all(solid(m, x + d[0], y + d[1]) and m.ch[y + d[1]][x + d[0]] == '#' for d in (w1, w2, w3)): continue
                ok = True; ar = set()
                for d in (o1, o2, o3):
                    cx, cy = x + d[0], y + d[1]
                    if m.ch[cy][cx] not in '.ABTD' or m.rid[cy][cx] >= 0: ok = False; break
                    ar.add(akey(m, cx, cy))
                if not ok or len(ar) != 1 or ar & skip_areas: continue
                fl = {m.h[y + d[1]][x + d[0]] for d in (o1, o2, o3)}
                if len(fl) != 1: continue
                if any(abs(x - px) <= 2 and abs(y - py) <= 2 for (px, py) in placed): continue
                if any(x0 - 3 <= x <= x1 + 3 and y0 - 3 <= y <= y1 + 3 for (x0, y0, x1, y1) in chokes): continue
                if any(m.ch[y + dy][x + dx] in 'wk' for dx in range(-2, 3) for dy in range(-2, 3)): continue
                if hash01(x, y, 5) > 0.7: continue
                m.cut[y][x] = o; placed.append((x, y)); break


def aim_spawn(m, x, y, goal):
    gy, gx = goal[1] - y, goal[0] - x
    base = math.degrees(math.atan2(gy, gx)); best = None
    for k in range(24):
        yaw = k * 15.0
        dd = abs((yaw - base + 180) % 360 - 180)
        if dd > 100: continue
        sc = min(min(free_dist(m, x, y, yaw + w, 16.0) for w in (-10.0, 0.0, 10.0)), 14.0) - dd * 0.04
        if best is None or sc > best[0]: best = (sc, yaw)
    return best[1]


def spawns(m):
    m.spawns = {'T': [], 'D': []}
    for r in range(4):
        for c in range(6):
            x, y = 4.5 + c * 2.0, design.FY(43.5 + r * 4.0)
            m.spawns['T'].append((x, y, aim_spawn(m, x, y, (design.FX(20.0), design.FY(49.5)))))
    for (y, goal) in ((48.5, (102.0, 42.0)), (49.5, (102.0, 42.0)), (51.5, (106.0, 58.0)), (52.5, (106.0, 58.0))):
        y = design.FY(y + 0.01) - 0.01   # rows on the middle of the repeated cell go to the far side
        for c in range(4):
            x = design.FX(101.5) + c * 2.0
            m.spawns['D'].append((x, y, aim_spawn(m, x, y, (design.FX(goal[0]), design.FY(goal[1])))))


def finish(m):
    fill_areas(m); buildings(m); cuts(m); spawns(m)


# ------------------------------------------------------------------------------------------------ dressing slots
def make_slots(m):
    S = []
    def add(kind, tag, x, y, z, yaw=0.0, ln=0.0, h=0.0, info='', area=None):
        ak = area or akey(m, int(x), int(y))
        S.append(dict(id=len(S), kind=kind, tag=tag, area=ak, x=round(x, 2), y=round(y, 2), z=int(z), yaw=yaw, len=round(ln, 2), h=round(h, 2), info=info))
        return len(S) - 1
    # --- wall segments (face looks into the open space), chunks of at most 10 m
    runs = []
    for f in 'NSEW':
        dx, dy = DIRV[f]            # direction from the open cell to the wall
        face = {'N': 'S', 'S': 'N', 'E': 'W', 'W': 'E'}[f]
        alongx = f in 'NS'
        outer = range(GH) if alongx else range(GW)
        inner = range(GW) if alongx else range(GH)
        for o in outer:
            cur = None
            for i in list(inner) + [None]:
                ok = False
                if i is not None:
                    x, y = (i, o) if alongx else (o, i)
                    if isopen(m, x, y) and solid(m, x + dx, y + dy) and 0 <= x + dx < GW and 0 <= y + dy < GH and m.ch[y + dy][x + dx] == '#':
                        key = (akey(m, x, y), m.bh[y + dy][x + dx], int(m.h[y][x]), m.cut[y + dy][x + dx] != '0')
                        ok = True
                if ok and cur and cur['key'] == key and cur['b'] == i - 1: cur['b'] = i
                else:
                    if cur: runs.append(cur)
                    cur = dict(f=face, o=o, a=i, b=i, key=key, alongx=alongx, dx=dx, dy=dy) if ok else None
        # (final flush happens through the None sentinel)
    segs = []
    for r in runs:
        a, b = r['a'], r['b']
        while a <= b:
            e = min(b, a + 9)
            if b - e in (1, 2): e = b
            segs.append(dict(r=r, a=a, b=e)); a = e + 1
    seg_at = {}
    for k, sg in enumerate(segs):
        r = sg['r']
        for i in range(sg['a'], sg['b'] + 1):
            x, y = (i, r['o']) if r['alongx'] else (r['o'], i)
            seg_at[(r['f'], x, y)] = k
    perp = {'N': 'W', 'S': 'E', 'E': 'N', 'W': 'S'}
    wallids = []
    for k, sg in enumerate(segs):
        r = sg['r']; f = r['f']; alongx = r['alongx']; dx, dy = r['dx'], r['dy']
        ln = sg['b'] - sg['a'] + 1
        def cell(i): return (i, r['o']) if alongx else (r['o'], i)
        ends = []
        for side in (-1, 1):
            i = sg['a'] - 1 if side < 0 else sg['b'] + 1
            cx, cy = cell(i)
            ix, iy = cell(sg['a'] if side < 0 else sg['b'])
            if alongx: pf_in = 'E' if side < 0 else 'W'; pf_out = 'W' if side < 0 else 'E'
            else: pf_in = 'S' if side < 0 else 'N'; pf_out = 'N' if side < 0 else 'S'
            if not isopen(m, cx, cy):
                ends.append(('inner', seg_at.get((pf_in, ix, iy), -1)))
            elif (f, cx, cy) in seg_at:
                ends.append(('flat', seg_at[(f, cx, cy)]))
            elif isopen(m, cx + dx, cy + dy):
                ends.append(('outer', seg_at.get((pf_out, cx + dx, cy + dy), -1)))
            else:
                ends.append(('flat', -1))
        c0 = cell(sg['a']); c1 = cell(sg['b'])
        cx_, cy_ = (c0[0] + c1[0]) / 2.0 + 0.5, (c0[1] + c1[1]) / 2.0 + 0.5
        wx, wy = cx_ + dx * 0.5, cy_ + dy * 0.5     # wall face centre (cell coordinates)
        bh = r['key'][1]
        low = r['key'][0] in design.LOW_AREAS
        info = 'bh=%d;c0=%s;c1=%s;n0=%d;n1=%d;%s' % (bh, ends[0][0], ends[1][0], ends[0][1], ends[1][1], 'low' if low else 'house')
        sid = add('wall', r['key'][0], wx, wy, r['key'][2], YAWOF[f], ln, bh, info, area=r['key'][0])
        sg['sid'] = sid; sg['wx'], sg['wy'] = wx, wy; sg['ln'] = ln; sg['bh'] = bh
        wallids.append(sid)
    # --- windows / shop doors / awnings / balconies on house walls facing streets
    noglass = {'baza', 'garaz', 'zjazd', 'przejazd', 'okno'}
    for sg in segs:
        r = sg['r']; f = r['f']; bh = sg['bh']; ar = r['key'][0]
        if ar in noglass or ar in design.LOW_AREAS or sg['ln'] < 3 or bh < 5: continue
        ux, uy = (1, 0) if r['alongx'] else (0, 1)
        fl = r['key'][2]
        ln = sg['ln']; base = (sg['wx'] - ux * ln / 2.0, sg['wy'] - uy * ln / 2.0)
        n = 0
        t = 1.5
        while t < ln - 0.9:
            px, py = base[0] + ux * t, base[1] + uy * t
            if n % 3 == 1 and ln >= 6:
                add('door', 'shop', px, py, fl, YAWOF[f], 1.2, 2.4, 'ground', ar)
            else:
                add('window', 'ground', px, py, fl + 120, YAWOF[f], 1.1, 1.4, 'sill=120', ar)
            if bh >= 7: add('window', 'upper', px, py, fl + 120 + 300, YAWOF[f], 1.1, 1.4, 'sill=420', ar)
            if bh >= 8 and n % 3 == 0 and ar in ('szewska', 'rzeznicza', 'kolanko', 'targ', 'plac', 'rynek', 'sklad', 'kreta'):
                add('balcony', 'house', px, py, fl + 300, YAWOF[f], 2.0, 1.1, '', ar)
            n += 1; t += 3.0
        if ln >= 5 and ar in ('szewska', 'rzeznicza', 'kolanko', 'targ', 'plac', 'rynek', 'sklad', 'sklep', 'a_long', 'dziedziniec'):
            add('awning', 'shop', sg['wx'], sg['wy'], fl + 280, YAWOF[f], min(ln, 6), 0.9, '', ar)
    # --- chamfers
    for y in range(GH):
        for x in range(GW):
            if m.cut[y][x] != '0':
                o = m.cut[y][x]
                fl = max(m.h[y + dy][x + dx] for dx in (-1, 0, 1) for dy in (-1, 0, 1) if isopen(m, x + dx, y + dy))
                add('cut', 'corner', x + 0.5, y + 0.5, fl, {'a': -45.0, 'b': 45.0, 'c': 45.0, 'd': -45.0}[o], 1.414, m.bh[y][x], 'orient=' + o)
    # --- doors
    for (x, y, f, ak) in m.doors:
        add('door', 'room', x + 0.5, y + 0.5, int(m.h[y][x]), YAWOF[f], 2.0, 2.6, 'frame', ak)
    for (kind, x0, y0, x1, y1) in m.breaks:
        if kind == 'w': add('boards', 'breakable', (x0 + x1) / 2.0 + 0.5, (y0 + y1) / 2.0 + 0.5, int(m.h[y0][x0]), 0.0 if x1 - x0 >= y1 - y0 else 90.0, max(x1 - x0, y1 - y0) + 1, 4.0, 'door_or_window')
    for n, (x0, y0, x1, y1) in m.chokes.items():
        add('arch', 'choke', (x0 + x1) / 2.0 + 0.5, (y0 + y1) / 2.0 + 0.5, int(m.h[y0][x0]), 0.0 if (x1 - x0) <= (y1 - y0) else 90.0, 0, 0, n + ';span=%d' % (max(x1 - x0, y1 - y0) + 1))
    for (x, y, span, ax) in m.arches:
        if isopen(m, x, y): add('arch', 'lane', x + 0.5, y + 0.5, int(m.h[y][x]), 0.0 if ax == 'x' else 90.0, span, 0, 'span=%d;axis=%s' % (span, ax))
    # --- props
    for (x, y, w, h, t) in m.props:
        add('prop', t, x + w / 2.0, y + h / 2.0, int(m.h[y][x]), 0.0 if w >= h else 90.0, max(w, h), 1.0 if m.ch[y][x] in 'cF' else 2.0, 'size=%dx%d' % (w, h))
    for k, (x, y, t) in m.landmarks.items():
        add('landmark', t, x + 0.5, y + 0.5, int(m.h[y][x]), 0.0, 0, 0, '', k)
    for (x, y) in m.trees:
        if isopen(m, x, y): add('tree', 'tree', x + 0.5, y + 0.5, int(m.h[y][x]), 0.0, 0, 0, '')
    # --- laundry ropes across narrow lanes between two houses
    ropes = []
    allow = {'pasaz_b', 'szewska', 'kolanko', 'rzeznicza', 'kreta', 'zaulek', 'sklad', 'targ', 'pasaz_a', 'sklep', 'ogrod'}
    for y in range(2, GH - 2, 2):
        x = 1
        while x < GW - 1:
            if isopen(m, x, y) and solid(m, x - 1, y):
                xe = x
                while isopen(m, xe + 1, y): xe += 1
                w = xe - x + 1
                if 4 <= w <= 8 and solid(m, xe + 1, y) and akey(m, x, y) in allow and min(m.bh[y][x - 1], m.bh[y][xe + 1]) >= 5 \
                        and all(abs(y - py) > 9 or abs(x - px) > 9 for (px, py) in ropes):
                    ropes.append((x, y)); add('rope', 'laundry', (x + xe) / 2.0 + 0.5, y + 0.5, int(m.h[y][x]) + 420, 90.0, w, 0, 'span=%d;axis=x' % w)
                x = xe + 1
            else: x += 1
    return S


# ------------------------------------------------------------------------------------------------ extra metrics
def symmetry(m):
    """share of B-half cells equal to the mirrored A-half cell. strict = only cells that are open in at least one of the two."""
    eq = tot = eqs = tots = 0
    for y in range(GH // 2, GH):
        my = GH - 1 - y
        for x in range(GW):
            a = (m.ch[my][x] != '#', int(m.h[my][x]) if m.ch[my][x] != '#' else 0, 'cCFwk'.find(m.ch[my][x]) >= 0)
            b = (m.ch[y][x] != '#', int(m.h[y][x]) if m.ch[y][x] != '#' else 0, 'cCFwk'.find(m.ch[y][x]) >= 0)
            tot += 1; eq += a == b
            if a[0] or b[0]: tots += 1; eqs += a == b
    return eq / tot, eqs / tots


def spawn_view(m):
    out = {}
    for k in ('T', 'D'):
        fr = [free_dist(m, x, y, yaw, 30.0) for (x, y, yaw) in m.spawns[k]]
        out[k] = (min(fr), sum(fr) / len(fr))
    return out


def sight_places(m, out, n=8):
    seen = []
    for (r, x, y, a) in out['lines']:
        if any(abs(x - sx) < 14 and abs(y - sy) < 14 for (_, sx, sy, _) in seen): continue
        seen.append((r, x, y, a))
        if len(seen) >= n: break
    res = []
    for (r, x, y, a) in seen:
        ex = x + 0.5 + math.cos(math.radians(a)) * r; ey = y + 0.5 + math.sin(math.radians(a)) * r
        e = (min(GW - 1, max(0, int(ex))), min(GH - 1, max(0, int(ey))))
        res.append((r, x, y, a, akey(m, x, y), akey(m, e[0], e[1])))
    return res


def approach(m, dist_from_t, key, last=42.0):
    """walk back from an entrance along the shortest route from the attack spawn; report gaps between cover objects on the last 'last' metres"""
    pt = m.points[key]; cur = (int(pt[0]), int(pt[1])); path = [cur]
    while dist_from_t.get(cur, 0) > 0.5 and len(path) < 600:
        best = None
        for i, (dx, dy) in enumerate(NB):
            n = (cur[0] + dx, cur[1] + dy)
            if n in dist_from_t and edge_ok(m, cur[0], cur[1], n[0], n[1]):
                c = dist_from_t[n] + (1.41 if i >= 4 else 1.0)
                if abs(c - dist_from_t[cur]) < 0.2 and (best is None or dist_from_t[n] < dist_from_t[best]): best = n
        if best is None: break
        cur = best; path.append(cur)
    path = path[:int(last * 1.1)]
    marks = []
    for i, (x, y) in enumerate(path):
        near = any(m.ch[y + dy][x + dx] in 'cCFk' for dx in range(-2, 3) for dy in range(-2, 3) if 0 <= x + dx < GW and 0 <= y + dy < GH)
        if near: marks.append(i)
    gaps = [b - a for a, b in zip(marks, marks[1:])]
    first = marks[0] if marks else len(path)
    return (max(gaps) if gaps else len(path)), first, len(marks)


def defender_angles(m, key, sector=30.0):
    """number of 30 degree sectors, seen from an entrance cell, that contain visible site cells 4..40 m away"""
    ch = m.chokes[key]; ex, ey = (ch[0] + ch[2]) / 2.0, (ch[1] + ch[3]) / 2.0
    site = 'A' if key.startswith('A') else 'B'
    bins = {}
    for y in range(GH):
        for x in range(GW):
            if m.ch[y][x] != site: continue
            d = math.hypot(x - ex, y - ey)
            if d < 4 or d > 40: continue
            if los(m, (int(ex), int(ey)), (x, y)):
                b = int(((math.degrees(math.atan2(y - ey, x - ex)) % 360) / sector))
                bins[b] = bins.get(b, 0) + 1
    return len([b for b, c in bins.items() if c >= 3])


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
    # area names (ascii key) at the centre of each area, letters A / B on the sites
    cen = {}
    for y in range(GH):
        for x in range(GW):
            i = m.area[y][x]
            if i: c = cen.setdefault(i, [0, 0, 0]); c[0] += x; c[1] += y; c[2] += 1
    for i, (sx, sy, n) in cen.items():
        key = design.AREAS[i - 1][1].replace('_', ' ')
        cx, cy = sx / n, sy / n
        img.text(mg + int(cx * S) - len(key) * 2, mg + int(cy * S) - 2, key, (255, 255, 255) if key not in ('baza', 'garaz') else (20, 20, 20), 1)
    for txt, (x, y), sc in (('A', (84, 19), 10), ('B', (80, 82), 10)):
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
    out['d0'] = d0
    for k in ('A_main', 'A_garden', 'A_short', 'B_main', 'B_garden', 'B_short'): T('atk->entrance ' + k, d0, k, 14, 17)
    d2 = dijkstra(m, (int(m.points['D2'][0]), int(m.points['D2'][1])))
    # defence rows: every spawn slot of each row to both plants
    pa = (int(m.points['PlantA'][0]), int(m.points['PlantA'][1])); pb = (int(m.points['PlantB'][0]), int(m.points['PlantB'][1]))
    da_ = dijkstra(m, pa); db_ = dijkstra(m, pb)
    rowN = [(x, y) for (x, y, _) in m.spawns['D'] if y < design.FY(50.0)]; rowS = [(x, y) for (x, y, _) in m.spawns['D'] if y > design.FY(50.0)]
    def rowt(row, dd): v = [sec(dd.get((int(x), int(y)), 1e9)) for (x, y) in row]; return min(v), max(v)
    for nm, row, dd, lo, hi in (('def N row -> A (near)', rowN, da_, 5, 7), ('def S row -> B (near)', rowS, db_, 5, 7),
                                ('def N row -> B (far)', rowN, db_, 5, 7.5), ('def S row -> A (far)', rowS, da_, 5, 7.5)):
        mn, mx = rowt(row, dd); rows.append((nm + ' [min..max]', lo, hi, mx, mx * RUN_CMS / 100.0)); out.setdefault('rowt', []).append((nm, mn, mx, lo, hi))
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


def oct_esc(t):
    return ''.join(c if ord(c) < 128 else ''.join('\\%03o' % b for b in c.encode('utf8')) for c in t)


def emit_slots(m, S):
    L = ['// GENERATED by Scripts/map_layout.py - dressing slots (kind, tag, area key, x, y in cell coordinates, z cm, yaw deg, len m, height m, info).']
    L.append('static const FSlotDef GSlots[] = {')
    for s_ in S:
        L.append('\t{ "%s", "%s", "%s", %.2ff, %.2ff, %d, %.1ff, %.2ff, %.2ff, "%s" },' % (s_['kind'], s_['tag'], s_['area'], s_['x'], s_['y'], s_['z'], s_['yaw'], s_['len'], s_['h'], s_['info']))
    L.append('};')
    open(os.path.join(ROOT, 'Source', 'Overprint', 'OPMapSlots.inc'), 'w', encoding='utf8', newline='\n').write('\n'.join(L) + '\n')
    json.dump(dict(cell_m=1.0, origin='cell coordinates, x east, y south, z cm; world = ((x - gw/2) * 100, (y - gh/2) * 100)', gw=GW, gh=GH,
                   areas=[dict(id=i + 1, name=n, key=k) for i, (n, k) in enumerate(design.AREAS)], slots=S),
              open(os.path.join(ROOT, 'Scripts', 'map_slots.json'), 'w', encoding='utf8'), ensure_ascii=False)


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
    L.append('static const char* const GArea[GH] = {')
    for y in range(GH): L.append('\t"' + ''.join(chr(48 + m.area[y][x]) for x in range(GW)) + '",')
    L.append('};')
    L.append('static const char* const GBld[GH] = {   // building height in metres on wall cells (0 = not a visible wall)')
    for y in range(GH): L.append('\t"' + ''.join(str(m.bh[y][x]) for x in range(GW)) + '",')
    L.append('};')
    L.append('static const char* const GCut[GH] = {   // 45 degree corner cuts: a/b/c/d = wall in NW/NE/SW/SE')
    for y in range(GH): L.append('\t"' + ''.join(m.cut[y]) + '",')
    L.append('};')
    L.append('static const char* const GAreaNames[] = { "", ' + ', '.join('"%s"' % oct_esc(n) for n, _ in design.AREAS) + ' };')
    L.append('static const char* const GAreaKeys[] = { "none", ' + ', '.join('"%s"' % k for _, k in design.AREAS) + ' };')
    L.append('constexpr int32 GAreaCount = %d;' % (len(design.AREAS) + 1))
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
        'namespace OPMapData\n{\n\tconstexpr int32 GW = %d;\n\tconstexpr int32 GH = %d;\n\tconstexpr float CellCm = %.1ff;\n\tconstexpr int32 ZoneCount = 13;\n\tconstexpr float RunSpeedCmS = %.1ff;\n' % (GW, GH, CELL, RUN_CMS)
        + '\t// layout 1 -> layout 2, used only through OPMapRemap.h: N new columns (rows) before old column (row) At, copies of At - 1\n'
        '\tconstexpr int32 LayoutVersion = %d, OldGW = %d, OldGH = %d;\n\tstruct FIns { int32 At, N; };\n' % (design.LAYOUT_VERSION, design.OLD_GW, design.OLD_GH)
        + ''.join('\tconstexpr FIns Ins%s[] = { %s };\n\tconstexpr int32 NumIns%s = %d;\n' % (a, ', '.join('{ %d, %d }' % t for t in ins), a, len(ins)) for a, ins in (('X', design.INS_X), ('Y', design.INS_Y)))
        + '}\n')
    js = dict(gw=GW, gh=GH, cell_cm=CELL, terrain=[''.join(r) for r in m.ch], zone=m.zone, height_cm=[[int(round(v)) for v in r] for r in m.h],
              ramps=ramps, points={k: [v[0] + .5, v[1] + .5] for k, v in m.points.items()}, chokes=m.chokes, spawns=m.spawns, cams=m.cams,
              breakables=m.breaks, zone_names=ZN, area=m.area, area_names=design.AREAS, building_h=m.bh, cuts=[''.join(r) for r in m.cut])
    json.dump(js, open(os.path.join(ROOT, 'Scripts', 'map_layout.json'), 'w'))


def main():
    m = layout()
    out = analyse(m)
    render_plan(m, os.path.join(ROOT, 'Saved', 'Shots', 'plan.png'))
    emit(m)
    S = make_slots(m); emit_slots(m, S)
    report(m, out)
    extra_report(m, out, S)


def extra_report(m, out, S):
    print('--- defence rows to sites (min..max s):', [(n, round(a, 1), round(b, 1), lo, hi) for (n, a, b, lo, hi) in out['rowt']])
    sy = symmetry(m); print('symmetry B vs mirrored A: all cells %.1f %%, strict (cells open in either) %.1f %%  (target < 60)' % (sy[0] * 100, sy[1] * 100))
    sv = spawn_view(m); print('spawn view free metres min/avg: T %.1f/%.1f  D %.1f/%.1f (target min >= 7)' % (sv['T'][0], sv['T'][1], sv['D'][0], sv['D'][1]))
    print('sight line places (m, x, y, deg, start area, end area):')
    for p in sight_places(m, out): print('   ', round(p[0]), p[1], p[2], int(p[3]), p[4], p[5])
    for key in ('A_main', 'A_garden', 'A_short', 'B_main', 'B_garden', 'B_short'):
        g, first, n = approach(m, out['d0'], key)
        print('approach %-9s max gap between cover %2d m, first cover %2d m from the entrance, %d cover cells on the last 46 m' % (key, g, first, n))
    print('defender angles (30 deg sectors visible from the entrance, 4-40 m):', {k: defender_angles(m, k) for k in ('A_main', 'A_garden', 'A_short', 'A_link', 'B_main', 'B_garden', 'B_short', 'B_link')})
    ar = {}
    for y in range(GH):
        for x in range(GW):
            if m.area[y][x]: ar[m.area[y][x]] = ar.get(m.area[y][x], 0) + 1
    print('areas %d (cells): %s' % (len(ar), ', '.join('%s %d' % (design.AREAS[i - 1][0], n) for i, n in sorted(ar.items()))))
    kinds = {}
    for s_ in S: kinds[s_['kind']] = kinds.get(s_['kind'], 0) + 1
    print('slots:', kinds, ' cuts:', sum(r.count('a') + r.count('b') + r.count('c') + r.count('d') for r in (''.join(x) for x in m.cut)))


if __name__ == '__main__':
    main()
