"""Bind pose of the two characters without the engine: python Scripts/char_preview.py <out.png> [folder with another char_design.py]
Front, side, back, three quarter of both teams; prints the lit team area seen from every side (cm2) and the bounds against the hit boxes."""
import sys, os, math, zlib, struct
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
if len(sys.argv) > 2: sys.path.insert(0, os.path.abspath(sys.argv[2]))
import char_design as D
from char_body import VERTS, build_envs
R = 0.4                                             # cm per pixel
W, H = int(80/R), int(196/R)
COL = {0: (52, 58, 86), 2: (70, 235, 245), 3: (190, 255, 255)}
FIN = [(0.19, (72, 50, 44)), (0.40, (104, 112, 134)), (0.59, (58, 62, 104)), (0.76, (84, 76, 116)), (0.92, (196, 146, 70)), (9, (255, 200, 110))]
def view(gm, yaw):
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    Z = [-1e9]*(W*H); I = [(30, 32, 44)]*(W*H); T = [0]*(W*H)
    def P(p): return ((40-(p[0]*c - p[1]*s))/R, (190-p[2])/R, p[0]*s + p[1]*c)      # camera in front (+Y), mirrored like a photo
    for v in VERTS:
        x, y, z = P(v)
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                i = (int(y)+dy)*W+int(x)+dx
                if 0 <= i < W*H and z > Z[i]: Z[i] = z; I[i] = COL[0]; T[i] = 0
    Q = [P(p) for p in gm.P]
    for t, mat in zip(gm.T, gm.M):
        a, b, d = Q[t[0]], Q[t[1]], Q[t[2]]
        ar = (b[0]-a[0])*(d[1]-a[1])-(b[1]-a[1])*(d[0]-a[0])
        if abs(ar) < 1e-6: continue
        n = gm.N[t[0]]; l = 0.45+0.55*max(0, n[0]*(c*0.4+s*0.6)+n[1]*(-s*0.4+c*0.6)+n[2]*0.6)
        if mat == 1: col = next(k for lim, k in FIN if gm.C[t[0]][2] < lim); col = tuple(min(255, int(k*l*1.2)) for k in col)
        else: col = tuple(int(k*(0.8+0.2*l)) for k in COL[mat])
        for y in range(max(0, math.ceil(min(a[1], b[1], d[1])-0.5)), min(H, int(max(a[1], b[1], d[1])+0.5)+1)):
            for x in range(max(0, math.ceil(min(a[0], b[0], d[0])-0.5)), min(W, int(max(a[0], b[0], d[0])+0.5)+1)):
                px, py = x+0.5, y+0.5
                w1 = ((px-a[0])*(d[1]-a[1])-(py-a[1])*(d[0]-a[0]))/ar; w2 = ((b[0]-a[0])*(py-a[1])-(b[1]-a[1])*(px-a[0]))/ar
                if w1 < -0.001 or w2 < -0.001 or w1+w2 > 1.001: continue
                z = a[2]+(b[2]-a[2])*w1+(d[2]-a[2])*w2; i = y*W+x
                if z > Z[i]: Z[i] = z; I[i] = col; T[i] = mat
    return I, sum(1 for t in T if t in (2, 3))*R*R
E = build_envs(); rows = []
for name, f in (("attack", D.build_attack), ("defend", D.build_defend)):
    gm = f(E); ims = []; area = []
    for yaw in (0, 90, 180, 270, 215, 35): i, a = view(gm, yaw); ims.append(i); area.append(round(a))
    print(name, 'tris', len(gm.T), 'team area front/side/back/side/back-3-4/front-3-4', area, 'bounds', [(round(min(p[k] for p in gm.P), 1), round(max(p[k] for p in gm.P), 1)) for k in range(3)])
    rows += [b''.join(bytes(c) for im in ims for c in im[y*W:(y+1)*W]) for y in range(H)]
def ch(t, d): return struct.pack('>I', len(d))+t+d+struct.pack('>I', zlib.crc32(t+d))
open(sys.argv[1], 'wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR', struct.pack('>IIBBBBB', W*6, len(rows), 8, 2, 0, 0, 0))+ch(b'IDAT', zlib.compress(b''.join(b'\0'+r for r in rows)))+ch(b'IEND', b''))
