# prev.py - tiny software rasteriser to look at generated meshes without Unreal (orthographic views, lambert + rim). Pure python.
import math, zlib, struct, json, os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
from kit_lib import *

def write_png(path, W, H, rgb):
    raw = bytearray()
    for y in range(H): raw.append(0); raw += rgb[y * W * 3:(y + 1) * W * 3]
    def ch(t, d): c = struct.pack(">I", len(d)) + t + d; return c + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0)) + ch(b"IDAT", zlib.compress(bytes(raw), 6)) + ch(b"IEND", b""))

def load_body(path):
    d = json.load(open(path)); return d

def render(tris, W, H, cam_yaw, zlo, zhi, cx=0.0, pitch=0.0, bg=(40, 44, 52), light=(0.4, -0.5, 0.75)):
    """tris: list of (p0,p1,p2,n0,n1,n2,color(rgb 0..1), ao). Orthographic, camera looks from yaw (deg, 0 = from +Y front)."""
    cy, sy = math.cos(math.radians(cam_yaw)), math.sin(math.radians(cam_yaw))
    scale = H / (zhi - zlo)
    zb = [1e9] * (W * H); buf = bytearray(bytes(bg) * (W * H))
    L = norm(light)
    def proj(p):
        x = p[0] * cy - p[1] * sy; d = p[0] * sy + p[1] * cy   # screen x = right, d = depth towards viewer
        return (W / 2 + (x - cx) * scale, H - (p[2] - zlo) * scale, -d)
    def rotn(n): return (n[0] * cy - n[1] * sy, n[0] * sy + n[1] * cy, n[2])
    for (p0, p1, p2, n0, n1, n2, col, ao) in tris:
        a, b, c = proj(p0), proj(p1), proj(p2)
        minx = max(0, int(min(a[0], b[0], c[0]))); maxx = min(W - 1, int(max(a[0], b[0], c[0])) + 1)
        miny = max(0, int(min(a[1], b[1], c[1]))); maxy = min(H - 1, int(max(a[1], b[1], c[1])) + 1)
        den = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
        if abs(den) < 1e-9: continue
        fn = cross(sub(p1, p0), sub(p2, p0)); fl = length(fn)
        if fl < 1e-9: continue
        # back-face cull using the vertex normals
        vn = add(add(n0, n1), n2)
        if dot(rotn(vn), (0, 0, 1)) * 0 + (vn[0] * (-sy) + vn[1] * cy) < -0.0 and False: continue
        rn0, rn1, rn2 = rotn(n0), rotn(n1), rotn(n2)
        for y in range(miny, maxy + 1):
            for x in range(minx, maxx + 1):
                l1 = ((b[1] - c[1]) * (x + 0.5 - c[0]) + (c[0] - b[0]) * (y + 0.5 - c[1])) / den
                l2 = ((c[1] - a[1]) * (x + 0.5 - c[0]) + (a[0] - c[0]) * (y + 0.5 - c[1])) / den
                l3 = 1 - l1 - l2
                if l1 < -0.001 or l2 < -0.001 or l3 < -0.001: continue
                z = l1 * a[2] + l2 * b[2] + l3 * c[2]
                i = y * W + x
                if z >= zb[i]: continue
                zb[i] = z
                n = (rn0[0] * l1 + rn1[0] * l2 + rn2[0] * l3, rn0[1] * l1 + rn1[1] * l2 + rn2[1] * l3, rn0[2] * l1 + rn1[2] * l2 + rn2[2] * l3)
                nl = math.sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) or 1.0
                n = (n[0] / nl, n[1] / nl, n[2] / nl)
                lam = max(0.0, n[0] * L[0] + n[1] * L[1] + n[2] * L[2])
                rim = (1 - max(0.0, n[1] * -1)) ** 2   # n.y is toward viewer after rotation? (depth axis y) keep simple
                sh = (0.38 + 0.18 * (n[2] * 0.5 + 0.5) + 0.62 * lam) * ao
                o = i * 3
                buf[o] = min(255, int(col[0] * sh * 255)); buf[o + 1] = min(255, int(col[1] * sh * 255)); buf[o + 2] = min(255, int(col[2] * sh * 255))
    return bytes(buf)

def mesh_tris(m, colors, body=False, ao=True):
    out = []
    for (a, b, c), mid in zip(m.T, m.M):
        col = colors.get(mid, (0.6, 0.6, 0.6))
        g = (m.C[a][1] + m.C[b][1] + m.C[c][1]) / 3.0 if ao else 1.0
        out.append((m.P[a], m.P[b], m.P[c], m.N[a], m.N[b], m.N[c], col, g))
    return out

def body_tris(d, col=(0.28, 0.30, 0.34)):
    P = d["pos"]; out = []
    # smooth normals
    acc = [(0, 0, 0)] * len(P)
    for (a, b, c) in d["tri"]:
        n = cross(sub(P[b], P[a]), sub(P[c], P[a]))
        for v in (a, b, c): acc[v] = add(acc[v], n)
    N = [norm(n) for n in acc]
    # winding fix: check against outward-ness using vertex normal
    for (a, b, c) in d["tri"]:
        n = cross(sub(P[b], P[a]), sub(P[c], P[a]))
        if dot(n, add(add(N[a], N[b]), N[c])) < 0: b, c = c, b
        out.append((P[a], P[b], P[c], N[a], N[b], N[c], col, 1.0))
    return out

def sheet(path, tris, views=((0, "front"), (90, "side"), (180, "back"), (45, "34")), W=300, H=560, zlo=-2, zhi=186, cx=0, bg=(40, 44, 52)):
    imgs = [render(tris, W, H, v, zlo, zhi, cx=cx, bg=bg) for v, _ in views]
    SW = W * len(views); rgb = bytearray(SW * H * 3)
    for k, im in enumerate(imgs):
        for y in range(H):
            rgb[(y * SW + k * W) * 3:(y * SW + k * W + W) * 3] = im[y * W * 3:(y + 1) * W * 3]
    write_png(path, SW, H, bytes(rgb))
