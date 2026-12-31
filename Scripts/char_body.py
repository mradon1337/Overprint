# char_body.py - measured envelopes of the Epic mannequin (from Saved/probe/manny_verts.json + bones.json written by Scripts/probe_dump.py)
import json, os, math
from char_lib import *
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
D = json.load(open(os.path.join(ROOT, "Scripts/manny_data.json")))
VERTS = D["pos"]; VB = D["bone"]; NAMES = D["names"]; BONES = {b["name"]: b for b in D["bones"]}
def bp(n): return tuple(BONES[n]["loc"])

def sel(prefixes=(), suffix=None, exact=()):
    out = []
    for i, p in enumerate(VERTS):
        n = NAMES[VB[i]]
        if n in exact or (any(n.startswith(x) for x in prefixes) and (suffix is None or n.endswith(suffix))): out.append(p)
    return out

def build_envs():
    E = {}
    E["torso"] = Env(sel(("pelvis", "spine", "clavicle")), (0, 0, 0), (0, 0, 1), 88, 150, nphi=48, step=1.2, win=1.6)
    E["head"] = Env(sel(("head", "neck_02")), (0, 0, 0), (0, 0, 1), 150, 181, nphi=40, step=1.0, win=1.4)
    E["neck"] = Env(sel(("neck", "head")), (0, 0, 0), (0, 0, 1), 146, 160, nphi=24, step=1.0, win=1.4)
    for sd, sg in (("l", 1), ("r", -1)):
        up, lo, hd = bp("upperarm_" + sd), bp("lowerarm_" + sd), bp("hand_" + sd)
        ax = sub(lo, up); E["uarm_" + sd] = Env(sel(("upperarm",), "_" + sd), up, ax, -4, length(ax) + 2, nphi=24, step=1.0, win=1.2, side=(sg, 0, 0))
        ax2 = sub(hd, lo); E["farm_" + sd] = Env(sel(("lowerarm",), "_" + sd), lo, ax2, -2, length(ax2) + 1, nphi=24, step=1.0, win=1.2, side=(sg, 0, 0))
        th, ca, ft, ba = bp("thigh_" + sd), bp("calf_" + sd), bp("foot_" + sd), bp("ball_" + sd)
        ax3 = sub(ca, th); E["thigh_" + sd] = Env(sel(("thigh",), "_" + sd), th, ax3, -4, length(ax3) + 2, nphi=28, step=1.2, win=1.4, side=(sg, 0, 0))
        ax4 = sub(ft, ca); E["calf_" + sd] = Env(sel(("calf",), "_" + sd), ca, ax4, -2, length(ax4) + 2, nphi=28, step=1.2, win=1.4, side=(sg, 0, 0))
        a5 = norm((ba[0] - ft[0] + sg * 0.6, ba[1] - ft[1], 0.0)); hl = (ft[0] - a5[0] * 5.6, ft[1] - a5[1] * 5.6, 4.0)      # foot: from the heel to the toes, front = up
        E["foot_" + sd] = Env(sel(("foot", "ball"), "_" + sd), hl, a5, 0, 27.0, front=(0, 0, 1), nphi=24, step=1.2, win=1.4, side=(sg, 0, 0))
    return E
