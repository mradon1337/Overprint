# char_skin.py - bone weights of the clothes, and the hidden triangles that are left out (pure python, shared by make_char.py and clip_test.py)
import math, os, json, zlib
HERE = os.path.dirname(os.path.abspath(__file__))

def copy_weights(body, gm):
    """body = [(position, {bone: weight})]. Vertices marked "@prefix,prefix|_side" (char_design.skin) take the blended weights of the nearest body vertices whose main
    bone fits: the cloth then bends, twists and stretches exactly like the body it covers. The same bones on both sides of a seam give the same motion."""
    body = [(max(a, key=a.get), p, a) for p, a in body if a]
    grids = {}; C = 4.0
    def grid(key):
        if key not in grids:
            pre, _, side = key[1:].partition("|"); pre = tuple(pre.split(",")); g = {}
            for b in body:
                if b[0].startswith(pre) and (not side or b[0].endswith(side) or not b[0].endswith(("_l", "_r"))):
                    g.setdefault(tuple(int(math.floor(c / C)) for c in b[1]), []).append(b)
            grids[key] = g
        return grids[key]
    memo = {}; n = 0
    for i, ws in enumerate(gm.W):
        key = ws[0][0]
        if not key.startswith("@"): continue
        p = gm.P[i]; mk = (key,) + tuple(round(c, 2) for c in p)
        if mk not in memo:
            g = grid(key); c0 = tuple(int(math.floor(c / C)) for c in p); near = []
            for R in range(1, 9):
                near = [(sum((a - b) ** 2 for a, b in zip(p, q[1])), k, q[2]) for x in range(-R, R + 1) for y in range(-R, R + 1) for z in range(-R, R + 1) for k, q in enumerate(g.get((c0[0] + x, c0[1] + y, c0[2] + z), ()))]
                if len(near) >= 6 and sorted(q[0] for q in near)[5] <= (R * C) ** 2: break
            acc = {}
            near.sort(key=lambda q: q[0])
            for d, _, a in near[:6]:
                for bn, w in a.items(): acc[bn] = acc.get(bn, 0) + w / (d + 1.0)
            top = sorted(acc.items(), key=lambda q: -q[1])[:8]; tot = sum(w for _, w in top)
            if not top: raise RuntimeError("no body under " + str(mk))
            memo[mk] = [(bn, w / tot) for bn, w in top]
        gm.W[i] = memo[mk]; n += 1
    return n

def stamp(gm, nbody):
    """changes with any change of the design or of the simplified body: a list made for another mesh is refused"""
    c = zlib.crc32(repr((nbody, len(gm.P), len(gm.T))).encode())
    for p in gm.P: c = zlib.crc32(b"%d %d %d" % (round(p[0] * 20), round(p[1] * 20), round(p[2] * 20)), c)
    return c

def cull_path(team): return os.path.join(HERE, "char_hidden_%s.json" % team.lower())

def load_cull(team, gm, nbody):
    """(body triangles, gear triangles) that never show in any tested pose: Scripts/clip_test.py --cull"""
    d = json.load(open(cull_path(team)))
    if d["stamp"] != stamp(gm, nbody): raise RuntimeError("char_hidden_%s.json is for another mesh: python Scripts/clip_test.py --cull" % team.lower())
    def runs(r): return [t for a, n in r for t in range(a, a + n)]
    return runs(d["body"]), runs(d["gear"])

def save_cull(team, gm, nbody, body, gear):
    def runs(l):
        o = []
        for t in sorted(l):
            if o and o[-1][0] + o[-1][1] == t: o[-1][1] += 1
            else: o.append([t, 1])
        return o
    json.dump({"stamp": stamp(gm, nbody), "body": runs(body), "gear": runs(gear)}, open(cull_path(team), "w"), separators=(",", ":"))
