/*
  breakthrough_search.cpp — Breakthrough (mAKArena)

  L'EVALUATION tient en deux idees, et la seconde est celle qui compte :

    1. Le MATERIEL. Un pion de plus, c'est un pion de plus.

    2. L'AVANCEMENT, et il est EXPONENTIEL. Un pion a une case du but n'est pas
       « un peu mieux » qu'un pion au milieu : c'est une MENACE DE VICTOIRE.
       Une echelle lineaire ferait echanger un pion sur le point de percer contre
       deux pions au fond — ce qui perd la partie sur-le-champ.

  D'ou la table ADVANCE ci-dessous, dont les paliers explosent sur la fin.
*/
#include "breakthrough_search.h"
#include <string.h>
#include <time.h>

namespace breakthrough {

static const DifficultySettings DIFFS[DIFF_COUNT] = {
    { "Simple",    2,  300, 30 },
    { "Normal",    5,  900,  8 },
    { "Difficile", 8, 2500,  0 },
};
const DifficultySettings& difficulty_settings(Difficulty d) {
    return DIFFS[(d < DIFF_COUNT) ? d : DIFF_NORMAL];
}

static uint32_t default_clock() { return (uint32_t)((uint64_t)clock() * 1000ULL / CLOCKS_PER_SEC); }
static ClockFn g_clock = default_clock;
void search_set_clock(ClockFn fn) { g_clock = fn ? fn : default_clock; }
static float g_scale = 1.0f;
void search_set_time_scale(float s) { g_scale = (s > 0) ? s : 1.0f; }
static uint32_t g_rng = 0xBEEF1234u;
void search_seed(uint32_t s) { g_rng = s ? s : 1u; }
static inline uint32_t rnd() { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return g_rng; }
static inline uint32_t rnd_below(uint32_t n) { return n ? (rnd() % n) : 0; }

constexpr int WIN = 100000;

// Valeur d'un pion selon la distance a son but. Les paliers EXPLOSENT sur la fin :
// un pion a une case du but est une menace de victoire, pas « un bon pion ».
static const int ADVANCE[8] = { 0, 6, 14, 26, 45, 90, 250, 900 };

int evaluate(const Board& b) {
    const Side me = b.side_to_move();
    int s = 0;

    for (int y = 0; y < SIZE; ++y)
        for (int x = 0; x < SIZE; ++x) {
            const uint8_t p = b.at(x, y);
            if (p == EMPTY) continue;

            const Side owner = (p == W_PAWN) ? WHITE : BLACK;
            // Progression : 0 = a la maison, 7 = arrive.
            const int adv = (owner == WHITE) ? (7 - y) : y;

            int v = 100 + ADVANCE[adv];

            // Un pion protege par un des siens en diagonale arriere vaut plus :
            // le prendre coute un pion. Un pion isole tombe.
            const int by = (owner == WHITE) ? y + 1 : y - 1;
            if (by >= 0 && by < SIZE) {
                if (x > 0        && b.at(x - 1, by) == p) v += 20;
                if (x < SIZE - 1 && b.at(x + 1, by) == p) v += 20;
            }

            s += (owner == me) ? v : -v;
        }
    return s;
}

static uint32_t g_nodes = 0, g_start = 0, g_limit = 0;
static bool g_stopped = false;
static volatile bool* g_ext = nullptr;

static inline bool time_up() {
    if ((g_nodes & 1023u) != 0) return g_stopped;
    if (g_ext && *g_ext) { g_stopped = true; return true; }
    if (g_limit && (g_clock() - g_start) >= g_limit) { g_stopped = true; return true; }
    return g_stopped;
}

static int negamax(Board& b, int depth, int alpha, int beta) {
    g_nodes++;
    if (time_up()) return 0;

    const GameResult r = b.result();
    if (r != RESULT_ONGOING) {
        const bool i_win = (r == RESULT_WHITE_WINS) == (b.side_to_move() == WHITE);
        return i_win ? (WIN - depth) : (-WIN + depth);
    }
    if (depth <= 0) return evaluate(b);

    MoveList l;
    b.generate_moves(l);
    if (l.count == 0) return -WIN + depth;

    // Tri : les CAPTURES d'abord, puis les coups qui avancent le plus.
    int16_t ord[MAX_MOVES];
    for (int i = 0; i < l.count; ++i) {
        const bool cap = (b.at(l[i].to) != EMPTY);
        const int  ty  = l[i].to / SIZE;
        const int  adv = (b.side_to_move() == WHITE) ? (7 - ty) : ty;
        ord[i] = (int16_t)((cap ? 1000 : 0) + adv * 10);
    }

    int best = -WIN * 2;
    UndoInfo u;

    for (int i = 0; i < l.count; ++i) {
        int bi = i;
        for (int j = i + 1; j < l.count; ++j) if (ord[j] > ord[bi]) bi = j;
        if (bi != i) {
            Move t = l.moves[i]; l.moves[i] = l.moves[bi]; l.moves[bi] = t;
            int16_t s2 = ord[i]; ord[i] = ord[bi]; ord[bi] = s2;
        }

        b.make_move(l[i], u);
        const int s = -negamax(b, depth - 1, -beta, -alpha);
        b.unmake_move(l[i], u);

        if (g_stopped) return 0;
        if (s > best) {
            best = s;
            if (s > alpha) alpha = s;
            if (alpha >= beta) break;
        }
    }
    return best;
}

SearchResult search_best_move(Board& b, Difficulty d, volatile bool* stop) {
    const DifficultySettings& cfg = difficulty_settings(d);
    SearchResult res;

    g_nodes = 0; g_stopped = false; g_ext = stop;
    g_start = g_clock();
    g_limit = (uint32_t)(cfg.time_ms * g_scale);
    if (g_limit < 20) g_limit = 20;

    MoveList l;
    b.generate_moves(l);
    if (l.count == 0) return res;
    if (l.count == 1) { res.best = l[0]; return res; }

    if (cfg.blunder_pct > 0 && (int)rnd_below(100) < cfg.blunder_pct) {
        res.best = l[rnd_below((uint32_t)l.count)];
        return res;
    }

    int best_score = -WIN * 2;
    Move best = l[0];
    UndoInfo u;
    for (int i = 0; i < l.count; ++i) {
        b.make_move(l[i], u);
        const int s = -negamax(b, cfg.max_depth - 1, -WIN * 2, WIN * 2);
        b.unmake_move(l[i], u);
        if (g_stopped) break;
        if (s > best_score) { best_score = s; best = l[i]; }
    }

    res.best = best; res.score = best_score; res.depth = cfg.max_depth; res.nodes = g_nodes;
    return res;
}

} // namespace breakthrough
