# weapon_lib.py - helpers for the weapon / item models. Frame: X right, Y forward (muzzle), Z up, origin = centre of the right hand grip.
# Material ids: 0 dark body, 1 accent paint (colour per weapon), 2 steel, 3 glass.
import math
from char_lib import *
BODY, ACC, STEEL, GLASS = 0, 1, 2, 3

def P(): 
    m = GMesh(); return m

def ext(m, pts, x0, x1, mat=BODY, rad=0.5, seg=2, var=0.5, wear=1.0):
    """extrude a side profile (y, z) along X from x0 to x1 with rounded corners"""
    m.extrude(fillet(pts, rad, seg=seg) if rad > 0 else pts, x0, x1, mat=mat, crease=35, var=var, wear=wear)
    return m

def bx(m, c, s, r=0.3, mat=BODY, var=0.5, wear=1.0, faces="xXyYzZ", seg=1):
    return xbox(m, c, s, r=min(r, min(s) * 0.45), mat=mat, var=var, wear=wear, faces=faces, seg=seg)

def cy(m, c, rad, length, axis=(0, 1, 0), mat=STEEL, seg=16, r=0.2, taper=1.0, var=0.5):
    return xcyl(m, c, axis, rad, length, seg=seg, r=min(r, rad * 0.45, length * 0.45), mat=mat, taper=taper, var=var)

def tube(m, y0, y1, z, rad, x=0.0, mat=STEEL, seg=16, r=0.2, taper=1.0, var=0.5):
    return cy(m, (x, (y0 + y1) / 2, z), rad, y1 - y0, (0, 1, 0), mat=mat, seg=seg, r=r, taper=taper, var=var)

def rail(m, y0, y1, z, w=2.2, h=0.9, slot=1.1, mat=BODY, var=0.4):
    """picatinny style: base plate + cross ribs"""
    bx(m, (0, (y0 + y1) / 2, z), (w, y1 - y0, h * 0.55), r=0.1, mat=mat, var=var)
    n = max(1, int((y1 - y0) / (slot * 2)))
    for i in range(n):
        y = y0 + slot + i * (y1 - y0 - slot * 2) / max(1, n - 1) if n > 1 else (y0 + y1) / 2
        bx(m, (0, y, z + h * 0.45), (w, slot, h * 0.6), r=0.1, mat=mat, var=var)

def vents(m, y0, y1, z, w, n, hgt=2.4, d=0.5, side=True, top=False, mat=BODY, var=0.05):
    """dark recessed slots on both sides of a handguard (thin boxes sitting just proud so they read as cut-outs)"""
    for i in range(n):
        y = y0 + (i + 0.5) * (y1 - y0) / n
        for sg in (1, -1):
            bx(m, (sg * (w / 2 + 0.02), y, z), (0.18, (y1 - y0) / n * 0.55, hgt), r=0.08, mat=mat, var=var, wear=0.0)

def screws(m, pts, r=0.28, axis=(1, 0, 0)):
    for p in pts: cy(m, p, r, 0.25, axis, mat=STEEL, seg=8, r=0.05, var=0.95)

def grip_panels(m, prof, x, thick=0.35, mat=ACC):
    ext(m, prof, x, x + thick, mat=mat, rad=0.5, wear=0.8)

def mirror_x_part(m, fn):
    fn(m)

def lens(m, c, rad, axis, mat=GLASS):
    cy(m, c, rad, 0.25, axis, mat=mat, seg=18, r=0.05, var=0.2)

def shift(pts, dy=0.0, dz=0.0): return [(y + dy, z + dz) for (y, z) in pts]

def dot_sight(m, y, z, w=3.0, l=6.0, h=4.4):
    """reflex sight on a rail at (y, z): base, open hood with glass window, emitter"""
    bx(m, (0, y, z + 0.5), (w, l, 1.0), r=0.25, mat=BODY)
    ext(m, shift([(-l / 2, 0.9), (l / 2, 0.9), (l / 2, h), (l / 2 - 0.8, h), (l / 2 - 0.8, 1.7), (-l / 2 + 0.8, 1.7), (-l / 2 + 0.8, h - 0.7), (-l / 2, h - 0.7)], y, z), -w / 2 + 0.3, w / 2 - 0.3, mat=BODY, rad=0.3)
    bx(m, (0, y - l / 2 + 0.55, z + h * 0.52), (w - 0.9, 0.3, h - 2.0), r=0.1, mat=GLASS, var=0.2)
    bx(m, (0, y + l / 2 - 0.4, z + h - 0.4), (w - 0.9, 0.8, 0.8), r=0.2, mat=BODY)
    return m

def mag_curved(m, y0, z_top, depth, ycurve, width, wall=0.0, mat=BODY, plate=True, var=0.4):
    """curved box magazine hanging below z_top: front/back edges bend forward by ycurve over its depth"""
    wd = 3.2
    pts = [(y0, z_top), (y0 + wd, z_top), (y0 + wd + ycurve, z_top - depth), (y0 + ycurve - 0.1, z_top - depth)]
    ext(m, pts, -width / 2, width / 2, mat=mat, rad=0.5, var=var)
    if plate:
        ext(m, [(y0 + ycurve - 0.5, z_top - depth + 0.9), (y0 + wd + ycurve + 0.5, z_top - depth + 0.9), (y0 + wd + ycurve + 0.5, z_top - depth - 0.6), (y0 + ycurve - 0.5, z_top - depth - 0.6)], -width / 2 - 0.15, width / 2 + 0.15, mat=ACC, rad=0.3, var=0.5)
    for sg in (1, -1):      # lit strip down each side: the magazine is what the eye follows during a reload
        x = sg * (width / 2 + 0.04)
        ext(m, [(y0 + 1.0, z_top - 2.0), (y0 + 2.2, z_top - 2.0), (y0 + 2.2 + ycurve * 0.8, z_top - depth + 1.6), (y0 + 1.0 + ycurve * 0.8, z_top - depth + 1.6)], min(x, x + sg * 0.14), max(x, x + sg * 0.14), mat=ACC, rad=0.05, var=1.0)
    return m
