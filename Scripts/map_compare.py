"""Pictures of the layout change: python Scripts/map_compare.py <out folder>   (porownanie.png, czasy.png, linie.png)"""
import sys, os, importlib, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
def load(v):
    os.environ['OP_LAYOUT'] = v
    for n in ('map_design', 'map_layout'): sys.modules.pop(n, None)
    L = importlib.import_module('map_layout'); return L, L.layout()
L1, m1 = load('1'); L2, m2 = load('2'); D = L2.design
out = sys.argv[1]; S = 12
insx = {p + D._n(p, D.INS_X, 0) - p - n + i for (p, n) in D.INS_X for i in range(n)}
insy = {p + D._n(p, D.INS_Y, 0) - p - n + i for (p, n) in D.INS_Y for i in range(n)}
NEW = {'schodki', 'przesmyk', 'warsztat', 'taras'}
def draw(img, L, m, ox, oy, mark):
    for y in range(L.GH):
        for x in range(L.GW):
            c = m.ch[y][x]; X, Y = ox + x * S, oy + y * S
            if c == '#': col = (40, 43, 52)
            elif c in 'wk': col = (245, 140, 30)
            elif c == 'C': col = (95, 55, 30)
            elif c in 'cF': col = (185, 135, 90)
            else: col = L.hcolor(m.h[y][x])
            if mark and c not in '#wk':
                if L.akey(m, x, y) in NEW: col = tuple(int(v * .45 + w * .55) for v, w in zip(col, (255, 250, 120)))
                elif x in insx or y in insy: col = tuple(int(v * .6 + 255 * .4) for v in col)
            img.rect(X, Y, X + S - 1, Y + S - 1, col)
            if c in 'AB' and (x + y) % 2 == 0: img.rect(X + 5, Y + 5, X + 7, Y + 7, (255, 255, 255))
    for k in 'TD':
        for (x, y, _) in m.spawns[k]: img.rect(ox + int(x * S) - 3, oy + int(y * S) - 3, ox + int(x * S) + 3, oy + int(y * S) + 3, (20, 200, 20) if k == 'T' else (20, 60, 230))
    cen = {}
    for y in range(L.GH):
        for x in range(L.GW):
            i = m.area[y][x]
            if i: c = cen.setdefault(i, [0, 0, 0]); c[0] += x; c[1] += y; c[2] += 1
    for i, (sx, sy, n) in cen.items():
        t = L.design.AREAS[i - 1][1].replace('_', ' '); X = ox + int(sx / n * S) - len(t) * 4; Y = oy + int(sy / n * S)
        img.rect(X - 2, Y - 2, X + len(t) * 8, Y + 12, (20, 20, 28)); img.text(X, Y, t, (255, 255, 255), 2)
def line(img, ox, oy, a, b, col, w=1):
    n = int(max(abs(a[0] - b[0]), abs(a[1] - b[1])) * S) + 1
    for i in range(n + 1):
        t = i / n; x = ox + int((a[0] + (b[0] - a[0]) * t) * S); y = oy + int((a[1] + (b[1] - a[1]) * t) * S); img.rect(x - w, y - w, x + w + 1, y + w + 1, col)
W1, H1, W2, H2 = L1.GW * S, L1.GH * S, L2.GW * S, L2.GH * S
img = L2.Img(W1 + W2 + 60, H2 + 70, (245, 244, 240))
img.text(20, 14, 'V1  %dX%d M  %d M2 TO WALK' % (L1.GW, L1.GH, L1.analyse(m1)['walkable']), (0, 0, 0), 5)
o2 = L2.analyse(m2)
img.text(W1 + 40, 14, 'V2  %dX%d M  %d M2   LIGHT  LONGER  YELLOW  NEW' % (L2.GW, L2.GH, o2['walkable']), (0, 0, 0), 5)
draw(img, L1, m1, 20, 50, False); draw(img, L2, m2, W1 + 40, 50, True); img.save(os.path.join(out, 'porownanie.png'))
# routes and times
img = L2.Img(W2 + 40, H2 + 40, (245, 244, 240)); draw(img, L2, m2, 20, 20, False)
def route(dist, end, col, lab):
    cur = (int(end[0]), int(end[1])); d = dist[cur]; e = cur
    while dist[cur] > .5:
        nx = min(((cur[0] + a, cur[1] + b) for a, b in L2.NB if (cur[0] + a, cur[1] + b) in dist and L2.edge_ok(m2, cur[0] + a, cur[1] + b, *cur)), key=lambda c: dist[c] + math.hypot(c[0] - cur[0], c[1] - cur[1]))
        if dist[nx] >= dist[cur]: break
        line(img, 20, 20, (cur[0] + .5, cur[1] + .5), (nx[0] + .5, nx[1] + .5), col, 1); cur = nx
    t = lab + ' %.1f' % (d / 5.6); X, Y = 20 + int(e[0] * S) - 20, 20 + int(e[1] * S) + 8
    img.rect(X - 3, Y - 3, X + len(t) * 12, Y + 18, col); img.text(X, Y, t, (255, 255, 255), 3)
P = m2.points; ip = lambda k: (int(P[k][0]), int(P[k][1]))
dT = L2.dijkstra(m2, ip('T'))
for k in ('A_main', 'A_garden', 'A_short', 'B_main', 'B_garden', 'B_short', 'gateM'): route(dT, P[k], (200, 60, 20), k[0:3] if k == 'gateM' else k.split('_')[1])
for p, dst in (('D', 'PlantA'), ('D2', 'PlantB')): route(L2.dijkstra(m2, ip(p)), P[dst], (30, 60, 200), 'DEF')
img.save(os.path.join(out, 'czasy.png'))
# sight lines from 38 m
img = L2.Img(W2 + 40, H2 + 40, (245, 244, 240)); draw(img, L2, m2, 20, 20, False); seen = []
al = []
for y in range(L2.GH):
    for x in range(L2.GW):
        if L2.walkable(m2, x, y):
            for k in range(120):
                a = math.radians(k * 3); r = 0.
                while m2.ch[int(y + .5 + math.sin(a) * (r + .5))][int(x + .5 + math.cos(a) * (r + .5))] not in L2.LOSBLOCK: r += .5
                if r >= 36: al.append((r, x + .5, y + .5, x + .5 + math.cos(a) * r, y + .5 + math.sin(a) * r))
al.sort(reverse=True)
for l in al:
    if any((abs(l[1] - s[1]) + abs(l[2] - s[2]) < 9 and abs(l[3] - s[3]) + abs(l[4] - s[4]) < 9) or (abs(l[1] - s[3]) + abs(l[2] - s[4]) < 9 and abs(l[3] - s[1]) + abs(l[4] - s[2]) < 9) for s in seen): continue
    seen.append(l)
for l in seen:
    col = (230, 30, 30) if l[0] >= 50 else (250, 120, 0) if l[0] >= 42 else (250, 220, 60)
    line(img, 20, 20, l[1:3], l[3:5], col, 0); img.text(20 + int((l[1] * .6 + l[3] * .4) * S), 20 + int((l[2] * .6 + l[4] * .4) * S), '%d' % l[0], col, 3)
img.save(os.path.join(out, 'linie.png')); print('max line', al[0], 'drawn', len(seen))
