import sys
path = sys.argv[1]
s = open(path, encoding='utf-8').read()
def rep(a, b):
    global s
    assert s.count(a) == 1, a[:50]
    s = s.replace(a, b)

rep("GUARD_RADIUS = 3      # garde un triangle a nous seulement si un ennemi est a cette distance (en maisons)\n",
    "GUARD_RADIUS = 3      # garde un triangle a nous seulement si un ennemi est a cette distance (en maisons)\n"
    "DANGER_PEN = 3        # cout ajoute a une cible par coin situe en zone de danger\n")

rep("    # ---------- 4. Choisir les triangles cibles ----------\n",
"""    # ---------- 3b. Zone de danger (A) : ou nos unites peuvent etre tuees au tour suivant ----------
    # ATTACK : toute maison voisine d'un coin (coins compris) d'un triangle adverse qui a 1 unite par coin.
    # Encerclement : maison dont toutes les voisines ont des unites ennemies.
    danger = set()
    for corners, owner, _, _ in tris:
        if owner == 1 and all(op[c] >= 1 for c in corners):
            for c in corners:
                danger.add(c)
                danger |= adj[c]
    for h in pos:
        if adj[h] and all(op[n] > 0 for n in adj[h]):
            danger.add(h)

    # ---------- 4. Choisir les triangles cibles ----------
""")

rep("        score = need + 3 * d\n",
    "        score = need + 3 * d + DANGER_PEN * sum(1 for c in corners if c in danger)\n")

rep("        best = min(nbs, key=lambda n: (0 if n in deficit else 1, op[n], n))\n",
    "        best = min(nbs, key=lambda n: (n in danger, 0 if n in deficit else 1, op[n], n))\n")

rep("""            options = [c for c in frontier if c not in taken and c != h and dist(h, c) < 999]
            if options:
                t = min(options, key=lambda c: (dist(h, c), c))
                taken.add(t)
            else:                         # plus de maison a viser : on avance vers l'ennemi
                near = [e for e in enemy if e != h and dist(h, e) < 999]
                if not near:
                    break
                t = min(near, key=lambda e: (dist(h, e), e))
            move(h, t, 1)""",
"""            options = [c for c in frontier if c not in taken and c != h and c not in danger and dist(h, c) < 999]
            if options:                   # maison a viser hors danger
                t = min(options, key=lambda c: (dist(h, c), c))
                taken.add(t)
            elif h in danger:             # on est en danger sans cible : on recule vers une voisine sure
                safe = [n for n in adj[h] if n not in danger]
                if not safe:
                    break
                t = min(safe, key=lambda n: (op[n], -my[n], n))
            else:                         # en securite et sans cible : on reste (plus de marche vers l'ennemi)
                break
            move(h, t, 1)""")

rep('    log(f"t{turn} tri={n_me}/{n_op} units={sum(my.values())}/{sum(op.values())} "\n',
    '    log(f"t{turn} tri={n_me}/{n_op} units={sum(my.values())}/{sum(op.values())} danger={len(danger)} "\n')
open(path, 'w', encoding='utf-8', newline='').write(s)
print('patch A ok')
