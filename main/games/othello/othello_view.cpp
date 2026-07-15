/*
  othello_view.cpp — Interface d'Othello (mAKArena)
*/
#include "othello_board.h"
#include "othello_search.h"
#include "../../shell/game_module.h"
#include "../../shell/ai_task.h"
#include "../../shell/ui.h"
#include "../../core/graphics.h"
#include "../../core/input.h"
#include "../../core/audio.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

namespace shell {

using namespace othello;
using namespace core;

constexpr int CELL = 24;
constexpr int BW   = CELL * 8;                       // 192
constexpr int BX   = (ui::SCR_W - BW) / 2;
constexpr int BY   = ui::MID_Y + (ui::MID_H - BW) / 2;

static Board      s_b;
static Difficulty s_level = DIFF_NORMAL;
static Color      s_human = BLACK;
static int        s_cursor = 0;
static uint64_t   s_legal  = 0;
static Move       s_last   = PASS;
static char       s_msg[40] = "";
static uint32_t   s_msg_until = 0;

// Historique pour defaire / refaire.
static Move     s_hist[64];
static UndoInfo s_undo[64];
static int      s_n = 0, s_max = 0;

static SearchResult s_ai_res;

// --- Animation de retournement -------------------------------------------
// Un coup retourne des pions ; on les montre pivoter au lieu de sauter d'une
// couleur a l'autre. Purement visuel : la logique du plateau, elle, est deja
// a jour des qu'apply() a rendu la main.
constexpr uint32_t FLIP_MS = 420;
static uint64_t s_flip_mask  = 0;      // pions en train de se retourner
static Color    s_flip_to    = BLACK;  // couleur finale des retournes
static Color    s_flip_from  = WHITE;  // couleur de depart
static uint32_t s_anim_start = 0;
static uint32_t s_anim_until = 0;

static inline bool anim_active(uint32_t now) { return now < s_anim_until; }

static void refresh() { s_legal = s_b.legal_mask(); }

static void say(const char* m, uint32_t now) {
    snprintf(s_msg, sizeof s_msg, "%s", m);
    s_msg_until = now + 2000;
}

static void o_start(int level, bool human_first) {
    s_b.set_startpos();
    s_level  = (Difficulty)((level < 0 || level >= DIFF_COUNT) ? DIFF_NORMAL : level);
    s_human  = human_first ? BLACK : WHITE;   // les noirs commencent toujours
    s_cursor = 26;                            // c4, un des 4 coups d'ouverture
    s_n = s_max = 0;
    s_last = PASS;
    s_msg[0] = 0;
    refresh();
}

// Recherche sur une COPIE : sinon la tache de rendu dessine s_b pendant que l'IA
// fait ses make/unmake, et l'on voit toute la recherche explorer l'arbre.
static Board s_ai_board;
static void ai_run() { s_ai_board = s_b; s_ai_res = search_best_move(s_ai_board, s_level, ai_stop_flag()); }

static void apply(Move m, uint32_t now) {
    const uint64_t old_black = s_b.pieces(BLACK);   // avant le coup
    if (s_n < 64) {
        s_hist[s_n] = m;
        s_b.make_move(m, s_undo[s_n]);
        s_n++;
        s_max = s_n;
    }
    s_last = m;
    if (m == PASS) {
        say(i18n::T(s_b.side_to_move() == s_human ? i18n::STR_AI_PASS
                                                  : i18n::STR_PASS), now);
    } else {
        // Les cases dont l'occupation-noire a change = retournements + pose.
        // Un retournement bascule toujours l'occupation-noire, dans les deux
        // sens ; on exclut la case posee, traitee a part.
        const uint64_t place = 1ULL << m;
        s_flip_mask  = (old_black ^ s_b.pieces(BLACK)) & ~place;
        s_flip_to    = opposite(s_b.side_to_move());   // le camp qui vient de jouer
        s_flip_from  = s_b.side_to_move();
        s_anim_start = now;
        s_anim_until = now + FLIP_MS;
        sfx_move();
    }
    refresh();
}

static void o_update(uint32_t now) {
    if (now >= s_msg_until) s_msg[0] = 0;
    if (s_b.is_game_over()) return;

    // Tant que des pions se retournent, on ne joue ni ne lance l'IA : le coup
    // reste lisible avant le suivant.
    if (anim_active(now)) return;

    if (ai_take_done()) { apply(s_ai_res.best, now); return; }

    const bool mine = (s_b.side_to_move() == s_human);

    if (!mine) {
        if (!ai_busy()) ai_request(ai_run);
        return;
    }

    // Passage force : le joueur n'a aucun coup.
    if (s_legal == 0) {
        if (input_was_pressed(Button::A)) apply(PASS, now);
        say(i18n::T(i18n::STR_PASS), now);
        return;
    }

    int x = s_cursor & 7, y = s_cursor >> 3;
    if (input_repeat(Button::Left))  { x = (x + 7) & 7; sfx_cursor(); }
    if (input_repeat(Button::Right)) { x = (x + 1) & 7; sfx_cursor(); }
    if (input_repeat(Button::Up))    { y = (y + 7) & 7; sfx_cursor(); }
    if (input_repeat(Button::Down))  { y = (y + 1) & 7; sfx_cursor(); }
    s_cursor = y * 8 + x;

    if (input_was_pressed(Button::A)) {
        if (s_legal & (1ULL << s_cursor)) apply((Move)s_cursor, now);
        else { sfx_illegal(); say(i18n::T(i18n::STR_ILLEGAL), now); }
    }
}

// Disque ecrase horizontalement (largeur x wscale, hauteur pleine) : c'est
// l'image d'un jeton vu de trois-quarts pendant qu'il pivote. Faute de
// primitive d'ellipse, on trace ligne par ligne.
static void flip_disc(int cx, int cy, int r, float wscale, uint16_t color) {
    if (wscale < 0.0f) wscale = -wscale;
    for (int dy = -r; dy <= r; ++dy) {
        const float t  = (float)dy / (float)r;
        const int   hw = (int)(wscale * r * sqrtf(1.0f - t * t) + 0.5f);
        if (hw > 0) graphics_hline_raw(cx - hw, cy + dy, 2 * hw + 1, color);
    }
}

static void o_draw(uint32_t now) {
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            const int sq = y * 8 + x;
            const int px = BX + x * CELL, py = BY + y * CELL;

            graphics_fill_rect_raw(px, py, CELL, CELL,
                                   ((x + y) & 1) ? ui::C_BOARD : ui::C_BOARD_ALT);
            graphics_draw_rect_raw(px, py, CELL, CELL, ui::C_GRID);

            const uint64_t bit = 1ULL << sq;
            const int dcx = px + CELL/2, dcy = py + CELL/2, dr = CELL/2 - 3;

            if (anim_active(now) && (s_flip_mask & bit)) {
                // Retournement : le jeton s'ecrase jusqu'a une arete verticale a
                // mi-course, moment ou il change de couleur, puis se redeploie.
                const float ft = (float)(now - s_anim_start) / (float)FLIP_MS; // 0..1
                const Color c  = (ft < 0.5f) ? s_flip_from : s_flip_to;
                const float w  = fabsf(cosf(3.14159265f * ft));                // 1->0->1
                flip_disc(dcx, dcy, dr, w, (c == BLACK) ? ui::C_P1 : ui::C_P2);
            }
            else if (s_b.pieces(BLACK) & bit)
                ui::disc(dcx, dcy, dr, ui::C_P1, ui::C_P1_DARK);
            else if (s_b.pieces(WHITE) & bit)
                ui::disc(dcx, dcy, dr, ui::C_P2, ui::C_P2_DARK);
            else if (!anim_active(now) && (s_legal & bit) && s_b.side_to_move() == s_human)
                // Pastille au centre : le sprite ne peut pas la masquer (il n'y en
                // a pas), et elle ne se confond pas avec le feutre.
                graphics_fill_circle_raw(dcx, dcy, 3, ui::C_TARGET);

            if (s_last != PASS && sq == s_last)
                graphics_draw_rect_raw(px + 1, py + 1, CELL - 2, CELL - 2, ui::C_LAST);

            if (sq == s_cursor && s_b.side_to_move() == s_human) {
                graphics_draw_rect_raw(px,     py,     CELL,     CELL,     ui::C_CURSOR);
                graphics_draw_rect_raw(px + 1, py + 1, CELL - 2, CELL - 2, ui::C_CURSOR);
            }
        }
    }
}

static Outcome o_outcome() {
    if (!s_b.is_game_over()) return OUT_ONGOING;
    const GameResult r = s_b.result();
    if (r == RESULT_DRAW) return OUT_DRAW;
    const bool black_wins = (r == RESULT_BLACK_WINS);
    return (black_wins == (s_human == BLACK)) ? OUT_WIN : OUT_LOSS;
}

// Defaire : on annule DEUX coups (le sien et la reponse de l'IA), sinon le trait
// reviendrait a l'IA qui rejouerait aussitot.
static void o_undo() {
    for (int k = 0; k < 2 && s_n > 0; ++k) {
        s_n--;
        s_b.unmake_move(s_hist[s_n], s_undo[s_n]);
        if (s_b.side_to_move() == s_human) break;
    }
    s_last = (s_n > 0) ? s_hist[s_n - 1] : PASS;
    refresh();
}
static void o_redo() {
    for (int k = 0; k < 2 && s_n < s_max; ++k) {
        s_b.make_move(s_hist[s_n], s_undo[s_n]);
        s_n++;
        if (s_b.side_to_move() == s_human) break;
    }
    s_last = (s_n > 0) ? s_hist[s_n - 1] : PASS;
    refresh();
}

static const char* o_status() {
    static char b[48];
    if (s_msg[0]) return s_msg;
    snprintf(b, sizeof b, "%s %d  -  %s %d",
             s_human == BLACK ? "*" : "o", s_b.count(BLACK),
             s_human == WHITE ? "*" : "o", s_b.count(WHITE));
    return b;
}

const GameModule& module_othello() {
    static const GameModule M = {
        i18n::GAME_OTHELLO, o_start, o_update, o_draw, o_outcome, o_undo, o_redo, o_status
    };
    return M;
}

} // namespace shell
