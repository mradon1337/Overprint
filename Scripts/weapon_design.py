# weapon_design.py - the six guns, grenades, bomb and charge. Each builder returns (parts, meta); parts = {name: GMesh}.
from weapon_lib import *

def new(): return {"body": P(), "mag": P(), "slide": P()}

# ------------------------------------------------------------------------------------------------ PISTOL
def pistol():
    p = new(); b, mg, sl = p["body"], p["mag"], p["slide"]
    # frame with trigger guard + slanted grip
    ext(b, [(-5.8, 5.4), (-5.8, 3.4), (-4.0, 2.2), (-3.6, -9.6), (3.0, -9.6), (3.1, 1.2), (4.3, 1.6), (7.0, 1.6), (7.4, 3.0), (13.0, 3.0), (13.6, 4.2), (13.6, 5.6)], -1.2, 1.2, mat=BODY, rad=0.6)
    ext(b, [(3.4, 1.8), (3.6, 0.0), (6.4, 0.0), (7.2, 1.8)], -1.0, 1.0, mat=BODY, rad=0.3)                           # trigger guard web
    ext(b, [(3.2, 0.9), (6.2, 0.9), (6.2, 0.2), (3.2, 0.2)], -0.12, 0.12, mat=BODY, rad=0.05)
    ext(b, [(1.2, 0.5), (1.9, 0.5), (1.5, -1.6), (0.9, -1.6)], -0.35, 0.35, mat=STEEL, rad=0.1)                      # trigger
    for sg in (1, -1):
        ext(b, [(-3.7, 1.0), (2.8, 1.0), (2.9, -9.0), (-3.4, -9.0)], sg * 1.2 if sg > 0 else -1.55, (1.55 if sg > 0 else -1.2), mat=ACC, rad=0.7, var=0.5)
    for i in range(6):   # grip serrations
        for sg in (1, -1): bx(b, (sg * 1.62, -0.4 - 0, -1.0 - i * 1.25), (0.1, 5.2, 0.35), r=0.05, mat=BODY, var=0.05, wear=0.0)
    bx(b, (0, 12.8, 5.0), (1.6, 1.4, 0.9), r=0.2, mat=STEEL)                                                         # recoil spring guide
    # slide
    ext(sl, [(-6.2, 5.6), (15.8, 5.6), (15.8, 10.2), (14.6, 10.8), (-4.6, 10.8), (-6.2, 10.0)], -1.3, 1.3, mat=BODY, rad=0.45, var=0.3)
    for i in range(7): bx(sl, (0, -5.0 + i * 0.75, 10.1), (2.7, 0.28, 1.2), r=0.05, mat=BODY, var=0.02, wear=0.0)      # rear serrations
    bx(sl, (0, -3.6 + 0, 11.0), (1.2, 0.9, 0.7), r=0.15, mat=BODY)                                                    # rear sight
    bx(sl, (0, 14.8, 11.1), (0.7, 0.8, 0.8), r=0.15, mat=ACC)                                                         # front sight (accent dot)
    bx(sl, (1.32, 4.0, 8.6), (0.14, 5.5, 1.9), r=0.1, mat=BODY, var=0.02, wear=0.0)                                   # ejection port
    ext(sl, [(1.0, 10.8), (8.0, 10.8), (8.0, 11.3), (1.0, 11.3)], -0.3, 0.3, mat=ACC, rad=0.1, var=1.0)                      # lit strip
    tube(sl, 15.6, 16.4, 8.0, 0.65, mat=STEEL, seg=12)                                                                # barrel tip
    screws(sl, [(1.4, -3.0, 8.5), (-1.4, -3.0, 8.5)])
    # magazine
    ext(mg, [(-3.0, 1.4), (2.5, 1.4), (2.6, -9.2), (-2.8, -9.2)], -1.0, 1.0, mat=BODY, rad=0.4, var=0.3)
    for sg in (1, -1): bx(mg, (sg * 1.05, -0.2, -4.4), (0.16, 1.8, 8.0), r=0.05, mat=ACC, var=1.0, wear=0.0)
    ext(mg, [(-3.2, -9.0), (2.8, -9.0), (2.8, -10.2), (-3.2, -10.2)], -1.35, 1.35, mat=ACC, rad=0.4, var=0.5)
    meta = dict(muzzle=(0, 16.6, 8.0), lgrip=None, magdir=(0, 0.12, -1), magtravel=14.0, slidetravel=3.2, eject=(1.5, 4.0, 9.0), accent=(1.0, 0.52, 0.10), left=(0, 4.0, -2.0))
    return p, meta

# ------------------------------------------------------------------------------------------------ HEAVY PISTOL
def heavy_pistol():
    # silhouette against the light pistol (slim, short): hand cannon with a long heavy barrel, a deep under-lug, a tall muzzle block and a hammer spur
    p = new(); b, mg, sl = p["body"], p["mag"], p["slide"]
    ext(b, [(-6.4, 6.4), (-6.4, 3.6), (-4.4, 2.4), (-4.0, -10.4), (3.6, -10.4), (3.8, 1.4), (5.0, 1.8), (8.4, 1.8), (9.0, 1.0), (29.0, 1.0), (30.0, 2.4), (30.0, 6.4), (-5.4, 6.4)], -1.7, 1.7, mat=BODY, rad=0.7)
    ext(b, [(3.8, 2.0), (4.0, -0.4), (7.8, -0.4), (8.6, 2.0)], -1.3, 1.3, mat=BODY, rad=0.4)
    ext(b, [(1.4, 0.6), (2.3, 0.6), (1.9, -2.0), (1.1, -2.0)], -0.4, 0.4, mat=STEEL, rad=0.12)
    for sg in (1, -1):
        ext(b, [(-4.2, 1.2), (3.2, 1.2), (3.4, -10.0), (-3.9, -10.0)], 1.7 if sg > 0 else -2.2, 2.2 if sg > 0 else -1.7, mat=ACC, rad=0.8)
    for i in range(7):
        for sg in (1, -1): bx(b, (sg * 2.25, -0.3, -0.6 - i * 1.3), (0.1, 6.0, 0.4), r=0.05, mat=BODY, var=0.05, wear=0.0)
    # under-lug: a thick slab under the whole barrel
    ext(b, [(12.0, 1.4), (28.0, 1.4), (28.6, 4.8), (12.0, 4.8)], -2.1, 2.1, mat=BODY, rad=0.8, var=0.45)
    for sg in (1, -1): bx(b, (sg * 2.14, 20.0, 3.0), (0.14, 12.0, 1.0), r=0.06, mat=ACC, var=1.0, wear=0.0)
    # slide: thick, with a tall rib
    ext(sl, [(-7.0, 6.4), (18.0, 6.4), (18.0, 12.8), (16.0, 13.4), (-5.0, 13.4), (-7.0, 12.2)], -2.0, 2.0, mat=BODY, rad=0.55, var=0.3)
    for i in range(8): bx(sl, (0, -5.7 + i * 0.8, 12.4), (4.1, 0.3, 2.0), r=0.05, mat=BODY, var=0.02, wear=0.0)
    bx(sl, (0, -4.5, 14.2), (1.8, 1.1, 1.2), r=0.2, mat=BODY)
    for i in range(3): bx(sl, (2.02, 5.0 + i * 3.6, 10.0), (0.14, 2.2, 0.7), r=0.05, mat=ACC, var=1.0)             # lit chevrons
    for i in range(3): bx(sl, (-2.02, 5.0 + i * 3.6, 10.0), (0.14, 2.2, 0.7), r=0.05, mat=ACC, var=1.0)
    screws(sl, [(2.05, -3.0, 9.0), (-2.05, -3.0, 9.0), (2.05, 16.0, 9.0), (-2.05, 16.0, 9.0)])
    # hammer spur
    ext(b, [(-6.2, 9.6), (-8.6, 12.6), (-9.6, 11.6), (-7.6, 7.6), (-6.2, 7.6)], -0.6, 0.6, mat=STEEL, rad=0.2)
    # long barrel with rib, then the muzzle block
    ext(b, [(17.6, 6.2), (30.0, 6.2), (30.0, 11.6), (17.6, 11.6)], -1.35, 1.35, mat=STEEL, rad=0.9, var=0.4)
    ext(b, [(17.6, 11.4), (29.0, 11.4), (29.0, 12.6), (17.6, 12.6)], -0.6, 0.6, mat=BODY, rad=0.2)
    ext(b, [(28.6, 2.0), (36.0, 2.0), (36.0, 14.0), (32.0, 15.0), (28.6, 13.6)], -2.4, 2.4, mat=BODY, rad=0.8, var=0.35)
    for i in range(3): bx(b, (0, 30.4 + i * 1.9, 14.6), (3.0, 0.8, 0.9), r=0.1, mat=STEEL, var=0.02, wear=0.0)
    for sg in (1, -1): bx(b, (sg * 2.44, 32.4, 8.4), (0.14, 3.4, 5.2), r=0.3, mat=ACC, var=0.6, wear=0.0)         # lit port on the muzzle block
    tube(b, 35.6, 37.2, 8.8, 1.5, mat=STEEL, seg=14)
    bx(b, (0, 33.8, 15.8), (0.9, 1.2, 1.4), r=0.2, mat=ACC)                                                      # front sight
    ext(mg, [(-3.4, 1.8), (3.0, 1.8), (3.1, -10.6), (-3.2, -10.6)], -1.25, 1.25, mat=BODY, rad=0.4, var=0.3)
    ext(mg, [(-3.6, -10.4), (3.3, -10.4), (3.3, -11.8), (-3.6, -11.8)], -1.7, 1.7, mat=ACC, rad=0.4, var=0.5)
    for sg in (1, -1): bx(mg, (sg * 1.3, -0.2, -4.6), (0.16, 2.0, 9.0), r=0.05, mat=ACC, var=1.0, wear=0.0)
    meta = dict(muzzle=(0, 37.4, 8.8), lgrip=None, magdir=(0, 0.1, -1), magtravel=16.0, slidetravel=4.2, eject=(2.1, 5.0, 11.0), accent=(1.0, 0.70, 0.16), left=(0, 4.0, -2.0))
    return p, meta

# ------------------------------------------------------------------------------------------------ SMG
def smg():
    p = new(); b, mg, sl = p["body"], p["mag"], p["slide"]
    # lower receiver + grip
    ext(b, [(-14.0, 6.0), (-14.0, 0.0), (-6.0, -0.5), (-5.0, -10.5), (1.6, -10.5), (2.0, -1.0), (5.0, -0.6), (16.0, -0.4), (16.0, 6.0)], -2.0, 2.0, mat=BODY, rad=0.6)
    ext(b, [(1.2, 0.0), (5.8, 0.0), (6.2, -2.0), (2.6, -2.8)], -1.1, 1.1, mat=BODY, rad=0.3)
    ext(b, [(1.2, -0.4), (1.9, -0.4), (1.5, -3.0), (0.9, -3.0)], -0.4, 0.4, mat=STEEL, rad=0.1)
    for sg in (1, -1): ext(b, [(-4.6, -1.5), (1.2, -1.5), (1.4, -10.0), (-4.2, -10.0)], 2.0 if sg > 0 else -2.4, 2.4 if sg > 0 else -2.0, mat=ACC, rad=0.7)
    # upper receiver
    ext(b, [(-15.0, 11.0), (-15.0, 5.6), (22.0, 5.6), (22.0, 11.2), (19.0, 12.0), (-12.0, 12.0)], -2.2, 2.2, mat=BODY, rad=0.7, var=0.3)
    rail(b, -12.0, 17.0, 12.0, w=2.4, h=1.0)
    dot_sight(b, 4.0, 12.9, w=3.2, l=6.5, h=4.6)
    # barrel shroud with vents + muzzle device
    tube(b, 22.0, 34.0, 8.3, 2.4, mat=BODY, seg=18, r=0.3, var=0.3)
    for i in range(6):
        for ang in (0, 60, 120, 180, 240, 300):
            a = math.radians(ang); bx(b, (math.cos(a) * 2.5, 23.4 + i * 1.9, 8.3 + math.sin(a) * 2.5), (0.5 if abs(math.cos(a)) > 0.5 else 1.0, 0.9, 1.0 if abs(math.cos(a)) > 0.5 else 0.5), r=0.05, mat=BODY, var=0.02, wear=0.0)
    tube(b, 34.0, 36.4, 8.3, 1.2, mat=STEEL, seg=14)
    tube(b, 34.6, 35.4, 8.3, 1.7, mat=ACC, seg=14)
    for sg in (1, -1): bx(b, (sg * 2.25, 9.0, 8.4), (0.16, 8.0, 0.8), r=0.07, mat=ACC, var=1.0, wear=0.0)      # lit slit
    # vertical foregrip + underside
    ext(b, [(15.6, 6.0), (22.0, 6.0), (22.0, -1.6), (18.6, -1.6), (15.6, 2.0)], -1.8, 1.8, mat=BODY, rad=0.4)   # joins the foregrip to the receiver
    ext(b, [(18.4, -1.2), (21.6, -1.2), (21.2, -9.6), (18.6, -9.6)], -1.5, 1.5, mat=ACC, rad=0.7, var=0.4)
    for i in range(5): bx(b, (0, 20.0, -2.5 - i * 1.3), (3.25, 0.25, 0.35), r=0.05, mat=BODY, var=0.05, wear=0.0)
    # collapsed stock (wire frame) and buffer
    ext(b, [(-15.0, 9.0), (-26.0, 8.4), (-26.0, 7.4), (-15.0, 7.8)], -0.6, 0.6, mat=STEEL, rad=0.2)
    for sg in (1, -1): tube(b, -26.0, -15.0, 8.2, 0.45, x=sg * 1.6, mat=STEEL, seg=8, r=0.05)
    ext(b, [(-26.0, 10.6), (-27.4, 10.0), (-27.4, 2.4), (-26.0, 2.0)], -2.6, 2.6, mat=ACC, rad=0.5)
    ext(b, [(-26.0, 10.0), (-26.0, 3.0)] + [(-26.0 + 0.0, 3.0)], -2.6, 2.6, mat=BODY, rad=0.0) if False else None
    bx(b, (0, -26.2, 6.5), (1.0, 1.4, 8.0), r=0.3, mat=STEEL, var=0.8)
    # ejection port, screws, bolt slide (charging handle)
    bx(b, (2.22, 4.0, 9.0), (0.12, 7.0, 2.4), r=0.08, mat=BODY, var=0.02, wear=0.0)
    screws(b, [(2.25, -9.0, 9.0), (2.25, 17.0, 9.0), (-2.25, -9.0, 9.0), (-2.25, 17.0, 9.0)])
    ext(sl, [(-4.0, 9.4), (5.0, 9.4), (5.0, 8.0), (-4.0, 8.0)], 2.25, 2.6, mat=STEEL, rad=0.15)                       # bolt carrier seen through the port
    bx(sl, (2.9, 4.5, 9.2), (0.9, 1.4, 1.6), r=0.25, mat=STEEL, var=0.9)                                              # charging knob
    mag_curved(mg, 5.0, 0.0, 17.0, 3.5, 3.4, var=0.35)
    mag_curved_h = None
    meta = dict(muzzle=(0, 36.6, 8.3), lgrip=(0, 20.0, -5.0), magdir=(0, 0.2, -1), magtravel=18.0, slidetravel=3.5, eject=(2.3, 4.0, 9.0), accent=(1.0, 0.33, 0.05), left=(0, 20.0, -4.0))
    return p, meta

# ------------------------------------------------------------------------------------------------ QUIET RIFLE (carbine + long suppressor)
def quiet_rifle():
    p = new(); b, mg, sl = p["body"], p["mag"], p["slide"]
    ext(b, [(-14.0, 0.0), (-14.0, 4.6), (-6.0, 4.6), (-5.2, -10.6), (1.4, -10.6), (1.8, -1.0), (5.0, -0.8), (11.0, -0.8), (12.0, -0.6), (12.0, 4.6), (12.0, 5.6), (-14.0, 5.6)], -2.0, 2.0, mat=BODY, rad=0.5)
    ext(b, [(1.0, 0.0), (5.6, 0.0), (6.0, -1.8), (2.4, -2.6)], -1.0, 1.0, mat=BODY, rad=0.3)
    ext(b, [(1.1, -0.2), (1.8, -0.2), (1.4, -2.8), (0.8, -2.8)], -0.4, 0.4, mat=STEEL, rad=0.1)
    for sg in (1, -1): ext(b, [(-4.8, -1.2), (1.2, -1.2), (1.4, -10.0), (-4.5, -10.0)], 2.0 if sg > 0 else -2.4, 2.4 if sg > 0 else -2.0, mat=BODY, rad=0.7, var=0.3)
    for i in range(6):
        for sg in (1, -1): bx(b, (sg * 2.42, -2.0, -2.6 - i * 1.2), (0.1, 4.4, 0.35), r=0.05, mat=BODY, var=0.05, wear=0.0)
    ext(b, [(-14.0, 12.6), (-14.0, 4.6), (14.0, 4.6), (14.0, 11.6), (11.0, 12.8)], -2.1, 2.1, mat=BODY, rad=0.7, var=0.3)                    # upper receiver
    ext(b, [(6.0, 8.4), (13.0, 8.4), (13.0, 7.0), (6.0, 7.0)], 2.1, 2.3, mat=BODY, rad=0.1)                                                      # fence
    bx(b, (-2.0, 12.4, 12.7), (2.2, 2.4, 0.9), r=0.2, mat=BODY)
    rail(b, -13.5, 36.0, 12.7, w=2.5, h=1.0)
    dot_sight(b, 2.0, 13.6, w=3.2, l=6.8, h=4.8)
    # handguard with slots + accent ring
    ext(b, [(12.0, 4.4), (12.0, 11.0), (38.0, 11.0), (38.0, 4.4)], -2.5, 2.5, mat=BODY, rad=0.9, var=0.3)
    vents(b, 14.0, 36.0, 7.9, 5.0, 9, hgt=3.6)
    for k in range(5): bx(b, (0, 14.0 + k * 5.6, 4.0), (3.0, 0.5, 0.35), r=0.05, mat=BODY)
    # barrel + suppressor (long, banded)
    tube(b, 38.0, 42.0, 8.0, 1.0, mat=STEEL, seg=12)
    tube(b, 40.0, 70.0, 8.0, 2.6, mat=BODY, seg=22, r=0.5, var=0.25)
    for y in (42.0, 50.0, 58.0, 66.0): tube(b, y, y + 0.9, 8.0, 2.78, mat=ACC, seg=22, r=0.2, var=1.0 if y in (50.0, 58.0) else 0.5)
    for i in range(8): tube(b, 43.0 + i * 3.4, 43.4 + i * 3.4, 8.0, 2.66, mat=STEEL, seg=22, r=0.05, var=0.8)
    tube(b, 70.0, 70.6, 8.0, 1.2, mat=BODY, seg=16)
    # stock
    ext(b, [(-14.0, 10.8), (-14.0, 3.0), (-20.0, 1.0), (-30.0, -3.0), (-30.0, 9.4), (-24.0, 11.2), (-18.0, 11.0)], -1.7, 1.7, mat=BODY, rad=1.0, var=0.3)
    ext(b, [(-23.0, 11.4), (-30.2, 9.6), (-30.2, 4.0), (-29.0, 4.0), (-24.0, 8.0)], -1.3, 1.3, mat=ACC, rad=0.5, var=0.5)
    ext(b, [(-30.0, 9.6), (-31.4, 9.0), (-31.4, -3.2), (-30.0, -3.0)], -1.9, 1.9, mat=BODY, rad=0.6, var=0.05)                                    # butt pad
    ext(b, [(-27.0, 9.6), (-19.0, 8.0), (-19.0, 3.0), (-27.0, 2.0)], -1.75, 1.75, mat=BODY, rad=1.6, var=0.15) if False else None
    bx(b, (2.2, 6.0, 8.6), (0.12, 5.5, 2.0), r=0.08, mat=BODY, var=0.02, wear=0.0)                                                                # ejection port
    screws(b, [(2.15, -10.0, 9.0), (-2.15, -10.0, 9.0), (2.15, 9.0, 9.0), (-2.15, 9.0, 9.0)])
    ext(sl, [(-6.0, 10.8), (6.0, 10.8), (6.0, 8.4), (-6.0, 8.4)], 2.1, 2.45, mat=STEEL, rad=0.15)
    bx(sl, (0, -13.2, 11.2), (3.0, 2.6, 1.6), r=0.4, mat=BODY)                                                                                    # charging handle
    mag_curved(mg, 5.5, -0.5, 18.0, 4.0, 3.2, var=0.35)
    meta = dict(muzzle=(0, 70.8, 8.0), lgrip=(0, 28.0, 5.5), magdir=(0, 0.2, -1), magtravel=20.0, slidetravel=3.0, eject=(2.3, 6.0, 9.0), accent=(1.0, 0.80, 0.30), left=(0, 26.0, 2.0))
    return p, meta

# ------------------------------------------------------------------------------------------------ HEAVY RIFLE
def heavy_rifle():
    p = new(); b, mg, sl = p["body"], p["mag"], p["slide"]
    ext(b, [(-16.0, -1.0), (-16.0, 5.0), (-7.0, 5.0), (-6.0, -11.5), (1.8, -11.5), (2.4, -1.4), (6.0, -1.2), (14.0, -1.2), (14.0, 5.0), (14.0, 6.0), (-16.0, 6.0)], -2.4, 2.4, mat=BODY, rad=0.6)
    ext(b, [(1.2, -0.2), (6.4, -0.2), (6.8, -2.2), (2.6, -3.0)], -1.2, 1.2, mat=BODY, rad=0.35)
    ext(b, [(1.3, -0.4), (2.2, -0.4), (1.7, -3.2), (0.9, -3.2)], -0.45, 0.45, mat=STEEL, rad=0.12)
    for sg in (1, -1): ext(b, [(-5.8, -1.0), (1.4, -1.0), (1.8, -11.0), (-5.2, -11.0)], 2.4 if sg > 0 else -3.0, 3.0 if sg > 0 else -2.4, mat=ACC, rad=0.8, var=0.45)
    for i in range(7):
        for sg in (1, -1): bx(b, (sg * 3.02, -2.2, -2.0 - i * 1.2), (0.12, 5.0, 0.4), r=0.05, mat=BODY, var=0.05, wear=0.0)
    ext(b, [(-16.0, 13.0), (-16.0, 5.0), (16.0, 5.0), (16.0, 12.0), (12.0, 13.4), (-12.0, 13.4)], -2.6, 2.6, mat=BODY, rad=0.9, var=0.3)
    ext(b, [(-12.0, 13.2), (14.0, 13.2), (14.0, 14.3), (-12.0, 14.3)], -1.3, 1.3, mat=BODY, rad=0.25)                                     # rail
    # carry handle / optic: rear aperture sight + front post
    ext(b, [(-13.0, 14.0), (-13.0, 17.4), (-9.0, 17.4), (-9.0, 14.0)], -1.7, 1.7, mat=BODY, rad=0.5)
    cy(b, (0, -11.0, 16.0), 0.9, 4.0, (0, 1, 0), mat=BODY, seg=12, r=0.1)
    ext(b, [(46.0, 8.0), (46.0, 14.8), (48.0, 14.8), (48.0, 8.0)], -0.5, 0.5, mat=BODY, rad=0.2)
    bx(b, (0, 47.0, 15.0), (0.5, 1.0, 1.4), r=0.1, mat=ACC)
    dot_sight(b, 4.0, 14.2, w=3.6, l=7.0, h=5.0)
    for sg in (1, -1):
        for k in range(3): bx(b, (sg * 2.65, -8.0 + k * 3.2, 7.6), (0.16, 2.2, 1.1), r=0.07, mat=ACC, var=1.0, wear=0.0)   # lit ammo windows
    # big handguard
    ext(b, [(14.0, 4.2), (14.0, 12.4), (44.0, 12.4), (44.0, 4.2)], -3.0, 3.0, mat=BODY, rad=1.2, var=0.3)
    ext(b, [(16.0, 12.4), (42.0, 12.4), (42.0, 13.4), (16.0, 13.4)], -1.4, 1.4, mat=BODY, rad=0.3)
    vents(b, 16.0, 42.0, 8.4, 6.0, 8, hgt=4.2)
    for i in range(4): ext(b, [(18.0 + i * 7.0, 4.0), (20.4 + i * 7.0, 4.0), (20.4 + i * 7.0, 2.8), (18.0 + i * 7.0, 2.8)], -2.2, 2.2, mat=ACC, rad=0.25) if i % 2 == 0 else None
    # barrel + muzzle brake
    tube(b, 44.0, 52.0, 8.2, 1.2, mat=STEEL, seg=12)
    tube(b, 50.0, 60.0, 8.2, 2.1, mat=BODY, seg=18, r=0.3, var=0.2)
    for i in range(4): bx(b, (0, 52.0 + i * 2.1, 8.2), (4.6, 0.6, 1.4), r=0.1, mat=BODY, var=0.05)
    tube(b, 59.0, 60.4, 8.2, 2.3, mat=ACC, seg=18, r=0.2)
    # stock: skeleton with cheek, adjustable rod
    ext(b, [(-16.0, 12.0), (-16.0, 3.0), (-24.0, 0.0), (-34.0, -4.0), (-34.0, 10.0), (-26.0, 12.4), (-18.0, 12.6)], -2.0, 2.0, mat=BODY, rad=1.0, var=0.3)
    ext(b, [(-22.0, 10.0), (-31.0, 7.6), (-31.0, 0.0), (-24.0, 3.0)], -2.05, 2.05, mat=BODY, rad=1.4, var=0.02)                                 # cut-out (dark pocket)
    ext(b, [(-24.0, 12.8), (-34.2, 10.2), (-34.2, 6.0), (-26.0, 9.0)], -1.4, 1.4, mat=ACC, rad=0.5, var=0.5)
    ext(b, [(-34.0, 10.2), (-35.6, 9.6), (-35.6, -4.4), (-34.0, -4.0)], -2.2, 2.2, mat=BODY, rad=0.7, var=0.05)
    bx(b, (2.6, 6.0, 9.4), (0.12, 6.0, 2.6), r=0.08, mat=BODY, var=0.02, wear=0.0)
    screws(b, [(2.65, -11.0, 9.0), (-2.65, -11.0, 9.0), (2.65, 12.0, 9.0), (-2.65, 12.0, 9.0), (2.65, 25.0, 9.0), (-2.65, 25.0, 9.0)])
    ext(sl, [(-8.0, 12.4), (8.0, 12.4), (8.0, 9.0), (-8.0, 9.0)], 2.6, 2.95, mat=STEEL, rad=0.2)
    bx(sl, (3.3, 5.0, 11.2), (1.0, 2.0, 2.2), r=0.3, mat=STEEL, var=0.9)
    mag_curved(mg, 6.0, -0.8, 21.0, 5.5, 3.8, var=0.35)
    meta = dict(muzzle=(0, 60.6, 8.2), lgrip=(0, 30.0, 6.0), magdir=(0, 0.25, -1), magtravel=22.0, slidetravel=3.5, eject=(2.8, 6.0, 10.0), accent=(1.0, 0.45, 0.08), left=(0, 28.0, 3.0))
    return p, meta

# ------------------------------------------------------------------------------------------------ SNIPER
def sniper():
    p = new(); b, mg, sl = p["body"], p["mag"], p["slide"]
    # chassis / stock: long thumbhole style
    ext(b, [(-14.0, 6.0), (-14.0, -1.0), (-6.0, -1.0), (-5.0, -12.0), (1.6, -12.0), (2.2, -1.2), (8.0, -1.0), (30.0, -0.6), (30.0, 5.0), (-14.0, 6.0)], -2.0, 2.0, mat=BODY, rad=0.6)
    ext(b, [(-5.4, -1.4), (1.6, -1.4), (1.9, -11.5), (-4.8, -11.5)], -2.3, 2.3, mat=ACC, rad=0.8, var=0.45)
    ext(b, [(1.2, -0.2), (5.8, -0.2), (6.2, -2.0), (2.6, -2.8)], -0.9, 0.9, mat=BODY, rad=0.3)
    ext(b, [(1.1, -0.4), (1.8, -0.4), (1.4, -2.9), (0.8, -2.9)], -0.4, 0.4, mat=STEEL, rad=0.1)
    ext(b, [(-14.0, 11.0), (-14.0, 0.0), (-24.0, -2.0), (-38.0, -6.0), (-38.0, 8.0), (-30.0, 11.0), (-22.0, 12.4), (-14.0, 11.6)], -1.8, 1.8, mat=BODY, rad=1.0, var=0.3)
    ext(b, [(-17.0, 8.0), (-30.0, 6.0), (-30.0, -1.0), (-17.0, 1.0)], -1.85, 1.85, mat=BODY, rad=2.2, var=0.02)                              # thumbhole
    ext(b, [(-22.0, 12.6), (-38.2, 8.6), (-38.2, 4.0), (-24.0, 8.4)], -1.2, 1.2, mat=ACC, rad=0.5, var=0.5)                               # cheek riser
    ext(b, [(-38.0, 8.4), (-39.6, 7.8), (-39.6, -6.2), (-38.0, -6.0)], -2.0, 2.0, mat=BODY, rad=0.7, var=0.05)
    # receiver
    ext(b, [(-12.0, 12.0), (-12.0, 4.6), (22.0, 4.6), (22.0, 11.4), (19.0, 12.6), (-8.0, 12.6)], -2.2, 2.2, mat=BODY, rad=0.8, var=0.3)
    rail(b, -10.0, 20.0, 12.6, w=2.4, h=1.0)
    bx(b, (2.3, 4.0, 8.8), (0.12, 7.0, 2.2), r=0.08, mat=BODY, var=0.02, wear=0.0)
    screws(b, [(2.25, -9.0, 9.0), (-2.25, -9.0, 9.0), (2.25, 17.0, 9.0), (-2.25, 17.0, 9.0)])
    # forend + long fluted barrel + brake
    ext(b, [(22.0, 3.6), (22.0, 11.0), (50.0, 10.0), (50.0, 4.2)], -2.2, 2.2, mat=BODY, rad=1.0, var=0.3)
    for i in range(5): bx(b, (0, 24.0 + i * 5.4, 3.7), (2.8, 0.5, 0.4), r=0.05, mat=BODY)
    tube(b, 20.0, 96.0, 8.0, 1.25, mat=STEEL, seg=16, r=0.2)
    for i in range(12): tube(b, 52.0 + i * 3.4, 54.0 + i * 3.4, 8.0, 1.42, mat=STEEL, seg=16, r=0.2, var=0.7) if i % 1 == 0 else None   # flutes read as rings
    tube(b, 92.0, 99.0, 8.0, 1.9, mat=BODY, seg=16, r=0.3)
    for i in range(3): bx(b, (0, 93.4 + i * 1.9, 8.0), (4.6, 0.5, 1.0), r=0.08, mat=BODY, var=0.05)
    tube(b, 97.0, 99.4, 8.0, 2.05, mat=ACC, seg=16, r=0.2)
    # bipod, folded
    for sg in (1, -1): ext(b, [(40.0, 3.6), (40.6, 3.6), (50.0, 1.8), (49.4, 1.8)], sg * 1.4 - 0.18, sg * 1.4 + 0.18, mat=STEEL, rad=0.1)
    # scope: rings, tube, bell, turrets, lenses
    for y in (2.0, 16.0):
        ext(b, shift([(-1.6, 0.0), (1.6, 0.0), (1.6, 4.6), (2.3, 6.0), (2.3, 7.6), (0.0, 8.8), (-2.3, 7.6), (-2.3, 6.0), (-1.6, 4.6)], y, 12.6), -1.1, 1.1, mat=BODY, rad=0.5)
    tube(b, -3.0, 28.0, 20.0, 2.15, mat=BODY, seg=22, r=0.35, var=0.3)
    tube(b, 22.0, 34.0, 20.0, 3.3, mat=BODY, seg=24, r=0.5, taper=1.0, var=0.3)
    tube(b, 33.6, 36.2, 20.0, 3.55, mat=BODY, seg=24, r=0.3)
    tube(b, -5.4, -2.0, 20.0, 2.7, mat=BODY, seg=22, r=0.4, taper=0.85)
    tube(b, 9.0, 11.0, 20.0, 2.6, mat=ACC, seg=22, r=0.3, var=1.0)
    cy(b, (0, 34.6, 20.0), 3.0, 0.4, (0, 1, 0), mat=GLASS, seg=24, r=0.05, var=0.2)           # objective lens
    cy(b, (0, -5.2, 20.0), 2.3, 0.4, (0, 1, 0), mat=GLASS, seg=22, r=0.05, var=0.2)          # eyepiece lens
    cy(b, (0, 12.0, 23.0), 1.0, 2.2, (0, 0, 1), mat=BODY, seg=14, r=0.2)                      # elevation turret
    cy(b, (2.9, 12.0, 20.0), 1.0, 2.0, (1, 0, 0), mat=BODY, seg=14, r=0.2)                    # windage turret
    cy(b, (0, 12.0, 24.3), 1.1, 0.5, (0, 0, 1), mat=ACC, seg=14, r=0.1)
    bx(b, (0, 30.0, 16.2), (1.4, 5.0, 1.6), r=0.3, mat=BODY)
    # bolt (moves) with swept handle + ball
    ext(sl, [(-6.0, 11.0), (8.0, 11.0), (8.0, 9.0), (-6.0, 9.0)], 2.2, 2.5, mat=STEEL, rad=0.15)
    cy(sl, (3.6, -3.0, 10.0), 0.5, 3.4, (1, 0, 0), mat=STEEL, seg=10, r=0.1)
    cy(sl, (5.6, -3.0, 9.0), 1.1, 2.0, (0, 0, 1), mat=ACC, seg=14, r=0.35)
    # box magazine
    ext(mg, [(5.0, -0.6), (12.0, -0.6), (12.0, -8.5), (5.0, -8.5)], -1.6, 1.6, mat=BODY, rad=0.5, var=0.3)
    for sg in (1, -1): bx(mg, (sg * 1.65, 8.5, -4.6), (0.16, 2.0, 6.0), r=0.05, mat=ACC, var=1.0, wear=0.0)
    ext(mg, [(4.6, -8.4), (12.4, -8.4), (12.4, -9.6), (4.6, -9.6)], -1.9, 1.9, mat=ACC, rad=0.4, var=0.5)
    meta = dict(muzzle=(0, 99.6, 8.0), lgrip=(0, 36.0, 5.0), magdir=(0, 0, -1), magtravel=12.0, slidetravel=7.0, eject=(2.5, 4.0, 10.0), accent=(1.0, 0.88, 0.55), left=(0, 30.0, 1.0))
    return p, meta

# ------------------------------------------------------------------------------------------------ ITEMS
def smoke():
    p = new(); b = p["body"]
    prof = [(0, -6.0), (2.4, -6.0), (3.2, -5.2), (3.4, -3.0), (3.4, 2.4), (3.0, 4.0), (2.0, 4.8), (1.7, 5.4), (1.7, 6.6), (0, 6.6)]
    b.revolve(prof, seg=22, closed=True, mat=BODY, crease=40, var=0.3)
    for z in (-4.2, 3.2): tube(b, z - 0.0, z, 0.0, 0.0, mat=BODY) if False else None
    b.revolve([(3.36, -1.2), (3.48, -1.2), (3.48, 0.8), (3.36, 0.8)], seg=22, closed=True, mat=ACC, crease=40, var=1.0)       # accent band
    b.revolve([(3.36, 1.6), (3.44, 1.6), (3.44, 2.1), (3.36, 2.1)], seg=22, closed=True, mat=STEEL, crease=40, var=0.9)
    b.revolve([(1.9, 4.4), (2.3, 4.4), (2.3, 5.2), (1.9, 5.2)], seg=18, closed=True, mat=STEEL, crease=40, var=0.8)           # fuze ring
    ext(b, [(2.6, 5.4), (4.2, 5.2), (4.2, 3.4), (3.4, 3.4), (3.4, 4.6), (2.6, 4.6)], -0.5, 0.5, mat=STEEL, rad=0.3, var=0.8)    # spoon
    b.sweep([(0.0, 0.0), (0.35, 0.0), (0.35, 0.35), (0.0, 0.35)], [(math.cos(t) * 1.3, 0.0, 7.0 + math.sin(t) * 1.3) for t in [i * math.pi * 2 / 14 for i in range(15)]], up=(0, 1, 0), mat=STEEL, closed=True, crease=60) if False else None
    cy(b, (0, 0, 7.1), 1.2, 0.35, (0, 1, 0), mat=STEEL, seg=16, r=0.1, var=0.9)                                              # pin ring (disc read)
    cy(b, (0, 0, 7.1), 0.55, 0.5, (0, 1, 0), mat=BODY, seg=12, r=0.05)
    meta = dict(muzzle=None, accent=(1.0, 0.80, 0.50), grasp=(0, 0, 0))
    return p, meta

def flash():
    p = new(); b = p["body"]
    prof = [(0, -5.0), (2.3, -5.0), (3.0, -4.4), (3.1, -3.0), (3.1, 3.4), (2.8, 4.2), (1.9, 4.8), (0, 4.8)]
    b.revolve(prof, seg=22, closed=True, mat=BODY, crease=40, var=0.3)
    b.revolve([(3.06, -2.0), (3.2, -2.0), (3.2, -0.6), (3.06, -0.6)], seg=22, closed=True, mat=ACC, crease=40, var=1.0)
    for i in range(10):
        a = i * 36.0; ar = math.radians(a)
        bx(b, (math.cos(ar) * 2.0, math.sin(ar) * 2.0, 4.6), (0.55, 0.55, 0.9), r=0.15, mat=STEEL, var=0.4)                  # vent ring
    b.revolve([(1.3, 4.5), (1.8, 4.5), (1.8, 5.3), (1.3, 5.3)], seg=16, closed=True, mat=STEEL, crease=40, var=0.8)
    ext(b, [(2.2, 5.0), (3.9, 4.8), (3.9, 3.0), (3.2, 3.0), (3.2, 4.2), (2.2, 4.2)], -0.5, 0.5, mat=STEEL, rad=0.3, var=0.8)
    cy(b, (0, 0, 6.6), 1.1, 0.35, (0, 1, 0), mat=STEEL, seg=16, r=0.1, var=0.9)
    meta = dict(muzzle=None, accent=(1.0, 0.85, 0.2), grasp=(0, 0, 0))
    return p, meta

def charge():
    """demolition charge: brick, magnet plate on the back (Y-), display + keypad on the front, wires, antenna"""
    p = new(); b = p["body"]
    bx(b, (0, 0, 0), (14.0, 6.0, 9.0), r=0.9, mat=BODY, var=0.3, seg=2)
    bx(b, (0, -3.4, 0), (14.4, 1.0, 9.4), r=0.4, mat=STEEL, var=0.5)                                                                  # magnet plate
    for sx in (-5.0, 5.0): cy(b, (sx, -3.9, 0), 1.6, 0.4, (0, 1, 0), mat=BODY, seg=14, r=0.08, var=0.1)
    for sx in (-1, 1): bx(b, (sx * 6.2, 0.0, 0), (1.6, 6.2, 9.4), r=0.5, mat=ACC, var=0.5)
    bx(b, (-1.2, 3.05, 1.4), (7.0, 0.4, 3.4), r=0.25, mat=BODY, var=0.1)                                                               # display bezel
    bx(b, (-1.2, 3.28, 1.4), (6.2, 0.2, 2.6), r=0.12, mat=GLASS, var=0.9)
    for r_ in range(2):
        for c_ in range(3): bx(b, (-3.0 + c_ * 1.9, 3.1, -2.2 - r_ * 1.6 + 0.4), (1.4, 0.35, 1.0), r=0.2, mat=STEEL, var=0.6)       # keypad
    bx(b, (4.2, 3.1, 0.4), (1.6, 0.4, 1.6), r=0.3, mat=ACC, var=1.0)                                                                  # arm button
    cy(b, (-5.4, 0.5, 5.4), 0.35, 5.0, (0, 0, 1), mat=STEEL, seg=8, r=0.1, var=0.7)                                                   # antenna
    b.sweep([(0.0, 0.0), (0.3, 0.0), (0.3, 0.3), (0.0, 0.3)], [(3.0 + 0.0, 2.6, 4.5), (4.0, 3.6, 6.0), (5.6, 3.8, 6.4), (6.6, 2.4, 5.4), (7.0, 0.0, 4.6)], up=(0, 0, 1), mat=ACC, crease=60) if False else None
    for i, (c0, c1) in enumerate((((3.0, 0.0, 4.5), (6.0, 4.4, 4.5)), ((4.2, 0.0, 4.5), (7.4, 5.2, 3.5)))):
        pts = [lerp3(c0, c1, t / 8.0) for t in range(9)]
        pts = [(p_[0], p_[1] + math.sin(t / 8.0 * math.pi) * 1.4, p_[2] + math.sin(t / 8.0 * math.pi) * 1.0) for t, p_ in enumerate(pts)]
        b.sweep([(-0.3, -0.3), (0.3, -0.3), (0.3, 0.3), (-0.3, 0.3)], pts, up=(0, 0, 1), mat=(ACC if i == 0 else STEEL), crease=60, wear=0.2)
    meta = dict(muzzle=None, accent=(1.0, 0.45, 0.08), grasp=(0, 0, 0))
    return p, meta

def bomb():
    """the bomb: heavy case with large display, handle, wires and a battery pack"""
    p = new(); b = p["body"]
    bx(b, (0, 0, 0), (32.0, 20.0, 11.0), r=1.6, mat=BODY, var=0.3, seg=2)
    bx(b, (0, 0, 5.4), (30.0, 18.0, 1.4), r=0.5, mat=STEEL, var=0.5)
    for sx in (-1, 1):
        bx(b, (sx * 13.0, 0, 0), (3.4, 20.4, 11.4), r=1.0, mat=ACC, var=0.5)
    bx(b, (0, 8.9, 0.8), (14.0, 0.6, 5.4), r=0.4, mat=BODY, var=0.1)                                                                 # display bezel
    bx(b, (0, 9.25, 0.8), (12.4, 0.2, 4.2), r=0.2, mat=GLASS, var=0.9)
    for i in range(4): bx(b, (-4.5 + i * 3.0, 9.2, 0.8), (2.0, 0.2, 2.8), r=0.1, mat=STEEL, var=0.1)                                  # digit blocks (dark, lit by the glass emissive)
    for r_ in range(3):
        for c_ in range(4): bx(b, (-5.0 + c_ * 3.3, 8.9, -3.8 - r_ * 0 + 0.0 - 0.0 + (-0.0)), (2.2, 0.5, 1.1), r=0.25, mat=STEEL, var=0.6) if r_ == 0 else None
    bx(b, (10.0, 8.9, -2.6), (3.0, 0.5, 3.0), r=0.4, mat=ACC, var=1.0)
    ext(b, [(-5.0, 5.4), (-4.0, 8.4), (4.0, 8.4), (5.0, 5.4), (3.6, 5.4), (3.0, 7.0), (-3.0, 7.0), (-3.6, 5.4)], -1.0, 1.0, mat=BODY, rad=0.5) if False else None
    ext(b, shift([(-7.0, 0.0), (-6.0, 3.6), (6.0, 3.6), (7.0, 0.0), (5.6, 0.0), (5.0, 2.2), (-5.0, 2.2), (-5.6, 0.0)], 0.0, 5.4), -1.1, 1.1, mat=BODY, rad=0.6)
    # battery pack on the back + antenna
    bx(b, (0, -10.6, 0), (22.0, 2.6, 8.0), r=0.7, mat=STEEL, var=0.6)
    cy(b, (11.0, -3.0, 9.8), 0.45, 9.0, (0, 0, 1), mat=STEEL, seg=8, r=0.1, var=0.7)
    cy(b, (11.0, -3.0, 14.4), 0.9, 0.9, (0, 0, 1), mat=ACC, seg=10, r=0.2, var=1.0)
    for i, (c0, c1) in enumerate((((-9.0, -9.5, 2.0), (-14.0, 0.0, 6.0)), ((-6.0, -9.5, 3.0), (-10.0, 2.0, 7.4)), ((4.0, -9.5, 2.0), (12.0, 4.0, 5.8)))):
        pts = []
        for t in range(10):
            u = t / 9.0; q = lerp3(c0, c1, u); pts.append((q[0], q[1] + math.sin(u * math.pi) * 3.0, q[2] + math.sin(u * math.pi) * 2.2 * (1 if i != 1 else -0.0) + 0.0))
        b.sweep([(-0.45, -0.45), (0.45, -0.45), (0.45, 0.45), (-0.45, 0.45)], pts, up=(0, 0, 1), mat=(ACC, STEEL, ACC)[i], crease=60, wear=0.2)
    screws(b, [(-14.0, 7.0, 5.6), (14.0, 7.0, 5.6), (-14.0, -7.0, 5.6), (14.0, -7.0, 5.6)], r=0.5, axis=(0, 0, 1))
    meta = dict(muzzle=None, accent=(1.0, 0.38, 0.04), grasp=(0, 0, 0))
    return p, meta

WEAPONS = dict(pistol=pistol, heavypistol=heavy_pistol, smg=smg, quietrifle=quiet_rifle, heavyrifle=heavy_rifle, sniper=sniper, smoke=smoke, flash=flash, charge=charge, bomb=bomb)
