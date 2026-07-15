/*
===============================================================================
  othello_board.cpp — Othello / Reversi (AKA Games)
===============================================================================
*/
#include "othello_board.h"
#include <stdio.h>

namespace othello {

// =============================================================================
//  Décalages avec masques anti-débordement
// -----------------------------------------------------------------------------
//  Décaler un bitboard de 1 bit fait passer la colonne h de la ligne n à la
//  colonne a de la ligne n+1 : le pion « sort par la droite et rentre par la
//  gauche ». C'est LE bug classique du bitboard, et il est silencieux — il ne
//  plante pas, il retourne juste des pions de l'autre côté du plateau.
//
//  On masque donc systématiquement après le décalage : vers l'est, on interdit
//  la colonne a d'apparaître ; vers l'ouest, la colonne h.
// =============================================================================
constexpr uint64_t NOT_FILE_A = 0xFEFEFEFEFEFEFEFEULL;   // toutes sauf la colonne a
constexpr uint64_t NOT_FILE_H = 0x7F7F7F7F7F7F7F7FULL;   // toutes sauf la colonne h

// bit 0 = a8 (haut-gauche), bit 63 = h1 (bas-droite).
// « Sud » = vers le bas de l'écran = décalage vers les bits hauts.
static inline uint64_t sh_E (uint64_t b) { return (b << 1) & NOT_FILE_A; }
static inline uint64_t sh_W (uint64_t b) { return (b >> 1) & NOT_FILE_H; }
static inline uint64_t sh_S (uint64_t b) { return  b << 8; }
static inline uint64_t sh_N (uint64_t b) { return  b >> 8; }
static inline uint64_t sh_SE(uint64_t b) { return (b << 9) & NOT_FILE_A; }
static inline uint64_t sh_SW(uint64_t b) { return (b << 7) & NOT_FILE_H; }
static inline uint64_t sh_NE(uint64_t b) { return (b >> 7) & NOT_FILE_A; }
static inline uint64_t sh_NW(uint64_t b) { return (b >> 9) & NOT_FILE_H; }

typedef uint64_t (*ShiftFn)(uint64_t);
static const ShiftFn SHIFTS[8] = { sh_E, sh_W, sh_S, sh_N, sh_SE, sh_SW, sh_NE, sh_NW };

// =============================================================================
//  Mise en place
// =============================================================================
void Board::set_startpos() {
    m_bb[0] = 0;
    m_bb[1] = 0;

    // Les quatre cases centrales, en diagonale croisée.
    //   bit = (8 - rangée) * 8 + colonne      (bit 0 = a8)
    //   d4 -> 35   e4 -> 36   d5 -> 27   e5 -> 28
    m_bb[WHITE] = (1ULL << 35) | (1ULL << 28);   // d4, e5
    m_bb[BLACK] = (1ULL << 27) | (1ULL << 36);   // d5, e4

    m_side = BLACK;                              // les noirs commencent
}

// Hachage de la position, pour la table de transposition.
// Pas de table Zobrist : les deux bitboards SONT déjà la position complète, on
// les mélange directement (finalisation de splitmix64).
uint64_t Board::key() const {
    uint64_t h = m_bb[0] * 0x9E3779B97F4A7C15ULL;
    h ^= m_bb[1] + 0xC2B2AE3D27D4EB4FULL + (h << 6) + (h >> 2);
    h ^= (uint64_t)m_side * 0x165667B19E3779F9ULL;
    h ^= h >> 30;  h *= 0xBF58476D1CE4E5B9ULL;
    h ^= h >> 27;  h *= 0x94D049BB133111EBULL;
    h ^= h >> 31;
    return h;
}

// =============================================================================
//  Retournements
// =============================================================================
//
//  Depuis la case posée, on avance dans une direction TANT QU'on marche sur des
//  pions adverses. Si l'on finit par tomber sur un pion à soi, toute la ligne
//  parcourue est retournée. Si l'on tombe sur du vide, ou si l'on sort du
//  plateau, elle ne l'est pas.
//
//  Cette dernière condition est ce qui rend un coup ILLÉGAL quand il ne retourne
//  rien — la règle centrale d'Othello, et celle qu'on oublie le plus souvent.
//
uint64_t Board::flips_for(Color c, int sq) const {
    const uint64_t bit = 1ULL << sq;
    if (occupied() & bit) return 0;              // case déjà prise

    const uint64_t me  = m_bb[c];
    const uint64_t opp = m_bb[c ^ 1];

    uint64_t flips = 0;
    for (int d = 0; d < 8; ++d) {
        const ShiftFn sh = SHIFTS[d];

        uint64_t line = 0;
        uint64_t x    = sh(bit);
        while (x & opp) { line |= x; x = sh(x); }

        // x est maintenant sur une case vide, hors plateau (0), ou sur un pion
        // a nous. Ce n'est QUE dans ce dernier cas que la ligne se retourne.
        if (x & me) flips |= line;
    }
    return flips;
}

// -----------------------------------------------------------------------------
// Masque de TOUS les coups légaux, calculé d'un coup pour les 8 directions.
//
// On propage depuis nos pions : on saute sur les pions adverses adjacents, puis
// on continue de proche en proche (6 fois au maximum — on ne peut pas encadrer
// plus de 6 pions dans une ligne de 8). La case vide juste après est jouable.
//
// Ça évite d'appeler flips_for() sur les 64 cases : ~50 opérations au lieu de
// ~500. Sur un ESP32, c'est la différence entre une IA jouable et une IA lente.
// -----------------------------------------------------------------------------
uint64_t Board::legal_mask_for(Color c) const {
    const uint64_t me    = m_bb[c];
    const uint64_t opp   = m_bb[c ^ 1];
    const uint64_t empty = ~(me | opp);

    uint64_t legal = 0;
    for (int d = 0; d < 8; ++d) {
        const ShiftFn sh = SHIFTS[d];

        uint64_t t = sh(me) & opp;               // 1er pion adverse rencontré
        t |= sh(t) & opp;                        // et les suivants dans la ligne
        t |= sh(t) & opp;
        t |= sh(t) & opp;
        t |= sh(t) & opp;
        t |= sh(t) & opp;                        // 6 propagations : le maximum

        legal |= sh(t) & empty;                  // la case vide juste après
    }
    return legal;
}

// =============================================================================
//  Coups
// =============================================================================
void Board::generate_moves(MoveList& list) const {
    list.clear();

    uint64_t m = legal_mask();

    // AUCUN coup légal : on PASSE. Et passer EST un coup — la liste n'est pas
    // vide, elle contient PASS.
    //
    // C'est le piège d'Othello. Une liste vide ferait croire à la recherche que
    // la partie est finie, alors que l'adversaire, lui, a peut-être des coups.
    // Et perft compte les passages : les oublier fausse tout.
    if (!m) { list.add(PASS); return; }

    while (m) {
        const int sq = __builtin_ctzll(m);
        m &= m - 1;
        list.add((Move)sq);
    }
}

void Board::make_move(Move m, UndoInfo& u) {
    if (m == PASS) {
        u.flipped  = 0;
        u.was_pass = true;
        m_side = opposite(m_side);
        return;
    }

    const uint64_t flips = flips_for(m_side, m);
    u.flipped  = flips;
    u.was_pass = false;

    const uint64_t bit = 1ULL << m;
    m_bb[m_side]     |= bit | flips;
    m_bb[m_side ^ 1] &= ~flips;

    m_side = opposite(m_side);
}

void Board::unmake_move(Move m, const UndoInfo& u) {
    m_side = opposite(m_side);
    if (u.was_pass) return;

    const uint64_t bit = 1ULL << m;
    m_bb[m_side]     &= ~(bit | u.flipped);      // on retire le pion posé...
    m_bb[m_side ^ 1] |= u.flipped;               // ...et on rend les retournés
}

// =============================================================================
//  Fin de partie
// =============================================================================
bool Board::is_game_over() const {
    // Terminé si PERSONNE ne peut jouer. Un seul camp bloqué ne suffit pas : il
    // passe, et l'autre continue.
    return legal_mask_for(BLACK) == 0 && legal_mask_for(WHITE) == 0;
}

GameResult Board::result() const {
    if (!is_game_over()) return RESULT_ONGOING;
    const int b = count(BLACK);
    const int w = count(WHITE);
    if (b > w) return RESULT_BLACK_WINS;
    if (w > b) return RESULT_WHITE_WINS;
    return RESULT_DRAW;
}

void Board::move_to_string(Move m, char* out, int out_size) {
    if (m == PASS) { snprintf(out, out_size, "--"); return; }
    const int col  = m & 7;
    const int rank = 8 - (m >> 3);               // bit 0 = a8
    snprintf(out, out_size, "%c%d", (char)('a' + col), rank);
}

} // namespace othello
