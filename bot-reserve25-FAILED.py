import sys
from collections import deque

# ---------- Lecture initiale ----------
house_count = int(input())
pos = {}
for _ in range(house_count):
    hid, x, y = map(int, input().split())
    pos[hid] = (x, y)

SPAWN_ALL_UNTIL = 40  # jusqu'a ce tour : SPAWN avec tous nos triangles (expansion maximale)
SPAWN_UNTIL = 120     # ensuite, jusqu'a ce tour : la moitie des triangles spawne ; apres : tout reste pour les points
ATTACK_MIN_KILL = 3   # attaque offensive : au moins 3 unites ennemies tuees (l'attaque coute 3 unites)
DEFEND_MIN_KILL = 2   # riposte : au moins 2 unites ennemies sur un coin conteste
BACKUP_MIN = 2        # troupe derriere : unites libres voisines de la cible, qui occupent la maison apres
MAX_ATTACKS = 1       # une seule attaque par tour
RESERVE_FRAC = 0.25   # part des triangles qu'on garde sans SPAWN (bloque la victoire adverse a 80 %)
GUARD_RADIUS = 3      # garde un triangle a nous seulement si un ennemi est a cette distance (en maisons)
DANGER_PEN = 3        # cout ajoute a une cible par coin situe en zone de danger
turn = 0
prev_targets = set()  # triangles vises au tour precedent (cle = coins tries)


def log(*a):
    print(*a, file=sys.stderr, flush=True)


def assign(units, slots, dist):
    """Affecte chaque place a au plus une unite en minimisant la somme des distances au carre.
    Retourne la liste de (indice_unite, indice_place). Hongrois sur matrice carree completee de zeros."""
    n = max(len(units), len(slots))
    if n == 0 or not units or not slots:
        return []
    INF = 10 ** 9
    cost = [[0] * (n + 1) for _ in range(n + 1)]
    for i in range(len(units)):
        for j in range(len(slots)):
            d = dist(units[i], slots[j])
            cost[i + 1][j + 1] = 10 ** 6 if d >= 999 else d * d
    u = [0] * (n + 1)
    v = [0] * (n + 1)
    p = [0] * (n + 1)
    way = [0] * (n + 1)
    for i in range(1, n + 1):
        p[0] = i
        j0 = 0
        minv = [INF] * (n + 1)
        used = [False] * (n + 1)
        while True:
            used[j0] = True
            i0, delta, j1 = p[j0], INF, 0
            for j in range(1, n + 1):
                if not used[j]:
                    cur = cost[i0][j] - u[i0] - v[j]
                    if cur < minv[j]:
                        minv[j], way[j] = cur, j0
                    if minv[j] < delta:
                        delta, j1 = minv[j], j
            for j in range(n + 1):
                if used[j]:
                    u[p[j]] += delta
                    v[j] -= delta
                else:
                    minv[j] -= delta
            j0 = j1
            if p[j0] == 0:
                break
        while True:
            j1 = way[j0]
            p[j0] = p[j1]
            j0 = j1
            if j0 == 0:
                break
    res = []
    for j in range(1, n + 1):
        i = p[j]
        if 1 <= i <= len(units) and j <= len(slots) and cost[i][j] < 10 ** 6:
            res.append((i - 1, j - 1))
    return res


def bfs(adj, start):
    dist = {start: 0}
    q = deque([start])
    while q:
        u = q.popleft()
        for v in adj[u]:
            if v not in dist:
                dist[v] = dist[u] + 1
                q.append(v)
    return dist


while True:
    turn += 1
    my_score, op_score = map(int, input().split())
    my, op = {}, {}
    for _ in range(house_count):
        hid, m, o = map(int, input().split())
        my[hid], op[hid] = m, o
    adj = {h: set() for h in pos}
    for _ in range(int(input())):
        a, b = map(int, input().split())
        adj[a].add(b)
        adj[b].add(a)
    tris = []
    for _ in range(int(input())):
        a, b, c, owner, me_cap, op_cap = map(int, input().split())
        tris.append(((a, b, c), owner, me_cap == 1, op_cap == 1))
    for _ in range(int(input())):
        input()  # chemins ajoutables : pas utilises dans cette ligue

    def owner_of(h):  # meme regle que l'arbitre
        nb = adj[h]
        if nb and all(my[n] > op[n] for n in nb):
            return 0
        if nb and all(op[n] > my[n] for n in nb):
            return 1
        if my[h] > op[h]:
            return 0
        if op[h] > my[h]:
            return 1
        return -1

    own = {h: owner_of(h) for h in pos}
    dist_cache = {}

    def dist(a, b):
        if a not in dist_cache:
            dist_cache[a] = bfs(adj, a)
        return dist_cache[a].get(b, 999)

    cmds = []
    free = dict(my)            # unites pas encore affectees ce tour
    moves = {}                 # (from, to) -> nb

    def move(h, t, n):
        if n <= 0 or h == t:
            return
        moves[(h, t)] = moves.get((h, t), 0) + n
        free[h] -= n

    # ---------- 1. Spawner avec une partie de nos triangles (mix armee / points) ----------
    def threat_of(corners):
        return sum(op[c] + sum(op[n] for n in adj[c]) for c in corners)

    mine = [t for t in tris if t[1] == 0]
    total_units = sum(my.values())
    spawn_set = []
    if turn <= SPAWN_UNTIL and mine:
        if turn <= SPAWN_ALL_UNTIL:
            n_spawn = len(mine)                    # debut : expansion maximale
        else:
            n_spawn = (len(mine) + 1) // 2         # ensuite : la moitie spawne, l'autre rapporte des points
        # on spawne en priorite avec les triangles menaces (de toute facon difficiles a garder)
        reserve = int(RESERVE_FRAC * len(tris) + 0.999)
        n_spawn = min(n_spawn, max(0, len(mine) - reserve))
        spawn_set = sorted(mine, key=lambda t: -threat_of(t[0]))[:n_spawn]
    for corners, _, _, _ in spawn_set:
        # coin le plus menace ; a egalite, le plus proche de la frontiere (voisines pas a nous)
        spot = max(corners, key=lambda c: (op[c] + sum(op[n] for n in adj[c]),
                                           sum(1 for n in adj[c] if own[n] != 0), -c))
        o = [c for c in corners if c != spot]
        cmds.append(f"SPAWN {spot} {o[0]} {o[1]}")
    spawned = {t[0] for t in spawn_set}

    # ---------- 2. Defendre les triangles qu'on garde ----------
    def guard_need(c):
        threat = max([op[n] for n in adj[c]] + [0])
        return op[c] + 1 + (1 if threat > 0 else 0)

    # Un triangle reste a nous tant que l'ennemi ne capture pas ses 3 coins :
    # on garde seulement si un ennemi est a moins de GUARD_RADIUS maisons d'un coin.
    enemy_houses = [h for h in pos if op[h] > 0]

    def enemy_near(corners):
        return any(dist(e, c) <= GUARD_RADIUS for e in enemy_houses for c in corners)

    for corners, owner, _, _ in tris:
        if owner == 0 and corners not in spawned and enemy_near(corners):
            for c in corners:
                k = min(free[c], guard_need(c))
                free[c] -= k

    # ---------- 3. Liberer les triangles neutres bloques (nos unites dessus) ----------
    # Apres un SPAWN, il faut vider les 3 coins pour pouvoir recapturer.
    blocked_nodes = set()
    for corners, owner, me_cap, _ in tris:
        if owner == -1 and not me_cap and any(my[c] > 0 for c in corners):
            blocked_nodes |= set(corners)

    # ---------- 3b. Zone de danger (A) : ou nos unites peuvent etre tuees au tour suivant ----------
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
    unit_list = [h for h in pos for _ in range(my[h])]   # une entree par unite

    def capture_time(corners):
        # tours pour poser une unite differente sur chacun des 3 coins (0 si deja en place)
        if len(unit_list) < 3:           # trop peu d'unites : on avance vers le coin le plus proche
            return 2 + min(dist(h, c) for h in unit_list for c in corners)
        opts = []
        for c in corners:
            ranked = sorted(range(len(unit_list)), key=lambda i: dist(unit_list[i], c))[:3]
            opts.append([(i, dist(unit_list[i], c)) for i in ranked])
        best = 999
        for a in opts[0]:
            for b in opts[1]:
                if b[0] == a[0]:
                    continue
                for c3 in opts[2]:
                    if c3[0] == a[0] or c3[0] == b[0]:
                        continue
                    best = min(best, max(a[1], b[1], c3[1]))
        return best

    cand = []
    for corners, owner, me_cap, _ in tris:
        if owner == 0 or not me_cap:
            continue
        need = sum(max(0, op[c] + 1 - my[c]) for c in corners if own[c] != 0)
        if not unit_list:
            continue
        d = capture_time(corners)
        if d >= 999:
            continue
        score = need + 3 * d + DANGER_PEN * sum(1 for c in corners if c in danger)
        if owner == 1:
            score -= 3          # voler un triangle adverse : +1 pour nous, -1 pour lui
        if tuple(sorted(corners)) in prev_targets:
            score -= 4          # rester sur la meme cible
        cand.append((score, corners))
    cand.sort()

    # Expansion : on vise autant de triangles que nos unites libres le permettent
    # (un coin partage entre deux cibles ne coute qu'une fois).
    budget = sum(free.values())
    chosen = []
    claimed = set()
    for score, corners in cand:
        cost = sum(op[c] + 1 for c in corners if c not in claimed)
        if cost > budget:
            continue
        chosen.append(corners)
        claimed |= set(corners)
        budget -= cost
    if not chosen and cand:          # meme sans assez d'unites, on avance vers la meilleure cible
        chosen.append(cand[0][1])
        claimed |= set(cand[0][1])
    prev_targets = {tuple(sorted(c)) for c in chosen}

    # ---------- 4b. ATTAQUE (ligue Argent) : seulement avec une troupe derriere ----------
    usable = [tr[0] for tr in mine if tr[0] not in spawned]  # triangles a nous, pas utilises pour un SPAWN
    used_tri = set()
    attacks = []

    def payers_for(t):
        # triangles qui peuvent payer une attaque sur t : voisins de t, 1 unite sur chaque coin
        return [u for u in usable if u not in used_tri
                and all(my[x] >= 1 for x in u) and any(t in adj[x] for x in u)]

    def try_attack(u, t):
        # troupe derriere : unites libres sur les maisons voisines de t (hors coins de u)
        backup = [(h, free[h]) for h in adj[t] if h not in u and free[h] > 0]
        if sum(n for _, n in backup) < BACKUP_MIN:
            return False
        for c in u:                       # cout : 1 unite sur chaque coin
            my[c] -= 1
            free[c] = min(free[c], my[c])
        op[t] = 0                         # toutes les unites ennemies de t meurent
        need = BACKUP_MIN
        for h, n in backup:               # la troupe occupe la maison videe dans le meme tour
            k = min(n, need)
            move(h, t, k)
            my[t] += k
            need -= k
            if need <= 0:
                break
        attacks.append(f"ATTACK {u[0]} {u[1]} {u[2]} {t}")
        used_tri.add(u)
        return True

    # Defense : on nous conteste un triangle -> on riposte (de preference avec un autre triangle)
    for corners, _, _, _ in mine:
        if len(attacks) >= MAX_ATTACKS:
            break
        if corners in spawned:
            continue
        for c in corners:
            if op[c] >= DEFEND_MIN_KILL and op[c] >= my[c]:
                payers = sorted(payers_for(c), key=lambda u: u == corners)
                if payers and try_attack(payers[0], c):
                    break

    # Offensive : une maison qui bloque un triangle qu'on vise, tenue par beaucoup d'ennemis
    if len(attacks) < MAX_ATTACKS:
        wanted = {c for corners in chosen for c in corners}
        for t in sorted(wanted, key=lambda x: -op[x]):
            if op[t] < ATTACK_MIN_KILL or own[t] == 0:
                continue
            payers = payers_for(t)
            if payers and try_attack(payers[0], t):
                break

    cmds.extend(attacks)

    # Reserver les unites deja en place sur les coins des cibles
    # Affectation optimale unites libres -> places sur les coins (G1) : une unite peut quitter
    # un coin si une autre le remplace ; le cout au carre favorise la capture la plus rapide.
    deficit = {}
    slots = []
    for c in sorted(claimed):            # chaque coin une seule fois, meme s'il est partage
        if c not in blocked_nodes:
            slots += [c] * (op[c] + 1)
    extra = slots[30:]                   # borne de temps : au-dela, le glouton de l'etape 5 prend le relais
    slots = slots[:30]
    pool = [h for h in sorted(pos) for _ in range(free[h])]
    if slots and len(pool) > len(slots) + 6:   # on ne garde que les unites les plus proches des places
        pool.sort(key=lambda h: min(dist(h, c) for c in slots))
        pool = pool[:len(slots) + 6]
    assigned = assign(pool, slots, dist)
    filled = [False] * len(slots)
    for ui, si in assigned:
        h, c = pool[ui], slots[si]
        filled[si] = True
        if h == c:
            free[h] -= 1
        else:
            move(h, c, 1)
    for si, c in enumerate(slots):
        if not filled[si]:
            deficit[c] = deficit.get(c, 0) + 1
    for c in extra:
        deficit[c] = deficit.get(c, 0) + 1

    # Vider les coins bloques : les unites partent vers un voisin utile
    for c in blocked_nodes:
        if free[c] <= 0:
            continue
        nbs = [n for n in adj[c] if n not in blocked_nodes]
        if not nbs:
            continue
        best = min(nbs, key=lambda n: (n in danger, 0 if n in deficit else 1, op[n], n))
        n_units = free[c]
        move(c, best, n_units)
        if best in deficit:
            deficit[best] -= n_units

    # ---------- 5. Envoyer les unites libres vers les deficits ----------
    pairs = sorted((dist(h, t), h, t) for h in pos if free[h] > 0
                   for t in deficit if t != h)
    for d, h, t in pairs:
        if d >= 999 or free[h] <= 0 or deficit[t] <= 0:
            continue
        n = min(free[h], deficit[t])
        move(h, t, n)
        deficit[t] -= n

    # ---------- 6. Le reste s'etale : 1 unite par maison visee, vers les triangles a prendre ----------
    frontier = {c for _, corners in cand for c in corners if own[c] != 0 and c not in claimed}
    taken = set()
    enemy = [h for h in pos if op[h] > 0]
    for h in sorted(pos):
        while free[h] > 0:
            options = [c for c in frontier if c not in taken and c != h and c not in danger and dist(h, c) < 999]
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
            move(h, t, 1)

    for (h, t), n in moves.items():
        cmds.append(f"MOVE {h} {t} {n}")
    n_me = sum(1 for t in tris if t[1] == 0)
    n_op = sum(1 for t in tris if t[1] == 1)
    log(f"t{turn} tri={n_me}/{n_op} units={sum(my.values())}/{sum(op.values())} danger={len(danger)} "
        f"targets={chosen} blocked={sorted(blocked_nodes)}")
    print(";".join(cmds) if cmds else "WAIT", flush=True)
