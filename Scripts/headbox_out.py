"""Lists the worst drawn-head vs box samples of a run: headbox_out.py <tag> [n]"""
import sys
tag = sys.argv[1]; N = int(sys.argv[2]) if len(sys.argv) > 2 else 40
P = 'D:/Overprint/Saved/Wk_postacie/Scripts/headbox_an.py'
src = open(P, encoding='utf-8').read().replace("os.path.dirname(os.path.abspath(__file__))", "'D:/Overprint/Saved/Wk_postacie/Scripts'")
sys.argv = ['x', tag]
import io, contextlib
g = {'__name__': 'm'}
with contextlib.redirect_stdout(io.StringIO()): exec(compile(src, 'a', 'exec'), g)
raw, rot, add, sub, C0, ln, dot = [g[k] for k in ('raw', 'rot', 'add', 'sub', 'C0', 'ln', 'dot')]
import math
out = []
for c, off, s_, dS, dH, dP in raw:
    d = sub(add(c[1:4], rot(c[4:8], C0)), s_[8:11]); a = math.radians(s_[4])
    f = [math.cos(a), math.sin(a), 0]; r = [-math.sin(a), math.cos(a), 0]
    out.append((ln(d), c[0], dot(d, f), dot(d, r), d[2], s_[6], s_[5], s_[7], s_[11], dS, dH, dP, c[14] if len(c) > 14 else -1, c[15] if len(c) > 15 else -1))
out.sort(reverse=True)
print('err   t        fwd   right  up    speed  pitch  hh   air dSpd dHH dPit cliFall cliVisAir')
for o in out[:N]: print('%5.1f %8.2f %6.1f %6.1f %6.1f %6.0f %6.1f %5.0f %d %5.0f %4.1f %5.1f %d %d' % o)
import collections
b = collections.Counter(int(o[1] // 3) for o in out if o[0] > 15)
print('count of >15cm samples per 3s bucket of server time:', sorted(b.items())[:60])
if len(sys.argv) > 0 and __import__('os').environ.get('T0'):
    t0, t1 = float(__import__('os').environ['T0']), float(__import__('os').environ['T1'])
    print('--- samples between', t0, t1)
    for o in sorted(out, key=lambda x: x[1]):
        if t0 <= o[1] <= t1: print('%5.1f %8.2f %6.1f %6.1f %6.1f %6.0f %6.1f %5.0f %d %5.0f %4.1f %5.1f %d %d' % o)
