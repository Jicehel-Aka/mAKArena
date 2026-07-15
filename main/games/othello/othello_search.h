/*
===============================================================================
  othello_search.h — Recherche (AKA Games)
-------------------------------------------------------------------------------
  Meme squelette qu'AKA Chess et mAKAdames, avec les memes lecons :

   - SCORES RACINE EXACTS des qu'il y a du bruit. Avec une fenetre (alpha, +inf),
     les coups qui echouent bas renvoient une borne egale a alpha, pas leur vraie
     valeur : le bruit tire alors au sort entre TOUS les coups.

   - RIEN de volumineux sur la pile.

   - LA SEPARATION DES NIVEAUX NE DOIT PAS DEPENDRE DE LA VITESSE DE LA MACHINE.
     Les plafonds de profondeur ne mordent pas sur une console lente : les niveaux
     hauts s'y ecrasent tous sur la meme profondeur effective. Le bruit et la
     gaffe, eux, produisent le meme ecart partout.

  PARTICULARITE D'OTHELLO : pas de quiescence.
  Il n'y a pas de « position calme » a atteindre : chaque coup retourne des pions,
  il n'existe pas d'equivalent d'une prise en suspens. En revanche, la FIN DE
  PARTIE se resout exactement : sous ~10 cases vides, on cherche jusqu'au bout et
  le score est le decompte reel, pas une estimation.
===============================================================================
*/
#pragma once
#include "othello_board.h"

namespace othello {

constexpr int SCORE_INFINITE = 32000;
constexpr int SCORE_WIN      = 30000;
constexpr int SCORE_WIN_MAX  = 29000;

inline bool is_win_score(int s) { return s > SCORE_WIN_MAX || s < -SCORE_WIN_MAX; }

// TROIS niveaux pour TOUS les jeux de la collection. Une echelle commune, c'est
// une promesse tenue : « Normal » veut dire la meme chose partout.
enum Difficulty : uint8_t { DIFF_SIMPLE = 0, DIFF_NORMAL, DIFF_HARD, DIFF_COUNT };

struct DifficultySettings {
    const char* name;
    uint8_t  max_depth;
    uint16_t time_ms;
    uint16_t eval_noise;
    uint8_t  blunder_pct;
    uint8_t  endgame_empties;   // en dessous, on resout EXACTEMENT jusqu'a la fin
};

const DifficultySettings& difficulty_settings(Difficulty d);

struct SearchResult {
    Move     best     {PASS};
    int      score    {0};
    int      depth    {0};
    uint32_t nodes    {0};
    uint32_t time_ms  {0};
    bool     exact    {false};   // score = decompte final, pas une estimation
};

typedef uint32_t (*ClockFn)();
void search_set_clock(ClockFn fn);

void     search_set_tt(void* memory, uint32_t entry_count);
uint32_t search_tt_entry_size();
void     search_clear_tt();

uint32_t search_workspace_size();
void     search_set_workspace(void* memory);

void search_seed(uint32_t seed);
void search_set_time_scale(float scale);   // pour les tests

SearchResult search_best_move(Board& b, Difficulty diff, volatile bool* stop = nullptr);
SearchResult search_analyze(Board& b, int depth, uint32_t time_ms, volatile bool* stop = nullptr);

} // namespace othello
