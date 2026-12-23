"""Regression of the drawn head against the box for standing, still characters: error (fwd, up) as a function of raw pitch, and crouch offsets. usage: headbox_pfit.py tag..."""
import sys, io, contextlib, math, collections
tags = sys.argv[1:]
P = 'D:/Overprint/Saved/Wk_postacie/Scripts/headbox_an.py'
src = open(P, encoding='utf-8').read().replace("os.path.dirname(os.path.abspath(__file__))", "'D:/Overprint/Saved/Wk_postacie/Scripts'")
sys.argv = ['x'] + tags; g = {'__name__': 'm'}
with contextlib.redirect_stdout(io.StringIO()): exec(compile(src, 'a', 'exec'), g)
raw, rot, add, sub, C0, ln, dot, pct = [g[k] for k in ('raw', 'rot', 'add', 'sub', 'C0', 'ln', 'dot', 'pct')]
rows = []
for c, off, s_, dS, dH, dP in raw:
    d = sub(add(c[1:4], rot(c[4:8], C0)), s_[8:11]); a = math.radians(s_[4])
    f = [math.cos(a), math.sin(a), 0]; r = [-math.sin(a), math.cos(a), 0]
    rows.append((s_[5], s_[6], s_[7], dS, dH, dP, dot(d, f), dot(d, r), d[2], s_[11], ln(d)))
def fit(xs, ys):
    n = len(xs); mx = sum(xs)/n; my = sum(ys)/n
    sxx = sum((x-mx)**2 for x in xs); sxy = sum((x-mx)*(y-my) for x, y in zip(xs, ys))
    return (sxy/sxx if sxx else 0), my - (sxy/sxx if sxx else 0)*mx
st = [r for r in rows if r[1] < 20 and r[2] > 89 and r[3] < 40 and r[4] < 1 and r[5] < 3 and not r[9]]
for nm, sel in (('look down (pitch<-5)', [r for r in st if r[0] < -5]), ('look up (pitch>5)', [r for r in st if r[0] > 5])):
    if len(sel) > 10:
        a, b = fit([r[0] for r in sel], [r[6] for r in sel]); a2, b2 = fit([r[0] for r in sel], [r[8] for r in sel])
        print(nm, len(sel), 'fwd error = %.3f*pitch %+.2f   up error = %.3f*pitch %+.2f   (current coefficients: up %.2f/%.2f, down %.2f)' % (a, b, a2, b2, 0.10, 0.11, 0.28))
cr = [r for r in rows if r[2] < 80 and r[4] < 1 and r[1] < 20 and abs(r[0]) < 8]
if cr: print('steady crouch standing', len(cr), 'hh', pct([r[2] for r in cr], 50), 'median error fwd %.1f right %.1f up %.1f' % tuple(pct([r[i] for r in cr], 50) for i in (6, 7, 8)))
