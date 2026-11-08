# Spec - Bot Fall Challenge 2026 (TryAngle Catch)

## 1. Requirements

- R1. Passer la ligue Bronze : finir classe au-dessus du boss (BOSS 1).
- R2. Repondre en moins de 50 ms par tour (1000 ms au premier tour), sinon defaite immediate.
- R3. N'utiliser que les commandes de la ligue : `MOVE from to n` et `SPAWN a b c`, separees par `;`.
- R4. Ne jamais rester sans unites ni triangles (defaite immediate).
- R5. Code lisible et modifiable par Smail (Python, une section par etape du tour).

## 2. Regles qui comptent (verifiees dans le code de l'arbitre)

- Maison possedee : plus d'unites que l'adversaire dessus, OU toutes ses voisines sont a nous (meme avec 0 unite dessus).
- Unite encerclee (toutes les voisines a l'adversaire) : elle meurt.
- Triangle capture : ses 3 coins sont a nous ET on a le droit de le capturer (`meCanCapture`).
- Points : +1 par triangle possede a la fin de chaque tour. 200 tours max.
- SPAWN : gratuit, +1 unite sur le coin choisi, MAIS le triangle redevient neutre.
  Pour le reprendre, il faut que nos unites quittent ses 3 coins (au moins un tour), puis y revenir.
  => Un SPAWN coute environ 2-3 tours de points sur ce triangle.
- Victoire immediate si on possede 80 % des triangles.

## 3. Design (ordre des etapes dans un tour)

1. Lire l'etat, calculer qui possede chaque maison (meme regle que l'arbitre).
2. SPAWN avec chaque triangle possede, tant que `turn <= SPAWN_UNTIL`.
3. Apres `SPAWN_UNTIL` : garder des unites sur nos triangles pour les defendre.
4. Reperer les triangles "bloques" (neutres, nos unites dessus, pas recapturables) et les vider.
5. Choisir des triangles cibles (score = unites manquantes + 2 x distance, bonus si triangle adverse,
   bonus si deja vise au tour precedent pour eviter les allers-retours).
   Environ 1 cible par groupe de 3 unites libres.
6. Reserver les unites deja sur les coins des cibles, envoyer les unites libres combler les manques.
7. Les unites restantes avancent vers l'ennemi le plus proche.

## 4. Questions ouvertes (a trancher ensemble)

- Q1. Jusqu'a quel tour on spawne ? -> Decision (mix) : tour 120.
- Q2. -> Decision (mix) : tous les triangles spawnent tant qu'on a moins de 8 unites, ensuite la moitie (les plus menaces) ; les autres sont gardes pour les points.
- Q3. -> Decision (mix) : on place des gardes sur les triangles gardes, le reste attaque.

## 5. Tasks

- [x] T1. Installer le skill, connecter le compte, recuperer l'enonce et le format d'entree.
- [x] T2. Script `test.ps1` pour lancer une partie de test et garder le log.
- [x] T3. V1 du bot (gagne parfois contre le boss).
- [x] T4. Corriger les allers-retours et les triangles bloques apres SPAWN (v2).
- [x] T5. Tester la v2 contre le boss (5 parties), lire les logs des defaites.
- [x] T6. Repondre aux questions Q1-Q3 et ajuster.
- [x] T7. Soumettre dans l'arene quand le bot bat le boss regulierement.
- [ ] T8. Suivre le classement ; apres promotion, relire l'enonce (nouvelles commandes : ATTACK, puis ADD_PATH / REMOVE_PATH).

## 6. Journal des tests

- v3 (mix) contre le boss : 5 victoires sur 5 (148-(-1), 944-32, 732-(-1), 125-(-1), 231-(-1)).
- Soumission v3 : 6e sur 72 en Bronze, devant le boss (score 21.51 contre 19.41). Promu en Argent le 2026-11-03 a 21h45 UTC.

## 7. Ligue Argent (nouvelles regles)

- Nouvelle commande : `ATTACK house1 house2 house3 target` tue toutes les unites adverses sur la maison `target`, qui doit etre voisine d'un coin du triangle utilise.
- Cout : 1 unite sur chacun des 3 coins du triangle (il faut qu'elles y soient depuis tout le tour), et le triangle redevient neutre comme pour un SPAWN.
- Ordre du tour : attaques, deplacements, spawns, encerclements, captures.
- Le format d'entree ne change pas. Le bot v3 ne fait pas d'ATTACK, il joue donc comme avant.
- A venir en Or : ADD_PATH / REMOVE_PATH.
- [x] T9. ATTACK ajoute au bot (v4) selon les regles ci-dessous. Fonctionne sans erreur, mais n'ameliore pas le classement par rapport a la v3 (voir journal).

### Regles ATTACK (decision de Smail : melange, uniquement avec une troupe derriere)

- Troupe derriere = au moins BACKUP_MIN (2) unites libres sur les maisons voisines de la cible (hors coins du triangle qui paie), qui vont occuper la maison dans le meme tour, juste apres l'attaque.
- Attaque offensive : cible = coin d'un triangle qu'on veut prendre, tenu par l'ennemi, avec au moins ATTACK_MIN_KILL (3) unites ennemies (cout de 3 unites). Troupe derriere obligatoire.
- Defense : declenchee seulement si on nous conteste un triangle (une unite ennemie au moins sur un coin, avec op >= nos unites, et au moins DEFEND_MIN_KILL (2) unites). On riposte avec de preference un autre triangle que celui menace. Troupe derriere obligatoire.
- Une seule attaque par tour (MAX_ATTACKS = 1). Jamais avec un triangle utilise pour un SPAWN ce tour-ci.
- Les 4 reglages sont des constantes en haut de bot.py.


## 8. Journal Argent (2026-11-03)

- La ligue Argent n'a pas de boss (la ligue Or ouvre le 2026-11-05 a 09:00 UTC). Plus de test contre le boss : on teste contre `default` et des agent_id du classement (script `batch.ps1`, memes graines pour comparer deux fichiers).
- v3 (sans attaque) en Argent apres 100 % des matchs : 473e sur 535, score 10.6.
- Test comparatif 18 parties (graines 1-3) : v3 et v4 battent `default` 3/3 ; contre les rangs 1 et 10 de la ligue, 0/3 chacune pour les deux versions.
- v4 : 0 erreur de commande, ATTACK declenche contre `default` (attaques de 3 unites tuees), jamais contre les tops (conditions non reunies).
- Cause des defaites contre les tops : ils prennent presque tous les triangles en une quinzaine de tours et gagnent par la regle des 80 %. Le probleme est la vitesse d'expansion du debut, pas l'attaque.
- [ ] T10. Accelerer l'expansion (decision de Smail : priorite a la vitesse d'expansion). Voir section 9.

## 9. Plan d'expansion (observe sur le joueur n1 d'Argent, a valider)

Observations (logs de test, ses commandes sont visibles) :
- Tour 1 : il deplace ses 3 unites, une par une, dans 3 directions differentes. Nous : 1 seule unite deplacee, les autres attendent. Il capture son premier triangle au tour 1-2, nous au tour 3-4.
- Des qu'il possede un triangle, il SPAWN avec (presque) tous ses triangles a chaque tour, sans en garder pour les points. Il passe de 3 a plus de 15 unites en 10 tours.
- Il etale ses unites (1 par maison, beaucoup de MOVE de 1) au lieu de les empiler : les maisons vides entourees de ses unites lui appartiennent aussi (regle des voisines).
- Apres un SPAWN, il vide les 3 coins au tour suivant pour pouvoir recapturer le triangle (cycle spawn, vider, recapturer).
- Resultat : 5 triangles captures d'un coup vers le tour 10, victoire par la regle des 80 % vers le tour 15-20.

Regles proposees :
- E1. Ouverture : au tour 1, chaque unite avance vers un triangle different (pas d'empilement).
- E2. SPAWN avec tous les triangles possedes jusqu'a un seuil (tour 40 ou 25 unites, a choisir), puis retour au melange actuel.
- E3. Etaler : ne jamais garder plus de ce qu'il faut sur une maison (1 unite, ou plus si l'ennemi est voisin) ; le reste part vers la maison utile la plus proche (nouveau triangle ou maison qui complete un triangle).
- E4. Vider les coins d'un triangle utilise des le tour suivant (deja fait en partie par `blocked_nodes`).

## 10. Journal 2026-11-04 (v5 a v8)
- v5: SPAWN avec tous les triangles jusqu'au tour 40 + selection budgetee de cibles. Gagne vs default, perd vs rang 1 et rang 10 (effacee en 8 a 17 tours).
- v6 (F1): garde seulement si un ennemi est a moins de 3 maisons. Aucun effet au depart (aucun triangle possede au tour 1). Gain vs rang 1 = surtout du bruit.
- v7 (F4): cible choisie par temps de capture (affectation unites -> coins). Premiere capture au tour 3 au lieu de 4.
- v8 (G1): affectation optimale (hongrois, cout = distance au carre) unites -> places sur les coins des cibles. Test seed 3 vs kovi: capture au tour 1 (comme l'adversaire). Vs default: victoires en 214 a 319 frames (avant 244 a 639), adversaire capture 7 a 15 (avant 16 a 29). Vs rang 1 et rang 10: toujours 0 victoire, parties de 51 a 89 frames.
- Regles verifiees dans l'arbitre: un triangle possede reste a nous quand les unites partent; l'ennemi peut toujours le capturer; MOVE avance d'une maison par tour; une maison est a nous si toutes ses voisines ont plus d'unites de notre cote (regle voisines), donc un coin de degre 2 se tient avec 2 unites.
- Ecart actuel vs top: ils ont 3 triangles possedes a chaque tour et font 3 SPAWN par tour (unites 20 au tour 10 contre 8 pour nous). Nous n'en avons que 0 a 1. Ils recapturent un triangle apres SPAWN en un tour grace a la regle voisines; nous mettons 2 a 4 tours.
- A faire: G2 (compter un coin comme acquis si toutes ses voisines sont a nous), puis revoir le SPAWN de tous les triangles a la fois, puis defense contre ATTACK (tour 14+).
- Outils: analyze_open.py (temps de capture de depart d'un log), logs bot avec tri=moi/eux et units=moi/eux par tour.

## 11. Journal 2026-11-04 (soiree) - mesures sur la vraie ladder
- Le rang affiche est tres bruite (meme code v9 : 340e puis 604e). On compare donc les TAUX DE VICTOIRE sur >= 60 parties reelles.
- v9 (soumission 41629435) : 18/31 = 58 % ; resoumise (41637471) : 38/61 = 62 %.
- v9 + reserve 25 % de triangles sans SPAWN (41629625) : 29/100 = 29 % -> mauvais, abandonne.
- Le simulateur local (sim/arena.py) et le bot C# de recherche (sim/search) NE PREDISENT PAS la ladder : ne servent qu'a detecter des bugs.
- Test en cours : v9 avec SPAWN_ALL_UNTIL = 200 (bot-spawnall.py), pour aller dans le sens inverse de la reserve.
- Resultat : v9 + SPAWN_ALL_UNTIL=200 (41637565) : 34/61 = 56 % (v9 : 56/92 = 61 %) -> pas mieux, v9 remise en ligne (bot.py = v9).
- Le rang/score affiche est fige a 604e / 8.58 pour toutes les soumissions recentes : il ne permet plus de comparer. Gold ouvre le 2026-11-05 09:00 UTC.
- Pistes non testees : defense contre ATTACK, ouverture plus rapide (premiere capture au tour 1-2), vraie recherche en C# (voir sim/search, prototype qui perd contre le boss).

## 12. Bot C++ (2026-11-08)

- Soumission 41671243 (`cpp/bot.cpp`, g++ -O2 -std=c++17). Compilation locale : WinLibs (winget BrechtSanders.WinLibs.POSIX.UCRT).
- Constat : un bot de recherche avec politique gloutonne generique (port du prototype C#) perd 0/40 contre la v9 :
  il ne capture pas assez de triangles (3 a 10 unites au tour 12 contre 31 pour la v9).
- Solution : la politique de la v9 est portee en C++ (deterministe, Hongrois inclus) et sert (a) de coup de base,
  (b) de modele de l'adversaire et de politique de deroules (5 tours simules par un simulateur fidele a l'arbitre).
  Une recherche locale (mutations du premier coup) ne remplace le coup v9 que si l'evaluation gagne plus de 10 points.
- Detail d'arbitre decouvert : un MOVE vers une maison lointaine avance d'un pas, par le premier voisin plus proche.
- Mesures locales (seeds 400-500, arbitre officiel) : port pur vs v9 Python 70 % ; avec recherche et marge 10 : 12-0 vs v9 ;
  vs boss local : v9 8/24 (33 %), C++ marge 10 14/24 (58 %). Marge 0.5 : 15 % (l'evaluation approuve de mauvais coups).
- Le simulateur local a deja trompe ; la ladder (>= 60 parties) tranchera.
- Temps : 30 ms de recherche par tour (mesure max 41 ms avec 38 ms), 850 ms au premier tour.

### 12b. Essais d'amelioration du bot C++ (2026-11-08/09), tous negatifs en local vs boss
- Resultat de la soumission C++ 41671243 : 41/61 victoires (67 %), rang 648/1034 (Argent 73/348), score 22,04 (boss 32,91).
- Reglages (horizon 3/8, poids unites/triangles/score, decroissance, marge) : plateau ; marge 4 pire (26/60 contre 38/60 pour marge 10).
- Adversaire multi-styles (3 styles : v9, spawn-partout, attaquant) : 36/60 vs 38/60, pas de gain (3x moins d'iterations).
- Passe systematique (bascule de chaque SPAWN + toutes les attaques valides) : 21/60 vs 31/60 sans la passe -> pire.
  L'evaluation du simulateur approuve de mauvais coups : c'est elle le facteur limitant, pas la recherche.
- Bruit : deux mesures du meme reglage ont donne 38/60 et 31/60 (recherche limitee par le temps, donc non deterministe).
- Defauts du code : NSTY=1, SYSTEMATIC=0 (= comportement soumis) ; options SB_NSTY, SB_SYS, SB_MARGIN, ... pour les essais.

### 12c. Le vrai boss de la ligue Argent (2026-11-09) — tests sur serveur reel
- Outil : `sim/testmany.py FICHIER LANGAGE boss -n 24` (parties de test reelles). Limite reelle : 30 parties de test par 900 s.
- Bot C++ (soumis) vs vrai boss : 3 victoires / 24 ; v9 : 0 / 16. En local : boss Or 60 %, boss Argent (level2/Boss.cs, compile dans sim/boss2) 90-100 %.
  Le vrai boss est donc beaucoup plus fort que les deux boss de l'arbitre : le simulateur local ne sert plus a regler le bot.
- Aucun ADD_PATH, aucune erreur de ligue, aucun depassement de temps dans les 24 journaux : nous sommes elimines (encerclements).
- Rythme moyen par partie (par tranche de 30 images) : le boss capture 11 / 17 / 16 triangles et spawne 9 / 17 / 16 unites, nous 9 / 9 / 6 captures
  et 7 / 10 / 6 spawns : il prend l'avantage des les 30-60 premieres images, puis ses encerclements s'accumulent (12,8 contre 3,6 sur 120-149).
- Mesures plus fines que victoire/defaite contre le boss : part de score finale (C++ 18 %, v9 14 %), score moyen (24 contre 10,6).
- Classement (1000 joueurs) : 147 Legende (75 % C++, 18 % Rust), 427 Or (59 % C++, 9 % Python), 349 Argent. 574 joueurs ont deja depasse le boss.
