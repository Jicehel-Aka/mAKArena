/*  gomoku_view.cpp — Interface du Gomoku (mAKArena)  */
#include "gomoku_board.h"
#include "gomoku_search.h"
#include "../../shell/game_module.h"
#include "../../shell/ai_task.h"
#include "../../shell/ui.h"
#include "../../core/graphics.h"
#include "../../core/input.h"
#include "../../core/audio.h"
#include <stdio.h>

namespace shell {
using namespace gomoku;
using namespace core;

constexpr int CELL = 13;
constexpr int BW   = CELL * SIZE;               // 195
constexpr int BX   = (ui::SCR_W - BW) / 2;
constexpr int BY   = ui::MID_Y + (ui::MID_H - BW) / 2;

static Board        s_b;
static Difficulty   s_level = DIFF_NORMAL;
static gomoku::Color s_human = BLACK;
static int          s_cx = SIZE / 2, s_cy = SIZE / 2;
static Move         s_hist[CELLS];
static int          s_n = 0, s_max = 0;
static SearchResult s_ai;

static void g_start(int level, bool human_first) {
    s_b.reset();
    s_level = (Difficulty)((level < 0 || level >= DIFF_COUNT) ? DIFF_NORMAL : level);
    s_human = human_first ? BLACK : WHITE;     // les noirs commencent
    s_cx = s_cy = SIZE / 2;
    s_n = s_max = 0;
}

// Recherche sur une COPIE : sinon la tache de rendu dessine s_b pendant que
// l'IA l'explore, et l'on verrait toutes ses tentatives a l'ecran.
static Board s_ai_board;
static void ai_run() { s_ai_board = s_b; s_ai = search_best_move(s_ai_board, s_level, ai_stop_flag()); }

static void place(Move m) {
    if (s_b.at(m) != EMPTY) { sfx_illegal(); return; }
    if (s_n < CELLS) { s_hist[s_n++] = m; s_max = s_n; }
    s_b.play(m);
    sfx_move();
}

static void g_update(uint32_t now) {
    (void)now;
    if (s_b.result() != RESULT_ONGOING) return;
    if (ai_take_done()) { if (s_ai.best != NO_MOVE) place(s_ai.best); return; }

    if (s_b.side_to_move() != s_human) { if (!ai_busy()) ai_request(ai_run); return; }

    if (input_repeat(Button::Left))  { s_cx = (s_cx + SIZE - 1) % SIZE; sfx_cursor(); }
    if (input_repeat(Button::Right)) { s_cx = (s_cx + 1) % SIZE;        sfx_cursor(); }
    if (input_repeat(Button::Up))    { s_cy = (s_cy + SIZE - 1) % SIZE; sfx_cursor(); }
    if (input_repeat(Button::Down))  { s_cy = (s_cy + 1) % SIZE;        sfx_cursor(); }

    if (input_was_pressed(Button::A)) place((Move)(s_cy * SIZE + s_cx));
}

static void g_draw(uint32_t now) {
    (void)now;
    graphics_fill_rect_raw(BX - 4, BY - 4, BW + 8, BW + 8, ui::C_BOARD);

    // Le gomoku se joue sur les INTERSECTIONS, pas dans les cases : on trace donc
    // une grille de lignes, et les pierres se posent DESSUS.
    for (int i = 0; i < SIZE; ++i) {
        const int p = i * CELL + CELL / 2;
        graphics_draw_line_raw(BX + CELL/2, BY + p, BX + BW - CELL/2, BY + p, ui::C_GRID);
        graphics_draw_line_raw(BX + p, BY + CELL/2, BX + p, BY + BW - CELL/2, ui::C_GRID);
    }

    for (int y = 0; y < SIZE; ++y)
        for (int x = 0; x < SIZE; ++x) {
            const gomoku::Color c = s_b.at(x, y);
            if (c == EMPTY) continue;
            const int px = BX + x * CELL + CELL/2;
            const int py = BY + y * CELL + CELL/2;
            ui::disc(px, py, CELL/2 - 1,
                     (c == BLACK) ? ui::C_P1 : ui::C_P2,
                     (c == BLACK) ? ui::C_P1_DARK : ui::C_P2_DARK);
        }

    const Move last = s_b.last_move();
    if (last != NO_MOVE) {
        const int px = BX + (last % SIZE) * CELL + CELL/2;
        const int py = BY + (last / SIZE) * CELL + CELL/2;
        graphics_draw_rect_raw(px - 3, py - 3, 6, 6, ui::C_LAST);
    }

    if (s_b.side_to_move() == s_human && s_b.result() == RESULT_ONGOING) {
        const int px = BX + s_cx * CELL, py = BY + s_cy * CELL;
        graphics_draw_rect_raw(px, py, CELL, CELL, ui::C_CURSOR);
    }
}

static Outcome g_outcome() {
    const GameResult r = s_b.result();
    if (r == RESULT_ONGOING) return OUT_ONGOING;
    if (r == RESULT_DRAW)    return OUT_DRAW;
    const bool black_wins = (r == RESULT_BLACK_WINS);
    return (black_wins == (s_human == BLACK)) ? OUT_WIN : OUT_LOSS;
}

static void g_undo() { for (int k = 0; k < 2 && s_n > 0; ++k) { s_n--; s_b.undo(s_hist[s_n]); } }
static void g_redo() { for (int k = 0; k < 2 && s_n < s_max; ++k) { s_b.play(s_hist[s_n]); s_n++; } }

static const char* g_status() {
    return i18n::T((s_b.side_to_move() == s_human) ? i18n::STR_YOUR_TURN : i18n::STR_THINKING);
}

const GameModule& module_gomoku() {
    static const GameModule M = {
        i18n::GAME_GOMOKU, g_start, g_update, g_draw, g_outcome, g_undo, g_redo, g_status
    };
    return M;
}
} // namespace shell
