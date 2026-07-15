/*
===============================================================================
  connect4_search.h — Puissance 4 (AKA Games)
-------------------------------------------------------------------------------
  Le Puissance 4 est un jeu RESOLU : avec un jeu parfait, le premier joueur gagne
  — et uniquement en jouant la colonne CENTRALE. Les colonnes voisines font nulle,
  les exterieures perdent.

  Consequence pour l'IA : le niveau « Maitre » ne peut pas etre battu si l'on joue
  second. C'est le jeu qui est comme ca, pas le moteur. Les niveaux inferieurs
  existent donc pour rendre la partie interessante — et la gaffe volontaire est ici
  encore plus indispensable qu'ailleurs.

  CONVENTION DE SCORE (celle de la litterature) :
      +(22 - coups_joues/2)  si l'on gagne
       0                     si nulle
      -(22 - coups_joues/2)  si l'on perd
  Autrement dit : gagner VITE vaut mieux que gagner tard, et perdre tard vaut
  mieux que perdre vite. C'est ce qui rend l'IA agressive quand elle gagne et
  tenace quand elle perd.
===============================================================================
*/
#pragma once
#include "connect4_board.h"

namespace connect4 {

// TROIS niveaux, comme partout dans la collection.
// ATTENTION : « Difficile » resout le jeu jusqu'au bout. Le Puissance 4 etant
// RESOLU, il est litteralement IMBATTABLE si l'on joue second. C'est le jeu qui
// est comme ca, pas le moteur — et les regles du jeu le disent au joueur.
enum Difficulty : uint8_t { DIFF_SIMPLE = 0, DIFF_NORMAL, DIFF_HARD, DIFF_COUNT };

struct DifficultySettings {
    const char* name;
    uint8_t  max_depth;
    uint16_t time_ms;
    uint8_t  blunder_pct;

};

const DifficultySettings& difficulty_settings(Difficulty d);

struct SearchResult {
    Move     best   {NO_MOVE};
    int      score  {0};
    int      depth  {0};
    uint32_t nodes  {0};
    bool     solved {false};   // score exact (partie resolue jusqu'au bout)
};

typedef uint32_t (*ClockFn)();
void search_set_clock(ClockFn fn);
void search_seed(uint32_t seed);

void     search_set_tt(void* memory, uint32_t entry_count);
uint32_t search_tt_entry_size();
void     search_clear_tt();

SearchResult search_best_move(Board& b, Difficulty d, volatile bool* stop = nullptr);

// Resolution EXACTE : renvoie le score theorique de la position. Lent sur une
// grille vide, instantane des que la grille se remplit.
int solve(Board& b, volatile bool* stop = nullptr);

} // namespace connect4
