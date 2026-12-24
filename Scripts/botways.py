"""Adds up bot matches: python Scripts/botways.py <log...>  wins by site, ways into the sites, new places, round and bomb clock."""
import re, sys, collections
W = []; stuck = 0; o3 = 0; roundtime = 100.; bomb = 35.; longest = 0
for f in sys.argv[1:]:
    for l in open(f, encoding='utf8', errors='replace'):
        g = re.search(r'OPWAY win=(\d) plan=(\d) entry=(\S) first=(\S+) plant=(\S) plantAt=(\S+) len=(\S+) ways:(.*?) \| new:(.*)', l)
        if g: W.append((int(g[1]), int(g[2]), g[3], g[4], g[5], float(g[6]), float(g[7]), dict((a, int(b)) for a, b in re.findall(r'(\w+)=(\d+)', g[8])), g[9].split()))
        g = re.search(r'stuckEvents=(\d+) over3s=(\d+) longest=(\S+)s', l)
        if g: stuck += int(g[1]); o3 += int(g[2]); longest = max(longest, float(g[3]))
n = len(W); pc = lambda a, b: '%d/%d = %.1f %%' % (a, b, 100. * a / b if b else 0)
print('rounds %d, attack wins %s, stuck %d (over 3 s %d, longest %.1f s)' % (n, pc(sum(w[0] for w in W), n), stuck, o3, longest))
for s in 'AB-': q = [w for w in W if w[2] == s]; print('  first entry on %s: attack wins %s, planted %s' % (s, pc(sum(w[0] for w in q), len(q)), pc(sum(w[4] != '-' for w in q), len(q))))
for s in 'AB': q = [w for w in W if w[4] == s]; print('  planted on %s: attack wins %s' % (s, pc(sum(w[0] for w in q), len(q))))
c = collections.Counter(); first = collections.defaultdict(lambda: [0, 0])
for w in W:
    for k, v in w[7].items(): c[k] += v
    if w[3] != '-': first[w[3]][0] += 1; first[w[3]][1] += w[0]
print('attackers entering a site from:', ', '.join('%s %d (%.0f %%)' % (k, v, 100. * v / sum(c.values())) for k, v in c.most_common()))
print('first man in from (attack wins):', ', '.join('%s %d (%.0f %%)' % (k, v[0], 100. * v[1] / v[0]) for k, v in sorted(first.items(), key=lambda t: -t[1][0])))
nw = collections.Counter(k for w in W for k in w[8])
for k, v in nw.most_common(): q = [w[0] for w in W if k in w[8]]; print('  %s in %s of rounds, attack wins %.0f %% of them' % (k, pc(v, n), 100. * sum(q) / len(q)))
to = [w for w in W if not w[0] and w[4] == '-' and w[6] >= roundtime - .6]; print('rounds ended by the clock:', pc(len(to), n), ' avg length %.1f s' % (sum(w[6] for w in W) / max(1, n)))
pl = sorted(roundtime - w[5] for w in W if w[4] != '-')
if pl: print('round time left at the plant: median %.0f s, 10th percentile %.0f s, under 10 s: %d of %d' % (pl[len(pl) // 2], pl[len(pl) // 10], sum(p < 10 for p in pl), len(pl)))
df = sorted(bomb - (w[6] - w[5]) for w in W if w[4] != '-' and not w[0])
if df: print('bomb time left at the defuse: median %.1f s, 10th percentile %.1f s, n %d' % (df[len(df) // 2], df[len(df) // 10], len(df)))
