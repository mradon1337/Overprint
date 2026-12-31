"""Drawn bodies (client, OPBC) against the server's bodies (OPBS) at the drawn time, for runs made by netab.sh: bodylog_an.py <tag> [tag...]
A tag with commas (n1,n2) pools runs. Both programs run on one machine, so their real times are the same clock."""
import sys, os, re, bisect, math, collections
L = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Saved', 'Logs')
def pct(a, p): a = sorted(a); return a[min(len(a)-1, int(round((len(a)-1)*p/100)))] if a else float('nan')
def q(a, d=1): return '/'.join(f'{pct(a, p):.{d}f}' for p in (50, 95, 99, 100)) + f' n={len(a)}'
def lines(f):
    for g in (f[:-4]+'.body', f):
        if os.path.exists(g): yield from open(g, encoding='utf-8', errors='ignore')
for group in sys.argv[1:]:
    G = collections.defaultdict(list); info = []
    for tag in group.split(','):
        S = collections.defaultdict(list); clock = []; hitS = []; hitC = []; sv = []; cl = []; corr = []
        for l in lines(f'{L}/nethost_{tag}.log'):
            i = l.find('OPBS ')
            if i >= 0:
                w = l[i+5:].split()
                if len(w) != 7: continue
                try: r = [float(x) for x in w[1:7]]
                except ValueError: continue
                S[w[0]].append((r[0], r[2], r[3], r[4], r[5]))
                if not clock or r[0] > clock[-1][1]: clock.append((r[1], r[0]))
                continue
            m = re.search(r'OPHITCH ([\d.]+)', l)
            if m: hitS.append(float(m[1]))
            m = re.search(r'OPNET server n=(\d+) hit=(\d).*?rewindMs=([-\d.]+)', l)
            if m: sv.append((int(m[1]), int(m[2]), float(m[3]), l))
        T = {k: [r[0] for r in v] for k, v in S.items()}; CR = [c[0] for c in clock]
        G['hf'] += [(clock[i][0]-clock[i-1][0])*1000 for i in range(len(clock)//4, len(clock))]
        slow = [CR_ for i in range(1, len(clock)) if clock[i][0]-clock[i-1][0] > 0.025 for CR_ in (clock[i][1],)]
        def calm(t): j = bisect.bisect_left(slow, t-0.2); return j >= len(slow) or slow[j] > t+0.2     # no host frame over 25 ms near that moment
        def at(k, t):
            v = S.get(k)
            if not v: return None
            j = bisect.bisect_right(T[k], t)
            if j == 0: return None
            if j >= len(v): return v[-1][1:4] if t-v[-1][0] < 0.05 else None
            o, n = v[j-1], v[j]
            if n[0]-o[0] > 0.6: return None
            a = (t-o[0])/max(1e-6, n[0]-o[0]); return [x+(y-x)*a for x, y in zip(o[1:4], n[1:4])]
        def now(real):      # the server's time at that real time, as if its clock ran evenly from its last frame
            j = bisect.bisect_right(CR, real)
            return clock[j-1][1]+real-clock[j-1][0] if j else None
        def d2(a, b): return math.hypot(a[0]-b[0], a[1]-b[1])
        prev = {}; seen = -1; delays = []; ft = []; lastreal = None
        for l in lines(f'{L}/netclient_{tag}.log'):
            i = l.find('OPBC ')
            if i < 0:
                m = re.search(r'OPHITCH ([\d.]+)', l)
                if m: hitC.append(float(m[1]))
                m = re.search(r'OPNET shot n=(\d+) clientHit=(\d) .*victim=(\S+)', l)
                if m: cl.append((int(m[1]), int(m[2]), m[3], l))
                m = re.search(r'OPNET corr .*?dist=([\d.]+)', l)
                if m: corr.append(float(m[1]))
                continue
            w = l[i+5:].split()
            if len(w) != 8: continue
            try: rt, real, x, y, z, hh, newest = [float(v) for v in w[1:8]]
            except ValueError: continue
            k = w[0]
            if real != seen:
                n = now(real)
                if n: delays.append((real, (n-rt)*1000))
                if seen > 0: ft.append((real-seen)*1000)
                seen = real
            p = at(k, rt)
            if p is None: prev.pop(k, None); continue
            a, b = at(k, rt-0.15), at(k, rt+0.10); c, e = at(k, rt-0.03), at(k, rt+0.02); tele = at(k, rt-0.6)
            old = prev.get(k); prev[k] = (real, x, y, z)
            if real < delays[0][0]+8: G['joinerr'].append(math.dist((x, y, z), p)); continue      # the time after joining is reported apart
            if not (a and b and c and e and tele) or d2(p, tele) > 450: continue
            # speed over three stretches: before, now, after
            v0, v1, v2 = d2(a, c)/0.12, d2(c, e)/0.05, d2(e, b)/0.08
            err = math.dist((x, y, z), p); G['all'].append(err)
            if calm(rt):
                G['call'].append(err)
                if max(v0, v1, v2) - min(v0, v1, v2) > 200: G['css'].append(err)
            if max(v0, v1, v2) - min(v0, v1, v2) > 200: G['startstop'].append(err)
            elif max(v0, v1, v2) < 5: G['rest'].append(err)
            if min(v0, v1, v2) > 400 and max(v0, v1, v2)-min(v0, v1, v2) < 40 and abs(p[2]-a[2]) < 2:
                G['run'].append(err)
                dt = real-old[0] if old else 0
                if 0 < dt < 0.034:
                    st = d2((x, y), old[1:3]); want = v1*dt
                    G['step'].append(abs(st-want)); (G['cstep'].append(abs(st-want)) if calm(rt) else None); (G['cstill'].append(st < 0.2*want) if calm(rt) else None); G['still'].append(st < 0.2*want)
        fin = pct([d for r, d in delays if r > delays[0][0]+20], 50) if delays else 0
        t0 = delays[0][0]; ok = None
        for r, d in delays:     # right = within 10 ms of the settled value for one second
            if abs(d-fin) > 10: ok = None
            elif ok is None: ok = r
            elif r-ok > 1: break
        if fin < -1000 or not [1 for r, d in delays if r > t0+20]: print(f'!! {tag}: shorter than 20 s, or the client was on another server - not a result'); continue
        late = [d for r, d in delays if r > t0+20]; G['delay'] += late; G['frame'] += [f for f in ft]
        G['join'].append((ok-t0 if ok else 99)*1000); G['first'].append(delays[min(5, len(delays)-1)][1]-fin)
        # shots: same order on both ends, the number restarts with every weapon component
        i = j = 0; pr = []
        while i < len(cl) and j < len(sv):
            if cl[i][0] == sv[j][0]: pr.append((cl[i], sv[j])); i += 1; j += 1
            elif cl[i][0] < sv[j][0] or cl[i][0]-sv[j][0] > 1000: i += 1
            else: j += 1
        ch = [p for p in pr if p[0][1]]; G['chit'] += [1]*len(ch); G['both'] += [1 for p in ch if p[1][1]]
        G['ghost'] += [1 for p in pr if p[1][1] and not p[0][1]]
        for c_, s_ in ch:       # the server had already killed him: overkill, not a wrong rewind
            if s_[1]: continue
            m = re.search(r'\s'+re.escape(c_[2])+r'=SKIP', s_[3]); G['dead'].append(1) if 'alive0' in s_[3] else G['miss'].append(1)
        G['rew'] += [s[2] for s in sv]; G['corr'] += corr
        G['snap'].append(0)
    if not G['join']: continue
    print(f'== {group}')
    print('  delay behind the server ms ', q(G['delay']), '| client frame ms', q(G['frame']), '| host frame ms', q(G['hf']))
    print('  after joining: ms until right', [round(x) for x in G['join']], 'error at first ms', [round(x) for x in G['first']], '| body error cm in the first 8 s', q(G['joinerr']))
    print('  body error cm (med/p95/p99/max): start-stop', q(G['startstop']), '| run', q(G['run']), '| rest', q(G['rest']), '| all', q(G['all']))
    print('  step error cm at steady run', q(G['step'], 2), f"| frames standing still {100*sum(G['still'])/max(1, len(G['still'])):.1f}%")
    print('  with no host frame over 25 ms within 0.2 s: start-stop', q(G['css']), '| all', q(G['call']), '| step', q(G['cstep'], 2), f"| still {100*sum(G['cstill'])/max(1, len(G['cstill'])):.1f}%")
    print(f"  client hits {len(G['chit'])}, server agrees {len(G['both'])}, victim or somebody dead {len(G['dead'])}, other misses {len(G['miss'])}, server only {len(G['ghost'])} | rewind ms {q(G['rew'])} | corrections {len(G['corr'])} {[round(x) for x in sorted(G['corr'])[-8:]]}")
