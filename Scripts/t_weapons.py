import sys, os, time
H=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, H)
from weapon_design import *
from prev import *
names = sys.argv[1:] or list(WEAPONS)
cols = {0:(0.42,0.44,0.5),1:(0.95,0.5,0.1),2:(0.62,0.64,0.68),3:(0.2,0.6,0.8)}
for n in names:
    t=time.time(); parts, meta = WEAPONS[n]()
    allm = GMesh()
    for k, m in parts.items(): allm.add(m)
    acc = meta.get("accent",(1,.5,.1)); c = dict(cols); c[1]=acc
    tris = mesh_tris(allm, c)
    print(n, "tris", len(allm.T), round(time.time()-t,1))
    # side view: yaw 90 shows the weapon from +X; set zlo/zhi by bounds
    lo, hi = allm.bounds()
    zc = (lo[2]+hi[2])/2; span = max(hi[2]-lo[2], (hi[1]-lo[1])*0.5)*1.25
    imgs=[]
    W,Hh=720,360
    out=os.path.join(H,"../Saved/probe/w_%s.png"%n)
    # render side (yaw 90), 3/4 (yaw 55) at horizontal scale
    def view(yaw):
        return render(tris, W, Hh, yaw, zc-span/1.2*0.5*1.0, zc+span/1.2*0.5*1.0, cx=(lo[1]+hi[1])/2*0, pitch=0)
    # render() projects x from p.x*cy - p.y*sy ; for yaw 90 screen x = -p.y -> muzzle to the left; shift via cx
    ims=[]
    for yaw in (90, 60):
        cy_, sy_ = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        xs=[p[0]*cy_-p[1]*sy_ for p in allm.P]; cxm=(min(xs)+max(xs))/2
        wid = max(xs)-min(xs); span2 = max((hi[2]-lo[2]), wid*Hh/W)*1.15
        ims.append(render(tris, W, Hh, yaw, zc-span2/2, zc+span2/2, cx=cxm))
    rgb = bytearray(W*2*Hh*3)
    for k, im in enumerate(ims):
        for y in range(Hh): rgb[(y*W*2+k*W)*3:(y*W*2+k*W+W)*3] = im[y*W*3:(y+1)*W*3]
    write_png(out, W*2, Hh, bytes(rgb))
