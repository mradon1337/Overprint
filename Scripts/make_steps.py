"""Cuts the footstep recordings (see Docs/stan/dzwieki.md) into Content/Sounds/kroki.bin and single .wav files for listening.
The sources are in Saved/Dzwieki/freesound_kroki as .wav (decoded from .ogg by importing and exporting them in the editor)."""
import wave,struct,math,sys
D='D:/Overprint/Saved/Dzwieki/freesound_kroki/'
def rd(p):
    w=wave.open(p); n=w.getnframes(); c=w.getnchannels(); d=struct.unpack('<%dh'%(n*c),w.readframes(n)); return [x/32768 for x in d[::c]],w.getframerate()
def bq(b,f,sr,kind,q=.707):
    w=2*math.pi*f/sr; al=math.sin(w)/(2*q); c=math.cos(w)
    B=((1+c)/2,-(1+c),(1+c)/2) if kind=='hp' else ((1-c)/2,1-c,(1-c)/2)
    a0=1+al; b0,b1,b2=[x/a0 for x in B]; a1=-2*c/a0; a2=(1-al)/a0; x1=x2=y1=y2=0.; o=[]
    for x in b: y=b0*x+b1*x1+b2*x2-a1*y1-a2*y2; x2=x1;x1=x;y2=y1;y1=y; o.append(y)
    return o
def onsets(b,sr):
    h=int(.002*sr); hp=bq(b,150,sr,'hp'); e=[math.sqrt(sum(x*x for x in hp[i:i+h])/h) for i in range(0,len(b)-h,h)]
    pk=sorted(e)[int(len(e)*.985)]; floor=sorted(e)[len(e)//5]; o=[]; last=-999
    # maxima at least 170 ms apart, then walk back to the start of the attack
    W=int(.085/.002)
    for i in range(W,len(e)-W):
        if e[i]>pk*.45 and e[i]==max(e[i-W:i+W+1]):
            j=i
            while j>0 and i-j<30 and e[j]>max(floor*3,e[i]*.06): j-=1
            o.append((j*h,i*h,e[i]))
    return o,floor,pk
import random,os
OUT='D:/Overprint/Saved/Dzwieki/wybrane/'
SET=[('bruk','273116',130,.27),('beton','272302',110,.26),('deski','273409',120,.27)]
def goe(b,sr,f):   # share of energy at one frequency (Goertzel)
    w=2*math.pi*f/sr; c=2*math.cos(w); s1=s2=0.
    for x in b: s0=x+c*s1-s2; s2=s1; s1=s0
    return s1*s1+s2*s2-c*s1*s2
def bands(b,sr):
    r=[]
    for lo,hi in ((40,160),(160,500),(500,1500),(1500,4000),(4000,9000)):
        r.append(sum(goe(b,sr,lo*(hi/lo)**((m+.5)/10)) for m in range(10))*(hi-lo))
    t=sum(r); return [x/t for x in r]
def loud(b,sr):    # level as heard: weighted towards the middle, loudest 40 ms
    h=bq(b,400,sr,'hp'); w=int(.04*sr); s=0.; best=0.; q=[x*x for x in h]
    for i,x in enumerate(q):
        s+=x
        if i>=w: s-=q[i-w]
        best=max(best,s)
    return math.sqrt(best/w)
allc={}
for name,n,cut,dur in SET:
    b,sr=rd(D+n+'.wav'); o,fl,pk=onsets(b,sr)
    st=[]; 
    for x in o:   # a second contact within 150 ms is the toe or a scuff of the same step
        if st and x[1]-st[-1][-1][1]<.15*sr and x[2]<st[-1][0][2]*1.5: st[-1].append(x)
        else: st.append([x])
    # a soft first contact followed by the main hit: keep the pair together
    b=bq(b,cut,sr,'hp'); c=[]
    for i,g in enumerate(st[:-3]):
        if i<1: continue
        nxt=st[i+1][0][0]; a=max(0,g[0][0]-int(.003*sr)); L=min(int(dur*sr),nxt-a-int(.008*sr))
        if L<.2*sr: continue
        s=b[a:a+L]; fi=int(.002*sr); fo=int(.07*sr)
        s=[x*min(1,k/fi)*min(1,.5-.5*math.cos(math.pi*min(1,(L-1-k)/fo))) for k,x in enumerate(s)]
        c.append(dict(foot='LP'[i%2],s=s,lv=loud(s,sr),bd=bands(s,sr),pk=max(abs(x) for x in s),n=len(g)))
    md=[sorted(x['bd'][k] for x in c)[len(c)//2] for k in range(5)]; ml=sorted(x['lv'] for x in c)[len(c)//2]
    for x in c: x['score']=sum(abs(x['bd'][k]-md[k]) for k in range(5))+.35*abs(math.log2(x['lv']/ml))+.25*(max(0,x['pk']/x['lv']-8)/8)
    sel=[]
    for f in 'LP':
        g=sorted((x for x in c if x['foot']==f),key=lambda x:x['score'])[:6]; sel+=g
    for x in sel:
        g=.11/x['lv']; g=min(g,.95/x['pk']); x['s']=[y*g for y in x['s']]; x['g']=g
    allc[name]=(sel,sr)
    print(name,'kandydatow',len(c),'mediana pasm',' '.join('%2.0f%%'%(100*v) for v in md),'| wybrane szczyt/glosnosc',[round(x['pk']/x['lv'],1) for x in sel],'dlugosc ms',[round(len(x['s'])/sr*1000) for x in sel])
def wr(p,b,sr):
    w=wave.open(p,'wb'); w.setparams((1,2,sr,0,'NONE','')); w.writeframes(b''.join(struct.pack('<h',int(max(-1,min(1,x))*32000)) for x in b)); w.close()
o=[]
data=bytearray(b'OPST'); rec=[]
for si,(name,(sel,sr)) in enumerate(allc.items()):
    k={'L':0,'P':0}; 
    for x in sel: rec.append((si,0,'LP'.index(x['foot']),k[x['foot']],x['s'])); wr(OUT+'%s_%s_%d.wav'%(name,x['foot'],k[x['foot']]),x['s'],sr); k[x['foot']]+=1
    L=[x for x in sel if x['foot']=='L']; P=[x for x in sel if x['foot']=='P']
    for t in range(3):   # landing: both boots, almost together, a little lower
        d=int((.012+.006*t)*sr); a,bb=L[t]['s'],P[5-t]['s']; r=.90+.03*t; N=int(max(len(a),len(bb)+d)/r); m=[]
        for i in range(N):
            q=i*r; j=int(q); fr=q-j; v=0.
            if j+1<len(a): v+=a[j]*(1-fr)+a[j+1]*fr
            if 0<=j-d and j-d+1<len(bb): v+=.85*(bb[j-d]*(1-fr)+bb[j-d+1]*fr)
            m.append(v)
        g=min(.135/loud(m,sr),.95/max(abs(y) for y in m)); m=[y*g for y in m]; rec.append((si,1,0,t,m)); wr(OUT+'%s_skok_%d.wav'%(name,t),m,sr)
    R=random.Random(3); seq=[0.]*int((14*.34+1.3)*sr); tk={'L':0,'P':0}
    for i in range(14):
        f='LP'[i%2]; tk[f]=(tk[f]+(2 if R.random()<.3 else 1))%6; s=(L if f=='L' else P)[tk[f]]['s']; q=int((.05+i*.34)*sr); a=R.uniform(.88,1)
        for j,y in enumerate(s): seq[q+j]+=y*a
    q=int((14*.34+.45)*sr); s=[r for r in rec if r[0]==si and r[1]==1][0][4]
    for j,y in enumerate(s):
        if q+j<len(seq): seq[q+j]+=y
    o+=seq
wr('D:/Overprint/Saved/Podglad/kroki/8_nagrane_plyty_beton_deski.wav',o,sr)
data+=struct.pack('<ii',len(rec),sr)
for si,kd,ft,t,s in rec: data+=struct.pack('<BBBBi',si,kd,ft,t,len(s))+b''.join(struct.pack('<h',int(max(-1,min(1,x))*32000)) for x in s)
os.makedirs('D:/Overprint/Content/Sounds',exist_ok=True); open('D:/Overprint/Content/Sounds/kroki.bin','wb').write(data); print(len(rec),'dzwiekow',len(data)//1024,'KB')
