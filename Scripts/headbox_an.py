"""Drawn head (client) against the server's head box for the same shot. usage: headbox_an.py <tag> [tag...]
The head centre in bone space is fitted on calm samples (standing, looking level), so the numbers are deviations from the calibrated box."""
import re, sys, os, collections, math
L = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Saved', 'Logs')
def add(a, b): return [x+y for x, y in zip(a, b)]
def sub(a, b): return [x-y for x, y in zip(a, b)]
def dot(a, b): return sum(x*y for x, y in zip(a, b))
def ln(a): return math.sqrt(dot(a, a))
def cross(a, b): return [a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]]
def rot(q, v):
    u = q[:3]; c = cross(u, add(cross(u, v), [q[3]*x for x in v])); return [x+2*y for x, y in zip(v, c)]
def inv(q, v): return rot([-q[0], -q[1], -q[2], q[3]], v)
def pct(a, p): a = sorted(a); return a[min(len(a)-1, int(round((len(a)-1)*p/100)))]
def lines(name):      # runs with -OPBodyLog keep these lines in a separate file
    f = f'{L}/{name}.body'
    return open(f if os.path.exists(f) else f'{L}/{name}.log', encoding='utf-8', errors='ignore')
rows = []   # (deviation vector, server record, client record)
raw = []
import bisect
for tag in sys.argv[1:]:
    srv = collections.defaultdict(list); n0 = len(raw); far = 0; tele_n = 0
    for l in lines(f'nethost_{tag}'):
        i = l.find('OPHS ')
        if i < 0: continue
        w = l[i+5:].split()
        if len(w) == 13: srv[w[0]].append([float(x) for x in w[1:]])
        elif len(w) == 14: srv['#' + w[13]].append([float(x) for x in w[1:13]])   # by player id: exact pairing
    T = {k: [r[0] for r in v] for k, v in srv.items()}
    for l in lines(f'netclient_{tag}'):
        i = l.find('OPHC ')
        if i < 0: continue
        w = l[i+5:].split()
        if len(w) not in (15, 17, 20, 21): continue
        pid = '#' + w[20] if len(w) == 21 else None
        c = [float(x) for x in w[1:20]]; c.append(w[0])   # the name goes last
        if c[13] > 34: continue   # frame slower than 30 fps: measures the busy machine, not the game
        best = None
        for k, v in ([(pid, srv.get(pid, []))] if pid else srv.items()):
            if not v: continue
            j = bisect.bisect_right(T[k], c[0])
            if j < 40 or j >= len(v): continue
            o, nw = v[j-1], v[j]
            if nw[0]-o[0] > 0.05: continue
            A = (c[0]-o[0])/max(1e-6, nw[0]-o[0])
            s_ = [x+(y-x)*A for x, y in zip(o, nw)]; s_[4] = o[4]+((nw[4]-o[4]+180) % 360-180)*A
            d = ln(sub(c[8:11], s_[1:4]))
            if not pid and abs((c[11]-s_[4]+180) % 360-180) > 40: continue   # drawn facing differs by more than 40 degrees: another character at (nearly) the same place, not this one
            if best is None or d < best[0]:
                b = v[bisect.bisect_right(T[k], c[0]-0.15)-1]
                b2 = v[max(0, bisect.bisect_right(T[k], c[0]-1.0)-1)]   # one second earlier: a jump of more than 3 m is a respawn / spawn, not walking
                tele = ln(sub(s_[1:4], b2[1:4])) > 300
                best = (d, s_, abs(s_[6]-b[6]) if c[0]-b[0] < 0.25 else 0, abs(s_[7]-b[7]), abs(s_[5]-b[5]), tele)
        if best is None or (not pid and best[0] > 60): far += 1; continue   # with ids a large offset is a real error and is counted
        if best[5]: tele_n += 1; continue
        raw.append((c,)+best[:5])
    print(tag, 'server records', sum(map(len, srv.values())), 'drawn heads compared', len(raw)-n0, 'without a partner', far, 'dropped within 1 s after a respawn/teleport', tele_n)
calm = [r for r in raw if r[2][6] < 5 and r[3] < 5 and abs(r[2][5]) < 8 and r[2][7] > 89 and r[4] < 1 and r[5] < 2 and r[2][11] == 0]
use = calm if len(calm) > 20 else raw
C0 = [pct([inv(r[0][4:8], sub(r[2][8:11], r[0][1:4]))[i] for r in use], 50) for i in range(3)]
print('calm samples', len(calm), 'head centre in bone space', [round(x, 1) for x in C0])
cat = collections.defaultdict(list)
for c, off, s_, dS, dH, dP in raw:
    d = sub(add(c[1:4], rot(c[4:8], C0)), s_[8:11])
    a = math.radians(s_[4]); f = [math.cos(a), math.sin(a), 0]; r = [-math.sin(a), math.cos(a), 0]
    air = s_[11] > 0
    k = 'air' if air else ('crouch ' if s_[7] < 80 else '') + ('stand' if s_[6] < 20 else 'walk' if s_[6] < 280 else 'run')
    steady = dS < 40 and dH < 1 and dP < 6 and not air
    for key in ('0 ALL', ('1 steady ' if steady else '2 changing ') + k, '3 look up' if s_[5] > 20 and steady else None, '3 look down' if s_[5] < -20 and steady else None,
                '4 speed change' if dS > 80 and not air else None, '4 crouch change' if dH > 3 else None, '4 pitch change' if dP > 10 else None):
        if key: cat[key].append((ln(d), dot(d, f), dot(d, r), d[2], off))
print(f"{'group':26s}{'n':>7s}{'med':>7s}{'p95':>7s}{'max':>7s}{'>10cm':>8s} | median fwd right up | p5..p95 fwd, up | body offset med/p95")
for k, a in sorted(cat.items()):
    q = lambda i, p: pct([x[i] for x in a], p)
    print(f"{k:26s}{len(a):7d}{q(0,50):7.1f}{q(0,95):7.1f}{q(0,100):7.1f}{100*sum(x[0] > 10 for x in a)/len(a):7.1f}% | {q(1,50):5.1f}{q(2,50):6.1f}{q(3,50):6.1f} | {q(1,5):5.1f}..{q(1,95):.1f}, {q(3,5):.1f}..{q(3,95):.1f} | {q(4,50):5.1f}{q(4,95):6.1f}")
import os
if os.environ.get('DUMP'):
    n = 0
    for c, off, s_, dS, dH, dP in raw:
        air = s_[11] > 0
        if s_[7] < 80 and s_[6] < 20 and not air and dS < 40 and dH < 1 and dP < 6:
            d = sub(add(c[1:4], rot(c[4:8], C0)), s_[8:11])
            print(f"vis={c[16:19]} t={c[0]:.2f} drawn head z={c[3]:.1f} root z={c[10]:.1f} | server loc z={s_[3]:.1f} HH={s_[7]} box z={s_[10]:.1f} | dev z={d[2]:.1f}"); n += 1
            if n >= 8: break
