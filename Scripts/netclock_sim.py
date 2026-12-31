"""The clock and interpolation of OPLagCompComponent (OnRep_Snap, GetRenderTime, UpdateVisual) replayed on made-up packets: no game, no load of the machine.
usage: netclock_sim.py [seconds]. One runner with stops and turns, nine others that make the packets frequent; server 128 Hz, client 144 fps."""
import sys, math, random, bisect
SEC = float(sys.argv[1]) if len(sys.argv) > 1 else 240.0
TICK = 1/128; DELAY = 0.030
def motion(sec):                    # position per server tick on a line: run 600 cm/s, hard stops (0.08 s) and starts (0.185 s)
    r = random.Random(1); p = 0; v = 0; out = []; want = 600; t = 0; nxt = 1
    for i in range(int(sec/TICK)):
        t = i*TICK
        if t >= nxt: want = r.choice([0, 600, 600, -600]); nxt = t + r.uniform(0.4, 2.5)
        a = 600/0.08 if abs(want) < abs(v) or want*v < 0 else 600/0.185
        v += max(-a*TICK, min(a*TICK, want-v)); p += v*TICK; out.append((t, p, v))
    return out
def run(mode, ahead, stop, lag, jit, loss, hitch=None, comp=True, burst=0.0, fps=144, seed=2, extra=0.05):
    """mode: old/new clock; ahead: how far past the newest stamp the clock may run; stop: snapshot right after a stop; comp: delay shortened by a client frame (the old clock did that by accident); burst: packets arrive only every so many seconds; hitch: ('c'|'s', ms)"""
    r = random.Random(seed); M = motion(SEC); P = [m[1] for m in M]; T = [m[0] for m in M]
    pk = []; sent = None; lastsend = -9; moved = False
    skip = 0; n = 0
    for t, p, v in M:
        if hitch and hitch[0] == 's' and t > 5 and (t % 4) < hitch[1]/1000: continue         # the server stands still
        ch = sent is None or abs(p-sent) > 0.05
        if ch or (moved and stop) or t-lastsend > 0.25: sent = p; lastsend = t; snap = (t, p, ch)
        else: snap = None
        moved = ch
        if snap: n += 1
        # the others keep the stream busy: the newest stamp comes with every packet
        if r.random() >= loss: pk.append((t+lag+r.uniform(-jit, jit), t, snap))
        elif snap: pk.append((t+lag+0.03+2*lag, t, snap))     # a lost property is sent again after the NAK
    if burst: pk = [(math.ceil(a/burst)*burst, st, sn) for a, st, sn in pk]
    pk.sort(key=lambda x: x[0])
    OFF = 100.0; off = None; newest = 0; last = 0; snaps = []; world = 0; win = []; i = 0; f = 0.0; res = dict(err=[], ss=[], step=[], still=[], delay=[]); prev = None; ph = 4.0
    t = 0.2; fd = 1/fps
    lastf = t
    while t < SEC-0.3:
        dt = 1/fps*r.uniform(0.9, 1.1)
        if hitch and hitch[0] == 'c' and t > ph+4: ph = t; dt = hitch[1]/1000
        # packets are read at the start of the frame, when the world clock still shows the previous frame
        while i < len(pk) and pk[i][0] <= t:
            _, st, snap = pk[i]; i += 1
            s = st-(t if mode == 'new' else lastf)
            if off is None: off = s
            else:
                for _ in range(3): off += (s-off)*(0.3 if s > off else 0.01)
            newest = max(newest, st)
            if mode == 'new':
                if not win: win = [t, s, 0]
                win[1] = max(win[1], s); win[2] += 1
                if t-win[0] > 0.5:
                    if win[2] >= 8 and win[1] < off-0.06: off = win[1]; last = 0
                    win = []
            if snap and (not snaps or snap[0] > snaps[-1][0]): snaps.append((snap[0], snap[1])); snaps = snaps[-32:]
        fd += (min(t-lastf, 0.017)-fd)*0.05
        c = t+off-(DELAY-(fd if mode == 'new' and comp else 0)) if off is not None else 0
        rt = max(min(c, newest+ahead) if mode == 'new' else c, last); last = rt
        if snaps:
            k = len(snaps)-1
            while k >= 0 and snaps[k][0] > rt: k -= 1
            if k < 0: x = snaps[0][1]
            elif k == len(snaps)-1:
                x = snaps[k][1]
                if k > 0: x += (snaps[k][1]-snaps[k-1][1])/(snaps[k][0]-snaps[k-1][0])*min(rt-snaps[k][0], extra)
            else: x = snaps[k][1]+(snaps[k+1][1]-snaps[k][1])*(rt-snaps[k][0])/(snaps[k+1][0]-snaps[k][0])
            if t > 5:
                j = min(rt/TICK, len(P)-2); a = int(j); true = P[a]+(P[a+1]-P[a])*(j-a)
                e = abs(x-true); v = [M[max(0, min(len(M)-1, a+d))][2] for d in (-19, 0, 13)]
                res['err'].append(e); res['delay'].append((t-rt)*1000)
                if max(v)-min(v) > 200: res['ss'].append(e)
                if prev is not None and min(map(abs, v)) > 590 and max(v)-min(v) < 5:
                    w = 600*(t-prev[0]); d = abs(x-prev[1]); res['step'].append(abs(d-w)); res['still'].append(d < 0.2*w)
            prev = (t, x)
        lastf = t; t += dt
    pc = lambda a, p: sorted(a)[min(len(a)-1, int(len(a)*p/100))]
    return [pc(res['ss'], 50), pc(res['ss'], 95), max(res['ss']), pc(res['step'], 95), pc(res['step'], 99), max(res['step']), 100*sum(res['still'])/len(res['still']), pc(res['delay'], 50), pc(res['delay'], 95), n]
K = dict
C = {'0 ms': K(lag=0.0005, jit=0, loss=0), '20+-10 one way': K(lag=0.02, jit=0.01, loss=0), '20, loss 2%': K(lag=0.02, jit=0, loss=0.02), '20+-20': K(lag=0.02, jit=0.02, loss=0),
     '20+-10, 60 fps': K(lag=0.02, jit=0.01, loss=0, fps=60), '20+-10, 300 fps': K(lag=0.02, jit=0.01, loss=0, fps=300), 'bursts 40 ms': K(lag=0.02, jit=0, loss=0, burst=0.04), 'bursts 70 ms': K(lag=0.02, jit=0, loss=0, burst=0.07),
     'client hitch 250': K(lag=0.02, jit=0.003, loss=0, hitch=('c', 250)), 'server hitch 250': K(lag=0.02, jit=0.003, loss=0, hitch=('s', 250))}
V = {'old': K(mode='old', ahead=0, stop=False), 'new, 30 ms, +10': K(mode='new', ahead=0.01, stop=True, comp=False), 'new +10': K(mode='new', ahead=0.010, stop=True), 'new +25': K(mode='new', ahead=0.025, stop=True), 'new +50': K(mode='new', ahead=0.050, stop=True)}
print(f"{'':18s}{'':16s}{'start-stop med  p95  max':>26s}{'step p95  p99  max':>24s}{'still %':>9s}{'delay med/p95':>16s}{'snaps':>8s}")
for cn, c in C.items():
    for vn, v in V.items():
        a = run(**v, **c)
        print(f"{cn:18s}{vn:16s}{a[0]:12.2f}{a[1]:7.2f}{a[2]:7.1f}{a[3]:10.2f}{a[4]:7.2f}{a[5]:7.1f}{a[6]:9.1f}{a[7]:9.1f}/{a[8]:.1f}{a[9]:9d}")
