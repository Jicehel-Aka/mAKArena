/*
===============================================================================
  connect4_board.h — Puissance 4 (AKA Games)
-------------------------------------------------------------------------------
  BITBOARDS 7 colonnes x 6 lignes.

  Astuce classique : on encode la grille sur 49 bits, avec une ligne SENTINELLE
  vide en haut de chaque colonne (7 colonnes x 7 lignes). Cette ligne fantôme ne
  sert à rien... sauf à rendre la détection d'alignement CORRECTE :

      bit = colonne * 7 + ligne          (ligne 0 = bas, ligne 5 = haut)
      la ligne 6 de chaque colonne reste TOUJOURS vide

  Sans elle, un alignement vertical « déborderait » d'une colonne sur la suivante
  lors du décalage — exactement le bug de bord des bitboards d'Othello, mais en
  pire : ici il produirait des victoires FANTÔMES. La sentinelle coupe le
  débordement sans un seul masque.

  DÉTECTION D'ALIGNEMENT — sans aucune boucle sur la grille :

      m = pos & (pos >> 1);   if (m & (m >> 2))  -> 4 alignés verticalement
      m = pos & (pos >> 7);   if (m & (m >> 14)) -> horizontalement
      m = pos & (pos >> 6);   if (m & (m >> 12)) -> diagonale /
      m = pos & (pos >> 8);   if (m & (m >> 16)) -> diagonale \

  Quatre paires d'opérations. C'est tout.

  POURQUOI PAS DE PERFT ICI
  Aucune victoire n'est possible avant le 7e coup : perft vaut donc simplement 7^n
  jusque-là, et ne prouve strictement rien sur les règles. La preuve est ailleurs :
  LE JEU EST RÉSOLU. Le premier joueur gagne, et seul le coup central le permet.
  C'est ça, notre valeur de référence.
===============================================================================
*/
#pragma once
#include <stdint.h>

namespace connect4 {

constexpr int WIDTH  = 7;
constexpr int HEIGHT = 6;

enum Color : uint8_t { RED = 0, YELLOW = 1 };   // rouge commence

typedef int8_t Move;                            // numéro de colonne 0..6
constexpr Move NO_MOVE = -1;

constexpr int MAX_MOVES = WIDTH;

struct MoveList {
    Move moves[MAX_MOVES];
    int  count {0};
    void clear() { count = 0; }
    void add(Move m) { if (count < MAX_MOVES) moves[count++] = m; }
    Move operator[](int i) const { return moves[i]; }
};

enum GameResult : uint8_t {
    RESULT_ONGOING = 0,
    RESULT_RED_WINS,
    RESULT_YELLOW_WINS,
    RESULT_DRAW,          // grille pleine
};

class Board {
public:
    Board() { reset(); }

    void reset();

    Color side_to_move() const { return m_side; }
    int   moves_played() const { return m_moves; }

    // Vrai si la colonne n'est pas pleine.
    bool can_play(int col) const;

    void generate_moves(MoveList& list) const;

    // Joue dans la colonne. À n'appeler que si can_play(col).
    void play(int col);
    void undo(int col);

    // Le camp qui VIENT de jouer a-t-il aligné 4 ? (à tester après play())
    bool last_move_won() const;

    // Jouer `col` alignerait-il 4 pour le camp au trait ? Utilisé par le tri des
    // coups : un coup gagnant se teste évidemment en premier.
    bool is_winning_move(int col) const;

    GameResult result() const;
    bool is_full() const { return m_moves >= WIDTH * HEIGHT; }

    // Contenu d'une case, pour l'affichage. -1 = vide.
    int cell(int col, int row) const;

    uint64_t key() const;

private:
    // m_pos  : les pions du camp AU TRAIT
    // m_mask : TOUS les pions (les deux camps)
    // Les pions de l'adversaire sont donc m_mask ^ m_pos. Deux bitboards
    // suffisent, et le changement de camp se fait par un simple XOR.
    uint64_t m_pos;
    uint64_t m_mask;
    Color    m_side;
    int      m_moves;

    static bool alignment(uint64_t pos);
};

} // namespace connect4
