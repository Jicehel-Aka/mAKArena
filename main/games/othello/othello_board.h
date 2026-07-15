/*
===============================================================================
  othello_board.h — Othello / Reversi (AKA Games)
-------------------------------------------------------------------------------
  BITBOARDS. Un plateau 8x8 = 64 cases = EXACTEMENT un uint64_t. C'est le seul
  de nos jeux où la structure de données tombe aussi juste, et il faut en
  profiter : toute la génération de coups se fait par décalages et masques, sans
  une seule boucle sur les cases.

      bit 0  = a8 (coin haut-gauche)      bit 7  = h8
      bit 56 = a1 (coin bas-gauche)       bit 63 = h1

  On stocke un bitboard par couleur. Une case vide est simplement absente des
  deux.

  RÈGLES
    - On pose un pion sur une case VIDE, de façon à ENCADRER au moins un pion
      adverse entre le pion posé et un pion à soi, en ligne droite (8 directions).
      Tous les pions ainsi encadrés sont RETOURNÉS.
    - Un coup qui ne retourne rien est ILLÉGAL. C'est la règle centrale, et elle
      a une conséquence contre-intuitive : on peut n'avoir AUCUN coup légal.
    - Dans ce cas, on PASSE (le trait revient à l'adversaire). Si les DEUX camps
      doivent passer, la partie est finie.
    - Le vainqueur est celui qui a le plus de pions à la fin.

  LE PIÈGE : le passage.
  Beaucoup d'implémentations amateur oublient qu'on peut être obligé de passer, ou
  bien passent le trait sans vérifier que l'adversaire, lui, a un coup. Perft le
  détecte immédiatement — les valeurs de référence comptent les passages.

  Validé par perft contre les valeurs publiées :
      1:4  2:12  3:56  4:244  5:1396  6:8200  7:55092  8:390216
===============================================================================
*/
#pragma once
#include <stdint.h>

namespace othello {

enum Color : uint8_t { BLACK = 0, WHITE = 1 };
inline Color opposite(Color c) { return (Color)(c ^ 1); }

// Un coup = un index de case 0..63, ou PASS.
typedef int8_t Move;
constexpr Move PASS = -1;

constexpr int MAX_MOVES = 34;   // borne large : au plus ~30 coups légaux

struct MoveList {
    Move moves[MAX_MOVES];
    int  count {0};
    void clear() { count = 0; }
    void add(Move m) { if (count < MAX_MOVES) moves[count++] = m; }
    Move  operator[](int i) const { return moves[i]; }
};

// Pour annuler un coup, il suffit de connaître les pions retournés : on les
// re-retourne. Aucun historique complexe.
struct UndoInfo {
    uint64_t flipped;
    bool     was_pass;
};

constexpr int MAX_HISTORY = 128;

enum GameResult : uint8_t {
    RESULT_ONGOING = 0,
    RESULT_BLACK_WINS,
    RESULT_WHITE_WINS,
    RESULT_DRAW,
};

class Board {
public:
    Board() { set_startpos(); }

    void set_startpos();

    uint64_t pieces(Color c) const { return m_bb[c]; }
    uint64_t occupied()      const { return m_bb[0] | m_bb[1]; }
    uint64_t empties()       const { return ~occupied(); }
    Color    side_to_move()  const { return m_side; }
    uint64_t key()           const;

    int count(Color c) const { return __builtin_popcountll(m_bb[c]); }

    // Bitboard de TOUTES les cases jouables par le camp au trait.
    uint64_t legal_mask() const { return legal_mask_for(m_side); }
    uint64_t legal_mask_for(Color c) const;

    // Liste des coups. Si aucun coup n'existe, la liste contient UNIQUEMENT
    // PASS — et non rien du tout : passer EST un coup, et l'oublier fausse
    // perft comme la recherche.
    void generate_moves(MoveList& list) const;

    // Les pions qui seraient retournés si l'on jouait `sq`. Zéro = coup illégal.
    uint64_t flips_for(Color c, int sq) const;

    void make_move(Move m, UndoInfo& u);
    void unmake_move(Move m, const UndoInfo& u);

    // Terminé si les DEUX camps doivent passer.
    bool is_game_over() const;
    GameResult result() const;

    static void move_to_string(Move m, char* out, int out_size);

private:
    uint64_t m_bb[2];
    Color    m_side;
};

} // namespace othello
