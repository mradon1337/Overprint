# gen_noise_bank.py - writes Saved/gen/T_KitNoiseBank.png (1024x1024 RGBA8, tileable): R = value noise (64 cells), G = 3-octave fBm (64/128/256 cells, weights .55/.30/.15),
# B = independent value noise, A = independent fBm. Smoothstep-interpolated like the old per-pixel VN() so the look matches. Pure python (no numpy). Usage: python Scripts/gen_noise_bank.py
import os, random, struct, zlib
S = 1024
def octave(cells, seed):
    rnd = random.Random(seed)
    L = [[rnd.random() for _ in range(cells)] for _ in range(cells)]
    k = cells / S
    wx = []; cx0 = []; cx1 = []
    for x in range(S):
        t = x * k; c = int(t); f = t - c
        wx.append(f * f * (3 - 2 * f)); cx0.append(c); cx1.append((c + 1) % cells)
    out = []
    for y in range(S):
        t = y * k; c = int(t); f = t - c; wy = f * f * (3 - 2 * f)
        r0 = L[c]; r1 = L[(c + 1) % cells]
        row = []
        for x in range(S):
            a0 = r0[cx0[x]]; a1 = r1[cx0[x]]; w = wx[x]
            a = a0 + (r0[cx1[x]] - a0) * w; b = a1 + (r1[cx1[x]] - a1) * w
            row.append(a + (b - a) * wy)
        out.append(row)
    return out
def comb(parts):
    out = []
    for y in range(S):
        rows = [(w, o[y]) for (w, o) in parts]
        out.append([sum(w * r[x] for (w, r) in rows) for x in range(S)])
    return out
R = octave(64, 11)
G = comb([(0.55, octave(64, 21)), (0.30, octave(128, 22)), (0.15, octave(256, 23))])
B = octave(64, 31)
A = comb([(0.55, octave(64, 41)), (0.30, octave(128, 42)), (0.15, octave(256, 43))])
def norm(ch):
    lo = min(min(r) for r in ch); hi = max(max(r) for r in ch)
    return [[(v - lo) / (hi - lo) for v in r] for r in ch]
# keep the mean at 0.5 and the contrast of the original (value noise 0..1); fBm is stretched like the original sum (0..1 range weights sum to 1) -> no normalisation of R/B, plain clamp of G/A
raw = []
def q16(v): return min(65535, max(0, int(v * 65535 + 0.5)))
for y in range(S):
    row = bytearray()
    for x in range(S):
        row += struct.pack(">HHHH", q16(R[y][x]), q16(G[y][x]), q16(B[y][x]), q16(A[y][x]))
    raw.append(b"\x00" + bytes(row))
data = b"".join(raw)
def chunk(t, d): c = struct.pack(">I", len(d)) + t + d; return c + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", S, S, 16, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(data, 6)) + chunk(b"IEND", b"")
os.makedirs("Saved/gen", exist_ok=True)
open("Saved/gen/T_KitNoiseBank.png", "wb").write(png); print("written", len(png))

# ---- derivative bank T_KitNoiseBankD: R,G = dG/dp (x,y; per noise cell, 64 cells per tile), B,A = same for A. Encoded v = 0.5 + d / 6 (decoded in the shader as (v - 0.5) * 6)
def deriv(F):
    k = S / 64.0   # texels per cell
    dx = [[(F[y][(x + 1) % S] - F[y][(x - 1) % S]) * 0.5 * k for x in range(S)] for y in range(S)]
    dy = [[(F[(y + 1) % S][x] - F[(y - 1) % S][x]) * 0.5 * k for x in range(S)] for y in range(S)]
    return dx, dy
gx, gy = deriv(G); ax, ay = deriv(A)
def enc(d): return min(65535, max(0, int((0.5 + d / 6.0) * 65535 + 0.5)))
raw = []
for y in range(S):
    row = bytearray()
    for x in range(S):
        row += struct.pack(">HHHH", enc(gx[y][x]), enc(gy[y][x]), enc(ax[y][x]), enc(ay[y][x]))
    raw.append(b"\x00" + bytes(row))
png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", S, S, 16, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(b"".join(raw), 6)) + chunk(b"IEND", b"")
open("Saved/gen/T_KitNoiseBankD.png", "wb").write(png); print("written D", len(png))
