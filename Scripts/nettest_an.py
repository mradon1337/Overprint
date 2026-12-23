import os,re,sys
tag=sys.argv[1]
L=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','Saved','Logs','')
c=open(L+f'netclient_{tag}.log',encoding='utf-8',errors='ignore').read().splitlines()
h=open(L+f'nethost_{tag}.log',encoding='utf-8',errors='ignore').read().splitlines()
shots={};
for l in c:
    m=re.search(r'OPNET shot n=(\d+) clientHit=(\d) head=(\d) victim=(\S+) dist=(\d+)',l)
    if m: shots.setdefault(int(m[1]),[]).append((int(m[2]),m[4]))
srv={}; rej=0; rew=[]
for l in h:
    m=re.search(r'OPNET server n=(\d+) hit=(\d)(?: head=\d kind=(\d) victim=(\S+))?.*?rewindMs=([-\d.]+)',l)
    if m:
        srv.setdefault(int(m[1]),[]).append((int(m[2]),m[4])); rew.append(float(m[5]))
        if 'reject' in l: rej+=1
# counter is uint16 increasing; pair by order of appearance for same n (n resets each respawn: weapon component recreated)
# pair sequentially using list order
cl=[];sv=[]
for l in c:
    m=re.search(r'OPNET shot n=(\d+) clientHit=(\d) .*victim=(\S+)',l)
    if m: cl.append((int(m[1]),int(m[2]),m[3]))
for l in h:
    m=re.search(r'OPNET server n=(\d+) hit=(\d)',l)
    if m: sv.append((int(m[1]),int(m[2]),'reject' in l, l))
print('client shots',len(cl),'server processed',len(sv),'rejects',rej)
# match in order by n
i=j=0;pairs=[]
while i<len(cl) and j<len(sv):
    if cl[i][0]==sv[j][0]: pairs.append((cl[i],sv[j])); i+=1;j+=1
    elif cl[i][0]<sv[j][0] and False: i+=1
    else:
        # skip whichever is behind (server missing the shot or client)
        if cl[i][0]<sv[j][0] or (cl[i][0]>sv[j][0] and cl[i][0]-sv[j][0]>1000): i+=1
        else: j+=1
ch=[p for p in pairs if p[0][1]==1]
ok=[p for p in ch if p[1][1]==1]
print('paired',len(pairs),'client hits',len(ch),'also server hit',len(ok), '%.1f%%'%(100*len(ok)/max(1,len(ch))))
sh=[p for p in pairs if p[1][1]==1]
print('server hits',len(sh),'of which client also hit',sum(1 for p in sh if p[0][1]==1))
if rew: 
    import statistics
    print('rewindMs mean %.1f max %.1f min %.1f'%(statistics.mean(rew),max(rew),min(rew)))
# stats
corr=0;mx=0;jj=0;jd=0;n=0;alive=0;ping=[]
for l in c:
    m=re.search(r'OPNET stats .*ping=(-?\d+) corr=(\d+) maxCorr=([\d.]+) jitJump=([\d.]+) jitDev=([\d.]+) stalls=(\d+).*phase=(\d).*alive=(\d)',l)
    if m and m[8]=='1':
        alive+=1; ping.append(int(m[1])); corr+=int(m[2]); mx=max(mx,float(m[3])); jj=max(jj,float(m[4])); jd=max(jd,float(m[5]))
print('alive seconds',alive,'avg ping',sum(ping)/max(1,len(ping)),'corrections',corr,'max corr cm',mx,'max jitJump',jj,'max jitDev(60Hz window)',jd)
v=[]
for l in c:
    m=re.search(r'OPNET stats .*jitDev=([\d.]+).*maxDtMs=(\d+).*alive=(\d)',l)
    if m and m[3]=='1' and int(m[2])<20: v.append(float(m[1]))
v.sort()
if v: print('jitDev clean secs',len(v),'median %.1f p90 %.1f max %.1f'%(v[len(v)//2],v[int(len(v)*.9)],v[-1]))
bad=[l for l in c+h if re.search(r'LogOutputDevice: (Error|Warning)|Ensure condition failed|Assertion failed|Fatal error|LogScript: Warning|ensure',l)]
print('errors/ensures',len(bad)); [print(x[:220]) for x in bad[:8]]
