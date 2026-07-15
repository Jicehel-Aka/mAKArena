/*
  i18n.h — GENERE par tools/gen_i18n.py, ne pas editer.
  5 langues latines. Les REGLES de chaque jeu sont ici aussi : ce sont
  des chaines comme les autres, et elles doivent tenir en 38 colonnes.
*/
#pragma once
#include <cstdint>

namespace i18n {

enum Lang : uint8_t {
    LANG_FR = 0,
    LANG_EN = 1,
    LANG_DE = 2,
    LANG_ES = 3,
    LANG_IT = 4,
    LANG_COUNT
};

enum StrId : uint16_t {
    STR_TITLE,
    STR_SUBTITLE,
    STR_PRESS_A,
    STR_PLAY,
    STR_RULES,
    STR_CONTROLS,
    STR_OPTIONS,
    STR_QUIT,
    STR_BACK,
    STR_LEVEL,
    STR_LVL_1,
    STR_LVL_2,
    STR_LVL_3,
    STR_LANG,
    STR_MUSIC,
    STR_SFX,
    STR_HINTS,
    STR_CALIB,
    STR_YES,
    STR_NO,
    STR_QUIT_CONFIRM,
    STR_YOUR_TURN,
    STR_THINKING,
    STR_YOU_WIN,
    STR_YOU_LOSE,
    STR_DRAW,
    STR_PASS,
    STR_AI_PASS,
    STR_UNDONE,
    STR_REDONE,
    STR_ILLEGAL,
    STR_MORE,
    STR_HELP_GAME,
    STR_HELP_MENU,
    STR_G_OTHELLO,
    STR_G_CONNECT4,
    STR_G_GOMOKU,
    STR_G_OWARE,
    STR_G_BREAK,
    STR_SCREENSHOT,
    STR_SHOT_OK,
    STR_COUNT
};

enum GameId : uint8_t {
    GAME_BREAK,
    GAME_OTHELLO,
    GAME_CONNECT4,
    GAME_GOMOKU,
    GAME_OWARE,
    GAME_COUNT
};

void  set_lang(Lang l);
Lang  lang();
const char* T(StrId id);
const char* lang_name(Lang l);

// Regles d'un jeu : `n` lignes, recuperees une par une.
int         rules_lines(GameId g);
const char* rules_line(GameId g, int i);

// Commandes (identiques pour tous les jeux).
int         controls_lines();
const char* controls_line(int i);

} // namespace i18n
