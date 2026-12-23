# check_lanterns_a.py - lantern brackets and banners of side A that would cover a window, shutter or sign.
# Run the game with -OPDressCheck -OPFacadeDump first (log Saved/Logs/fdump.log), then: python Scripts/check_lanterns_a.py
# Hits left over from the shared rules (Lane()) are not from OPLanterns_A.inc. Fixes go to Scripts/scenes_a_nudge.json.
import re
P=[];B=[]
for l in open('Saved/Logs/fdump.log',encoding='utf-8',errors='replace'):
    m=re.search(r'OPFD P (\S+) (.*)',l)
    if m: P.append((m[1],[float(v) for v in m[2].split()]))
    m=re.search(r'OPFD ([AB]) (.*)',l)
    if m: B.append((m[1],)+tuple(float(v) for v in m[2].split()))
GW=None
h=open('Source/Overprint/OPMapConst.h').read()
W=int(re.search(r'GW\s*=\s*(\d+)',h)[1]) if re.search(r'GW\s*=\s*(\d+)',h) else 110
H=int(re.search(r'GH\s*=\s*(\d+)',h)[1]) if re.search(r'GH\s*=\s*(\d+)',h) else 64
R=[(74,11,95,30),(74,30,78,41),(36,41,68,46),(2,40,18,60),(18,47,31,53),(18,28,23,44),(18,14,35,28),(35,19,52,25),(63,11,74,15),(54,4,80,11),(95,26,100,30),(100,26,105,45),(35,12,45,19),(24,32,34,40)]
def box(t,x,y,z,nx,ny):
    tx,ty=-ny,nx
    if t=='B': o0,o1,a,z0,z1=2,75,24,z-70,z+8
    else: o0,o1,a,z0,z1=8,18,42,z-222,z+3
    pts=[(x+nx*o+tx*s, y+ny*o+ty*s) for o in (o0,o1) for s in (-a,a)]
    return (min(p[0] for p in pts),max(p[0] for p in pts),min(p[1] for p in pts),max(p[1] for p in pts),z0,z1)
def hits(b):
    out=[]
    for n,q in P:
        if all(min(b[2*i+1],q[2*i+1])-max(b[2*i],q[2*i])>3 for i in range(3)): out.append(n)
    return out
seen=set();res=[]
for t,x,y,z,nx,ny in B:
    cx,cy=x/100+W/2,y/100+H/2
    cx+=nx*0.01;cy+=ny*0.01
    if not any(a<=cx<c and b<=cy<d for a,b,c,d in R): continue
    if (t,x,y,z) in seen: continue
    seen.add((t,x,y,z))
    ht=hits(box(t,x,y,z,nx,ny))
    if ht: res.append((t,x/100+W/2,y/100+H/2,z,nx,ny,ht))
print(W,H,len(seen),len(res))
for r in res: print(r[0], round(r[1],2), round(r[2],2), r[3], int(r[4]), int(r[5]), r[6][:4])

