/*
  breakthrough_rules.cpp — LA regle qui fait le jeu : on ne capture pas tout droit.
*/
#include "../main/games/breakthrough/breakthrough_board.h"
#include <stdio.h>
#include <string.h>

using namespace breakthrough;
static int fails = 0;
static void check(const char* n, long g, long w) {
    const bool ok = (g == w);
    if (!ok) fails++;
    printf("  %-56s %3ld (attendu %3ld)  %s\n", n, g, w, ok ? "OK" : "<<< ECHEC");
}

static Board from(const char* rows[8], Side s) {
    Board b;
    struct Hack { uint8_t cell[64]; Side side; };
    Hack* h = (Hack*)&b;
    memset(h->cell, EMPTY, 64);
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) {
            if (rows[y][x] == 'W') h->cell[y*8+x] = W_PAWN;
            if (rows[y][x] == 'B') h->cell[y*8+x] = B_PAWN;
        }
    h->side = s;
    return b;
}

int main() {
    printf("\n=== 1) POSITION DE DEPART\n");
    {
        Board b;
        check("16 pions blancs", b.count(WHITE), 16);
        check("16 pions noirs",  b.count(BLACK), 16);
        MoveList l; b.generate_moves(l);
        // Ligne 6 : 8 pions. Chacun peut aller tout droit + 2 diagonales, sauf les
        // deux des bords (1 diagonale). Les cases visees (ligne 5) sont vides.
        //   6 pions x 3 + 2 pions x 2 = 22
        check("22 coups d'ouverture", l.count, 22);
    }

    printf("\n=== 2) ON NE CAPTURE PAS TOUT DROIT (la regle centrale)\n");
    {
        // Pion blanc en e4, pion noir juste devant en e5. Le blanc monte.
        // Il ne peut NI avancer NI prendre : il est BLOQUE.
        const char* rows[8] = {
            "........",
            "........",
            "........",
            "....B...",     // e5 noir  (ligne 3)
            "....W...",     // e4 blanc (ligne 4)
            "........",
            "........",
            "........",
        };
        Board b = from(rows, WHITE);
        MoveList l; b.generate_moves(l);
        // Le blanc en (4,4) : tout droit (3,4) = occupe -> interdit.
        //                     diagonales (3,3) et (3,5) = vides -> 2 coups.
        check("Pion bloque de face : aucun coup TOUT DROIT", l.count, 2);

        bool straight = false;
        for (int i = 0; i < l.count; ++i)
            if ((l[i].to % 8) == (l[i].from % 8)) straight = true;
        check("  ... et aucun coup ne va tout droit", straight ? 1 : 0, 0);
    }

    printf("\n=== 3) MAIS ON CAPTURE EN DIAGONALE\n");
    {
        const char* rows[8] = {
            "........",
            "........",
            "........",
            "...B.B..",     // d5 et f5 noirs
            "....W...",     // e4 blanc
            "........",
            "........",
            "........",
        };
        Board b = from(rows, WHITE);
        MoveList l; b.generate_moves(l);
        // tout droit (3,4) vide -> 1 coup. Deux diagonales occupees par des noirs
        // -> 2 captures. Total 3.
        check("Deux captures diagonales + 1 avance", l.count, 3);

        int caps = 0;
        for (int i = 0; i < l.count; ++i)
            if (b.at(l[i].to) == B_PAWN) caps++;
        check("  ... dont 2 captures", caps, 2);
    }

    printf("\n=== 4) ATTEINDRE LA RANGEE DE FOND = VICTOIRE\n");
    {
        // ATTENTION : le pion noir ne doit PAS etre sur la ligne 7 — c'est sa
        // rangee d'ARRIVEE. Ma premiere version l'y avait pose : il avait donc
        // deja gagne avant que le test ne commence, et le test « echouait »
        // alors que le moteur avait parfaitement raison.
        const char* rows[8] = {
            "........",
            "....W...",     // blanc en ligne 1, a une case du but
            "........",
            "........",
            "........",
            "........",
            "...B....",     // noir en ligne 6 (PAS 7 : il n'a pas encore gagne)
            "........",
        };
        Board b = from(rows, WHITE);
        check("Partie en cours", b.result() == RESULT_ONGOING ? 1 : 0, 1);

        UndoInfo u;
        b.make_move({ (uint8_t)(1*8+4), (uint8_t)(0*8+4) }, u);
        check("Blanc atteint la ligne 0 -> il GAGNE",
              b.result() == RESULT_WHITE_WINS ? 1 : 0, 1);
    }

    printf("\n=== 5) REVERSIBILITE (100 000 coups au hasard)\n");
    {
        uint32_t seed = 777;
        int bad = 0; long n = 0;
        for (int g = 0; g < 2000; ++g) {
            Board b;
            for (int ply = 0; ply < 120; ++ply) {
                if (b.is_over()) break;
                MoveList l; b.generate_moves(l);
                if (l.count == 0) break;
                seed = seed * 1103515245u + 12345u;
                const Move m = l[(seed >> 16) % l.count];

                Board before = b;
                UndoInfo u;
                b.make_move(m, u);
                Board after = b;
                b.unmake_move(m, u);
                if (memcmp(&b, &before, sizeof(Board)) != 0) bad++;
                b = after;
                n++;
            }
        }
        printf("  %ld coups joues\n", n);
        check("make/unmake parfaitement reversible", bad, 0);
    }

    printf("\n===============================================================\n");
    printf(fails ? "%d ECHEC(S).\n" : "TOUS LES TESTS PASSENT.\n", fails);
    return fails ? 1 : 0;
}
