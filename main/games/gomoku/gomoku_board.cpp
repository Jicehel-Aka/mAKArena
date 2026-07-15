/*
===============================================================================
  gomoku_board.cpp — Gomoku (mAKArena)
===============================================================================
*/
#include "gomoku_board.h"
#include <string.h>
#include <stdio.h>

namespace gomoku {

// Zobrist : une cle par (case, couleur).
static uint64_t Z[CELLS][2];
static uint64_t Z_SIDE;
static bool     g_ready = false;

static uint64_t xs(uint64_t& s) {
    s ^= s >> 12; s ^= s << 25; s ^= s >> 27;
    return s * 0x2545F4914F6CDD1DULL;
}

static void init_zobrist() {
    uint64_t s = 0xC0FFEE123456789ULL;
    for (int i = 0; i < CELLS; ++i) { Z[i][0] = xs(s); Z[i][1] = xs(s); }
    Z_SIDE = xs(s);
    g_ready = true;
}

// Les 4 directions (l'autre sens est symetrique).
static const int DX[4] = { 1, 0, 1,  1 };
static const int DY[4] = { 0, 1, 1, -1 };

void Board::reset() {
    if (!g_ready) init_zobrist();
    memset(m_cell, EMPTY, sizeof(m_cell));
    m_side   = BLACK;
    m_stones = 0;
    m_last   = NO_MOVE;
    m_key    = 0;
}

// -----------------------------------------------------------------------------
// Longueur du plus long alignement passant par `idx`.
//
// ATTENTION AU BORD. On travaille en coordonnees (x, y) et NON en index lineaire :
// avancer d'une case « a droite » depuis la colonne 14 doit SORTIR du plateau, pas
// reapparaitre colonne 0 de la ligne suivante. En index lineaire, ces deux cases
// sont voisines en memoire — c'est le meme piege que le debordement de bitboard
// d'Othello, et il est tout aussi silencieux.
// -----------------------------------------------------------------------------
int Board::line_length(int idx, Color c) const {
    const int x0 = idx % SIZE;
    const int y0 = idx / SIZE;

    int best = 0;
    for (int d = 0; d < 4; ++d) {
        int n = 1;
        for (int s = -1; s <= 1; s += 2) {
            int x = x0 + DX[d] * s;
            int y = y0 + DY[d] * s;
            while (x >= 0 && x < SIZE && y >= 0 && y < SIZE &&
                   m_cell[y * SIZE + x] == c) {
                n++;
                x += DX[d] * s;
                y += DY[d] * s;
            }
        }
        if (n > best) best = n;
    }
    return best;
}

void Board::generate_moves(MoveList& list) const {
    list.clear();

    // Premier coup : le centre. Toute autre case est equivalente par symetrie —
    // proposer les 225 serait absurde.
    if (m_stones == 0) {
        list.add((Move)(SIZE / 2 * SIZE + SIZE / 2));
        return;
    }

    // On ne garde que les cases vides a distance <= 2 d'une pierre. Le facteur de
    // branchement tombe de 225 a une vingtaine.
    bool near[CELLS];
    memset(near, 0, sizeof(near));

    for (int i = 0; i < CELLS; ++i) {
        if (m_cell[i] == EMPTY) continue;
        const int x0 = i % SIZE, y0 = i / SIZE;
        for (int dy = -2; dy <= 2; ++dy)
            for (int dx = -2; dx <= 2; ++dx) {
                const int x = x0 + dx, y = y0 + dy;
                if (x < 0 || x >= SIZE || y < 0 || y >= SIZE) continue;
                const int j = y * SIZE + x;
                if (m_cell[j] == EMPTY) near[j] = true;
            }
    }

    for (int i = 0; i < CELLS && list.count < MAX_MOVES; ++i)
        if (near[i]) list.add((Move)i);
}

void Board::play(Move m) {
    m_cell[m] = (uint8_t)m_side;
    m_key ^= Z[m][m_side];
    m_key ^= Z_SIDE;
    m_side = opponent(m_side);
    m_stones++;
    m_last = m;
}

void Board::undo(Move m) {
    m_side = opponent(m_side);
    m_cell[m] = EMPTY;
    m_key ^= Z[m][m_side];
    m_key ^= Z_SIDE;
    m_stones--;
    m_last = NO_MOVE;
}

bool Board::is_winning_move(Move m) const {
    if (m_cell[m] != EMPTY) return false;
    Board& self = const_cast<Board&>(*this);
    self.m_cell[m] = (uint8_t)m_side;
    const int len = line_length(m, m_side);
    self.m_cell[m] = EMPTY;
    return len >= 5;
}

bool Board::opponent_would_win(Move m) const {
    if (m_cell[m] != EMPTY) return false;
    const Color opp = opponent(m_side);

    Board& self = const_cast<Board&>(*this);
    self.m_cell[m] = (uint8_t)opp;
    const int len = line_length(m, opp);
    self.m_cell[m] = EMPTY;
    return len >= 5;
}

bool Board::last_move_won() const {
    if (m_last == NO_MOVE) return false;
    const Color c = opponent(m_side);          // celui qui vient de jouer
    return line_length(m_last, c) >= 5;
}

GameResult Board::result() const {
    if (last_move_won())
        return (opponent(m_side) == BLACK) ? RESULT_BLACK_WINS : RESULT_WHITE_WINS;
    if (is_full()) return RESULT_DRAW;
    return RESULT_ONGOING;
}

void Board::move_to_string(Move m, char* out, int out_size) {
    if (m == NO_MOVE) { snprintf(out, out_size, "--"); return; }
    snprintf(out, out_size, "%c%d", (char)('A' + (m % SIZE)), (m / SIZE) + 1);
}

} // namespace gomoku
