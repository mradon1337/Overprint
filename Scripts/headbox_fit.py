# Drawn head relative to the capsule centre by speed, direction and pitch (reads the logs of run hb2; change sys.argv below for another tag).
import sys, math, collections, bisect, pickle
sys.argv=['x','hb2']
import io, contextlib
P='D:/Overprint/Saved/Wk_postacie/Scripts/headbox_an.py'
src=open(P,encoding='utf-8').read().replace("os.path.dirname(os.path.abspath(__file__))","'D:/Overprint/Saved/Wk_postacie/Scripts'")
g={'__name__':'m'}
# keep srv/T from the loop (single tag)
exec(compile(src,'a','exec'),g)
raw,srv,T,rot,add,sub,C0,pct,ln=[g[k] for k in ('raw','srv','T','rot','add','sub','C0','pct','ln')]
# filtered local velocity per server record: same filters as the drawing (40/s, then FInterpTo 18/s)
F={}
for k,v in srv.items():
    vx=vy=0;sp=0;ang=0;pi=v[0][5];hh=v[0][7];out=[]
    for i,r in enumerate(v):
        if i==0 or r[0]-v[i-1][0]>0.2: vx=vy=0;sp=0;pi=r[5];hh=r[7];out.append((0,0,pi,hh));continue
        dt=r[0]-v[i-1][0]
        rx,ry=(r[1]-v[i-1][1])/dt,(r[2]-v[i-1][2])/dt
        if rx*rx+ry*ry>9e6: rx=ry=0
        a=1-math.exp(-dt*40); vx+=(rx-vx)*a; vy+=(ry-vy)*a
        s=math.hypot(vx,vy); sp+=(s-sp)*min(1,dt*18)
        if s>20:
            t=math.degrees(math.atan2(vy,vx))-r[4]; ang+=((t-ang+180)%360-180)*min(1,dt*14)
        pi+=(r[5]-pi)*min(1,dt*30); hh+=(r[7]-hh)*min(1,dt*20)
        out.append((sp,(ang+180)%360-180,pi,hh))
    F[k]=out
rows=[]
for c,off,s_,dS,dH,dP in raw:
    if s_[11]>0 or off>8: continue
    best=None
    for k,v in srv.items():
        j=bisect.bisect_right(T[k],c[0])-1
        if 0<=j<len(v) and abs(v[j][0]-c[0])<.05:
            d=ln(sub(c[8:11],v[j][1:4]))
            if best is None or d<best[0]: best=(d,k,j)
    if not best or best[0]>60: continue
    sp,an,pi,hh=F[best[1]][best[2]]
    h=sub(add(c[1:4],rot(c[4:8],C0)),c[8:11]); a=math.radians(c[11])
    loc=[h[0]*math.cos(a)+h[1]*math.sin(a), -h[0]*math.sin(a)+h[1]*math.cos(a), h[2]]
    rows.append((sp,an,pi,hh,loc,s_[6],s_[5],s_[7],c[12]))
pickle.dump(rows,open(sys.path[0]+'/rows.pkl','wb')) if False else None
print('speed histogram',sorted(collections.Counter(int(r[5]//50)*50 for r in rows).items()))
print('--- head relative to capsule centre by speed / direction, |pitch|<12, standing height')
b=collections.defaultdict(list)
for sp,an,pi,hh,l,*_ in rows:
    if abs(pi)<12 and hh>89: b[('0 still' if sp<8 else '1 mid' if 8<=sp<330 else '2 run', '' if sp<8 else int(round(an/45))*45%360)].append(l)
for k,a in sorted(b.items(),key=lambda x:(x[0][0],str(x[0][1]))):
    print(k,len(a),[f"{pct([x[i] for x in a],50):.1f} [{pct([x[i] for x in a],10):.1f}..{pct([x[i] for x in a],90):.1f}]" for i in range(3)])
print('--- crouched'); 
b=collections.defaultdict(list)
for sp,an,pi,hh,l,*_ in rows:
    if hh<89: b[(int(hh//6)*6,'still' if sp<8 else 'move')].append(l)
for k,a in sorted(b.items()): print(k,len(a),[round(pct([x[i] for x in a],50),1) for i in range(3)])
print('--- pitch, still')
b=collections.defaultdict(list)
for sp,an,pi,hh,l,*_ in rows:
    if sp<8 and hh>89: b[int(round(pi/10))*10].append(l)
for k,a in sorted(b.items()): print(k,len(a),[round(pct([x[i] for x in a],50),1) for i in range(3)])
