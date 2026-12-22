import sys,csv,statistics as st,collections
d=collections.OrderedDict()
for f in sys.argv[1:]:
    for r in csv.DictReader(open(f)):
        if r['round']=='round': continue
        d.setdefault(r['name'],[]).append(r)
print("%-14s %5s | frame ms: min  med | GPU ms: min  med | settle pso_new"%("config","n"))
for n,rs in d.items():
    f=lambda k:[float(r[k]) for r in rs]
    print("%-14s %5d | %9.2f %5.2f | %8.2f %5.2f | %5.1f %s"%(n,len(rs),min(f('dt_min')),st.median(f('dt_med')),min(f('gpu_min')),st.median(f('gpu_med')),max(f('settle_s')),sum(int(r['pso_new']) for r in rs)))
