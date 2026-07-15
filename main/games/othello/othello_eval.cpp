/*
===============================================================================
  othello_eval.cpp — Évaluation (AKA Games)
-------------------------------------------------------------------------------
  LA CONTRE-INTUITION D'OTHELLO

  Compter les pions est, en milieu de partie, non seulement inutile mais
  NUISIBLE. Le débutant retourne le maximum de pions à chaque coup ; il se
  retrouve avec une masse de pions en bordure de vide, tous retournables, et il
  perd. Le bon joueur en a souvent MOINS que son adversaire jusqu'au bout — puis
  il retourne tout dans les dix derniers coups.

  Ce qui compte réellement :

    1. LA MOBILITÉ. Le nombre de coups dont on dispose, moins celui de
       l'adversaire. Un adversaire à court de coups est obligé de jouer mal — et
       finit par devoir livrer un coin. C'est le facteur dominant.

    2. LES COINS. Un pion posé dans un coin ne peut JAMAIS être retourné : il n'a
       pas de case au-delà pour l'encadrer. C'est le seul pion définitivement
       acquis, et il ancre toute une région.

    3. LES CASES X ET C. Celles qui touchent un coin (b2, b1, a2...). Y jouer,
       c'est offrir le coin. Elles valent donc un malus FRANC — l'une des rares
       positions du jeu où poser un pion est objectivement mauvais.

    4. LA FRONTIÈRE. Un pion adjacent à une case vide est retournable. Plus on en
       a, plus on offre de prises à l'adversaire.

    5. LE NOMBRE DE PIONS — mais SEULEMENT en fin de partie, quand il n'y a plus
       assez de coups pour que la situation se retourne.

  C'est pour ça qu'Othello convient si bien à cette console : tout se joue dans
  l'ÉVALUATION, pas dans la profondeur brute. Un moteur qui cherche à 8 coups
  avec une bonne évaluation écrase un moteur qui cherche à 12 avec une mauvaise.
  La lenteur du S3 cesse d'être un handicap.
===============================================================================
*/
#include "othello_eval.h"

namespace othello {

// -----------------------------------------------------------------------------
// Poids positionnels classiques. Les coins valent une fortune ; les cases qui
// les TOUCHENT valent une fortune NÉGATIVE, parce qu'y jouer les offre.
//
//   bit 0 = a8 (haut-gauche), ligne par ligne.
// -----------------------------------------------------------------------------
static const int8_t SQUARE_VALUE[64] = {
    100, -20,  10,   5,   5,  10, -20, 100,   // les 4 coins sont ici et en bas
    -20, -50,  -2,  -2,  -2,  -2, -50, -20,   // cases X : -50, le pire du plateau
     10,  -2,   5,   1,   1,   5,  -2,  10,
      5,  -2,   1,   0,   0,   1,  -2,   5,
      5,  -2,   1,   0,   0,   1,  -2,   5,
     10,  -2,   5,   1,   1,   5,  -2,  10,
    -20, -50,  -2,  -2,  -2,  -2, -50, -20,
    100, -20,  10,   5,   5,  10, -20, 100,
};

constexpr uint64_t CORNERS = (1ULL << 0) | (1ULL << 7) | (1ULL << 56) | (1ULL << 63);

// -----------------------------------------------------------------------------
// Pions de FRONTIÈRE : ceux qui touchent au moins une case vide. Ce sont eux
// que l'adversaire peut retourner. Un pion entouré de pions ne risque rien.
// -----------------------------------------------------------------------------
constexpr uint64_t NOT_FILE_A = 0xFEFEFEFEFEFEFEFEULL;
constexpr uint64_t NOT_FILE_H = 0x7F7F7F7F7F7F7F7FULL;

static inline uint64_t neighbours(uint64_t b) {
    uint64_t n = 0;
    n |= (b << 1) & NOT_FILE_A;
    n |= (b >> 1) & NOT_FILE_H;
    n |=  b << 8;
    n |=  b >> 8;
    n |= (b << 9) & NOT_FILE_A;
    n |= (b << 7) & NOT_FILE_H;
    n |= (b >> 7) & NOT_FILE_A;
    n |= (b >> 9) & NOT_FILE_H;
    return n;
}

static inline int frontier_count(uint64_t mine, uint64_t empty) {
    return __builtin_popcountll(mine & neighbours(empty));
}

// -----------------------------------------------------------------------------
// Stabilité (approchée) : les pions ancrés à un coin, le long des bords.
//
// Une vraie analyse de stabilité est coûteuse. Ici on se contente de ce qui
// représente l'essentiel : depuis chaque coin OCCUPÉ, on remonte les deux bords
// tant qu'ils sont de la même couleur. Ces pions-là sont définitivement acquis.
// -----------------------------------------------------------------------------
static int stable_edge_count(uint64_t me, int corner, int step_a, int n_a,
                             int step_b, int n_b) {
    if (!(me & (1ULL << corner))) return 0;

    int stable = 1;                                  // le coin lui-même
    for (int i = 1, sq = corner + step_a; i < n_a; ++i, sq += step_a) {
        if (!(me & (1ULL << sq))) break;
        stable++;
    }
    for (int i = 1, sq = corner + step_b; i < n_b; ++i, sq += step_b) {
        if (!(me & (1ULL << sq))) break;
        stable++;
    }
    return stable;
}

static int stability(uint64_t me) {
    int s = 0;
    s += stable_edge_count(me,  0,  1, 8,  8, 8);    // a8 : vers l'est et vers le sud
    s += stable_edge_count(me,  7, -1, 8,  8, 8);    // h8
    s += stable_edge_count(me, 56,  1, 8, -8, 8);    // a1
    s += stable_edge_count(me, 63, -1, 8, -8, 8);    // h1
    return s;
}

// =============================================================================
//  Évaluation
// =============================================================================
int evaluate(const Board& b) {
    const Color me   = b.side_to_move();
    const Color opp  = opposite(me);

    const uint64_t bb_me  = b.pieces(me);
    const uint64_t bb_opp = b.pieces(opp);
    const uint64_t empty  = b.empties();

    const int n_empty = __builtin_popcountll(empty);

    // --- FIN DE PARTIE : le nombre de pions devient LA seule chose qui compte --
    // En dessous de ~10 cases vides, la situation ne peut plus se retourner : on
    // bascule sur le décompte exact. C'est le moment, et le SEUL, où compter les
    // pions est juste.
    if (n_empty <= 10) {
        const int diff = __builtin_popcountll(bb_me) - __builtin_popcountll(bb_opp);
        return diff * 100;
    }

    // --- MOBILITÉ : le facteur dominant --------------------------------------
    const int mob_me  = __builtin_popcountll(b.legal_mask_for(me));
    const int mob_opp = __builtin_popcountll(b.legal_mask_for(opp));

    // Un adversaire SANS coup est en très mauvaise posture : il devra passer, et
    // on rejoue. C'est souvent gagnant à soi seul.
    int mobility;
    if (mob_me + mob_opp != 0)
        mobility = 100 * (mob_me - mob_opp) / (mob_me + mob_opp);
    else
        mobility = 0;

    // --- POSITION ------------------------------------------------------------
    int positional = 0;
    uint64_t x = bb_me;
    while (x) { const int sq = __builtin_ctzll(x); x &= x - 1; positional += SQUARE_VALUE[sq]; }
    x = bb_opp;
    while (x) { const int sq = __builtin_ctzll(x); x &= x - 1; positional -= SQUARE_VALUE[sq]; }

    // --- COINS ---------------------------------------------------------------
    const int corners = __builtin_popcountll(bb_me  & CORNERS)
                      - __builtin_popcountll(bb_opp & CORNERS);

    // --- STABILITÉ -----------------------------------------------------------
    const int stab = stability(bb_me) - stability(bb_opp);

    // --- FRONTIÈRE (un malus : moins on en a, mieux c'est) --------------------
    const int frontier = frontier_count(bb_opp, empty) - frontier_count(bb_me, empty);

    // --- PARITÉ --------------------------------------------------------------
    // Jouer le DERNIER coup d'une région vide est un avantage : on retourne sans
    // que l'adversaire puisse répondre. Avec un nombre PAIR de cases vides, c'est
    // l'adversaire qui joue en dernier.
    const int parity = (n_empty & 1) ? 8 : -8;

    // Le nombre de pions ne pèse quasiment RIEN avant la fin de partie — il est
    // même légèrement négatif : en avoir moins, c'est laisser moins de prise.
    const int discs = __builtin_popcountll(bb_me) - __builtin_popcountll(bb_opp);

    return   mobility   * 10
           + corners    * 250
           + stab       *  30
           + positional *   2
           + frontier   *   6
           + parity
           - discs      *   1;    // oui, NÉGATIF : cf. l'en-tête de ce fichier
}

} // namespace othello
