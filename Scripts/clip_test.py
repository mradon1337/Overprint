"""Clothing test of both characters, without the engine: which parts go through which, in every motion.
  python Scripts/clip_test.py [out.json] [--cull] [--src <folder with another char_design.py/char_lib.py>] [--team attack|defend]
  python Scripts/clip_test.py --render <out.png> <team> <clip:index:yaw>[,...] [cm per pixel] [centre height]
Needs Saved/clip/body.json (bash Scripts/pyrun.sh Scripts/clip_export.py) and Saved/clip/poses.txt (game with -OPModelShots -OPStudioPoses -OPStudioQuit, see Docs/stan/postacie.md).
--cull also writes Scripts/char_hidden_<team>.json, the triangles that never show; make_char.py leaves them out (run it after every change of the design)."""
import sys, os, json, struct, subprocess, zlib, glob
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE); CL = os.path.join(ROOT, "Saved", "clip")
A = sys.argv[1:]
def opt(n, d=None):
    if n in A: i = A.index(n); v = A[i + 1]; del A[i:i + 2]; return v
    return d
src = opt("--src"); only = opt("--team")
sys.path.insert(0, HERE)
if src: sys.path.insert(0, os.path.abspath(src))
import char_design as D, char_skin
from char_body import build_envs

EXE = os.path.join(CL, "clip_tool.exe"); CPP = os.path.join(HERE, "clip_tool.cpp")
def compile_tool():
    if os.path.exists(EXE) and os.path.getmtime(EXE) > os.path.getmtime(CPP): return
    vc = r"C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
    bat = os.path.join(CL, "cc.bat")
    open(bat, "w").write('@call "%s" >nul\n@cl /nologo /O2 /EHsc /std:c++17 /arch:AVX2 "%s" /Fe:"%s" /Fo:"%s"\n' % (vc, CPP, EXE, os.path.join(CL, "clip_tool.obj")))
    r = subprocess.run(["cmd", "/c", bat], capture_output=True, text=True, errors="replace")
    if r.returncode: print(r.stdout, r.stderr); sys.exit(1)

BODY = json.load(open(os.path.join(CL, "body.json")))
def make(team, drop=None):
    """merged mesh -> binary for the tool; returns (gear mesh, number of body triangles)"""
    gm = (D.build_attack if team == "attack" else D.build_defend)(build_envs())
    names = BODY["names"]; bi = {n: i for i, n in enumerate(names)}
    char_skin.copy_weights([(tuple(p), {names[b]: w for b, w in ws}) for p, ws in zip(BODY["P"], BODY["W"])], gm)
    P = [tuple(p) for p in BODY["P"]] + gm.P; nb = len(BODY["P"])
    N = [[0, 0, 0] for _ in range(nb)]
    for a, b, c in BODY["T"]:
        n = D.cross(D.sub(BODY["P"][c], BODY["P"][a]), D.sub(BODY["P"][b], BODY["P"][a]))
        for v in (a, b, c):
            for k in range(3): N[v][k] += n[k]
    N = [D.norm(n) for n in N] + gm.N
    PT = getattr(gm, "PT", None) or [""] * len(gm.P); parts = ["cialo"] + sorted(set(PT)); pi = {n: i for i, n in enumerate(parts)}
    S = getattr(gm, "S", None) or [1] * len(gm.P)
    W = BODY["W"] + [[(bi[b], w) for b, w in ws] for ws in gm.W]
    T = [tuple(t) for t in BODY["T"]] + [tuple(v + nb for v in t) for t in gm.T]; M = [0] * len(BODY["T"]) + gm.M
    if drop: T, M = zip(*[(t, m) for i, (t, m) in enumerate(zip(T, M)) if i not in drop])
    o = [struct.pack("i", len(names))] + [struct.pack("i", len(n)) + n.encode() for n in names] + [struct.pack("i", len(parts))] + [struct.pack("i", len(n)) + n.encode() for n in parts]
    o.append(struct.pack("ii", len(P), len(T)))
    o += [struct.pack("3f", *p) for p in P] + [struct.pack("3f", *n) for n in N]
    fw = []; fi = []
    for ws in W:
        ws = sorted(ws, key=lambda q: -q[1])[:8]; tot = sum(w for _, w in ws); ws = [(b, w / tot) for b, w in ws] + [(0, 0.0)] * (8 - len(ws))
        fi.append(struct.pack("8i", *(b for b, _ in ws))); fw.append(struct.pack("8f", *(w for _, w in ws)))
    o += fi + fw
    o.append(struct.pack("%di" % len(P), *([0] * nb + S))); o.append(struct.pack("%di" % len(P), *([0] * nb + [pi[x] for x in PT]))); o.append(struct.pack("%df" % len(P), *([0.0] * nb + [c[2] for c in gm.C])))
    o.append(b"".join(struct.pack("3i", *t) for t in T)); o.append(struct.pack("%di" % len(M), *M))
    f = os.path.join(CL, "mesh_%s.bin" % team); open(f, "wb").write(b"".join(o)); return gm, len(BODY["T"]), f

def png(path, W, H, rows):
    def ch(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0)) + ch(b"IDAT", zlib.compress(b"".join(b"\0" + r for r in rows), 6)) + ch(b"IEND", b""))

compile_tool(); POSES = os.path.join(CL, "poses.txt")
if "--render" in A:
    _, out, team, views = A[:4]; R = float(A[4]) if len(A) > 4 else 0.25; cz = float(A[5]) if len(A) > 5 else 92.0
    drop = None
    if not src:
        try:
            gm0, nt, _ = make(team); b, g = char_skin.load_cull(team, gm0, len(BODY["P"])); drop = set(b) | {t + nt for t in g}
        except Exception as e: print("bez ukrywania:", e)
    _, _, f = make(team, drop); vs = views.split(","); W, H = int(560 * 0.25 / R) if len(A) <= 4 else 760, 800; ims = []
    for v in vs:
        c, i, y = v.split(":"); raw = os.path.join(CL, "r.raw"); subprocess.run([EXE, "render", f, POSES, raw, c, i, y, str(W), str(H), str(R), "0", str(cz)], check=True); ims.append(open(raw, "rb").read())
    png(out, W * len(vs), H, [b"".join(im[y * W * 3:(y + 1) * W * 3] for im in ims) for y in range(H)]); sys.exit()

GROUPS = [("stoi", ("stoi",)), ("bieg", ("bieg",)), ("chod", ("chod",)), ("kucanie", ("kuca",)), ("skok", ("skok",)), ("gora", ("gora",)), ("dol", ("dol",)), ("przelad.", ("przelad",)), ("smierc", ("smierc",))]
def grp(c): return next(g for g, pre in GROUPS if c.startswith(pre))
cull = "--cull" in A; A = [a for a in A if a != "--cull"]; res = {}
for team in ("attack", "defend"):
    if only and team != only: continue
    gm, nt, f = make(team); out = os.path.join(CL, "test_%s.txt" % team)
    subprocess.run([EXE, "test", f, POSES, out, "1" if cull else "0"], check=True)
    tot = {}; bad = {}; pair = {}
    for l in open(out):
        q = l.rstrip("\n").split("\t")
        if q[0] == "total": k = (q[3], grp(q[1])); tot[k] = tot.get(k, 0) + int(q[4])
        elif q[0] == "bad":
            for K, d in (((q[3], grp(q[1])), bad), ((q[3], q[4]), pair)):
                a = d.setdefault(K, [0, 0.0, 0.0, ""]); a[0] += int(q[5]); a[1] += int(q[5]) * float(q[6])
                if float(q[7]) > a[2]: a[2] = float(q[7]); a[3] = q[1] + ":" + q[2]
        elif l.startswith("cull"):
            ids = [int(x) for x in l.split()[1:]]; b = [t for t in ids if t < nt]; g = [t - nt for t in ids if t >= nt]
            char_skin.save_cull(team, gm, len(BODY["P"]), b, g); print("%s: ukryte trojkaty: cialo %d z %d, ubranie %d z %d, zostaje %d" % (team, len(b), nt, len(g), len(gm.T), nt + len(gm.T) - len(ids)))
    parts = sorted({k[0] for k in tot}); print("\n== %s ==  %% wierzcholkow przebitych / najglebiej w cm" % team)
    print("%-14s" % "czesc" + "".join("%13s" % g for g, _ in GROUPS) + "%13s" % "razem"); T0 = [0, 0, 0.0]
    for p in parts + ["RAZEM"]:
        row = "%-14s" % p; s = [0, 0, 0.0]
        for g, _ in GROUPS + [("*", 0)]:
            ps = parts if p == "RAZEM" else [p]; gs = [x for x, _ in GROUPS] if g == "*" else [g]
            n = sum(tot.get((a, b), 0) for a in ps for b in gs); c = sum(bad.get((a, b), [0])[0] for a in ps for b in gs); mx = max(bad.get((a, b), [0, 0, 0.0])[2] for a in ps for b in gs)
            row += "%13s" % ("%.2f / %.1f" % (100.0 * c / max(n, 1), mx)); res["%s|%s|%s" % (team, p, g)] = [n, c, mx]
        print(row)
    print("najwieksze pary (przebita <- co wychodzi):")
    for k, a in sorted(pair.items(), key=lambda q: -q[1][1])[:16]: print("  %-14s <- %-14s %6d  sr. %.2f  max %.2f  %s" % (k[0], k[1], a[0], a[1] / a[0], a[2], a[3]))
if A: json.dump(res, open(A[0], "w"))
