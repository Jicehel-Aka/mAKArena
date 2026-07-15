/*
  othello_perft.cpp — Validation de la generation de coups (Othello)

  Valeurs de reference publiees, depuis la position de depart :
      1:4  2:12  3:56  4:244  5:1396  6:8200  7:55092  8:390216  9:3005288
*/
#include "../main/games/othello/othello_board.h"
#include <stdio.h>
#include <string.h>
#include <chrono>

using namespace othello;

static uint64_t perft(Board& b, int depth) {
    if (depth == 0) return 1;
    MoveList l;
    b.generate_moves(l);
    if (depth == 1) return (uint64_t)l.count;

    uint64_t n = 0;
    UndoInfo u;
    for (int i = 0; i < l.count; ++i) {
        b.make_move(l[i], u);
        n += perft(b, depth - 1);
        b.unmake_move(l[i], u);
    }
    return n;
}

static void divide(Board& b) {
    MoveList l;
    b.generate_moves(l);
    char s[8];
    printf("    coups au depart :");
    for (int i = 0; i < l.count; ++i) {
        Board::move_to_string(l[i], s, sizeof s);
        printf(" %s", s);
    }
    printf("\n");
}

int main() {
    const uint64_t REF[] = { 1, 4, 12, 56, 244, 1396, 8200, 55092, 390216, 3005288 };
    const int MAXD = 9;

    Board b;
    b.set_startpos();
    printf("Position de depart : %d noirs, %d blancs, trait aux %s\n",
           b.count(BLACK), b.count(WHITE), b.side_to_move() == BLACK ? "NOIRS" : "BLANCS");
    divide(b);
    printf("\n");

    int fails = 0;
    auto t0 = std::chrono::steady_clock::now();

    for (int d = 1; d <= MAXD; ++d) {
        Board bb; bb.set_startpos();
        const uint64_t got = perft(bb, d);
        const bool ok = (got == REF[d]);
        if (!ok) fails++;
        printf("  perft(%d) = %-10llu  attendu %-10llu  %s\n",
               d, (unsigned long long)got, (unsigned long long)REF[d],
               ok ? "OK" : "<<<<<< ECHEC");

        // Reversibilite : apres des millions de make/unmake, la position doit
        // etre STRICTEMENT identique a l'origine.
        Board fresh; fresh.set_startpos();
        if (bb.pieces(BLACK) != fresh.pieces(BLACK) ||
            bb.pieces(WHITE) != fresh.pieces(WHITE) ||
            bb.side_to_move() != fresh.side_to_move()) {
            printf("     !! MAKE/UNMAKE NON REVERSIBLE\n");
            fails++;
        }
    }
    auto t1 = std::chrono::steady_clock::now();
    printf("\n%.2f s\n", std::chrono::duration<double>(t1 - t0).count());
    printf(fails ? "RESULTAT : %d ECHEC(S)\n" : "RESULTAT : TOUS LES TESTS PASSENT.\n", fails);
    return fails ? 1 : 0;
}
