import sys, itertools
from collections import deque

# Usage: python analyze_open.py <log>
# Lit la carte de depart d'un log de test et donne, pour chaque camp,
# les triangles classes par temps de capture (tours) avec les unites de depart.
lines = open(sys.argv[1], encoding='utf-8', errors='replace').read().splitlines()
units = edges = None
for l in lines:
    s = l.strip()
    if s.startswith('units='):
        units = s[6:]
    elif s.startswith('edges='):
        edges = s[6:]
    if units and edges:
        break

mine, theirs = [], []
for i, e in enumerate(units.split('_')):
    a, b = e.split(',')
    mine += [i] * int(a)
    theirs += [i] * int(b)
adj = {}
for e in edges.split('_'):
    a, b = map(int, e.split(','))
    adj.setdefault(a, set()).add(b)
    adj.setdefault(b, set()).add(a)
print('maisons:', len(adj), 'depart nous:', mine, 'eux:', theirs)


def bfs(s):
    d = {s: 0}
    q = deque([s])
    while q:
        u = q.popleft()
        for v in adj[u]:
            if v not in d:
                d[v] = d[u] + 1
                q.append(v)
    return d


D = {h: bfs(h) for h in adj}
tris = sorted({tuple(sorted((a, b, c))) for a in adj for b in adj[a] for c in adj[a] & adj[b]})
print('triangles:', len(tris))


def ctime(units_list, tri):
    best = 999
    for perm in itertools.permutations(range(len(units_list)), 3):
        t = max(D[units_list[p]][c] for p, c in zip(perm, tri))
        best = min(best, t)
    return best


for name, ul in (('nous', mine), ('eux', theirs)):
    res = sorted((ctime(ul, t), t) for t in tris)
    print(name, 'meilleurs triangles (temps, coins):', res[:8])
    print(name, 'nb triangles a 1 tour:', sum(1 for r in res if r[0] <= 1), ' a 2 tours:', sum(1 for r in res if r[0] == 2))
