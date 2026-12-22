import sys, os, time
H=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, H)
from char_design import *
from prev import *
t=time.time(); E=build_envs()
which = sys.argv[1] if len(sys.argv)>1 else "attack"
m = build_attack(E) if which=="attack" else build_defend(E)
print("tris", len(m.T), "verts", len(m.P), time.time()-t)
body = load_body(os.path.join(H,"../Saved/probe/body12k.json"))
tris = body_tris(body, (0.16,0.17,0.2)) + mesh_tris(m, {1:(0.38,0.4,0.43),2:(0.9,0.15,0.2),3:(0.1,0.5,0.6)})
sheet(os.path.join(H,"../Saved/probe/t_%s.png"%which), tris, W=330, H=620)
print("done", time.time()-t)
