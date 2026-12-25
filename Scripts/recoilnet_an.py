import re, sys
def read(f, tag):
    out = []
    for l in open(f, encoding='utf8', errors='replace'):
        m = re.search(tag + r' n=(\d+) .*spread=([\d.]+) .*ri=([\d.]+) off=([-\d.]+),([-\d.]+)', l)
        if m: out.append((int(m[1]), float(m[2]), float(m[3]), float(m[4]), float(m[5])))
    return out
c, s = read(sys.argv[1], 'cspd'), read(sys.argv[2], 'sspd')
# the shot counter starts again with every new pawn: pair in order
i = n = bad = 0; mi = mo = ms = 0.0; far = 0
for a in s:
    j = next((k for k in range(i, min(i + 60, len(c))) if c[k][0] == a[0]), None)
    if j is None: continue
    b = c[j]; i = j + 1; n += 1
    di = abs(a[2] - b[2]); do = ((a[3] - b[3]) ** 2 + (a[4] - b[4]) ** 2) ** .5
    if di > 1e-4 or do > 1e-4:
        bad += 1
        if bad <= 8: print('diff', b, a)
    mi = max(mi, di); mo = max(mo, do); ms = max(ms, abs(a[1] - b[1])); far = max(far, a[2])
print(f'client shots {len(c)}, server {len(s)}, compared {n}, different {bad}, max index {mi:.5f}, max offset {mo:.5f} deg, max spread diff {ms:.2f}, farthest pattern point {far:.0f}')
