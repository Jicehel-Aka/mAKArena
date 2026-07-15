/*  breakthrough_view.cpp — Interface de Breakthrough (mAKArena)  */
#include "breakthrough_board.h"
#include "breakthrough_search.h"
#include "../../shell/game_module.h"
#include "../../shell/ai_task.h"
#include "../../shell/ui.h"
#include "../../core/graphics.h"
#include "../../core/input.h"
#include "../../core/audio.h"
#include <stdio.h>

namespace shell {
using namespace breakthrough;
using namespace core;

constexpr int CELL = 24;
constexpr int BW = CELL * 8;
constexpr int BX = (ui::SCR_W - BW) / 2;
constexpr int BY = ui::MID_Y + (ui::MID_H - BW) / 2;

static Board        s_b;
static Difficulty   s_level = DIFF_NORMAL;
static Side         s_human = WHITE;
static int          s_cursor = 48;
static int          s_sel = -1;
static bool         s_targets[64];
static Move         s_hist[200];
static UndoInfo     s_undo[200];
static int          s_n = 0, s_max = 0;
static SearchResult s_ai;

static void refresh() {
    for (int i = 0; i < 64; ++i) s_targets[i] = false;
    if (s_sel < 0) return;
    MoveList l; s_b.generate_moves(l);
    for (int i = 0; i < l.count; ++i)
        if (l[i].from == s_sel) s_targets[l[i].to] = true;
}

static void b_start(int level, bool human_first) {
    s_b.reset();
    s_level  = (Difficulty)((level < 0 || level >= DIFF_COUNT) ? DIFF_NORMAL : level);
    s_human  = human_first ? WHITE : BLACK;     // le blanc commence
    s_cursor = (s_human == WHITE) ? 48 : 8;
    s_sel = -1;
    s_n = s_max = 0;
    refresh();
}

// Recherche sur une COPIE : sinon la tache de rendu dessine s_b pendant que
// l'IA l'explore, et l'on verrait toutes ses tentatives a l'ecran.
static Board s_ai_board;
static void ai_run() { s_ai_board = s_b; s_ai = search_best_move(s_ai_board, s_level, ai_stop_flag()); }

static void apply(Move m) {
    const bool cap = (s_b.at(m.to) != EMPTY);
    if (s_n < 200) { s_hist[s_n] = m; s_b.make_move(m, s_undo[s_n]); s_n++; s_max = s_n; }
    s_sel = -1;
    refresh();
    if (cap) sfx_capture(); else sfx_move();
}

static void b_update(uint32_t now) {
    (void)now;
    if (s_b.is_over()) return;
    if (ai_take_done()) { if (!is_null(s_ai.best)) apply(s_ai.best); return; }
    if (s_b.side_to_move() != s_human) { if (!ai_busy()) ai_request(ai_run); return; }

    int x = s_cursor % 8, y = s_cursor / 8;
    if (input_repeat(Button::Left))  { x = (x + 7) & 7; sfx_cursor(); }
    if (input_repeat(Button::Right)) { x = (x + 1) & 7; sfx_cursor(); }
    if (input_repeat(Button::Up))    { y = (y + 7) & 7; sfx_cursor(); }
    if (input_repeat(Button::Down))  { y = (y + 1) & 7; sfx_cursor(); }
    s_cursor = y * 8 + x;

    const uint8_t me = (s_human == WHITE) ? W_PAWN : B_PAWN;

    if (input_was_pressed(Button::B)) { s_sel = -1; refresh(); sfx_cancel(); }

    if (input_was_pressed(Button::A)) {
        if (s_sel < 0) {
            if (s_b.at(s_cursor) == me) { s_sel = s_cursor; refresh(); sfx_select(); }
            else sfx_illegal();
        } else if (s_targets[s_cursor]) {
            apply({ (uint8_t)s_sel, (uint8_t)s_cursor });
        } else if (s_b.at(s_cursor) == me) {
            s_sel = s_cursor; refresh(); sfx_select();
        } else sfx_illegal();
    }
}

static void b_draw(uint32_t now) {
    (void)now;
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) {
            const int i = y * 8 + x;
            const int px = BX + x * CELL, py = BY + y * CELL;
            graphics_fill_rect_raw(px, py, CELL, CELL,
                                   ((x + y) & 1) ? ui::C_BOARD : ui::C_BOARD_ALT);

            const uint8_t p = s_b.at(i);
            if (p != EMPTY)
                ui::disc(px + CELL/2, py + CELL/2, CELL/2 - 3,
                         (p == W_PAWN) ? ui::C_P2 : ui::C_P1,
                         (p == W_PAWN) ? ui::C_P2_DARK : ui::C_P1_DARK);

            // Marqueur APRES le pion : sur une case OCCUPEE (donc une capture,
            // le coup le plus interessant), un simple liseré serait invisible.
            if (s_targets[i]) {
                if (p != EMPTY) {
                    graphics_draw_rect_raw(px,     py,     CELL,     CELL,     ui::C_LAST);
                    graphics_draw_rect_raw(px + 1, py + 1, CELL - 2, CELL - 2, ui::C_LAST);
                } else {
                    graphics_fill_circle_raw(px + CELL/2, py + CELL/2, 3, ui::C_TARGET);
                }
            }
            if (i == s_sel)
                graphics_draw_rect_raw(px, py, CELL, CELL, ui::C_ACCENT);
            if (i == s_cursor && s_b.side_to_move() == s_human) {
                graphics_draw_rect_raw(px,     py,     CELL,     CELL,     ui::C_CURSOR);
                graphics_draw_rect_raw(px + 1, py + 1, CELL - 2, CELL - 2, ui::C_CURSOR);
            }
        }
}

static Outcome b_outcome() {
    const GameResult r = s_b.result();
    if (r == RESULT_ONGOING) return OUT_ONGOING;
    const bool white_wins = (r == RESULT_WHITE_WINS);
    return (white_wins == (s_human == WHITE)) ? OUT_WIN : OUT_LOSS;
}

static void b_undo() {
    for (int k = 0; k < 2 && s_n > 0; ++k) { s_n--; s_b.unmake_move(s_hist[s_n], s_undo[s_n]); }
    s_sel = -1; refresh();
}
static void b_redo() {
    for (int k = 0; k < 2 && s_n < s_max; ++k) { s_b.make_move(s_hist[s_n], s_undo[s_n]); s_n++; }
    s_sel = -1; refresh();
}

static const char* b_status() {
    static char b[48];
    snprintf(b, sizeof b, "%d - %d", s_b.count(s_human), s_b.count(other(s_human)));
    return b;
}

const GameModule& module_breakthrough() {
    static const GameModule M = {
        i18n::GAME_BREAK, b_start, b_update, b_draw, b_outcome, b_undo, b_redo, b_status
    };
    return M;
}
} // namespace shell
