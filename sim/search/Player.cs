using System;
using System.Collections.Generic;
using System.Diagnostics;

// Bot TryAngle Catch : simulateur fidele a l'arbitre + recherche locale par deroules.
// Moi = joueur 0, adversaire = joueur 1 dans toute la simulation.
class Player
{
    // ---------- Reglages ----------
    const int BUDGET_MS = 34;        // temps de recherche par tour (limite 50 ms)
    const int FIRST_BUDGET_MS = 800; // premier tour (limite 1000 ms)
    const int HORIZON = 5;           // tours simules par evaluation
    const double SPAWN_P = 0.85;     // proba de spawn par triangle dans les deroules
    const double W_SCORE = 10, W_TRI = 3, W_UNIT = 2, W_NODE = 0.5;

    // ---------- Graphe ----------
    static int N, T;
    static int[][] adj, tc, tnear;
    static int[,] D;

    sealed class St
    {
        public int[][] u = { new int[50], new int[50] };
        public sbyte[] own = new sbyte[256];
        public bool[][] cap = { new bool[256], new bool[256] };
        public int[] sc = new int[2];

        public void CopyFrom(St o)
        {
            Array.Copy(o.u[0], u[0], N); Array.Copy(o.u[1], u[1], N);
            Array.Copy(o.own, own, T);
            Array.Copy(o.cap[0], cap[0], T); Array.Copy(o.cap[1], cap[1], T);
            sc[0] = o.sc[0]; sc[1] = o.sc[1];
        }
    }

    sealed class Act
    {
        public List<int> mf = new List<int>(), mt = new List<int>(), mn = new List<int>();
        public List<int> st = new List<int>(), sc = new List<int>();
        public int at = -1, atg = -1;

        public void Clear() { mf.Clear(); mt.Clear(); mn.Clear(); st.Clear(); sc.Clear(); at = -1; atg = -1; }

        public void CopyFrom(Act o)
        {
            Clear();
            mf.AddRange(o.mf); mt.AddRange(o.mt); mn.AddRange(o.mn);
            st.AddRange(o.st); sc.AddRange(o.sc);
            at = o.at; atg = o.atg;
        }
    }

    // ---------- Aleatoire ----------
    static uint rs = 2463534242;
    static uint NextU() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
    static double Rnd() { return (NextU() & 0xFFFFFF) / 16777216.0; }
    static int RndInt(int n) { return (int)(NextU() % (uint)n); }

    // ---------- Simulation ----------
    static int[][] rem = { new int[50], new int[50] };
    static sbyte[] init = new sbyte[256];
    static int[] nodeOwner = new int[50];

    static void ComputeOwners(St s)
    {
        for (int h = 0; h < N; h++)
        {
            int[] a = adj[h];
            int r = -1;
            if (a.Length > 0)
            {
                bool all0 = true, all1 = true;
                for (int k = 0; k < a.Length; k++)
                {
                    int n = a[k];
                    if (!(s.u[0][n] > s.u[1][n])) all0 = false;
                    if (!(s.u[1][n] > s.u[0][n])) all1 = false;
                }
                if (all0) r = 0; else if (all1) r = 1;
            }
            if (r < 0) { if (s.u[0][h] > s.u[1][h]) r = 0; else if (s.u[1][h] > s.u[0][h]) r = 1; }
            nodeOwner[h] = r;
        }
    }

    static void Step(St s, Act a0, Act a1)
    {
        Act[] acts = { a0, a1 };
        for (int i = 0; i < N; i++) { rem[0][i] = s.u[0][i]; rem[1][i] = s.u[1][i]; }
        for (int t = 0; t < T; t++) init[t] = s.own[t];

        // 1. attaques
        for (int p = 0; p < 2; p++)
        {
            Act a = acts[p];
            if (a.at < 0) continue;
            int t = a.at;
            int[] c = tc[t];
            if (s.own[t] == p && init[t] == p && rem[p][c[0]] >= 1 && rem[p][c[1]] >= 1 && rem[p][c[2]] >= 1)
            {
                for (int k = 0; k < 3; k++) { s.u[p][c[k]]--; rem[p][c[k]]--; }
                s.own[t] = -1; s.cap[p][t] = false;
                int q = 1 - p;
                s.u[q][a.atg] = 0; rem[q][a.atg] = 0;
            }
        }
        // 2. deplacements
        for (int p = 0; p < 2; p++)
        {
            Act a = acts[p];
            for (int k = 0; k < a.mf.Count; k++)
            {
                int f = a.mf[k], to = a.mt[k];
                int m = Math.Min(a.mn[k], rem[p][f]);
                if (m <= 0 || f == to) continue;
                s.u[p][f] -= m; rem[p][f] -= m; s.u[p][to] += m;
            }
        }
        // 3. spawns
        for (int p = 0; p < 2; p++)
        {
            Act a = acts[p];
            for (int k = 0; k < a.st.Count; k++)
            {
                int t = a.st[k];
                if (s.own[t] == p && init[t] == p)
                {
                    s.own[t] = -1; s.cap[p][t] = false;
                    s.u[p][a.sc[k]]++;
                }
            }
        }
        // 4. fin de tour : encerclement, captures (meme boucle que l'arbitre)
        bool first = true;
        while (true)
        {
            for (int t = 0; t < T; t++)
            {
                int[] c = tc[t];
                for (int i = 0; i < 2; i++)
                {
                    if (s.own[t] >= 0) s.cap[i][t] = s.own[t] != i;
                    else if (s.u[i][c[0]] == 0 && s.u[i][c[1]] == 0 && s.u[i][c[2]] == 0) s.cap[i][t] = true;
                }
            }
            if (first)
            {
                first = false;
                bool killed = false;
                // avantage calcule avant les morts, pour les deux camps
                bool[] kill0 = new bool[N], kill1 = new bool[N];
                for (int h = 0; h < N; h++)
                {
                    int[] a = adj[h];
                    if (a.Length == 0) continue;
                    if (s.u[0][h] > 0)
                    {
                        bool all = true;
                        for (int k = 0; k < a.Length; k++) if (!(s.u[1][a[k]] > s.u[0][a[k]])) { all = false; break; }
                        if (all) kill0[h] = true;
                    }
                    if (s.u[1][h] > 0)
                    {
                        bool all = true;
                        for (int k = 0; k < a.Length; k++) if (!(s.u[0][a[k]] > s.u[1][a[k]])) { all = false; break; }
                        if (all) kill1[h] = true;
                    }
                }
                for (int h = 0; h < N; h++)
                {
                    if (kill0[h]) { s.u[0][h] = 0; killed = true; }
                    if (kill1[h]) { s.u[1][h] = 0; killed = true; }
                }
                if (killed) continue;
            }
            ComputeOwners(s);
            bool changed = false;
            for (int t = 0; t < T; t++)
            {
                int[] c = tc[t];
                sbyte old = s.own[t];
                if (s.cap[0][t] && nodeOwner[c[0]] == 0 && nodeOwner[c[1]] == 0 && nodeOwner[c[2]] == 0) s.own[t] = 0;
                if (s.cap[1][t] && nodeOwner[c[0]] == 1 && nodeOwner[c[1]] == 1 && nodeOwner[c[2]] == 1) s.own[t] = 1;
                if (s.own[t] != old) changed = true;
            }
            if (!changed) break;
        }
        for (int t = 0; t < T; t++) if (s.own[t] >= 0) s.sc[s.own[t]]++;
    }

    // ---------- Politique gloutonne (deroules et coup de l'adversaire) ----------
    static int[] free = new int[50];
    static int[] dmin = new int[50];
    static bool[] claimed = new bool[50];
    static int[] unitNodes = new int[50];
    static double[] tscore = new double[256];
    static int[] tidx = new int[256];

    static void AddMove(Act a, int f, int to, int n)
    {
        for (int k = 0; k < a.mf.Count; k++)
            if (a.mf[k] == f && a.mt[k] == to) { a.mn[k] += n; return; }
        a.mf.Add(f); a.mt.Add(to); a.mn.Add(n);
    }

    static int StepToward(int h, int c)
    {
        int best = -1, bd = int.MaxValue;
        int[] a = adj[h];
        for (int k = 0; k < a.Length; k++)
            if (D[a[k], c] < bd) { bd = D[a[k], c]; best = a[k]; }
        return best;
    }

    static void Greedy(St s, int p, Act act, double spawnP)
    {
        act.Clear();
        int q = 1 - p;
        int[] me = s.u[p], en = s.u[q];
        Array.Copy(me, free, N);

        // 1. spawns
        for (int t = 0; t < T; t++)
        {
            if (s.own[t] != p) continue;
            if (Rnd() >= spawnP) continue;
            int[] c = tc[t];
            int bc = c[0]; double bv = -1;
            for (int k = 0; k < 3; k++)
            {
                double v = en[c[k]] * 2 + Rnd();
                foreach (int n in adj[c[k]]) v += en[n];
                if (v > bv) { bv = v; bc = c[k]; }
            }
            act.st.Add(t); act.sc.Add(bc);
        }

        // 2. vider les triangles bloques (neutres, pas recapturables, nos unites dessus)
        for (int t = 0; t < T; t++)
        {
            if (s.own[t] != -1 || s.cap[p][t]) continue;
            int[] c = tc[t];
            for (int k = 0; k < 3; k++)
            {
                int h = c[k];
                if (free[h] <= 0) continue;
                int best = -1; double bv = 1e9;
                foreach (int n in adj[h])
                {
                    if (n == c[0] || n == c[1] || n == c[2]) continue;
                    double v = en[n] * 3 - me[n] + Rnd();
                    if (v < bv) { bv = v; best = n; }
                }
                if (best < 0) continue;
                AddMove(act, h, best, free[h]);
                free[h] = 0;
            }
        }

        // 3. choisir des triangles cibles
        int nu = 0;
        for (int h = 0; h < N; h++) if (free[h] > 0) unitNodes[nu++] = h;
        if (nu == 0) return;
        for (int c = 0; c < N; c++)
        {
            int m = 999;
            for (int k = 0; k < nu; k++) { int d = D[unitNodes[k], c]; if (d < m) m = d; }
            dmin[c] = m;
        }
        int nc = 0;
        for (int t = 0; t < T; t++)
        {
            if (s.own[t] == p || !s.cap[p][t]) continue;
            int[] c = tc[t];
            double sc = 0; bool ok = true;
            for (int k = 0; k < 3; k++)
            {
                int h = c[k];
                int need = Math.Max(0, en[h] + 1 - me[h]);
                if (need > 0) { if (dmin[h] >= 999) { ok = false; break; } sc += need * 1.5 + dmin[h]; }
            }
            if (!ok) continue;
            if (s.own[t] == q) sc -= 2;
            tscore[t] = sc + Rnd() * 0.5;
            tidx[nc++] = t;
        }
        // tri par insertion (nc petit)
        for (int i = 1; i < nc; i++)
        {
            int x = tidx[i]; double v = tscore[x]; int j = i - 1;
            while (j >= 0 && tscore[tidx[j]] > v) { tidx[j + 1] = tidx[j]; j--; }
            tidx[j + 1] = x;
        }
        Array.Clear(claimed, 0, N);
        int freeTotal = 0;
        for (int h = 0; h < N; h++) freeTotal += free[h];
        for (int i = 0; i < nc && freeTotal > 0; i++)
        {
            int[] c = tc[tidx[i]];
            for (int k = 0; k < 3 && freeTotal > 0; k++)
            {
                int h = c[k];
                if (claimed[h]) continue;
                claimed[h] = true;
                int need = en[h] + 1;
                int hold = Math.Min(free[h], need);
                free[h] -= hold; freeTotal -= hold; need -= hold;
                while (need > 0 && freeTotal > 0)
                {
                    int bn = -1, bd = 999;
                    for (int j = 0; j < N; j++)
                        if (free[j] > 0 && D[j, h] < bd) { bd = D[j, h]; bn = j; }
                    if (bn < 0) break;
                    int nx = StepToward(bn, h);
                    free[bn]--; freeTotal--; need--;
                    if (nx >= 0) AddMove(act, bn, nx, 1);
                }
            }
        }
    }

    // ---------- Evaluation ----------
    static double Eval(St s)
    {
        int t0 = 0, t1 = 0, u0 = 0, u1 = 0, n0 = 0, n1 = 0;
        for (int t = 0; t < T; t++) { if (s.own[t] == 0) t0++; else if (s.own[t] == 1) t1++; }
        for (int h = 0; h < N; h++) { u0 += s.u[0][h]; u1 += s.u[1][h]; }
        if (t1 * 5 >= T * 4) return -1e9;
        if (t0 * 5 >= T * 4) return 1e9;
        if (u0 == 0 && t0 == 0) return -1e9;
        if (u1 == 0 && t1 == 0) return 1e9;
        ComputeOwners(s);
        for (int h = 0; h < N; h++) { if (nodeOwner[h] == 0) n0++; else if (nodeOwner[h] == 1) n1++; }
        return W_SCORE * (s.sc[0] - s.sc[1]) + W_TRI * (t0 - t1) + W_UNIT * (u0 - u1) + W_NODE * (n0 - n1);
    }

    static St root = new St(), work = new St();
    static Act myA = new Act(), opA = new Act(), gA = new Act(), gB = new Act();
    static uint baseSeed = 1;

    static double Evaluate(Act cand, Act opFirst)
    {
        work.CopyFrom(root);
        rs = baseSeed;
        Step(work, cand, opFirst);
        for (int h = 1; h < HORIZON; h++)
        {
            Greedy(work, 0, gA, SPAWN_P);
            Greedy(work, 1, gB, SPAWN_P);
            Step(work, gA, gB);
        }
        return Eval(work);
    }

    // ---------- Mutations du premier coup ----------
    static void Mutate(Act a, St s)
    {
        int kind = RndInt(5);
        if (kind == 0)
        { // basculer un spawn
            int t = RndInt(T);
            if (s.own[t] == 0)
            {
                int idx = a.st.IndexOf(t);
                if (idx >= 0) { a.st.RemoveAt(idx); a.sc.RemoveAt(idx); }
                else { a.st.Add(t); a.sc.Add(tc[t][RndInt(3)]); }
            }
        }
        else if (kind == 1)
        { // rediriger un deplacement existant
            if (a.mf.Count > 0)
            {
                int k = RndInt(a.mf.Count);
                int f = a.mf[k];
                if (Rnd() < 0.2) { a.mf.RemoveAt(k); a.mt.RemoveAt(k); a.mn.RemoveAt(k); }
                else a.mt[k] = adj[f][RndInt(adj[f].Length)];
            }
        }
        else if (kind == 2)
        { // ajouter un deplacement d'une unite pas encore deplacee
            int h = RndInt(N);
            if (s.u[0][h] > 0 && adj[h].Length > 0)
            {
                int moved = 0;
                for (int k = 0; k < a.mf.Count; k++) if (a.mf[k] == h) moved += a.mn[k];
                if (moved < s.u[0][h]) AddMove(a, h, adj[h][RndInt(adj[h].Length)], 1);
            }
        }
        else if (kind == 3)
        { // attaque
            if (Rnd() < 0.3) { a.at = -1; a.atg = -1; return; }
            int t = RndInt(T);
            if (s.own[t] != 0) return;
            int[] c = tc[t];
            if (s.u[0][c[0]] < 1 || s.u[0][c[1]] < 1 || s.u[0][c[2]] < 1) return;
            int[] near = tnear[t];
            int g = near[RndInt(near.Length)];
            if (s.u[1][g] <= 0) return;
            a.at = t; a.atg = g;
            int idx = a.st.IndexOf(t);
            if (idx >= 0) { a.st.RemoveAt(idx); a.sc.RemoveAt(idx); }
        }
        else
        { // regrouper : deplacer une unite vers un voisin au hasard
            if (a.mf.Count > 1)
            {
                int k = RndInt(a.mf.Count);
                int j = RndInt(a.mf.Count);
                if (a.mf[k] == a.mf[j]) a.mt[k] = a.mt[j];
            }
        }
    }

    // ---------- Sortie ----------
    static string Format(Act a)
    {
        var parts = new List<string>();
        if (a.at >= 0)
            parts.Add("ATTACK " + tc[a.at][0] + " " + tc[a.at][1] + " " + tc[a.at][2] + " " + a.atg);
        for (int k = 0; k < a.st.Count; k++)
        {
            int t = a.st[k], c = a.sc[k];
            var o = new List<int>();
            foreach (int x in tc[t]) if (x != c) o.Add(x);
            parts.Add("SPAWN " + c + " " + o[0] + " " + o[1]);
        }
        for (int k = 0; k < a.mf.Count; k++)
            if (a.mn[k] > 0 && a.mf[k] != a.mt[k]) parts.Add("MOVE " + a.mf[k] + " " + a.mt[k] + " " + a.mn[k]);
        return parts.Count == 0 ? "WAIT" : string.Join(";", parts);
    }

    static void Main()
    {
        int n0 = int.Parse(Console.ReadLine());
        N = n0;
        for (int i = 0; i < n0; i++) Console.ReadLine();
        int turn = 0;
        var sw = new Stopwatch();
        while (true)
        {
            string line = Console.ReadLine();
            if (line == null) return;
            sw.Restart();
            turn++;
            string[] sc = line.Split(' ');
            root.sc[0] = int.Parse(sc[0]); root.sc[1] = int.Parse(sc[1]);
            for (int i = 0; i < N; i++)
            {
                string[] p = Console.ReadLine().Split(' ');
                int id = int.Parse(p[0]);
                root.u[0][id] = int.Parse(p[1]); root.u[1][id] = int.Parse(p[2]);
            }
            int pc = int.Parse(Console.ReadLine());
            var lists = new List<int>[N];
            for (int i = 0; i < N; i++) lists[i] = new List<int>();
            for (int i = 0; i < pc; i++)
            {
                string[] p = Console.ReadLine().Split(' ');
                int a = int.Parse(p[0]), b = int.Parse(p[1]);
                lists[a].Add(b); lists[b].Add(a);
            }
            adj = new int[N][];
            for (int i = 0; i < N; i++) adj[i] = lists[i].ToArray();
            int tn = int.Parse(Console.ReadLine());
            T = tn;
            tc = new int[T][];
            var capIn0 = new bool[T]; var capIn1 = new bool[T];
            for (int i = 0; i < T; i++)
            {
                string[] p = Console.ReadLine().Split(' ');
                tc[i] = new[] { int.Parse(p[0]), int.Parse(p[1]), int.Parse(p[2]) };
                int ow = int.Parse(p[3]);
                root.own[i] = (sbyte)ow;
                root.cap[0][i] = p[4] != "0"; root.cap[1][i] = p[5] != "0";
            }
            int lk = int.Parse(Console.ReadLine());
            for (int i = 0; i < lk; i++) Console.ReadLine();

            // distances et voisinage des triangles
            D = new int[N, N];
            for (int s = 0; s < N; s++)
            {
                for (int j = 0; j < N; j++) D[s, j] = 999;
                var q = new Queue<int>(); D[s, s] = 0; q.Enqueue(s);
                while (q.Count > 0)
                {
                    int x = q.Dequeue();
                    foreach (int y in adj[x]) if (D[s, y] == 999) { D[s, y] = D[s, x] + 1; q.Enqueue(y); }
                }
            }
            tnear = new int[T][];
            for (int t = 0; t < T; t++)
            {
                var set = new SortedSet<int>();
                foreach (int c in tc[t]) { set.Add(c); foreach (int y in adj[c]) set.Add(y); }
                var arr = new int[set.Count]; set.CopyTo(arr); tnear[t] = arr;
            }

            // coup de depart : glouton
            baseSeed = (uint)(turn * 2654435761u + 12345);
            rs = baseSeed;
            Greedy(root, 1, opA, SPAWN_P);
            Greedy(root, 0, myA, 1.0);
            Act best = new Act(); best.CopyFrom(myA);
            double bestV = Evaluate(best, opA);
            Act cand = new Act();
            int budget = turn == 1 ? FIRST_BUDGET_MS : BUDGET_MS;
            int iters = 0;
            while (sw.ElapsedMilliseconds < budget)
            {
                cand.CopyFrom(best);
                int m = 1 + RndInt(2);
                rs = (uint)(iters * 747796405u + 2891336453u) | 1;
                for (int k = 0; k < m; k++) Mutate(cand, root);
                double v = Evaluate(cand, opA);
                if (v >= bestV) { bestV = v; best.CopyFrom(cand); }
                iters++;
            }
            {
                int mt = 0, ot = 0, mu = 0, ou = 0;
                for (int t = 0; t < T; t++) { if (root.own[t] == 0) mt++; else if (root.own[t] == 1) ot++; }
                for (int h = 0; h < N; h++) { mu += root.u[0][h]; ou += root.u[1][h]; }
                string msg = "t" + turn + " it=" + iters + " v=" + bestV.ToString("F1") + " tri=" + mt + "/" + ot + " u=" + mu + "/" + ou + " T=" + T + " cmd=" + Format(best);
                Console.Error.WriteLine(msg);
                string lf = Environment.GetEnvironmentVariable("SB_LOG");
                if (lf != null) System.IO.File.AppendAllText(lf, msg + Environment.NewLine);
            }
            Console.WriteLine(Format(best));
            Console.Out.Flush();
        }
    }
}
