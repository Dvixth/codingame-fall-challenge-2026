import sys, subprocess, itertools

# Usage: python turn1.py <log> <bot.py> [side]
# Rejoue le tour 1 d'un log avec un bot donne (side 0 = nous, 1 = adversaire en miroir) et affiche sa sortie.
log, bot = sys.argv[1], sys.argv[2]
side = int(sys.argv[3]) if len(sys.argv) > 3 else 0
lines = open(log, encoding='utf-8', errors='replace').read().splitlines()
units = edges = nodes = None
for l in lines:
    s = l.strip()
    if s.startswith('units='):
        units = s[6:]
    elif s.startswith('edges='):
        edges = s[6:]
    elif s.startswith('nodes='):
        nodes = s[6:]
    if units and edges and nodes:
        break
mine, theirs = {}, {}
for i, e in enumerate(units.split('_')):
    a, b = map(int, e.split(','))
    mine[i], theirs[i] = (a, b) if side == 0 else (b, a)
E = [tuple(map(int, e.split(','))) for e in edges.split('_')]
adj = {}
for a, b in E:
    adj.setdefault(a, set()).add(b)
    adj.setdefault(b, set()).add(a)
tris = sorted({tuple(sorted((a, b, c))) for a in adj for b in adj[a] for c in adj[a] & adj[b]})
n = len(mine)
out = [str(n)]
for i, xy in enumerate(nodes.split('_')):
    x, y = xy.split(',')
    out.append(f"{i} {x} {y}")
out.append("0 0")
for i in range(n):
    out.append(f"{i} {mine[i]} {theirs[i]}")
out.append(str(len(E)))
out += [f"{a} {b}" for a, b in E]
out.append(str(len(tris)))
out += [f"{a} {b} {c} -1 1 1" for a, b, c in tris]
out.append("0")
inp = "\n".join(out) + "\n"
r = subprocess.run([sys.executable, bot], input=inp, capture_output=True, text=True)
print("maisons:", n, "triangles:", len(tris))
print("stdout:", r.stdout.strip())
print("log:", [l for l in r.stderr.splitlines() if l.startswith('t1 ')][:1])
