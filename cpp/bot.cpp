// Bot TryAngle Catch (C++) : simulateur fidele a l'arbitre + recherche locale par deroules.
// Moi = joueur 0, adversaire = joueur 1 dans toute la simulation.
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>
using namespace std;

// ---------- Reglages ----------
static double BUDGET_MS = 30;        // temps de recherche par tour (limite 50 ms)
static double FIRST_BUDGET_MS = 850; // premier tour (limite 1000 ms)
static int HORIZON = 5;              // tours simules par evaluation
static double MARGIN = 10;           // gain minimal pour s'ecarter du coup de base
static double W_SCORE = 1.0, W_TRI = 2.0, W_NODE = 0.3;
static double W_UNIT_EARLY = 5.0, W_UNIT_LATE = 1.0;
static int UNIT_DECAY_TURN = 120;

const int MAXN = 64, MAXT = 256;

// ---------- Graphe ----------
static int N, T;
static vector<int> adj[MAXN];
static int tc[MAXT][3];
static vector<int> tnear[MAXT];
static int D[MAXN][MAXN];
static int turnNo = 0;

struct St {
    int u[2][MAXN];
    signed char own[MAXT];
    bool cap[2][MAXT];
    int sc[2];
    void copyFrom(const St& o) { memcpy(this, &o, sizeof(St)); }
};

struct Act {
    vector<int> mf, mt, mn, st, sc;
    int at = -1, atg = -1;
    void clear() { mf.clear(); mt.clear(); mn.clear(); st.clear(); sc.clear(); at = -1; atg = -1; }
    void copyFrom(const Act& o) { *this = o; }
};

// ---------- Aleatoire ----------
static uint32_t rs = 2463534242u;
static inline uint32_t nextU() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static inline double rnd() { return (nextU() & 0xFFFFFF) / 16777216.0; }
static inline int rndInt(int n) { return (int)(nextU() % (uint32_t)n); }

// ---------- Simulation ----------
static int rem_[2][MAXN];
static signed char init_[MAXT];
static int nodeOwner[MAXN];

static void computeOwners(const St& s) {
    for (int h = 0; h < N; h++) {
        const vector<int>& a = adj[h];
        int r = -1;
        if (!a.empty()) {
            bool all0 = true, all1 = true;
            for (int n : a) {
                if (!(s.u[0][n] > s.u[1][n])) all0 = false;
                if (!(s.u[1][n] > s.u[0][n])) all1 = false;
            }
            if (all0) r = 0; else if (all1) r = 1;
        }
        if (r < 0) { if (s.u[0][h] > s.u[1][h]) r = 0; else if (s.u[1][h] > s.u[0][h]) r = 1; }
        nodeOwner[h] = r;
    }
}

static void step(St& s, const Act& a0, const Act& a1) {
    const Act* acts[2] = {&a0, &a1};
    for (int i = 0; i < N; i++) { rem_[0][i] = s.u[0][i]; rem_[1][i] = s.u[1][i]; }
    for (int t = 0; t < T; t++) init_[t] = s.own[t];

    // 1. attaques
    for (int p = 0; p < 2; p++) {
        const Act& a = *acts[p];
        if (a.at < 0) continue;
        int t = a.at;
        const int* c = tc[t];
        if (s.own[t] == p && init_[t] == p && rem_[p][c[0]] >= 1 && rem_[p][c[1]] >= 1 && rem_[p][c[2]] >= 1) {
            for (int k = 0; k < 3; k++) { s.u[p][c[k]]--; rem_[p][c[k]]--; }
            s.own[t] = -1; s.cap[p][t] = false;
            int q = 1 - p;
            s.u[q][a.atg] = 0; rem_[q][a.atg] = 0;
        }
    }
    // 2. deplacements
    for (int p = 0; p < 2; p++) {
        const Act& a = *acts[p];
        for (size_t k = 0; k < a.mf.size(); k++) {
            int f = a.mf[k], to = a.mt[k];
            int m = min(a.mn[k], rem_[p][f]);
            if (m <= 0 || f == to) continue;
            int nx = -1;
            for (int n : adj[f]) if (D[n][to] < D[f][to]) { nx = n; break; }
            if (nx < 0) continue;
            s.u[p][f] -= m; rem_[p][f] -= m; s.u[p][nx] += m;
        }
    }
    // 3. spawns
    for (int p = 0; p < 2; p++) {
        const Act& a = *acts[p];
        for (size_t k = 0; k < a.st.size(); k++) {
            int t = a.st[k];
            if (s.own[t] == p && init_[t] == p) {
                s.own[t] = -1; s.cap[p][t] = false;
                s.u[p][a.sc[k]]++;
            }
        }
    }
    // 4. fin de tour : encerclement, captures (meme boucle que l'arbitre)
    bool first = true;
    while (true) {
        for (int t = 0; t < T; t++) {
            const int* c = tc[t];
            for (int i = 0; i < 2; i++) {
                if (s.own[t] >= 0) s.cap[i][t] = s.own[t] != i;
                else if (s.u[i][c[0]] == 0 && s.u[i][c[1]] == 0 && s.u[i][c[2]] == 0) s.cap[i][t] = true;
            }
        }
        if (first) {
            first = false;
            bool killed = false;
            bool kill0[MAXN] = {false}, kill1[MAXN] = {false};
            for (int h = 0; h < N; h++) {
                const vector<int>& a = adj[h];
                if (a.empty()) continue;
                if (s.u[0][h] > 0) {
                    bool all = true;
                    for (int n : a) if (!(s.u[1][n] > s.u[0][n])) { all = false; break; }
                    if (all) kill0[h] = true;
                }
                if (s.u[1][h] > 0) {
                    bool all = true;
                    for (int n : a) if (!(s.u[0][n] > s.u[1][n])) { all = false; break; }
                    if (all) kill1[h] = true;
                }
            }
            for (int h = 0; h < N; h++) {
                if (kill0[h]) { s.u[0][h] = 0; killed = true; }
                if (kill1[h]) { s.u[1][h] = 0; killed = true; }
            }
            if (killed) continue;
        }
        computeOwners(s);
        bool changed = false;
        for (int t = 0; t < T; t++) {
            const int* c = tc[t];
            signed char old = s.own[t];
            if (s.cap[0][t] && nodeOwner[c[0]] == 0 && nodeOwner[c[1]] == 0 && nodeOwner[c[2]] == 0) s.own[t] = 0;
            if (s.cap[1][t] && nodeOwner[c[0]] == 1 && nodeOwner[c[1]] == 1 && nodeOwner[c[2]] == 1) s.own[t] = 1;
            if (s.own[t] != old) changed = true;
        }
        if (!changed) break;
    }
    for (int t = 0; t < T; t++) if (s.own[t] >= 0) s.sc[(int)s.own[t]]++;
}

// ---------- Politique v9 (portee de bot.py) : deroules deterministes et coup de base ----------
#include <bitset>
struct Style { int spawnAll, spawnUntil, atkMin, defMin; };
static const int NSTY_MAX = 3;
// 0 : style v9 (aussi le notre) ; 1 : spawne partout toute la partie, n'attaque jamais ; 2 : attaquant
static const Style STY[NSTY_MAX] = {{40, 120, 3, 2}, {1000, 1000, 99, 99}, {60, 120, 2, 1}};
static const int BACKUP_MIN = 2, GUARD_RADIUS = 3, DANGER_PEN = 3;
typedef bitset<MAXT> Mask;

static void addMove(Act& a, int f, int to, int n) {
    for (size_t k = 0; k < a.mf.size(); k++)
        if (a.mf[k] == f && a.mt[k] == to) { a.mn[k] += n; return; }
    a.mf.push_back(f); a.mt.push_back(to); a.mn.push_back(n);
}

// Hongrois : chaque place a au plus une unite, somme des distances au carre minimale.
static void assignHung(const vector<int>& units, const vector<int>& slots, vector<pair<int,int>>& res) {
    res.clear();
    int nu = (int)units.size(), ns = (int)slots.size();
    int n = max(nu, ns);
    if (nu == 0 || ns == 0) return;
    const int INF = 1000000000;
    static int cost[90][90];
    static int u_[90], v_[90], p_[90], way[90], minv[90];
    static bool used[90];
    for (int i = 0; i <= n; i++) for (int j = 0; j <= n; j++) cost[i][j] = 0;
    for (int i = 0; i < nu; i++)
        for (int j = 0; j < ns; j++) {
            int d = D[units[i]][slots[j]];
            cost[i + 1][j + 1] = d >= 999 ? 1000000 : d * d;
        }
    for (int i = 0; i <= n; i++) { u_[i] = 0; v_[i] = 0; p_[i] = 0; way[i] = 0; }
    for (int i = 1; i <= n; i++) {
        p_[0] = i; int j0 = 0;
        for (int j = 0; j <= n; j++) { minv[j] = INF; used[j] = false; }
        while (true) {
            used[j0] = true;
            int i0 = p_[j0], delta = INF, j1 = 0;
            for (int j = 1; j <= n; j++) if (!used[j]) {
                int cur = cost[i0][j] - u_[i0] - v_[j];
                if (cur < minv[j]) { minv[j] = cur; way[j] = j0; }
                if (minv[j] < delta) { delta = minv[j]; j1 = j; }
            }
            for (int j = 0; j <= n; j++) {
                if (used[j]) { u_[p_[j]] += delta; v_[j] -= delta; }
                else minv[j] -= delta;
            }
            j0 = j1;
            if (p_[j0] == 0) break;
        }
        while (true) { int j1 = way[j0]; p_[j0] = p_[j1]; j0 = j1; if (j0 == 0) break; }
    }
    for (int j = 1; j <= n; j++) {
        int i = p_[j];
        if (i >= 1 && i <= nu && j <= ns && cost[i][j] < 1000000) res.push_back({i - 1, j - 1});
    }
}

static bool cornerLess(int a, int b) {   // ordre lexicographique des coins (comme les tuples Python)
    for (int k = 0; k < 3; k++) if (tc[a][k] != tc[b][k]) return tc[a][k] < tc[b][k];
    return false;
}

// Coup du joueur p (0 = moi, 1 = adversaire) selon la logique de bot.py. prev = triangles vises au tour precedent.
static void policy(const St& s, int p, int turn, Mask& prev, Act& act, const Style& sty = STY[0]) {
    act.clear();
    int q = 1 - p;
    int my[MAXN], op[MAXN], own[MAXN], fr[MAXN];
    for (int h = 0; h < N; h++) { my[h] = s.u[p][h]; op[h] = s.u[q][h]; }
    for (int h = 0; h < N; h++) {
        const vector<int>& nb = adj[h];
        bool all0 = !nb.empty(), all1 = !nb.empty();
        for (int n : nb) { if (!(my[n] > op[n])) all0 = false; if (!(op[n] > my[n])) all1 = false; }
        own[h] = all0 ? 0 : all1 ? 1 : my[h] > op[h] ? 0 : op[h] > my[h] ? 1 : -1;
        fr[h] = my[h];
    }
    int rel[MAXT];
    for (int t = 0; t < T; t++) rel[t] = s.own[t] < 0 ? -1 : (s.own[t] == p ? 0 : 1);
    auto move = [&](int h, int t, int n) { if (n <= 0 || h == t) return; addMove(act, h, t, n); fr[h] -= n; };

    // 1. spawns
    auto threat = [&](int t) { int r = 0; for (int k = 0; k < 3; k++) { int c = tc[t][k]; r += op[c]; for (int n : adj[c]) r += op[n]; } return r; };
    vector<int> mine;
    for (int t = 0; t < T; t++) if (rel[t] == 0) mine.push_back(t);
    bool spawned[MAXT] = {false};
    if (turn <= sty.spawnUntil && !mine.empty()) {
        int ns = turn <= sty.spawnAll ? (int)mine.size() : ((int)mine.size() + 1) / 2;
        vector<int> order = mine;
        stable_sort(order.begin(), order.end(), [&](int a, int b) { return threat(a) > threat(b); });
        for (int i = 0; i < ns; i++) {
            int t = order[i];
            int spot = -1, b0 = 0, b1 = 0;
            for (int k = 0; k < 3; k++) {
                int c = tc[t][k];
                int k0 = op[c]; for (int n : adj[c]) k0 += op[n];
                int k1 = 0; for (int n : adj[c]) if (own[n] != 0) k1++;
                if (spot < 0 || k0 > b0 || (k0 == b0 && (k1 > b1 || (k1 == b1 && c < spot)))) { spot = c; b0 = k0; b1 = k1; }
            }
            act.st.push_back(t); act.sc.push_back(spot);
            spawned[t] = true;
        }
    }

    // 2. garder les triangles menaces
    bool enemyHouse[MAXN];
    for (int h = 0; h < N; h++) enemyHouse[h] = op[h] > 0;
    auto enemyNear = [&](int t) {
        for (int e = 0; e < N; e++) if (enemyHouse[e])
            for (int k = 0; k < 3; k++) if (D[e][tc[t][k]] <= GUARD_RADIUS) return true;
        return false;
    };
    for (int t = 0; t < T; t++) {
        if (rel[t] == 0 && !spawned[t] && enemyNear(t)) {
            for (int k = 0; k < 3; k++) {
                int c = tc[t][k];
                int th = 0; for (int n : adj[c]) th = max(th, op[n]);
                int need = op[c] + 1 + (th > 0 ? 1 : 0);
                fr[c] -= min(fr[c], need);
            }
        }
    }

    // 3. liberer les triangles neutres bloques
    bool blocked[MAXN] = {false};
    for (int t = 0; t < T; t++)
        if (rel[t] == -1 && !s.cap[p][t] && (my[tc[t][0]] > 0 || my[tc[t][1]] > 0 || my[tc[t][2]] > 0))
            for (int k = 0; k < 3; k++) blocked[tc[t][k]] = true;

    // 3b. zone de danger
    bool danger[MAXN] = {false};
    for (int t = 0; t < T; t++)
        if (rel[t] == 1 && op[tc[t][0]] >= 1 && op[tc[t][1]] >= 1 && op[tc[t][2]] >= 1)
            for (int k = 0; k < 3; k++) { int c = tc[t][k]; danger[c] = true; for (int n : adj[c]) danger[n] = true; }
    for (int h = 0; h < N; h++) {
        if (adj[h].empty()) continue;
        bool all = true;
        for (int n : adj[h]) if (!(op[n] > 0)) { all = false; break; }
        if (all) danger[h] = true;
    }

    // 4. triangles cibles
    vector<int> ul;
    for (int h = 0; h < N; h++) for (int k = 0; k < my[h]; k++) ul.push_back(h);
    auto captureTime = [&](int t) {
        const int* cs = tc[t];
        if (ul.size() < 3) {
            int m = 999;
            for (int h : ul) for (int k = 0; k < 3; k++) m = min(m, D[h][cs[k]]);
            return 2 + m;
        }
        vector<pair<int,int>> opts[3];
        for (int k = 0; k < 3; k++) {
            vector<int> idx(ul.size());
            for (size_t i = 0; i < idx.size(); i++) idx[i] = (int)i;
            stable_sort(idx.begin(), idx.end(), [&](int a, int b) { return D[ul[a]][cs[k]] < D[ul[b]][cs[k]]; });
            for (int j = 0; j < 3; j++) opts[k].push_back({idx[j], D[ul[idx[j]]][cs[k]]});
        }
        int best = 999;
        for (auto& a : opts[0]) for (auto& b : opts[1]) {
            if (b.first == a.first) continue;
            for (auto& c3 : opts[2]) {
                if (c3.first == a.first || c3.first == b.first) continue;
                best = min(best, max(a.second, max(b.second, c3.second)));
            }
        }
        return best;
    };
    struct Cand { int score, t; };
    vector<Cand> cand;
    if (!ul.empty()) {
        for (int t = 0; t < T; t++) {
            if (rel[t] == 0 || !s.cap[p][t]) continue;
            int need = 0;
            for (int k = 0; k < 3; k++) { int c = tc[t][k]; if (own[c] != 0) need += max(0, op[c] + 1 - my[c]); }
            int d = captureTime(t);
            if (d >= 999) continue;
            int sc = need + 3 * d;
            for (int k = 0; k < 3; k++) if (danger[tc[t][k]]) sc += DANGER_PEN;
            if (rel[t] == 1) sc -= 3;
            if (prev.test(t)) sc -= 4;
            cand.push_back({sc, t});
        }
    }
    sort(cand.begin(), cand.end(), [](const Cand& a, const Cand& b) { return a.score != b.score ? a.score < b.score : cornerLess(a.t, b.t); });

    int budget = 0;
    for (int h = 0; h < N; h++) budget += fr[h];
    vector<int> chosen;
    bool claimed[MAXN] = {false};
    for (auto& cd : cand) {
        int cost = 0;
        for (int k = 0; k < 3; k++) { int c = tc[cd.t][k]; if (!claimed[c]) cost += op[c] + 1; }
        if (cost > budget) continue;
        chosen.push_back(cd.t);
        for (int k = 0; k < 3; k++) claimed[tc[cd.t][k]] = true;
        budget -= cost;
    }
    if (chosen.empty() && !cand.empty()) {
        chosen.push_back(cand[0].t);
        for (int k = 0; k < 3; k++) claimed[tc[cand[0].t][k]] = true;
    }
    prev.reset();
    for (int t : chosen) prev.set(t);

    // 4b. attaque
    bool usedTri[MAXT] = {false};
    int nAttacks = 0;
    auto payers = [&](int tgt) {
        vector<int> r;
        for (int t : mine) {
            if (spawned[t] || usedTri[t]) continue;
            const int* cs = tc[t];
            if (!(my[cs[0]] >= 1 && my[cs[1]] >= 1 && my[cs[2]] >= 1)) continue;
            bool adjc = false;
            for (int k = 0; k < 3 && !adjc; k++) for (int n : adj[cs[k]]) if (n == tgt) { adjc = true; break; }
            if (adjc) r.push_back(t);
        }
        return r;
    };
    auto tryAttack = [&](int u, int tgt) {
        const int* cs = tc[u];
        vector<pair<int,int>> backup;
        int tot = 0;
        for (int h : adj[tgt]) {
            if (h == cs[0] || h == cs[1] || h == cs[2] || fr[h] <= 0) continue;
            backup.push_back({h, fr[h]}); tot += fr[h];
        }
        if (tot < BACKUP_MIN) return false;
        for (int k = 0; k < 3; k++) { int c = cs[k]; my[c]--; fr[c] = min(fr[c], my[c]); }
        op[tgt] = 0;
        int need = BACKUP_MIN;
        for (auto& bk : backup) {
            int k = min(bk.second, need);
            move(bk.first, tgt, k); my[tgt] += k; need -= k;
            if (need <= 0) break;
        }
        act.at = u; act.atg = tgt;
        usedTri[u] = true; nAttacks++;
        return true;
    };
    for (int t : mine) {
        if (nAttacks >= 1) break;
        if (spawned[t]) continue;
        for (int k = 0; k < 3; k++) {
            int c = tc[t][k];
            if (op[c] >= sty.defMin && op[c] >= my[c]) {
                vector<int> ps = payers(c);
                stable_sort(ps.begin(), ps.end(), [&](int a, int b) { return (a == t) < (b == t); });
                if (!ps.empty() && tryAttack(ps[0], c)) break;
            }
        }
    }
    if (nAttacks < 1) {
        bool wanted[MAXN] = {false};
        for (int t : chosen) for (int k = 0; k < 3; k++) wanted[tc[t][k]] = true;
        vector<int> w;
        for (int h = 0; h < N; h++) if (wanted[h]) w.push_back(h);
        stable_sort(w.begin(), w.end(), [&](int a, int b) { return op[a] > op[b]; });
        for (int h : w) {
            if (op[h] < sty.atkMin || own[h] == 0) continue;
            vector<int> ps = payers(h);
            if (!ps.empty() && tryAttack(ps[0], h)) break;
        }
    }

    // affectation optimale unites libres -> places sur les coins cibles
    int defc[MAXN] = {0};
    bool hasDef[MAXN] = {false};
    vector<int> slots, extra;
    for (int c = 0; c < N; c++) if (claimed[c] && !blocked[c]) for (int k = 0; k < op[c] + 1; k++) slots.push_back(c);
    if (slots.size() > 30) { extra.assign(slots.begin() + 30, slots.end()); slots.resize(30); }
    vector<int> pool;
    for (int h = 0; h < N; h++) for (int k = 0; k < fr[h]; k++) pool.push_back(h);
    if (!slots.empty() && pool.size() > slots.size() + 6) {
        vector<int> key(N, 999);
        for (int h = 0; h < N; h++) for (int c : slots) key[h] = min(key[h], D[h][c]);
        stable_sort(pool.begin(), pool.end(), [&](int a, int b) { return key[a] < key[b]; });
        pool.resize(slots.size() + 6);
    }
    vector<pair<int,int>> asg;
    assignHung(pool, slots, asg);
    vector<char> filled(slots.size(), 0);
    for (auto& pr : asg) {
        int h = pool[pr.first], c = slots[pr.second];
        filled[pr.second] = 1;
        if (h == c) fr[h]--; else move(h, c, 1);
    }
    for (size_t i = 0; i < slots.size(); i++) if (!filled[i]) { defc[slots[i]]++; hasDef[slots[i]] = true; }
    for (int c : extra) { defc[c]++; hasDef[c] = true; }

    // vider les coins bloques
    for (int c = 0; c < N; c++) {
        if (!blocked[c] || fr[c] <= 0) continue;
        int best = -1;
        for (int n : adj[c]) {
            if (blocked[n]) continue;
            if (best < 0) { best = n; continue; }
            auto key = [&](int x) { return make_tuple((int)danger[x], hasDef[x] ? 0 : 1, op[x], x); };
            if (key(n) < key(best)) best = n;
        }
        if (best < 0) continue;
        int nn = fr[c];
        move(c, best, nn);
        if (hasDef[best]) defc[best] -= nn;
    }

    // 5. envoyer les unites libres vers les deficits
    {
        vector<tuple<int,int,int>> pairs;
        for (int h = 0; h < N; h++) if (fr[h] > 0)
            for (int t = 0; t < N; t++) if (hasDef[t] && t != h) pairs.push_back(make_tuple(D[h][t], h, t));
        sort(pairs.begin(), pairs.end());
        for (auto& pr : pairs) {
            int d = get<0>(pr), h = get<1>(pr), t = get<2>(pr);
            if (d >= 999 || fr[h] <= 0 || defc[t] <= 0) continue;
            int nn = min(fr[h], defc[t]);
            move(h, t, nn); defc[t] -= nn;
        }
    }

    // 6. le reste s'etale
    bool frontier[MAXN] = {false}, taken[MAXN] = {false};
    for (auto& cd : cand) for (int k = 0; k < 3; k++) { int c = tc[cd.t][k]; if (own[c] != 0 && !claimed[c]) frontier[c] = true; }
    for (int h = 0; h < N; h++) {
        while (fr[h] > 0) {
            int tgt = -1, bd = 1 << 30;
            for (int c = 0; c < N; c++)
                if (frontier[c] && !taken[c] && c != h && !danger[c] && D[h][c] < 999 && D[h][c] < bd) { bd = D[h][c]; tgt = c; }
            if (tgt >= 0) taken[tgt] = true;
            else if (danger[h]) {
                int bn = -1;
                for (int n : adj[h]) {
                    if (danger[n]) continue;
                    if (bn < 0 || make_tuple(op[n], -my[n], n) < make_tuple(op[bn], -my[bn], bn)) bn = n;
                }
                if (bn < 0) break;
                tgt = bn;
            } else break;
            move(h, tgt, 1);
        }
    }
}

// ---------- Evaluation ----------
static double eval(St& s) {
    int t0 = 0, t1 = 0, u0 = 0, u1 = 0, n0 = 0, n1 = 0;
    for (int t = 0; t < T; t++) { if (s.own[t] == 0) t0++; else if (s.own[t] == 1) t1++; }
    for (int h = 0; h < N; h++) { u0 += s.u[0][h]; u1 += s.u[1][h]; }
    if (t1 * 5 >= T * 4) return -1e9;
    if (t0 * 5 >= T * 4) return 1e9;
    if (u0 == 0 && t0 == 0) return -1e9;
    if (u1 == 0 && t1 == 0) return 1e9;
    computeOwners(s);
    for (int h = 0; h < N; h++) { if (nodeOwner[h] == 0) n0++; else if (nodeOwner[h] == 1) n1++; }
    double f = min(1.0, (double)turnNo / UNIT_DECAY_TURN);
    double wu = W_UNIT_EARLY + (W_UNIT_LATE - W_UNIT_EARLY) * f;
    return W_SCORE * (s.sc[0] - s.sc[1]) + W_TRI * (t0 - t1) + wu * (u0 - u1) + W_NODE * (n0 - n1);
}

static St root, work;
static Act myA, opAs[NSTY_MAX], gA, gB;
static Mask prevMineRoot, prevOppRoot[NSTY_MAX];
static int NSTY = 1;
static int SYSTEMATIC = 0;
static double MINSLACK = 0.0;        // un coup ne doit etre moins bon que le coup de base contre aucun style

// valeur du coup cand contre chaque style d'adversaire (bornee pour que les victoires/defaites ne dominent pas la moyenne)
static void evaluateAll(const Act& cand, double* out) {
    for (int k = 0; k < NSTY; k++) {
        work.copyFrom(root);
        step(work, cand, opAs[k]);
        Mask pm = prevMineRoot, po = prevOppRoot[k];
        for (int h = 1; h < HORIZON; h++) {
            policy(work, 0, turnNo + h, pm, gA);
            policy(work, 1, turnNo + h, po, gB, STY[k]);
            step(work, gA, gB);
        }
        out[k] = max(-200.0, min(200.0, eval(work)));
    }
}

// ---------- Mutations du premier coup ----------
static int indexOf(const vector<int>& v, int x) {
    for (size_t i = 0; i < v.size(); i++) if (v[i] == x) return (int)i;
    return -1;
}

static void mutate(Act& a, const St& s) {
    int kind = rndInt(5);
    if (kind == 0) { // basculer un spawn
        int t = rndInt(T);
        if (s.own[t] == 0) {
            int idx = indexOf(a.st, t);
            if (idx >= 0) { a.st.erase(a.st.begin() + idx); a.sc.erase(a.sc.begin() + idx); }
            else { a.st.push_back(t); a.sc.push_back(tc[t][rndInt(3)]); }
        }
    } else if (kind == 1) { // rediriger un deplacement existant
        if (!a.mf.empty()) {
            int k = rndInt((int)a.mf.size());
            int f = a.mf[k];
            if (rnd() < 0.2) { a.mf.erase(a.mf.begin() + k); a.mt.erase(a.mt.begin() + k); a.mn.erase(a.mn.begin() + k); }
            else a.mt[k] = adj[f][rndInt((int)adj[f].size())];
        }
    } else if (kind == 2) { // ajouter un deplacement d'une unite pas encore deplacee
        int h = rndInt(N);
        if (s.u[0][h] > 0 && !adj[h].empty()) {
            int moved = 0;
            for (size_t k = 0; k < a.mf.size(); k++) if (a.mf[k] == h) moved += a.mn[k];
            if (moved < s.u[0][h]) addMove(a, h, adj[h][rndInt((int)adj[h].size())], 1);
        }
    } else if (kind == 3) { // attaque
        if (rnd() < 0.3) { a.at = -1; a.atg = -1; return; }
        int t = rndInt(T);
        if (s.own[t] != 0) return;
        const int* c = tc[t];
        if (s.u[0][c[0]] < 1 || s.u[0][c[1]] < 1 || s.u[0][c[2]] < 1) return;
        const vector<int>& nr = tnear[t];
        int g = nr[rndInt((int)nr.size())];
        if (s.u[1][g] <= 0) return;
        a.at = t; a.atg = g;
        int idx = indexOf(a.st, t);
        if (idx >= 0) { a.st.erase(a.st.begin() + idx); a.sc.erase(a.sc.begin() + idx); }
    } else { // regrouper
        if (a.mf.size() > 1) {
            int k = rndInt((int)a.mf.size());
            int j = rndInt((int)a.mf.size());
            if (a.mf[k] == a.mf[j]) a.mt[k] = a.mt[j];
        }
    }
}

// ---------- Sortie ----------
static string format(const Act& a) {
    string out;
    auto add = [&](const string& s) { if (!out.empty()) out += ";"; out += s; };
    if (a.at >= 0)
        add("ATTACK " + to_string(tc[a.at][0]) + " " + to_string(tc[a.at][1]) + " " + to_string(tc[a.at][2]) + " " + to_string(a.atg));
    for (size_t k = 0; k < a.st.size(); k++) {
        int t = a.st[k], c = a.sc[k];
        int o[2], m = 0;
        for (int x : tc[t]) if (x != c) o[m++] = x;
        add("SPAWN " + to_string(c) + " " + to_string(o[0]) + " " + to_string(o[1]));
    }
    for (size_t k = 0; k < a.mf.size(); k++)
        if (a.mn[k] > 0 && a.mf[k] != a.mt[k])
            add("MOVE " + to_string(a.mf[k]) + " " + to_string(a.mt[k]) + " " + to_string(a.mn[k]));
    return out.empty() ? "WAIT" : out;
}

static bool readLine(string& s) { return (bool)getline(cin, s); }

static void envD(const char* name, double& v) { const char* e = getenv(name); if (e) v = atof(e); }

int main() {
    ios::sync_with_stdio(false);
    envD("SB_BUDGET", BUDGET_MS);
    envD("SB_WSCORE", W_SCORE); envD("SB_WTRI", W_TRI); envD("SB_WNODE", W_NODE);
    envD("SB_WUE", W_UNIT_EARLY); envD("SB_WUL", W_UNIT_LATE);
    { double h = HORIZON; envD("SB_HORIZON", h); HORIZON = (int)h; }
    envD("SB_MARGIN", MARGIN); envD("SB_SLACK", MINSLACK);
    { double h = SYSTEMATIC; envD("SB_SYS", h); SYSTEMATIC = (int)h; }
    { double h = NSTY; envD("SB_NSTY", h); NSTY = max(1, min(NSTY_MAX, (int)h)); }
    { double h = UNIT_DECAY_TURN; envD("SB_DECAY", h); UNIT_DECAY_TURN = (int)h; }

    string line;
    readLine(line); N = atoi(line.c_str());
    for (int i = 0; i < N; i++) readLine(line);
    FILE* lf = getenv("SB_LOG") ? fopen(getenv("SB_LOG"), "a") : nullptr;
    bool dbg = lf != nullptr;
    while (true) {
        if (!readLine(line)) return 0;
        auto t0 = chrono::steady_clock::now();
        turnNo++;
        int s0, s1;
        sscanf(line.c_str(), "%d %d", &s0, &s1);
        root.sc[0] = s0; root.sc[1] = s1;
        memset(root.u, 0, sizeof(root.u));
        for (int i = 0; i < N; i++) {
            readLine(line);
            int id, a, b; sscanf(line.c_str(), "%d %d %d", &id, &a, &b);
            root.u[0][id] = a; root.u[1][id] = b;
        }
        readLine(line); int pc = atoi(line.c_str());
        for (int i = 0; i < N; i++) adj[i].clear();
        for (int i = 0; i < pc; i++) {
            readLine(line);
            int a, b; sscanf(line.c_str(), "%d %d", &a, &b);
            adj[a].push_back(b); adj[b].push_back(a);
        }
        readLine(line); T = atoi(line.c_str());
        for (int i = 0; i < T; i++) {
            readLine(line);
            int a, b, c, ow, m0, m1;
            sscanf(line.c_str(), "%d %d %d %d %d %d", &a, &b, &c, &ow, &m0, &m1);
            tc[i][0] = a; tc[i][1] = b; tc[i][2] = c;
            root.own[i] = (signed char)ow;
            root.cap[0][i] = m0 != 0; root.cap[1][i] = m1 != 0;
        }
        readLine(line); int lk = atoi(line.c_str());
        for (int i = 0; i < lk; i++) readLine(line);

        // distances et voisinage des triangles
        for (int s = 0; s < N; s++) {
            for (int j = 0; j < N; j++) D[s][j] = 999;
            int q[MAXN], qh = 0, qt = 0;
            D[s][s] = 0; q[qt++] = s;
            while (qh < qt) {
                int x = q[qh++];
                for (int y : adj[x]) if (D[s][y] == 999) { D[s][y] = D[s][x] + 1; q[qt++] = y; }
            }
        }
        for (int t = 0; t < T; t++) {
            vector<int> v;
            for (int k = 0; k < 3; k++) { int c = tc[t][k]; v.push_back(c); for (int y : adj[c]) v.push_back(y); }
            sort(v.begin(), v.end()); v.erase(unique(v.begin(), v.end()), v.end());
            tnear[t] = v;
        }

        // coup de depart : politique v9 ; l'adversaire est simule avec plusieurs styles
        Mask pm;
        pm.reset();
        for (int k = 0; k < NSTY; k++) { prevOppRoot[k].reset(); policy(root, 1, turnNo, prevOppRoot[k], opAs[k], STY[k]); }
        policy(root, 0, turnNo, pm, myA);
        prevMineRoot = pm;
        Act best; best.copyFrom(myA);
        double bestV[NSTY_MAX], v[NSTY_MAX];
        evaluateAll(best, bestV);
        Act cand;
        double budget = turnNo == 1 ? FIRST_BUDGET_MS : BUDGET_MS;
        int iters = 0;
        if (SYSTEMATIC) {
            // passe systematique : bascule de chaque SPAWN et chaque ATTAQUE possible, on garde la meilleure variante
            Act bestVar; double bestVarV[NSTY_MAX]; bool found = false; double bestGain = MARGIN;
            auto tryVariant = [&](const Act& var) {
                evaluateAll(var, v);
                double gain = 0, worst = 1e18;
                for (int k = 0; k < NSTY; k++) { gain += v[k] - bestV[k]; worst = min(worst, v[k] - bestV[k]); }
                gain /= NSTY;
                if (gain > bestGain && worst >= -MINSLACK) { bestGain = gain; bestVar.copyFrom(var); for (int k = 0; k < NSTY; k++) bestVarV[k] = v[k]; found = true; }
            };
            for (int t = 0; t < T; t++) {
                if (root.own[t] != 0) continue;
                cand.copyFrom(best);
                int idx = indexOf(cand.st, t);
                if (idx >= 0) { cand.st.erase(cand.st.begin() + idx); cand.sc.erase(cand.sc.begin() + idx); }
                else {
                    int spot = tc[t][0], bs = -1;
                    for (int k = 0; k < 3; k++) {
                        int c = tc[t][k], sc2 = root.u[1][c] * 2;
                        for (int n : adj[c]) sc2 += root.u[1][n];
                        if (sc2 > bs) { bs = sc2; spot = c; }
                    }
                    cand.st.push_back(t); cand.sc.push_back(spot);
                }
                tryVariant(cand);
                if (root.u[0][tc[t][0]] >= 1 && root.u[0][tc[t][1]] >= 1 && root.u[0][tc[t][2]] >= 1) {
                    for (int g : tnear[t]) {
                        if (root.u[1][g] < 1) continue;
                        cand.copyFrom(best);
                        cand.at = t; cand.atg = g;
                        int j = indexOf(cand.st, t);
                        if (j >= 0) { cand.st.erase(cand.st.begin() + j); cand.sc.erase(cand.sc.begin() + j); }
                        tryVariant(cand);
                    }
                }
            }
            if (found) { best.copyFrom(bestVar); for (int k = 0; k < NSTY; k++) bestV[k] = bestVarV[k]; }
        }
        while (chrono::duration<double, milli>(chrono::steady_clock::now() - t0).count() < budget) {
            cand.copyFrom(best);
            int m = 1 + rndInt(2);
            rs = (uint32_t)(iters * 747796405u + 2891336453u) | 1;
            for (int k = 0; k < m; k++) mutate(cand, root);
            evaluateAll(cand, v);
            double gain = 0, worst = 1e18;
            for (int k = 0; k < NSTY; k++) { gain += v[k] - bestV[k]; worst = min(worst, v[k] - bestV[k]); }
            gain /= NSTY;
            if (gain > MARGIN && worst >= -MINSLACK) { for (int k = 0; k < NSTY; k++) bestV[k] = v[k]; best.copyFrom(cand); }
            iters++;
        }
        string out = format(best);
        if (dbg) {
            int mt = 0, ot = 0, mu = 0, ou = 0;
            for (int t = 0; t < T; t++) { if (root.own[t] == 0) mt++; else if (root.own[t] == 1) ot++; }
            for (int h = 0; h < N; h++) { mu += root.u[0][h]; ou += root.u[1][h]; }
            fprintf(lf, "t%d ms=%.1f it=%d v=%.1f tri=%d/%d u=%d/%d cmd=%s\n", turnNo, chrono::duration<double, milli>(chrono::steady_clock::now() - t0).count(), iters, bestV[0], mt, ot, mu, ou, out.c_str());
            fflush(lf);
        }
        cout << out << endl;
    }
}
