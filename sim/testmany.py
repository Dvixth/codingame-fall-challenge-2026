"""Lance N parties de test CodinGame (serveur reel) contre un adversaire et compte les victoires.

Usage : python sim/testmany.py FICHIER LANGAGE ADVERSAIRE [-n 20] [--save DOSSIER]
ADVERSAIRE : boss | default | me | agent_id (joueur de la ligue ou des ligues inferieures).
Limite CodinGame : 10 parties de test par minute -> on respecte ce rythme.
"""
import argparse
import json
import os
import re
import sys
import time
import urllib.error
import urllib.request

API = "https://www.codingame.com/api/v1"
CH = f"{API}/challenges/fall-challenge-2026"


def call(token, url, body=None):
    req = urllib.request.Request(url, data=None if body is None else json.dumps(body).encode("utf-8"),
                                 headers={"Authorization": f"Bearer {token}", "Content-Type": "application/json"})
    try:
        with urllib.request.urlopen(req, timeout=120) as r:
            return json.loads(r.read().decode("utf-8"))
    except urllib.error.HTTPError as e:
        return {"error": e.code, "detail": e.read().decode("utf-8", "replace")[:300]}


def one_game(token, code, lang, opp, seed=None):
    body = {"language": lang, "code": code, "opponents": [opp]}
    if seed:
        body["game_options"] = f"seed={seed}"
    r = call(token, f"{CH}/test-games?wait=30", body)
    while "error" not in r and not r.get("log") and r.get("status") != "failed":
        r = call(token, f"{API}/test-games/{r['test_game_id']}?wait=30&format=json")
    return r


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("file")
    ap.add_argument("lang")
    ap.add_argument("opp")
    ap.add_argument("-n", type=int, default=20)
    ap.add_argument("--save", default="")
    a = ap.parse_args()
    token = open(os.path.expanduser("~/.config/codingame/token")).read().strip()
    code = open(a.file, encoding="utf-8").read()
    wins = losses = other = 0
    for i in range(a.n):
        t0 = time.time()
        r = one_game(token, code, a.lang, a.opp)
        if "error" in r:
            print("erreur", r, flush=True)
            time.sleep(30)
            continue
        log = r["log"] if isinstance(r.get("log"), str) else json.dumps(r.get("log"))
        m = re.search(r"scores:\s*0=(-?\d+)\s+1=(-?\d+)", log)
        w = re.search(r"winner first\):\s*(\d)", log)
        if a.save:
            os.makedirs(a.save, exist_ok=True)
            open(os.path.join(a.save, f"{a.opp}-{i}.log"), "w", encoding="utf-8").write(log)
        if m and w:
            win = w.group(1) == "0"
            wins += win
            losses += not win
            print(f"{i}: {m.group(1)}-{m.group(2)} {'V' if win else 'D'}", flush=True)
        else:
            other += 1
            print(f"{i}: resultat illisible", flush=True)
        time.sleep(max(0, 6.5 - (time.time() - t0)))   # <= 10 parties/minute
    print(f"=== {a.file} vs {a.opp}: {wins}V {losses}D ({other} illisibles)")


if __name__ == "__main__":
    main()
