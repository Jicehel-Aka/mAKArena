/*
===============================================================================
  breakthrough_board.h — Breakthrough (mAKArena)
-------------------------------------------------------------------------------
  Un abstrait moderne dont les regles tiennent en trois lignes — et c'est
  precisement pour ca qu'il est bon.

    - 8x8. Chaque camp a 16 pions, sur ses DEUX rangees de fond.
    - Un pion avance d'UNE case : tout droit OU en diagonale avant, sur une case
      VIDE.
    - Il capture UNIQUEMENT en diagonale avant. JAMAIS tout droit.
    - Gagne le premier qui atteint la rangee de fond adverse. Ou qui capture tout.

  LA REGLE QUI FAIT LE JEU : on ne capture pas tout droit.
  Un pion adverse juste devant vous vous BLOQUE — vous ne pouvez ni avancer ni le
  prendre. C'est ce qui transforme une simple course en un jeu de position.
  C'est aussi la regle que les implementations amateur ratent : elles autorisent
  la prise frontale, et le jeu perd tout son sel.
===============================================================================
*/
#pragma once
#include <stdint.h>

namespace breakthrough {

constexpr int SIZE  = 8;
constexpr int CELLS = 64;

enum Side : uint8_t { WHITE = 0, BLACK = 1 };   // blanc en bas, il MONTE
inline Side other(Side s) { return (Side)(s ^ 1); }

constexpr uint8_t EMPTY = 0;
constexpr uint8_t W_PAWN = 1;
constexpr uint8_t B_PAWN = 2;

struct Move { uint8_t from, to; };
constexpr Move NO_MOVE = { 0, 0 };
inline bool is_null(Move m) { return m.from == 0 && m.to == 0; }

constexpr int MAX_MOVES = 64;   // 16 pions x 3 directions = 48 au plus

struct MoveList {
    Move moves[MAX_MOVES];
    int  count {0};
    void clear() { count = 0; }
    void add(Move m) { if (count < MAX_MOVES) moves[count++] = m; }
    Move operator[](int i) const { return moves[i]; }
};

struct UndoInfo { uint8_t captured; };

enum GameResult : uint8_t { RESULT_ONGOING = 0, RESULT_WHITE_WINS, RESULT_BLACK_WINS };

class Board {
public:
    Board() { reset(); }
    void reset();

    uint8_t at(int idx)      const { return m_cell[idx]; }
    uint8_t at(int x, int y) const { return m_cell[y * SIZE + x]; }
    Side    side_to_move()   const { return m_side; }
    int     count(Side s)    const;

    void generate_moves(MoveList& list) const;
    void make_move(Move m, UndoInfo& u);
    void unmake_move(Move m, const UndoInfo& u);

    GameResult result() const;
    bool is_over() const { return result() != RESULT_ONGOING; }

    uint64_t key() const;
    static void move_to_string(Move m, char* out, int n);

private:
    uint8_t m_cell[CELLS];
    Side    m_side;
};

} // namespace breakthrough
