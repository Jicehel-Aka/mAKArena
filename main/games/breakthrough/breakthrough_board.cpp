#include "breakthrough_board.h"
#include <string.h>
#include <stdio.h>

namespace breakthrough {

void Board::reset() {
    memset(m_cell, EMPTY, sizeof(m_cell));
    // Les NOIRS occupent les deux rangees du haut, les BLANCS celles du bas.
    for (int i = 0; i < 16; ++i)  m_cell[i] = B_PAWN;          // lignes 0 et 1
    for (int i = 48; i < 64; ++i) m_cell[i] = W_PAWN;          // lignes 6 et 7
    m_side = WHITE;                                            // les blancs commencent
}

int Board::count(Side s) const {
    const uint8_t p = (s == WHITE) ? W_PAWN : B_PAWN;
    int n = 0;
    for (int i = 0; i < CELLS; ++i) if (m_cell[i] == p) n++;
    return n;
}

void Board::generate_moves(MoveList& list) const {
    list.clear();

    const uint8_t me  = (m_side == WHITE) ? W_PAWN : B_PAWN;
    const uint8_t opp = (m_side == WHITE) ? B_PAWN : W_PAWN;
    const int     dy  = (m_side == WHITE) ? -1 : +1;           // le blanc MONTE

    for (int y = 0; y < SIZE; ++y) {
        for (int x = 0; x < SIZE; ++x) {
            if (m_cell[y * SIZE + x] != me) continue;

            const int ny = y + dy;
            if (ny < 0 || ny >= SIZE) continue;

            // Tout droit : UNIQUEMENT sur une case vide. Un pion adverse juste
            // devant BLOQUE — on ne peut ni avancer, ni le prendre. C'est LA
            // regle qui fait le jeu.
            if (m_cell[ny * SIZE + x] == EMPTY)
                list.add({ (uint8_t)(y * SIZE + x), (uint8_t)(ny * SIZE + x) });

            // Diagonales : case vide OU pion adverse (capture).
            for (int dx = -1; dx <= 1; dx += 2) {
                const int nx = x + dx;
                if (nx < 0 || nx >= SIZE) continue;
                const uint8_t t = m_cell[ny * SIZE + nx];
                if (t == EMPTY || t == opp)
                    list.add({ (uint8_t)(y * SIZE + x), (uint8_t)(ny * SIZE + nx) });
            }
        }
    }
}

void Board::make_move(Move m, UndoInfo& u) {
    u.captured   = m_cell[m.to];
    m_cell[m.to] = m_cell[m.from];
    m_cell[m.from] = EMPTY;
    m_side = other(m_side);
}

void Board::unmake_move(Move m, const UndoInfo& u) {
    m_side = other(m_side);
    m_cell[m.from] = m_cell[m.to];
    m_cell[m.to]   = u.captured;
}

GameResult Board::result() const {
    // Un pion sur la rangee de fond adverse : victoire immediate.
    for (int x = 0; x < SIZE; ++x) {
        if (m_cell[0 * SIZE + x] == W_PAWN) return RESULT_WHITE_WINS;   // blanc arrive en haut
        if (m_cell[7 * SIZE + x] == B_PAWN) return RESULT_BLACK_WINS;   // noir arrive en bas
    }
    // Plus un seul pion : on a perdu.
    if (count(WHITE) == 0) return RESULT_BLACK_WINS;
    if (count(BLACK) == 0) return RESULT_WHITE_WINS;

    // Aucun coup legal : on a perdu (le cas est theorique, mais il faut le traiter).
    MoveList l;
    generate_moves(l);
    if (l.count == 0)
        return (m_side == WHITE) ? RESULT_BLACK_WINS : RESULT_WHITE_WINS;

    return RESULT_ONGOING;
}

uint64_t Board::key() const {
    uint64_t h = 0;
    for (int i = 0; i < CELLS; ++i) h = h * 3 + m_cell[i];
    h = h * 2 + m_side;
    h ^= h >> 30;  h *= 0xBF58476D1CE4E5B9ULL;
    h ^= h >> 27;  h *= 0x94D049BB133111EBULL;
    h ^= h >> 31;
    return h;
}

void Board::move_to_string(Move m, char* out, int n) {
    snprintf(out, n, "%c%d%c%d",
             (char)('a' + (m.from % SIZE)), 8 - (m.from / SIZE),
             (char)('a' + (m.to   % SIZE)), 8 - (m.to   / SIZE));
}

} // namespace breakthrough
