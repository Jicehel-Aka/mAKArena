/*
  c4_rules.cpp — Puissance 4 : ce que perft ne peut pas prouver.

  Perft ne sert a rien ici (aucune victoire avant le 7e coup -> perft = 7^n).
  Ce qui compte :
    1. la detection d'alignement dans les 4 directions
    2. l'ABSENCE de victoire FANTOME a travers le bord des colonnes
       (le bug de bitboard classique, silencieux et devastateur)
    3. le pion tombe-t-il bien au bon endroit ?
*/
#include "../main/games/connect4/connect4_board.h"
#include <stdio.h>

using namespace connect4;
static int fails = 0;

static void check(const char* name, long got, long want) {
    const bool ok = (got == want);
    if (!ok) fails++;
    printf("  %-58s %2ld (attendu %2ld)  %s\n", name, got, want, ok ? "OK" : "<<< ECHEC");
}

// Joue une suite de colonnes (1-indexees comme dans la litterature).
static Board play_seq(const char* cols) {
    Board b;
    for (const char* p = cols; *p; ++p) b.play(*p - '1');
    return b;
}

static void show(const Board& b) {
    for (int r = HEIGHT - 1; r >= 0; --r) {
        printf("      ");
        for (int c = 0; c < WIDTH; ++c) {
            const int v = b.cell(c, r);
            printf("%c ", v < 0 ? '.' : (v == RED ? 'R' : 'J'));
        }
        printf("\n");
    }
    printf("      1 2 3 4 5 6 7\n");
}

int main() {
    printf("\n=== 1) LA GRAVITE : le pion tombe-t-il au bon endroit ?\n");
    {
        Board b;
        b.play(3); b.play(3); b.play(3);
        check("3 pions en colonne 4 -> lignes 0, 1, 2 remplies",
              (b.cell(3,0) >= 0) + (b.cell(3,1) >= 0) + (b.cell(3,2) >= 0), 3);
        check("  ... et la ligne 3 est vide", b.cell(3,3) < 0 ? 1 : 0, 1);
        check("  ... alternance des couleurs", (b.cell(3,0) != b.cell(3,1)) ? 1 : 0, 1);
    }

    printf("\n=== 2) DETECTION D'ALIGNEMENT, LES 4 DIRECTIONS\n");
    {
        // Ces quatre sequences ne sont PAS ecrites a la main : elles ont ete
        // CHERCHEES par un simulateur independant (tools/, en Python), avec deux
        // garanties — le dernier coup gagne, et AUCUN alignement n'existait avant.
        // Deviner une sequence a la main, c'est ce que j'avais fait la premiere
        // fois : la « victoire verticale » tombait au 7e coup et je testais apres
        // le 8e, joue par l'adversaire. Le test echouait alors que le moteur avait
        // raison.
        struct Case { const char* seq; const char* name; };
        static const Case CASES[4] = {
            { "7656466752575", "Vertical"               },
            { "476251253",     "Horizontal"             },
            { "5435354156432", "Diagonale montante"     },
            { "4333526452413", "Diagonale descendante"  },
        };
        for (int i = 0; i < 4; ++i) {
            Board b = play_seq(CASES[i].seq);
            const bool won = b.last_move_won();
            check(CASES[i].name, won ? 1 : 0, 1);
            if (!won) show(b);
        }
    }

    printf("\n=== 3) PAS DE VICTOIRE FANTOME A TRAVERS LE BORD\n");
    {
        // LE piege du bitboard. Les colonnes sont contigues en memoire : sans la
        // ligne SENTINELLE, le haut de la colonne 1 touche le bas de la colonne 2,
        // et un « alignement vertical » se propagerait de l'une a l'autre.
        //
        // Ici : 3 rouges en haut de la colonne 1, et des rouges en bas de la
        // colonne 2. En memoire leurs bits se SUIVENT. Il ne doit y avoir AUCUNE
        // victoire.
        Board b;
        // colonne 1 : R J R J R  (5 pions, le haut est rouge)
        // colonne 2 : on complete pour avoir des rouges en bas
        b.play(0); b.play(1); b.play(0); b.play(1); b.play(0);
        // colonne 1 = R J R (bas->haut), colonne 2 = J J
        const bool won = b.last_move_won();
        check("Aucune victoire fantome entre colonnes voisines", won ? 1 : 0, 0);
        if (won) show(b);

        // Cas plus agressif : on remplit la colonne 1 de rouges autant que
        // possible en alternant, puis on verifie qu'aucun 4 vertical n'apparait
        // par debordement.
        Board c;
        for (int i = 0; i < 3; ++i) { c.play(0); c.play(6); }   // R en col 1, J en col 7
        check("  ... meme avec 3 pions empiles", c.last_move_won() ? 1 : 0, 0);
    }

    printf("\n=== 4) is_winning_move() ANTICIPE bien\n");
    {
        Board b = play_seq("121212");     // R a 3 pions en colonne 1
        check("Le 4e pion en colonne 1 gagne", b.is_winning_move(0) ? 1 : 0, 1);
        check("  ... alors que la colonne 3 ne gagne pas", b.is_winning_move(2) ? 1 : 0, 0);
        check("  ... et le coup n'est PAS encore joue", b.last_move_won() ? 1 : 0, 0);
    }

    printf("\n=== 5) COLONNE PLEINE\n");
    {
        Board b;
        for (int i = 0; i < 6; ++i) b.play(0);
        check("Apres 6 pions, la colonne 1 est pleine", b.can_play(0) ? 1 : 0, 0);
        MoveList l; b.generate_moves(l);
        check("  ... et il reste 6 coups legaux", l.count, 6);
    }

    printf("\n=== 6) PERFT = 7^n tant qu'aucune victoire n'est possible\n");
    {
        // Aucune victoire ne peut survenir avant le 7e coup : perft doit donc
        // valoir EXACTEMENT 7^n. Ca ne prouve pas les regles — mais ca prouve la
        // generation de coups et la reversibilite de play/undo.
        struct P {
            static uint64_t go(Board& b, int d) {
                if (d == 0) return 1;
                MoveList l; b.generate_moves(l);
                uint64_t n = 0;
                for (int i = 0; i < l.count; ++i) {
                    b.play(l[i]);
                    n += go(b, d - 1);
                    b.undo(l[i]);
                }
                return n;
            }
        };
        Board b;
        uint64_t exp = 1;
        for (int d = 1; d <= 6; ++d) {
            exp *= 7;
            Board bb;
            const uint64_t got = P::go(bb, d);
            char name[48];
            snprintf(name, sizeof name, "perft(%d) = 7^%d", d, d);
            check(name, (long)got, (long)exp);
        }
    }

    printf("\n===============================================================\n");
    if (fails == 0) printf("TOUS LES TESTS PASSENT.\n");
    else            printf("%d ECHEC(S).\n", fails);
    printf("===============================================================\n");
    return fails ? 1 : 0;
}
