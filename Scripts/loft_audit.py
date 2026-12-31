# loft_audit.py - lists kit pieces with lofts whose end caps come out inside out (front faces culled in the game). Plain python, no editor:
#   python Scripts/loft_audit.py
import sys, os, types, collections
from unittest.mock import MagicMock
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
sys.modules["unreal"] = MagicMock(); os.environ["KIT_ONLY"] = "__none__"
import importlib; importlib.reload = lambda m: m          # keep the patched class
import kit_lib
from kit_lib import Mesh, cross, dot, sub
BAD = collections.defaultdict(int); ALL = collections.defaultdict(int); CUR = [""]
def caps_bad(m, t0, frames):
    """the walls of a loft always face outwards (Mesh.tri turns them after their normals); its two end caps only when it runs along ax x ay"""
    ids = {i for t in m.T[t0:] for i in t}; c = [sum(m.P[i][k] for i in ids) / len(ids) for k in range(3)]
    bad = 0; n = 0
    for o, ax, ay in (frames[0], frames[-1]):
        d = kit_lib.norm(cross(ax, ay))
        for t in m.T[t0:]:
            if abs(abs(dot(m.N[t[0]], d)) - 1) > 1e-6 or m.N[t[0]] != m.N[t[1]] or m.N[t[0]] != m.N[t[2]] or any(abs(dot(sub(m.P[i], o), d)) > 1.0 for i in t): continue
            n += 1; bad += dot(m.N[t[0]], sub(m.P[t[0]], c)) < -1e-4
    return bad
old = Mesh.loft
def loft(s, profile, frames, closed=True, loop=False, *a, **k):
    t0 = len(s.T); r = old(s, profile, frames, closed, loop, *a, **k)
    if closed and not loop and k.get("caps", True) and len(s.T) > t0:
        ALL[CUR[0]] += 1; BAD[CUR[0]] += caps_bad(s, t0, frames) > 0
    return r
Mesh.loft = loft
seen = set()
for f in ("make_kit_detail.py", "make_kit_murals.py", "make_kit_noc_a.py", "make_kit_noc_b.py", *sys.argv[2:]):
    g = {"__file__": os.path.join(HERE, f), "__name__": "audit"}
    for e in ("DET_ONLY", "MU_ONLY", "NOC_ONLY", "NB_ONLY"): os.environ[e] = "__none__"
    try: exec(compile(open(os.path.join(HERE, f), encoding="utf-8").read(), f, "exec"), g)
    except Exception as e: print("skip", f, repr(e)[:200]); 
    for p in g.get("PIECES", []):
        if p["name"] in seen: continue
        seen.add(p["name"]); CUR[0] = p["name"]
        try: p["fn"]()
        except Exception as e: print("ERR", p["name"], repr(e)[:120])
print("pieces", len(seen), "inside-out end caps in", len([n for n in BAD if BAD[n]]), "pieces")
for n in sorted(BAD):
    if BAD[n]: print("%s %d/%d" % (n, BAD[n], ALL[n]))
if len(sys.argv) > 1: print(sys.argv[1], sys.argv[1] in seen, "lofts", ALL[sys.argv[1]], "bad", BAD.get(sys.argv[1], 0))
