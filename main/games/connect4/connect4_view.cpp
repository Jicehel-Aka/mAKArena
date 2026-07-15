/*  connect4_view.cpp — Interface du Puissance 4 (mAKArena)  */
#include "connect4_board.h"
#include "connect4_search.h"
#include "../../shell/game_module.h"
#include "../../shell/ai_task.h"
#include "../../shell/ui.h"
#include "../../core/graphics.h"
#include "../../core/input.h"
#include "../../core/audio.h"
#include <stdio.h>

namespace shell {
using namespace connect4;
using namespace core;

constexpr int CELL = 28;
constexpr int BW = CELL * WIDTH;              // 196
constexpr int BH = CELL * HEIGHT;             // 168
constexpr int BX = (ui::SCR_W - BW) / 2;
constexpr int BY = ui::MID_Y + (ui::MID_H - BH) / 2 + 6;

static Board      s_b;
static Difficulty s_level = DIFF_NORMAL;
static bool       s_human_red = true;
static int        s_col = 3;
static int        s_last_col = -1;
static Move       s_hist[WIDTH * HEIGHT];
static int        s_n = 0, s_max = 0;
static SearchResult s_ai;
static char       s_msg[40] = "";

static bool my_turn() {
    return (s_b.side_to_move() == RED) == s_human_red;
}

static void c_start(int level, bool human_first) {
    s_b.reset();
    s_level = (Difficulty)((level < 0 || level >= DIFF_COUNT) ? DIFF_NORMAL : level);
    s_human_red = human_first;   // le ROUGE commence toujours
    s_col = 3;
    s_last_col = -1;
    s_n = s_max = 0;
    s_msg[0] = 0;
}

// La recherche fait des make/unmake par millions sur le plateau qu'on lui passe.
// On lui donne une COPIE : sinon la tache de rendu dessine s_b pendant que l'IA
// l'explore, et l'on verrait toutes ses tentatives a l'ecran.
static Board s_ai_board;
static void ai_run() { s_ai_board = s_b; s_ai = search_best_move(s_ai_board, s_level, ai_stop_flag()); }

static void drop(int col) {
    if (!s_b.can_play(col)) { sfx_illegal(); return; }
    if (s_n < WIDTH * HEIGHT) { s_hist[s_n++] = (Move)col; s_max = s_n; }
    s_b.play(col);
    s_last_col = col;
    sfx_move();
}

static void c_update(uint32_t now) {
    (void)now;
    if (s_b.result() != RESULT_ONGOING) return;

    if (ai_take_done()) { if (s_ai.best != NO_MOVE) drop(s_ai.best); return; }

    if (!my_turn()) { if (!ai_busy()) ai_request(ai_run); return; }

    if (input_repeat(Button::Left))  { s_col = (s_col + WIDTH - 1) % WIDTH; sfx_cursor(); }
    if (input_repeat(Button::Right)) { s_col = (s_col + 1) % WIDTH;         sfx_cursor(); }
    // Le stick vertical NE joue PAS : en Puissance 4 on ne choisit qu'une colonne.
    // (Avant, input_repeat(Down) lachait un jeton -> chutes parasites.)
    if (input_was_pressed(Button::A)) drop(s_col);
}

static void c_draw(uint32_t now) {
    (void)now;
    // Le curseur, AU-DESSUS de la grille : c'est la colonne qu'on vise, pas une
    // case. Un jeton fantome montre ou il tombera.
    if (my_turn() && s_b.result() == RESULT_ONGOING) {
        const int cx = BX + s_col * CELL + CELL / 2;
        graphics_fill_rect_raw(BX + s_col * CELL, BY - 16, CELL, 3, ui::C_CURSOR);
        ui::disc(cx, BY - 9, 5, ui::C_CURSOR, ui::C_CURSOR);
    }

    graphics_fill_rect_raw(BX - 3, BY - 3, BW + 6, BH + 6, ui::C_GRID);

    for (int r = 0; r < HEIGHT; ++r) {
        for (int c = 0; c < WIDTH; ++c) {
            const int px = BX + c * CELL;
            const int py = BY + (HEIGHT - 1 - r) * CELL;   // ligne 0 = EN BAS
            graphics_fill_rect_raw(px, py, CELL, CELL, ui::C_BOARD);

            const int v = s_b.cell(c, r);
            if (v < 0) {
                graphics_fill_circle_raw(px + CELL/2, py + CELL/2, CELL/2 - 3, ui::C_BG);
            } else {
                const bool red = (v == RED);
                ui::disc(px + CELL/2, py + CELL/2, CELL/2 - 3,
                         red ? ui::C_LAST : ui::C_CURSOR,
                         red ? ui::C_P1_DARK : ui::C_P2_DARK);
            }
        }
    }
}

static Outcome c_outcome() {
    const GameResult r = s_b.result();
    if (r == RESULT_ONGOING) return OUT_ONGOING;
    if (r == RESULT_DRAW)    return OUT_DRAW;
    const bool red_wins = (r == RESULT_RED_WINS);
    return (red_wins == s_human_red) ? OUT_WIN : OUT_LOSS;
}

static void c_undo() {
    for (int k = 0; k < 2 && s_n > 0; ++k) { s_n--; s_b.undo(s_hist[s_n]); }
    s_last_col = (s_n > 0) ? s_hist[s_n - 1] : -1;
}
static void c_redo() {
    for (int k = 0; k < 2 && s_n < s_max; ++k) { s_b.play(s_hist[s_n]); s_n++; }
    s_last_col = (s_n > 0) ? s_hist[s_n - 1] : -1;
}

static const char* c_status() {
    if (s_msg[0]) return s_msg;
    return i18n::T(my_turn() ? i18n::STR_YOUR_TURN : i18n::STR_THINKING);
}

const GameModule& module_connect4() {
    static const GameModule M = {
        i18n::GAME_CONNECT4, c_start, c_update, c_draw, c_outcome, c_undo, c_redo, c_status
    };
    return M;
}
} // namespace shell
