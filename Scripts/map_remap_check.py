"""How many hand-placed things of layout 1 lose their wall or floor in the present layout.  python Scripts/map_remap_check.py [-v]"""
import re, sys, os, math, importlib, glob
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
S = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Source', 'Overprint')
def load(v):
    os.environ['OP_LAYOUT'] = v
    for n in ('map_design', 'map_layout'): sys.modules.pop(n, None)
    L = importlib.import_module('map_layout'); return L, L.layout()
L1, m1 = load('1'); L2, m2 = load('2'); D = L2.design
F = r'(-?[\d.]+)f?'
def ch(m, x, y):
    x, y = int(math.floor(x)), int(math.floor(y)); return m.ch[y][x] if 0 <= y < len(m.ch) and 0 <= x < len(m.ch[0]) else '#'
def onwall(m, x, y, n): return ch(m, x + n[0] * .3, y + n[1] * .3) != '#' and ch(m, x - n[0] * .3, y - n[1] * .3) == '#'
def near(m, x, y, d): return ch(m, x, y) != '#' and any(ch(m, x + a * d, y + b * d) == '#' for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)))
def free(m, x, y): return ch(m, x, y) in '.TDAB'
N = {'PX': (1, 0), 'MX': (-1, 0), 'PY': (0, 1), 'MY': (0, -1)}
R = {}
def test(kind, ok, x, y, note=''):
    """ok(m, x, y); things that were wrong before are not counted"""
    if not ok(m1, x, y): return
    X, Y = D.FX(x), D.FY(y); r = R.setdefault(kind, [0, []]); r[0] += 1
    if not ok(m2, X, Y): r[1].append('%s (%.1f, %.1f) -> (%.1f, %.1f)' % (note, x, y, X, Y))
rd = lambda f: open(os.path.join(S, f), encoding='utf8').read()
for f in glob.glob(os.path.join(S, 'OPDressScenes*.inc')):
    for g in re.finditer(r'\{ TEXT\("(K|N|KF|NF)"\), TEXT\("(\w+)"\), %s, %s, %s' % (F, F, F), rd(os.path.basename(f))):
        x, y, a = map(float, g.groups()[2:]); n = (round(math.cos(math.radians(a))), round(math.sin(math.radians(a))))
        if g[1] in 'KN': test('ozdoby na scianach', lambda m, u, v: onwall(m, u, v, n), x, y, g[2])
        else: test('ozdoby na ziemi', free, x, y, g[2])
    for g in re.finditer(r'\{ TEXT\("RP"\), TEXT\("(\w+)"\), %s, %s, %s, %s, %s, %s, %s' % ((F,) * 7), rd(os.path.basename(f))):
        for x, y in ((float(g[2]), float(g[3])), (float(g[7]), float(g[8]))): test('konce lin (sceny)', lambda m, u, v: near(m, u, v, .3), x, y, g[1])
for f in ('OPLanterns.cpp', 'OPLanterns_A.inc', 'OPLanterns_B.inc'):
    s = rd(f)
    for g in re.finditer(r'M\.(Bracket|Banner)\(M\.W\(%s, %s, %s\), (?:FVector\((-?\d), (-?\d), 0\)|(PX|MX|PY|MY))' % (F, F, F), s):
        n = N[g[7]] if g[7] else (int(g[5]), int(g[6])); test('lampiony i choragwie na scianach', lambda m, u, v: onwall(m, u, v, n), float(g[2]), float(g[3]), g[1])
    for g in re.finditer(r'B\.(Br|Banner)\(%s, %s,(?: %s,)? B\.(PX|MX|PY|MY)' % (F, F, F), s): test('lampiony i choragwie na scianach', lambda m, u, v: onwall(m, u, v, N[g[5]]), float(g[2]), float(g[3]), g[1])
    for g in re.finditer(r'(?:Candles\(M\.W\(|B\.Candle\()%s, %s' % (F, F), s): test('swiece', lambda m, u, v: near(m, u, v, .35), float(g[1]), float(g[2]), 'Candles')
    for ln in s.split('\n'):
        if re.search(r'\bString\(|\.Str\(|Cords?\b|Cord\(|Radiate\(M', ln):
            pts = re.findall(r'(?:M\.W|B\.At|B\.On)\(%s, %s' % (F, F), ln)
            r = re.match(r'\s*Radiate\(M, %s, %s, %s, %s, %s' % ((F,) * 5), ln)
            if r: pts = [(r[4], r[5])]
            for x, y in pts: test('konce sznurow lampionow', lambda m, u, v: near(m, u, v, .12), float(x), float(y), 'cord')
    for g in re.finditer(r'(?:Item\(TEXT\("(\w+)"\), |Lamp\(|Umbrella\(|TreeLights\()(?:M\.W\(|B\.At\(|B\.On\()?%s, %s' % (F, F), s): test('wiszace i swiatla', lambda m, u, v: ch(m, u, v) != '#', float(g[2]), float(g[3]), g[1] or 'lamp')
s = rd('OPDressMarks.cpp')
for g in re.finditer(r'\{ TEXT\("(\w+)"\), %s, %s, [01] \}' % (F, F), s): test('punkty znakow', free, float(g[2]), float(g[3]), g[1])
for g in re.finditer(r'TEXT\("(m_\w+)"\), AtCell\(%s, %s' % (F, F), s): test('kamery obchodu', free, float(g[2]), float(g[3]), g[1])
s = rd('OPDress.cpp')
for g in re.finditer(r'\{ TEXT\("(\w+)"\), %s, %s, %s, %s \}' % ((F,) * 4), s): test('kamery obchodu', free, float(g[2]), float(g[3]), g[1])
for (n, x, y, a, p) in m1.cams: test('kamery ukladu', free, x, y, n)
for k, (n, bad) in R.items():
    print('%-34s %4d, zle %3d (%.1f %%)' % (k, n, len(bad), 100. * len(bad) / n))
    if '-v' in sys.argv: print('    ' + '\n    '.join(bad))
