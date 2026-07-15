/*
===============================================================================
  connect4_board.cpp — Puissance 4 (AKA Games)
===============================================================================
*/
#include "connect4_board.h"

namespace connect4 {

// Colonne c, ligne r (0 = bas) -> bit c*7 + r.
// La ligne 6 de chaque colonne est la SENTINELLE : toujours vide.
static inline int bit_of(int col, int row) { return col * 7 + row; }

// Bit du HAUT de chaque colonne (ligne 5). Si ce bit est occupe, la colonne est
// pleine. Un simple test, sans compter les pions.
static inline uint64_t top_bit(int col) { return 1ULL << bit_of(col, HEIGHT - 1); }

// Colonne pleine de 1, du bas jusqu'a la ligne 5 (la sentinelle exclue).
static inline uint64_t bottom_bit(int col) { return 1ULL << bit_of(col, 0); }

void Board::reset() {
    m_pos   = 0;
    m_mask  = 0;
    m_side  = RED;
    m_moves = 0;
}

bool Board::can_play(int col) const {
    if (col < 0 || col >= WIDTH) return false;
    return (m_mask & top_bit(col)) == 0;
}

void Board::generate_moves(MoveList& list) const {
    list.clear();
    // Ordre naturel : du CENTRE vers les bords. Ce n'est pas cosmetique — au
    // Puissance 4, le centre est massivement plus fort (il participe a plus
    // d'alignements), et ce seul ordre divise l'arbre de recherche par plusieurs
    // ordres de grandeur.
    static const int ORDER[WIDTH] = { 3, 2, 4, 1, 5, 0, 6 };
    for (int i = 0; i < WIDTH; ++i)
        if (can_play(ORDER[i])) list.add((Move)ORDER[i]);
}

void Board::play(int col) {
    // Le pion tombe sur la premiere case libre de la colonne. En bitboard :
    // on ajoute le bit du BAS a la colonne, la retenue fait monter le pion
    // jusqu'a la premiere case libre. Deux operations, aucune boucle.
    m_pos ^= m_mask;                       // on passe au point de vue de l'ADVERSAIRE
    m_mask |= m_mask + bottom_bit(col);    // et on ajoute le pion

    m_side = (Color)(m_side ^ 1);
    m_moves++;
}

void Board::undo(int col) {
    // On retire le pion le plus haut de la colonne.
    uint64_t colmask = 0;
    for (int r = 0; r < HEIGHT; ++r) colmask |= 1ULL << bit_of(col, r);

    const uint64_t in_col = m_mask & colmask;
    if (!in_col) return;

    // Bit de poids fort = le pion du dessus.
    const uint64_t top = 1ULL << (63 - __builtin_clzll(in_col));

    m_mask &= ~top;
    m_pos  ^= m_mask;                      // on revient au point de vue precedent
    m_side  = (Color)(m_side ^ 1);
    m_moves--;
}

// -----------------------------------------------------------------------------
// Quatre alignes ? Sans une seule boucle sur la grille.
//
//   pos & (pos >> k)          -> les paires espacees de k
//   puis & (celui-ci >> 2k)   -> quatre a la suite
//
// k = 1  : vertical      (dans une colonne, les lignes sont contigues)
// k = 7  : horizontal    (une colonne = 7 bits, sentinelle comprise)
// k = 6  : diagonale montante
// k = 8  : diagonale descendante
//
// (Note : on ecrit « montante / descendante » et NON le symbole contre-oblique.
//  Une contre-oblique en fin de ligne est un caractere de CONTINUATION en C++ —
//  y compris dans un commentaire « // ». Elle avalait la ligne suivante, et le
//  `return false;` final se retrouvait DANS le commentaire. Sans -Wreturn-type,
//  cette fonction serait partie en production en renvoyant n'importe quoi.)
//
// La SENTINELLE (ligne 6, toujours vide) est ce qui rend le test vertical
// correct : sans elle, le haut d'une colonne toucherait le bas de la suivante et
// produirait des victoires FANTOMES.
// -----------------------------------------------------------------------------
bool Board::alignment(uint64_t pos) {
    uint64_t m;
    m = pos & (pos >> 1);  if (m & (m >> 2))  return true;   // vertical
    m = pos & (pos >> 7);  if (m & (m >> 14)) return true;   // horizontal
    m = pos & (pos >> 6);  if (m & (m >> 12)) return true;   // diagonale montante
    m = pos & (pos >> 8);  if (m & (m >> 16)) return true;   // diagonale descendante
    return false;
}

bool Board::last_move_won() const {
    // m_pos est le point de vue du camp AU TRAIT. Celui qui vient de jouer est
    // donc l'autre : ses pions sont m_mask ^ m_pos.
    return alignment(m_mask ^ m_pos);
}

bool Board::is_winning_move(int col) const {
    if (!can_play(col)) return false;
    // On simule : le pion tombe, et on regarde si le camp au trait aligne 4.
    const uint64_t pos = m_pos | ((m_mask + bottom_bit(col)) & ~m_mask);
    return alignment(pos);
}

GameResult Board::result() const {
    if (last_move_won()) {
        // Le camp qui vient de jouer a gagne : c'est l'oppose du camp au trait.
        return (m_side == RED) ? RESULT_YELLOW_WINS : RESULT_RED_WINS;
    }
    if (is_full()) return RESULT_DRAW;
    return RESULT_ONGOING;
}

int Board::cell(int col, int row) const {
    const uint64_t bit = 1ULL << bit_of(col, row);
    if (!(m_mask & bit)) return -1;                     // vide

    // m_pos est le point de vue du camp AU TRAIT. Un pion present dans m_pos
    // appartient donc au camp au trait.
    const bool mine = (m_pos & bit) != 0;
    return mine ? (int)m_side : (int)(m_side ^ 1);
}

uint64_t Board::key() const {
    // La position est ENTIEREMENT decrite par (m_pos, m_mask). Cle classique du
    // Puissance 4 : pos + mask est une bijection.
    uint64_t h = (m_pos + m_mask + bottom_bit(0)) * 0x9E3779B97F4A7C15ULL;
    h ^= h >> 30;  h *= 0xBF58476D1CE4E5B9ULL;
    h ^= h >> 27;  h *= 0x94D049BB133111EBULL;
    h ^= h >> 31;
    return h;
}

} // namespace connect4
