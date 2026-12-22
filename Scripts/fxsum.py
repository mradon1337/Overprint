# Scripts/fxsum.py <csv>: min and median over the rounds per phase (A-B-A-B), and the A-B differences
import csv, sys, statistics as st
rows = list(csv.DictReader(open(sys.argv[1])))
ph = {}
for r in rows: ph.setdefault(r['phase'], []).append(r)
def agg(p, k, f): return f([float(r[k]) for r in ph[p]])
cols = ['dt_min','dt_med','dt_p99','gpu_min','gpu_med','gpu_p99','game_med','game_p99','game_max','render_med','fxcpu_ms_per_frame']
print('%-12s' % 'phase' + ''.join('%11s' % c[:10] for c in cols))
for p in ph:
    print('%-12s' % p + ''.join('%11.3f' % agg(p, c, min if c.endswith('min') else st.median) for c in cols))
def diff(a, b, name):
    if a in ph and b in ph:
        print('%s: ' % name + '  '.join('%s %+.3f' % (c, agg(a, c, min if c.endswith('min') else st.median) - agg(b, c, min if c.endswith('min') else st.median)) for c in ('dt_min','dt_med','gpu_min','gpu_med','gpu_p99','game_med','game_p99','game_max')))
diff('fight','nofight','effects in a heavy fight (fight - nofight)')
diff('blast','noblast','bomb+charge blasts every 1.4 s (blast - noblast)')
diff('destroy','nofight','destruction only (destroy - nofight)')
diff('destroy_fx','nofight','destruction + effects (destroy_fx - nofight)')
diff('smoke_in','nofight','full-screen smoke (smoke_in - nofight)')
