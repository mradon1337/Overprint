import re, sys, collections
pat = re.compile(r"OPMEAS LIVE \S+ spd (\d+) crouch (\d) pitch (-?\d+) HH=\d+ col=1 \| head vis X\[(-?\d+)\.\.(-?\d+)\] Y\[(-?\d+)\.\.(-?\d+)\] Z\[(-?\d+)\.\.(-?\d+)\] box X\[(-?\d+)\.\.(-?\d+)\] Y\[(-?\d+)\.\.(-?\d+)\] Z\[(-?\d+)\.\.(-?\d+)\] \| torso vis X\[(-?\d+)\.\.(-?\d+)\] Y\[(-?\d+)\.\.(-?\d+)\] Z\[(-?\d+)\.\.(-?\d+)\] box X\[(-?\d+)\.\.(-?\d+)\] Y\[(-?\d+)\.\.(-?\d+)\] Z\[(-?\d+)\.\.(-?\d+)\]")
cat = collections.defaultdict(list)
for l in open(sys.argv[1], errors="ignore"):
    m = pat.search(l)
    if not m: continue
    v = list(map(int, m.groups())); spd, cr, pt = v[0], v[1], v[2]; h = v[3:15]; t = v[15:27]
    k = ("crouch-" if cr else "") + ("stand" if spd < 20 else "walk" if spd < 200 else "run") + (" up" if pt > 20 else " down" if pt < -20 else "")
    # under: visible head outside box (positive = visible sticks out), over: box larger than visible
    hv = h[0:6]; hb = h[6:12]
    out = [hb[0]-hv[0], hv[1]-hb[1], hb[2]-hv[2], hv[3]-hb[3], hb[4]-hv[4], hv[5]-hb[5]]  # sticking out per face
    tv = t[0:6]; tb = t[6:12]
    tout = [tb[0]-tv[0], tv[1]-tb[1], tb[2]-tv[2], tv[3]-tb[3]]
    cat[k].append((out, tout))
for k, rows in sorted(cat.items()):
    n = len(rows)
    mx = [max(r[0][i] for r in rows) for i in range(6)]
    p90 = [sorted(r[0][i] for r in rows)[int(n*0.9)] for i in range(6)]
    tx = [max(r[1][i] for r in rows) for i in range(4)]
    print("%-14s n=%3d head sticks out (cm; <0 = box larger) max[-X +X -Y +Y -Z +Z]=%s p90=%s | torso X/Y max=%s" % (k, n, mx, p90, tx))

# head centre offsets (visible centre - box centre) per category: median and p10/p90
print("--- head visible centre minus box centre (X Y Z), median [p10..p90], and visible size")
import statistics
cat2 = collections.defaultdict(list)
for l in open(sys.argv[1], errors="ignore"):
    m = pat.search(l)
    if not m: continue
    v = list(map(int, m.groups())); spd, cr, pt = v[0], v[1], v[2]; h = v[3:15]
    k = ("crouch-" if cr else "") + ("stand" if spd < 20 else "walk" if spd < 200 else "run") + (" up" if pt > 20 else " down" if pt < -20 else "")
    cx = [(h[0]+h[1])/2-(h[6]+h[7])/2, (h[2]+h[3])/2-(h[8]+h[9])/2, (h[4]+h[5])/2-(h[10]+h[11])/2]
    sz = [h[1]-h[0], h[3]-h[2], h[5]-h[4]]
    cat2[k].append((cx, sz, spd, pt))
for k, rows in sorted(cat2.items()):
    s = []
    for i in range(3):
        a = sorted(r[0][i] for r in rows); n = len(a); s.append("%.0f[%.0f..%.0f]" % (a[n//2], a[int(n*0.1)], a[int(n*0.9)]))
    print("%-14s n=%d dX %s dY %s dZ %s size %s" % (k, len(rows), s[0], s[1], s[2], [round(statistics.median(r[1][i] for r in rows)) for i in range(3)]))
print("--- torso visible centre minus box centre (X Y), size (X Y)")
cat3 = collections.defaultdict(list)
for l in open(sys.argv[1], errors="ignore"):
    m = pat.search(l)
    if not m: continue
    v = list(map(int, m.groups())); spd, cr, pt = v[0], v[1], v[2]; t = v[15:27]
    k = ("crouch-" if cr else "") + ("stand" if spd < 20 else "walk" if spd < 200 else "run")
    cat3[k].append(((t[0]+t[1])/2-(t[6]+t[7])/2, (t[2]+t[3])/2-(t[8]+t[9])/2, t[1]-t[0], t[3]-t[2], (t[4]+t[5])/2-(t[10]+t[11])/2, t[5]-t[4]))
for k, rows in sorted(cat3.items()):
    med = lambda i: sorted(r[i] for r in rows)[len(rows)//2]
    print(k, "dX", med(0), "dY", med(1), "sizeX", med(2), "sizeY", med(3), "dZ", med(4), "sizeZ", med(5))
