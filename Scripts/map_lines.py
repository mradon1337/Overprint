"""Fine check of the layout: long sight lines by area and narrow places.  python Scripts/map_lines.py [min length]"""
import sys, math, collections
import map_layout as L
m = L.layout(); lim = float(sys.argv[1]) if len(sys.argv) > 1 else 42.0
res = collections.OrderedDict(); allr = []
for y in range(L.GH):
    for x in range(L.GW):
        if not L.walkable(m, x, y): continue
        for k in range(120):
            a = math.pi * 2 * k / 120; dx, dy = math.cos(a), math.sin(a); r = 0.0
            while True:
                r += 0.5; cx = int(math.floor(x + .5 + dx * r)); cy = int(math.floor(y + .5 + dy * r))
                if m.ch[cy][cx] in L.LOSBLOCK: break
            if r >= lim:
                r2 = r - 1.0; e = (int(x + .5 + dx * r2), int(y + .5 + dy * r2)); allr.append((r, x, y, k * 3, e))
allr.sort(reverse=True)
for (r, x, y, a, e) in allr:
    key = (L.akey(m, x, y), L.akey(m, *e)); res.setdefault(key, [0, r, x, y, a, e]); res[key][0] += 1
for k, v in res.items(): print('%-12s -> %-12s n=%4d  %4.1f m from %d,%d angle %d to %s' % (*k, *v))
nar = []
for y in range(1, L.GH - 1):
    for x in range(1, L.GW - 1):
        if not L.walkable(m, x, y): continue
        for (dx, dy) in ((1, 0), (0, 1)):
            if not L.walkable(m, x - dx, y - dy) and not L.walkable(m, x + dx, y + dy): nar.append((x, y, L.akey(m, x, y)))
print('one cell wide:', nar)
