"""Error of the drawn head against the box for moving characters, by direction of movement and speed: headbox_dir.py tag..."""
import sys, io, contextlib, math, collections, bisect
tags = sys.argv[1:]
P = 'D:/Overprint/Saved/Wk_postacie/Scripts/headbox_an.py'
src = open(P, encoding='utf-8').read().replace("os.path.dirname(os.path.abspath(__file__))", "'D:/Overprint/Saved/Wk_postacie/Scripts'")
sys.argv = ['x'] + tags; g = {'__name__': 'm'}
with contextlib.redirect_stdout(io.StringIO()): exec(compile(src, 'a', 'exec'), g)
raw, rot, add, sub, C0, ln, dot, pct, srv, T = [g[k] for k in ('raw', 'rot', 'add', 'sub', 'C0', 'ln', 'dot', 'pct', 'srv', 'T')]
b = collections.defaultdict(list)
for c, off, s_, dS, dH, dP in raw:
    if s_[11] or s_[7] < 80 or s_[6] < 60 or dS > 40 or dH > 1 or dP > 6: continue
    # direction of travel from the server records around this time (400 ms back)
    best = None
    for k, v in srv.items():
        j = bisect.bisect_right(T[k], c[0]) - 1
        if 0 < j < len(v) and ln(sub(v[j][1:4], s_[1:4])) < 20:
            i0 = bisect.bisect_right(T[k], c[0] - 0.1) - 1
            if i0 >= 0: best = (v[j], v[i0])
            break
    if not best: continue
    dx, dy = best[0][1] - best[1][1], best[0][2] - best[1][2]
    if math.hypot(dx, dy) < 5: continue
    ang = (math.degrees(math.atan2(dy, dx)) - s_[4]) % 360
    d = sub(add(c[1:4], rot(c[4:8], C0)), s_[8:11]); a = math.radians(s_[4])
    f = [math.cos(a), math.sin(a), 0]; r = [-math.sin(a), math.cos(a), 0]
    b[('run' if s_[6] > 220 else 'walk', int(round(ang / 45)) % 8 * 45)].append((ln(d), dot(d, f), dot(d, r), d[2]))
print('gait dir   n   med   p95  | median fwd right up')
for k in sorted(b):
    a = b[k]; q = lambda i, p: pct([x[i] for x in a], p)
    print('%-5s %3d %4d %5.1f %5.1f | %5.1f %5.1f %5.1f' % (k[0], k[1], len(a), q(0, 50), q(0, 95), q(1, 50), q(2, 50), q(3, 50)))
