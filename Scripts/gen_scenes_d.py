# gen_scenes_d.py - wall detail round: painted murals and the eye-level layer. Writes Source/Overprint/OPDressScenes_D.inc (GENERATED, edit this script).
# Positions are map cells. A wall face is (yaw of the outward normal, line of the wall plane); 'u' runs along it (x for yaw +-90, y for 0 / 180).
# The scene placer skips any line that would overlap a window, door, sign or breakable wall (log: OPSCENE ... SKIPPED).
import os
OUT = []

def k(piece, face, line, u, z=0.0, s=1.0, sx=None, sz=None, cls=1, note="", tint=""):
    x, y = (u, line) if face in (90, -90) else (line, u)
    sx = s if sx is None else sx; sz = s if sz is None else sz
    OUT.append('\t{ TEXT("K"), TEXT("%s"), %.2ff, %.2ff, %.1ff, %.1ff, 0.f, %.3ff, 1.000f, %.3ff, TEXT("%s"), %d, TEXT("%s") },' % (piece, x, y, face, z, sx, sz, tint, cls, note or piece))

def mural(piece, face, line, u, z=115.0, s=1.0):
    k("mu_" + piece, face, line, u, z, s, cls=0, note="mural over")

# ---------------------------------------------------------------- painted murals: one landmark per area, never two alike
mural("wave",       -90, 15, 72.2, 118, 0.95)     # A approach: right wall before the arch
mural("kite",       90, 68, 58.0, 112, 1.0)       # Rzeznicza: long blank wall
mural("fish",       180, 109, 66.0, 118, 1.05)    # Podworze B: the blue wall
mural("compass",    0, 95, 52.0, 112, 1.0)        # Garaz: end wall of the defence yard
mural("lighthouse", 90, 32, 30.5, 110, 1.0)       # Piwnica
mural("heron",      0, 100, 35.5, 92, 0.95)        # Podworze A
mural("moon",       180, 81, 7.5, 92, 0.95)       # Ogrod: end wall
mural("octopus",    0, 18, 76.35, 122, 0.9)        # Sklad: harbour store
mural("boat",       90, 40, 10.0, 110, 1.0)       # attack base, north side
mural("guild",      -90, 59, 41.0, 108, 0.9)         # Zjazd / Rynek
mural("teapot",     -90, 67, 27.8, 112, 0.95)     # Magazyn: tea store

# ---------------------------------------------------------------- eye level: dado in sections with quiet stretches, a few boards and tools
MURALS = [("mu", l) for l in []]
def dado(piece, face, line, a, b, skip=()):
    """2 m sections between cells a and b; 'skip' = (from, to) ranges left bare (murals); every = leave each n-th section out"""
    u = a + 1.0
    while u + 1.0 <= b + 0.01:
        if not any(u + 1.0 > s0 and u - 1.0 < s1 for s0, s1 in skip):
            k("dt_" + piece, face, line, u, 0.0, note="dado", cls=1, sz=0.78 if piece in ("tiles", "panel") else None)
        u += 2.0

# defence side: the grey walls get colour below eye height
dado("band_sea",   -90, 55, 95.0, 105.0)
dado("band_sea",    90, 45, 92.0, 100.0)
dado("band_sea",    90, 45, 105.0, 109.0)
dado("band_sea",   180, 109, 45.0, 55.0)
dado("band_sea",     0, 100, 30.0, 45.0)
dado("band_rust",  180, 109, 55.0, 75.0)
dado("band_navy",   90, 47, 21.0, 31.0)
dado("band_navy",  180, 34, 32.0, 40.0)
dado("band_navy",   90, 32, 24.0, 34.0)
dado("band_navy",    0, 24, 37.0, 40.0)
dado("band_navy",  -90, 40, 24.0, 31.0)
# zjazd end wall and the garden walls
dado("band_teal",    0, 31, 40.0, 47.0)
dado("band_teal",    0, 31, 53.0, 59.0)
dado("band_teal",  180, 34, 44.0, 56.0)
dado("band_teal",   90, 4, 56.0, 80.0)
dado("band_teal",  -90, 10, 59.0, 64.0)
# shop lanes: tiles
dado("tiles",       90, 14, 22.0, 35.0)
dado("tiles",      -90, 28, 24.0, 35.0)
dado("tiles",       90, 50, 36.0, 48.0)
# boards, price lists
for face, line, u, z in ((-90, 59, 66.0, 122), (90, 4, 61.0, 122), (90, 40, 5.0, 108), (90, 40, 14.5, 108), (-90, 25, 57.5, 108), (90, 70, 72.5, 108), (90, 50, 49.0, 108), (-90, 55, 101.0, 122), (180, 105, 38.0, 122)):
    k("dt_notice", face, line, u, z, note="notice board")
for face, line, u in ((90, 14, 33.5), (90, 68, 53.5), (90, 66, 39.0), (-90, 28, 27.0), (90, 50, 46.0), (-90, 59, 34.5)):
    k("dt_prices", face, line, u, 112, note="price board")
# attack lane to site A: the near part of the right wall below the wave
dado("band_rust",  -90, 15, 66.0, 70.0)
k("dt_notice", -90, 15, 70.0, 145, s=0.55, note="notice board")
# cellar: gear hung above the dado
k("na_net", -90, 40, 27.0, 175, note="net")
k("na_oars", 0, 24, 38.5, 185, note="oars")

# Heaven: the deck edge above site A gets stone courses with a coping (west face x = 85, south face y = 17)
for u in (86.0, 88.0): k("dt_retain", 90, 17, u, 0.0, note="retaining wall")
for u in (12.0, 14.0, 16.0): k("dt_retain", 180, 85, u, 0.0, note="retaining wall")

# ---------------------------------------------------------------- round 2: the emptiest walls and bare ground (festival being set up)
def g(piece, x, y, yaw=0.0, s=1.0, note="ground"):
    OUT.append('\t{ TEXT("KF"), TEXT("%s"), %.2ff, %.2ff, %.1ff, 0.f, 0.f, %.3ff, %.3ff, 1.000f, TEXT(""), 2, TEXT("%s") },' % (piece, x, y, yaw, s, s, note))

for face, line, u in ((0, 74, 27.35), (0, 100, 65.35), (90, 55.35, 41), (90, 35.35, 56), (-90, 35.35, 44)):
    if face in (90, -90): line, u = u, line
    k("dt_drying", face, line, u, 345, note="lanterns drying")
for x, y, yaw in ((101.0, 47.6, 20), (9.0, 47.5, 70), (12.5, 55.5, 190), (71.5, 53.0, 10), (68.0, 56.0, 120), (27.0, 20.5, 80), (31.5, 23.0, 200), (29.0, 36.5, 40), (40.0, 43.5, 0), (56.0, 57.5, 95), (76.0, 36.0, 215)):
    g("gd_scraps", x, y, yaw)
for x, y in ((10.0, 50.0), (29.5, 35.5), (70.0, 54.5)):
    g("drain_cover_100", x, y, note="drain")

# ---------------------------------------------------------------- round 3: architecture on the long blank walls (face, wall line, u along it)
def w3(piece, face, line, u, z=0.0, s=1.0, sz=None):
    k(piece, face, line, u, z, s, sz=sz, cls=1, note="arch3", tint="dark" if piece == "wa_timber" else "")
# Plac: south wall seen from the middle (s2_h) and the end wall (v_plac). Free spans were found by probing (windows stay).
w3("wa_arch", -90, 59, 54.8, sz=0.9); w3("wa_shrine", -90, 59, 59.4, 112)
w3("wa_arch", -90, 59, 63.0, sz=0.9); w3("wa_shrine", -90, 59, 67.0, 112); w3("wa_buttress", -90, 59, 71.0)
# Zaulek: walls close to the player
w3("wa_shrine", -90, 44, 35.2, 112); w3("wa_buttress", -90, 44, 36.3)
w3("wa_buttress", -90, 46, 39.7); w3("wa_shrine", -90, 46, 49.2, 112)
w3("wa_arch", 90, 41, 35.8, sz=0.9); w3("wa_buttress", 90, 41, 39.7)
# short lane, east wall
w3("wa_shrine", 180, 78, 33.0, 112); w3("wa_buttress", 180, 78, 39.1)
# passage
w3("wa_arch", 90, 45, 84.5, sz=0.9); w3("wa_timber", 90, 45, 89.3, sz=0.85); w3("wa_buttress", 90, 45, 95.0); w3("wa_shrine", 90, 45, 97.8, 112)
w3("wa_arch", -90, 49, 77.4, sz=0.9); w3("wa_shrine", -90, 49, 86.3, 112); w3("wa_timber", -90, 49, 91.5, sz=0.85)
# Podworze A
w3("wa_ladder", 180, 105, 31.6); w3("wa_buttress", 180, 105, 35.0); w3("wa_arch", 180, 105, 36.7, sz=0.9); w3("wa_shrine", 180, 105, 43.0, 112)

# festival being set up where nobody fights (the attackers' spawn): ladders with lanterns, a net left to be mended
w3("wa_ladder", -90, 53, 22.4); w3("wa_ladder", 90, 47, 27.5)
k("na_net", -90, 53, 25.6, 110, 0.8, cls=1, note="net being mended")
# the plac: a border on either side of the stall
for x in (65.0, 69.0, 73.0): g("gd_inlay", x, 55.4, 0, note="paving")

# wide bare ground: borders with arrow stones toward the sites, drain channels
for x, y, yaw in ((12.0, 45.5, -90), (12.0, 41.5, -90), (12.0, 54.5, 90), (12.0, 58.0, 90), (15.5, 50.0, 0), (20.0, 50.0, 0)):
    g("gd_inlay", x, y, yaw, note="paving")
for x, y, yaw in ((7.5, 47.0, 90), (7.5, 53.0, 90), (100.5, 52.5, 0), (104.5, 52.5, 0), (66.0, 56.6, 0), (70.0, 56.6, 0)):
    g("gd_gutter", x, y, yaw, note="drain")
for x, y in ((12.0, 50.0), (101.0, 49.5)):
    g("canal_cover_100", x, y, note="drain")

head = ["// Wall detail round (murals, eye-level layer). GENERATED by Scripts/gen_scenes_d.py - edit the script, then run it."]
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Source", "Overprint", "OPDressScenes_D.inc"), "w", encoding="utf-8", newline="\n").write("\n".join(head + OUT) + "\n")
print(len(OUT), "lines")
