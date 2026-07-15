# mAKArena

Cinq jeux de plateau pour la **Gamebuino AKA** (ESP32-S3, 320×240, ESP-IDF).
2D, cinq langues, règles embarquées dans le jeu.

| Jeu | Ce qu'il est |
|---|---|
| **Othello** | Le classique. Tout se joue dans l'évaluation, pas dans la profondeur. |
| **Puissance 4** | Résolu. Au niveau Difficile, la machine ne perd **jamais** si elle commence. |
| **Gomoku** | Cinq alignés sur 15×15. |
| **Awalé** | Le mancala. On sème des graines, on ne pose pas de pions. |
| **Breakthrough** | Trois lignes de règles, une profondeur réelle. |

---

## La preuve, jeu par jeu — parce qu'elle n'est pas la même

C'est le cœur de ce projet. Un moteur qu'on n'a pas prouvé est un moteur faux qui
s'ignore.

| Jeu | Preuve | Résultat |
|---|---|---|
| **Othello** | **perft**, valeurs publiées | **9/9 exact** : 4, 12, 56, 244, 1396, 8200, 55092, 390216, 3005288 |
| **Puissance 4** | **minimax brute-force** (zéro élagage, zéro table) | **200 positions**, accord **total**. Plus 60 scores confirmés par la partie réellement jouée. |
| **Awalé** | **conservation des graines** | **320 000 coups** au hasard : la somme fait **toujours 48** |
| **Gomoku** | tests ciblés | 4 directions + le **piège du bord** |
| **Breakthrough** | tests ciblés | la règle centrale + **128 000 coups** réversibles |

### Ce que perft ne voit pas

C'est la leçon la plus utile du projet. **Perft peut être parfait et ne rien
prouver.**

- Aux **échecs** (projet voisin) : perft(8) est exact, mais depuis la position de
  départ **aucune dame n'apparaît avant le coup 11** — il ne teste donc aucune
  règle de la dame.
- À **Othello** : perft(9) est exact, mais **on ne peut jamais être obligé de
  passer si tôt**. La règle du passage n'est pas testée du tout.
- Au **Puissance 4** : aucune victoire n'est possible avant le 7ᵉ coup, donc
  perft vaut simplement **7ⁿ**. Il ne prouve *rien* sur les règles.

D'où, pour chaque jeu, des tests **ciblés** sur ce que perft ne peut pas voir.

### Le piège du bord — trois fois, sous trois formes

Le même bug, silencieux à chaque fois :

- **Othello** (bitboard) : décaler d'un bit fait passer la colonne h de la ligne
  *n* à la colonne a de la ligne *n+1*. Le pion « sort par la droite et rentre par
  la gauche ». Il ne plante pas — il retourne des pions à l'autre bout du plateau.
- **Puissance 4** : sans la **ligne sentinelle** (7ᵉ ligne, toujours vide), le
  haut d'une colonne touche le bas de la suivante et produit des **victoires
  fantômes**.
- **Gomoku** : en index linéaire, la case (14, *y*) et (0, *y+1*) sont **voisines
  en mémoire**. Un code qui avance « d'une case à droite » sans vérifier la
  colonne les enchaîne.

Chacun a son test dédié.

---

## Commandes

| Touche | Action |
|---|---|
| D-Pad | Curseur |
| **A** | Jouer / valider |
| **B** | Annuler la sélection |
| **D** | Défaire |
| **R1** | Refaire |
| **MENU** (court) | Menu |
| **MENU** (long) | Capture d'écran |
| **RUN + MENU** (500 ms) | Retour au loader |

*L'appui long ne peut pas se déclencher au front montant : il faut attendre le
relâchement pour savoir de quel appui il s'agissait. C'est fait dans la coquille.*

---

## Trois niveaux, et une règle de conception

**Simple / Normal / Difficile**, identiques dans les cinq jeux.

> **La séparation des niveaux ne doit PAS dépendre de la puissance de calcul.**

Leçon payée cher sur un projet voisin : les niveaux hauts ne se distinguaient que
par leur *profondeur*, mais aucun n'atteignait son plafond dans le temps imparti.
Mesure : **8,0 / 16. Exactement 50 %.** Les deux niveaux étaient identiques. Et sur
la console, 30× plus lente, c'était pire.

Les niveaux se séparent donc par des leviers qui **ne coûtent aucun calcul** — le
bruit d'évaluation et la gaffe volontaire — et produisent le même écart sur un PC
et sur la console.

Au **Puissance 4**, le levier est encore plus honnête : le niveau Simple cherche à
**profondeur 1**. Il ne *peut pas* voir que l'adversaire va aligner quatre au coup
suivant. C'est exactement l'erreur d'un débutant humain, et elle est obtenue en
n'écrivant **aucun code spécial**.

---

## Architecture

```
main/
  app_main.cpp        init materiel, topologie des taches
  core/               graphics / input / audio   (2D, UTF-8, accents)
  shell/
    shell.cpp         ecran-titre, menu, regles, commandes, options
    ui.cpp            palette, bandeaux, menus, jetons
    i18n.cpp          5 langues + REGLES de chaque jeu (genere)
    ai_task.cpp       la recherche dans SA propre tache (CPU 0)
    game_module.h     l'interface commune : 6 fonctions par jeu
  games/<jeu>/        _board / _search / _view
  tasks/
    task_system.cpp   SEUL proprietaire du materiel (CPU 0, prio 6)
    task_game.cpp     boucle 30 fps (CPU 1)
```

**Ajouter un 6ᵉ jeu, c'est écrire les six fonctions de `GameModule`** — et rien
d'autre. La coquille s'occupe des menus, des règles, de la langue, du son, de la
sauvegarde et du retour au loader.

### Répartition des cœurs

```
CPU 0                                  CPU 1
SysTask   prio 6  (10 ms)              GameTask  prio 5  (30 fps)
  -> SEUL a appeler g_core.pool()        -> entrees (cache), logique, rendu
AudioTask prio 5  (2 ms)
AiTask    prio 4  recherche
```

`SysTask` est **au-dessus** de l'IA (6 > 4) : au niveau Difficile, la recherche
occupe le CPU 0 plusieurs secondes. Toute tâche de priorité inférieure y serait
**affamée** — plus de boutons, et RUN+MENU ne répondrait plus.

---

## Deux pièges de configuration (déjà payés)

**`ZERO_BUFFER_PSRAM` n'est pas une option Kconfig.** C'est un `#define` en dur
dans `gb_config.h`. Le mettre dans `sdkconfig.defaults` ne fait *rien* et
provoque un `warning: unknown kconfig symbol`.

**Les noms de fichiers longs sont désactivés** (`CONFIG_FATFS_LFN_NONE=y`). Sur la
carte SD, format **8.3** obligatoire — `CFG.DAT`, `SHOT0000.BMP`. Un nom long est
accepté à l'écriture puis **introuvable** à la relecture.

---

## Compilation

```bash
idf.py set-target esp32s3
idf.py build
idf.py -p COMx flash monitor
```

**Rappel CMake** : les composants (`gamebuino`, `nvs_flash`, `app_update`,
`esp_partition`, `esp_system`, `fatfs`) vont dans **`REQUIRES`**, jamais dans
`INCLUDE_DIRS`.

**ESP-IDF compile en `-Werror`.** Tous les modules portables sont recompilés en
natif avec `-Werror=return-type -Werror=comment` avant livraison. Ce dernier n'est
pas décoratif : un commentaire `// diagonale \` se terminant par une
**contre-oblique** est un caractère de *continuation de ligne* en C++, **même dans
un commentaire `//`**. Il avalait le `return false;` suivant. Sans `-Werror`, la
fonction serait partie en production en renvoyant n'importe quoi.

---

## Régénérer

```bash
python3 tools/gen_i18n.py main/shell            # textes + regles, 5 langues
python3 tools/gen_font.py main/assets/gfx       # glyphes accentues 8x8
python3 tools/gen_title.py titre.png main/assets/title.bin
```
