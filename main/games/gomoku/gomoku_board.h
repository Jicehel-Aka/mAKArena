/*
===============================================================================
  gomoku_board.h — Gomoku / Morpion a 5 (mAKArena)
-------------------------------------------------------------------------------
  Plateau 15x15. On pose une pierre sur une intersection vide ; le premier qui en
  aligne CINQ (ou plus) gagne. Les noirs commencent.

  LE PIEGE DU GOMOKU : 225 cases.
  Un generateur de coups naif propose 225 coups au premier tour, 224 au suivant...
  L'arbre explose avant la profondeur 4. Or 99 % de ces cases sont a l'autre bout
  du plateau et n'ont aucun interet.

  On ne genere donc QUE les cases proches d'une pierre deja posee (distance <= 2).
  Le facteur de branchement tombe de 225 a ~20, et la recherche redevient
  possible sur une console. Ce n'est pas une optimisation : c'est ce qui rend le
  jeu jouable du tout.
===============================================================================
*/
#pragma once
#include <stdint.h>

namespace gomoku {

constexpr int SIZE  = 15;
constexpr int CELLS = SIZE * SIZE;   // 225

enum Color : uint8_t { BLACK = 0, WHITE = 1, EMPTY = 2 };
inline Color opponent(Color c) { return (Color)(c ^ 1); }

typedef int16_t Move;                // index 0..224
constexpr Move NO_MOVE = -1;

constexpr int MAX_MOVES = 64;        // on ne garde que les meilleurs candidats

struct MoveList {
    Move moves[MAX_MOVES];
    int  count {0};
    void clear() { count = 0; }
    void add(Move m) { if (count < MAX_MOVES) moves[count++] = m; }
    Move operator[](int i) const { return moves[i]; }
};

enum GameResult : uint8_t {
    RESULT_ONGOING = 0,
    RESULT_BLACK_WINS,
    RESULT_WHITE_WINS,
    RESULT_DRAW,          // plateau plein
};

class Board {
public:
    Board() { reset(); }

    void reset();

    Color at(int idx)          const { return (Color)m_cell[idx]; }
    Color at(int x, int y)     const { return (Color)m_cell[y * SIZE + x]; }
    Color side_to_move()       const { return m_side; }
    int   stones()             const { return m_stones; }
    Move  last_move()          const { return m_last; }

    // Coups CANDIDATS : uniquement les cases vides a distance <= 2 d'une pierre.
    // Au tout premier coup, le centre.
    void generate_moves(MoveList& list) const;

    void play(Move m);
    void undo(Move m);

    // Poser en `m` alignerait-il 5 pour le camp au trait ?
    bool is_winning_move(Move m) const;

    // Et pour l'ADVERSAIRE ? (sert a detecter une menace a bloquer)
    // Methode dediee, plutot qu'un cast vers une structure miroir : ce genre de
    // bricolage marche jusqu'au jour ou la classe change de disposition memoire,
    // et ce jour-la il ne plante pas, il donne de FAUX resultats.
    bool opponent_would_win(Move m) const;

    // Le camp qui vient de jouer a-t-il aligne 5 ?
    bool last_move_won() const;

    GameResult result() const;
    bool is_full() const { return m_stones >= CELLS; }

    uint64_t key() const { return m_key; }

    static void move_to_string(Move m, char* out, int out_size);

private:
    uint8_t  m_cell[CELLS];
    Color    m_side;
    int      m_stones;
    Move     m_last;
    uint64_t m_key;

    // Longueur du plus long alignement passant par `idx` pour la couleur `c`.
    int line_length(int idx, Color c) const;
};

} // namespace gomoku
