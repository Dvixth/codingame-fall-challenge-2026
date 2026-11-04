"""Joue des parties locales entre deux bots avec l'arbitre officiel (dossier referee/).

Usage : python sim/arena.py botA.py botB.py [-n 40] [-j 6] [--league 2] [--seed 1]
Chaque graine est jouee deux fois (A en siege 0 puis en siege 1) pour annuler l'avantage du siege.
Un bot est soit un fichier .py, soit une commande complete entre guillemets.
"""
import argparse
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REF = os.path.join(ROOT, "referee")
JAVA = os.path.join(os.environ.get("JAVA_HOME", r"C:\Program Files\Eclipse Adoptium\jdk-17.0.21.9-hotspot"),
                    "bin", "java")


def cmd_of(bot):
    if bot.endswith(".py"):
        return f'"{sys.executable}" "{os.path.abspath(bot)}"'
    return bot


def classpath():
    with open(os.path.join(REF, "cp.txt")) as f:
        deps = f.read().strip()
    return os.pathsep.join([os.path.join(REF, "target", "classes"),
                            os.path.join(REF, "target", "test-classes"), deps])


def play(league, seed, c0, c1, cp):
    out = subprocess.run([JAVA, "--add-opens", "java.base/java.lang=ALL-UNNAMED", "-cp", cp,
                          "LocalRunner", str(league), str(seed), c0, c1],
                         capture_output=True, text=True, cwd=REF, timeout=600)
    for line in out.stdout.splitlines():
        if line.startswith("RESULT"):
            _, _, s0, s1, frames = line.split()
            if s0 == "null":
                return None
            return int(s0), int(s1), int(frames)
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("a")
    ap.add_argument("b")
    ap.add_argument("-n", type=int, default=20, help="nombre de graines (2 parties par graine)")
    ap.add_argument("-j", type=int, default=6, help="parties en parallele")
    ap.add_argument("--league", type=int, default=2)
    ap.add_argument("--seed", type=int, default=1, help="premiere graine")
    args = ap.parse_args()
    ca, cb, cp = cmd_of(args.a), cmd_of(args.b), classpath()

    jobs = []
    for s in range(args.seed, args.seed + args.n):
        jobs.append((s, 0, ca, cb))   # A en siege 0
        jobs.append((s, 1, cb, ca))   # A en siege 1

    def run(job):
        s, seat_a, c0, c1 = job
        r = play(args.league, s, c0, c1, cp)
        if r is None:
            return s, seat_a, None
        s0, s1, frames = r
        me, them = (s0, s1) if seat_a == 0 else (s1, s0)
        return s, seat_a, (me, them, frames)

    wins = losses = draws = fails = 0
    margin = 0
    with ThreadPoolExecutor(args.j) as ex:
        for s, seat_a, r in ex.map(run, jobs):
            if r is None:
                fails += 1
                print(f"seed {s} seat {seat_a}: ECHEC", flush=True)
                continue
            me, them, frames = r
            if me > them:
                wins += 1
            elif me < them:
                losses += 1
            else:
                draws += 1
            margin += me - them
            print(f"seed {s} seat {seat_a}: A={me} B={them} frames={frames}", flush=True)
    played = wins + losses + draws
    rate = 100.0 * (wins + 0.5 * draws) / played if played else 0.0
    print(f"--- A={args.a} vs B={args.b} : {wins}V {losses}D {draws}N "
          f"({rate:.0f}% pour A), echecs={fails}, marge moyenne={margin / max(played, 1):.1f}")


if __name__ == "__main__":
    main()
