/*
  gomoku_rules.cpp — Le piege du bord, et rien d'autre ne compte autant.
*/
#include "../main/games/gomoku/gomoku_board.h"
#include "../main/games/gomoku/gomoku_search.h"
#include <stdio.h>
#include <stdlib.h>

using namespace gomoku;
static int fails = 0;
static void check(const char* n, long g, long w) {
    const bool ok = (g == w);
    if (!ok) fails++;
    printf("  %-56s %2ld (attendu %2ld)  %s\n", n, g, w, ok ? "OK" : "<<< ECHEC");
}

// Pose des pierres directement (sans alterner le trait).
static void put(Board& b, int x, int y, Color c) {
    struct Hack { uint8_t cell[CELLS]; Color side; int stones; Move last; uint64_t key; };
    Hack* h = (Hack*)&b;
    h->cell[y * SIZE + x] = (uint8_t)c;
    h->stones++;
}
static void set_side(Board& b, Color c) {
    struct Hack { uint8_t cell[CELLS]; Color side; int stones; Move last; uint64_t key; };
    ((Hack*)&b)->side = c;
}

int main() {
    printf("\n=== 1) DETECTION DES 5, DANS LES 4 DIRECTIONS\n");
    {
        const int DX[4] = { 1, 0, 1,  1 };
        const int DY[4] = { 0, 1, 1, -1 };
        const char* NAMES[4] = { "Horizontal", "Vertical", "Diagonale montante",
                                 "Diagonale descendante" };
        for (int d = 0; d < 4; ++d) {
            Board b;
            for (int k = 0; k < 4; ++k) put(b, 5 + DX[d]*k, 7 + DY[d]*k, BLACK);
            set_side(b, BLACK);
            const int m = (7 + DY[d]*4) * SIZE + (5 + DX[d]*4);
            check(NAMES[d], b.is_winning_move((Move)m) ? 1 : 0, 1);
        }
    }

    printf("\n=== 2) LE PIEGE DU BORD (silencieux, comme le bitboard d'Othello)\n");
    {
        // En index LINEAIRE, la case (14, y) et la case (0, y+1) sont VOISINES en
        // memoire. Un code qui avance « d'une case a droite » sans verifier la
        // colonne les enchainerait — et verrait un alignement de 5 la ou il n'y a
        // que deux bouts de lignes differentes.
        Board b;
        put(b, 12, 5, BLACK);
        put(b, 13, 5, BLACK);
        put(b, 14, 5, BLACK);   // fin de la ligne 5
        put(b,  0, 6, BLACK);   // debut de la ligne 6 : VOISIN EN MEMOIRE
        put(b,  1, 6, BLACK);
        set_side(b, BLACK);

        // Poser en (2,6) ferait « 5 » si l'on ignorait le bord. Il ne doit RIEN
        // faire : il n'y a que 3 pierres alignees sur la ligne 6.
        check("Aucun alignement a travers le bord droit",
              b.is_winning_move((Move)(6 * SIZE + 2)) ? 1 : 0, 0);
    }

    printf("\n=== 3) LE MOTEUR PREND LA VICTOIRE\n");
    {
        Board b;
        for (int k = 0; k < 4; ++k) put(b, 5 + k, 7, BLACK);
        put(b, 5, 9, WHITE); put(b, 6, 9, WHITE);
        set_side(b, BLACK);
        SearchResult r = search_best_move(b, DIFF_NORMAL);
        char s[8]; Board::move_to_string(r.best, s, sizeof s);
        const bool ok = (r.best == 7 * SIZE + 9) || (r.best == 7 * SIZE + 4);
        if (!ok) fails++;
        printf("  coup joue : %-5s  %s\n", s, ok ? "OK (il complete son 5)" : "<<< ECHEC");
    }

    printf("\n=== 4) LE MOTEUR BLOQUE LA VICTOIRE ADVERSE\n");
    {
        Board b;
        for (int k = 0; k < 4; ++k) put(b, 5 + k, 7, WHITE);   // BLANC menace
        put(b, 5, 10, BLACK); put(b, 7, 11, BLACK);
        set_side(b, BLACK);                                     // au NOIR de jouer
        SearchResult r = search_best_move(b, DIFF_NORMAL);
        char s[8]; Board::move_to_string(r.best, s, sizeof s);
        const bool ok = (r.best == 7 * SIZE + 9) || (r.best == 7 * SIZE + 4);
        if (!ok) fails++;
        printf("  coup joue : %-5s  %s\n", s, ok ? "OK (il bouche le quatre)" : "<<< ECHEC");
    }

    printf("\n=== 5) LES COUPS CANDIDATS SONT RESTREINTS\n");
    {
        Board b;
        b.play((Move)(7 * SIZE + 7));       // une seule pierre au centre
        MoveList l; b.generate_moves(l);
        printf("  %d coups candidats (et non 224)\n", l.count);
        check("Le facteur de branchement est maitrise", (l.count <= 30) ? 1 : 0, 1);
    }

    printf("\n===============================================================\n");
    printf(fails ? "%d ECHEC(S).\n" : "TOUS LES TESTS PASSENT.\n", fails);
    return fails ? 1 : 0;
}
