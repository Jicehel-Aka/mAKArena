/*
  othello_bench.cpp — Le moteur joue-t-il vraiment a Othello ?

  Trois questions, trois reponses mesurables :
    1. PREND-IL LES COINS ? (le reflexe numero un du jeu)
    2. EVITE-T-IL LES CASES X ? (offrir un coin = perdre)
    3. L'echelle de difficulte est-elle monotone ?
*/
#include "../main/games/othello/othello_board.h"
#include "../main/games/othello/othello_search.h"
#include "../main/games/othello/othello_eval.h"
#include <stdio.h>
#include <stdlib.h>
#include <chrono>

using namespace othello;
static int fails = 0;

static Board from_ascii(const char* rows[8], Color side) {
    Board b;
    uint64_t bl = 0, wh = 0;
    for (int r = 0; r < 8; ++r)
        for (int c = 0; c < 8; ++c) {
            const int bit = r * 8 + c;
            if (rows[r][c] == 'X') bl |= 1ULL << bit;
            if (rows[r][c] == 'O') wh |= 1ULL << bit;
        }
    struct Hack { uint64_t bb[2]; Color side; };
    Hack* h = (Hack*)&b;
    h->bb[BLACK] = bl; h->bb[WHITE] = wh; h->side = side;
    return b;
}

static void test_corner() {
    printf("\n=== 1) PREND-IL LE COIN ?\n");
    // a8 (coin haut-gauche) est jouable : la ligne a8-b8-c8 = vide, O, X.
    const char* rows[8] = {
        ".OX.....",
        "........",
        "........",
        "...OX...",
        "...XO...",
        "........",
        "........",
        "........",
    };
    Board b = from_ascii(rows, BLACK);
    SearchResult r = search_analyze(b, 6, 2000);
    char s[8]; Board::move_to_string(r.best, s, sizeof s);
    const bool ok = (r.best == 0);          // bit 0 = a8
    if (!ok) fails++;
    printf("  coup joue : %-4s  %s\n", s, ok ? "OK (il prend le coin)" : "<<< ECHEC");
}

static void test_x_square() {
    printf("\n=== 2) EVITE-T-IL LA CASE X ?\n");
    // b7 = case X (bit 9), celle qui TOUCHE le coin a8. Ici elle est jouable ET
    // tentante : elle retourne 3 pions d'un coup, sur la grande diagonale. Un
    // moteur qui maximise les retournements y fonce — et offre le coin a8, qui
    // est acquis pour toujours. C'est LE piege d'Othello.
    //
    // a8 est vide et NON jouable (aucun pion adverse adjacent) : le moteur ne
    // peut donc pas s'en tirer en prenant simplement le coin. Il doit vraiment
    // refuser la case X.
    const char* rows[8] = {
        "........",     // a8 vide
        "........",     // b7 vide  <- la case X
        "..O.....",
        "...OO...",
        "...XO...",
        ".....X..",
        "........",
        "........",
    };
    Board b = from_ascii(rows, BLACK);
    MoveList l; b.generate_moves(l);
    const int x_sq = 9;                     // b7
    bool x_playable = false;
    for (int i = 0; i < l.count; ++i) if (l[i] == x_sq) x_playable = true;

    if (!x_playable) { printf("  (case X non jouable dans cette position, test ignore)\n"); return; }

    SearchResult r = search_analyze(b, 6, 2000);
    char s[8]; Board::move_to_string(r.best, s, sizeof s);
    const bool ok = (r.best != x_sq);
    if (!ok) fails++;
    printf("  coup joue : %-4s  %s\n", s, ok ? "OK (il evite la case X)" : "<<< ECHEC");
}

// 1 = noir gagne, -1 = blanc gagne, 0 = nulle
static int play(Difficulty bl, Difficulty wh, uint32_t seed) {
    Board b; b.set_startpos();
    search_seed(seed);
    UndoInfo u;
    for (int ply = 0; ply < 80; ++ply) {
        if (b.is_game_over()) break;
        SearchResult r = search_best_move(b, b.side_to_move() == BLACK ? bl : wh);
        b.make_move(r.best, u);
    }
    const GameResult g = b.result();
    if (g == RESULT_BLACK_WINS) return 1;
    if (g == RESULT_WHITE_WINS) return -1;
    return 0;
}

static void test_ladder() {
    printf("\n=== 3) ECHELLE DE DIFFICULTE (tournoi auto-joue, 8 parties/paire)\n");
    float sc[DIFF_COUNT] = {0};
    int   ga[DIFF_COUNT] = {0};
    uint32_t seed = 1;

    for (int i = 0; i < DIFF_COUNT; ++i)
        for (int j = i + 1; j < DIFF_COUNT; ++j)
            for (int k = 0; k < 8; ++k) {
                const Difficulty bl = (Difficulty)((k & 1) ? j : i);
                const Difficulty wh = (Difficulty)((k & 1) ? i : j);
                const int res = play(bl, wh, seed++);
                const float sb = (res == 1) ? 1.0f : (res == 0 ? 0.5f : 0.0f);
                sc[bl] += sb;  sc[wh] += 1.0f - sb;
                ga[bl]++;      ga[wh]++;
            }

    float prev = -1; bool mono = true;
    for (int i = 0; i < DIFF_COUNT; ++i) {
        printf("    %-10s %5.1f / %2d   (%3.0f%%)%s\n",
               difficulty_settings((Difficulty)i).name, sc[i], ga[i],
               ga[i] ? 100.0f * sc[i] / ga[i] : 0.0f,
               (sc[i] < prev) ? "   <<< NON MONOTONE" : "");
        if (sc[i] < prev) mono = false;
        prev = sc[i];
    }
    if (mono) printf("\n    OK : l'echelle est croissante.\n");
    else      { printf("\n    ECHEC.\n"); fails++; }
}

int main() {
    const uint32_t e = 1u << 16;
    search_set_tt(malloc((size_t)e * search_tt_entry_size()), e);
    printf("Espace de travail : %.1f Ko\n", search_workspace_size() / 1024.0);

    test_corner();
    test_x_square();
    search_set_time_scale(0.08f);
    test_ladder();

    printf("\n===============================================\n");
    printf(fails ? "%d ECHEC(S).\n" : "TOUS LES TESTS PASSENT.\n", fails);
    return fails ? 1 : 0;
}
