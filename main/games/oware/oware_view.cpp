/*  oware_view.cpp — Interface de l'Awale (mAKArena)
    Le seul jeu de la collection qui n'a pas de grille : douze trous en anneau. */
#include "oware_board.h"
#include "oware_search.h"
#include "../../shell/game_module.h"
#include "../../shell/ai_task.h"
#include "../../shell/ui.h"
#include "../../core/graphics.h"
#include "../../core/input.h"
#include "../../core/audio.h"
#include <stdio.h>

namespace shell {
using namespace oware;
using namespace core;

constexpr int PW = 44, PH = 52;                        // trou
constexpr int BX = (ui::SCR_W - PW * 6) / 2;
constexpr int BY = ui::MID_Y + 34;

static Board        s_b;
static Difficulty   s_level = DIFF_NORMAL;
static Player       s_human = SOUTH;                   // le joueur est EN BAS
static int          s_cursor = 6;
static Move         s_hist[220];
static UndoInfo     s_undo[220];
static int          s_n = 0, s_max = 0;
static SearchResult s_ai;
static char         s_msg[44] = "";
static uint32_t     s_msg_until = 0;

static void say(const char* m, uint32_t now) { snprintf(s_msg, sizeof s_msg, "%s", m); s_msg_until = now + 2000; }

static void w_start(int level, bool human_first) {
    s_b.reset();
    s_level  = (Difficulty)((level < 0 || level >= DIFF_COUNT) ? DIFF_NORMAL : level);
    // Le NORD commence toujours. Si le joueur veut commencer, il est au Nord.
    s_human  = human_first ? NORTH : SOUTH;
    s_cursor = (s_human == NORTH) ? 0 : 6;
    s_n = s_max = 0;
    s_msg[0] = 0;
}

// Recherche sur une COPIE : sinon la tache de rendu dessine s_b pendant que
// l'IA l'explore, et l'on verrait toutes ses tentatives a l'ecran.
static Board s_ai_board;
static void ai_run() { s_ai_board = s_b; s_ai = search_best_move(s_ai_board, s_level, ai_stop_flag()); }

static void play(Move m, uint32_t now) {
    const int h = s_b.harvest_preview(m);
    if (s_n < 220) { s_hist[s_n] = m; s_b.make_move(m, s_undo[s_n]); s_n++; s_max = s_n; }
    if (h > 0) { sfx_capture(); char b[40]; snprintf(b, sizeof b, "+%d", h); say(b, now); }
    else       sfx_move();
}

static void w_update(uint32_t now) {
    if (now >= s_msg_until) s_msg[0] = 0;
    if (s_b.is_over()) return;
    if (ai_take_done()) { if (s_ai.best != NO_MOVE) play(s_ai.best, now); return; }

    if (s_b.side_to_move() != s_human) { if (!ai_busy()) ai_request(ai_run); return; }

    // Le curseur ne se deplace que sur SES trous.
    const int base = (s_human == NORTH) ? 0 : PITS_SIDE;
    int i = s_cursor - base;
    if (input_repeat(Button::Left))  { i = (i + PITS_SIDE - 1) % PITS_SIDE; sfx_cursor(); }
    if (input_repeat(Button::Right)) { i = (i + 1) % PITS_SIDE;             sfx_cursor(); }
    s_cursor = base + i;

    if (input_was_pressed(Button::A)) {
        MoveList l; s_b.generate_moves(l);
        bool legal = false;
        for (int k = 0; k < l.count; ++k) if (l[k] == s_cursor) legal = true;
        if (legal) play((Move)s_cursor, now);
        else { sfx_illegal(); say(i18n::T(i18n::STR_ILLEGAL), now); }
    }
}

// Les graines : de petits points, disposes en grille dans le trou. Au-dela de 12,
// on ecrit le nombre — mieux vaut un chiffre lisible qu'une bouillie de points.
static void draw_pit(int px, int py, int n, bool cursor, bool mine, bool playable) {
    graphics_fill_rect_raw(px + 2, py + 2, PW - 4, PH - 4,
                           mine ? ui::C_BOARD : ui::C_BOARD_ALT);
    graphics_draw_rect_raw(px + 2, py + 2, PW - 4, PH - 4, ui::C_GRID);

    if (playable) graphics_draw_rect_raw(px + 4, py + 4, PW - 8, PH - 8, ui::C_TARGET);
    if (cursor) {
        graphics_draw_rect_raw(px,     py,     PW,     PH,     ui::C_CURSOR);
        graphics_draw_rect_raw(px + 1, py + 1, PW - 2, PH - 2, ui::C_CURSOR);
    }

    if (n == 0) return;

    if (n <= 12) {
        for (int k = 0; k < n; ++k) {
            const int cx = px + 10 + (k % 4) * 8;
            const int cy = py + 12 + (k / 4) * 10;
            ui::disc(cx, cy, 3, ui::C_ACCENT, ui::C_P1_DARK);
        }
    } else {
        char b[12];   // un int tient dans 11 caracteres + le zero final
        snprintf(b, sizeof b, "%d", n);
        graphics_draw_text_raw(px + PW/2 - graphics_text_width(b)/2, py + PH/2 - 4,
                               b, ui::C_TEXT);
    }
}

static void w_draw(uint32_t now) {
    (void)now;
    MoveList l; s_b.generate_moves(l);
    const bool mine = (s_b.side_to_move() == s_human);

    // NORD en haut, SUD en bas — et le joueur est TOUJOURS en bas, quel que soit
    // le camp qu'il a. On retourne donc l'affichage s'il joue au Nord.
    for (int row = 0; row < 2; ++row) {
        for (int c = 0; c < PITS_SIDE; ++c) {
            // Rangee du bas = le camp du joueur.
            const Player p = (row == 1) ? s_human : opponent(s_human);
            const int idx = (p == NORTH) ? c : (PITS_SIDE + c);

            // Le semis tourne dans un sens : la rangee du HAUT se lit a l'envers.
            const int col = (row == 0) ? (PITS_SIDE - 1 - c) : c;
            const int px = BX + col * PW;
            const int py = BY + row * (PH + 6);

            bool playable = false;
            if (mine && p == s_human)
                for (int k = 0; k < l.count; ++k) if (l[k] == idx) playable = true;

            draw_pit(px, py, s_b.seeds(idx),
                     (idx == s_cursor && mine), (p == s_human), playable);
        }
    }

    // Les greniers.
    char b[24];
    snprintf(b, sizeof b, "%d", s_b.score(opponent(s_human)));
    graphics_draw_text_raw(BX - 22, BY + 20, b, ui::C_TEXT);
    snprintf(b, sizeof b, "%d", s_b.score(s_human));
    graphics_draw_text_raw(BX + PW * 6 + 6, BY + PH + 26, b, ui::C_ACCENT);
}

static Outcome w_outcome() {
    const GameResult r = s_b.result();
    if (r == RESULT_ONGOING) return OUT_ONGOING;
    if (r == RESULT_DRAW)    return OUT_DRAW;
    const bool north_wins = (r == RESULT_NORTH_WINS);
    return (north_wins == (s_human == NORTH)) ? OUT_WIN : OUT_LOSS;
}

static void w_undo() {
    for (int k = 0; k < 2 && s_n > 0; ++k) { s_n--; s_b.unmake_move(s_undo[s_n]); }
}
static void w_redo() {
    for (int k = 0; k < 2 && s_n < s_max; ++k) { UndoInfo u; s_b.make_move(s_hist[s_n], u); s_undo[s_n] = u; s_n++; }
}

static const char* w_status() {
    static char b[48];
    if (s_msg[0]) return s_msg;
    snprintf(b, sizeof b, "%d - %d   (25)", s_b.score(s_human), s_b.score(opponent(s_human)));
    return b;
}

const GameModule& module_oware() {
    static const GameModule M = {
        i18n::GAME_OWARE, w_start, w_update, w_draw, w_outcome, w_undo, w_redo, w_status
    };
    return M;
}
} // namespace shell
