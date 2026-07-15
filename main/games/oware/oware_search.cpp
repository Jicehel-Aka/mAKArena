/*
===============================================================================
  oware_search.cpp — Oware (mAKArena)
-------------------------------------------------------------------------------
  L'EVALUATION DE L'AWALE tient en trois idees, et la premiere est evidente :

    1. LES GRAINES RECOLTEES. C'est le score. 25 sur 48 et la partie est finie.
       Rien ne compte autant.

    2. LES GRAINES QU'ON A EN MAIN. Des graines de son cote, ce sont des coups
       possibles. Un camp presque vide est un camp qui subit.

    3. LA VULNERABILITE. Un trou adverse contenant 1 ou 2 graines est une PROIE :
       une graine de plus et il passe a 2 ou 3, donc il devient recoltable.
       Symetriquement, avoir soi-meme des trous a 1 ou 2 graines, c'est s'offrir.

  L'awale est un jeu de comptage, pas de position : une evaluation sobre y suffit,
  et c'est la profondeur qui fait la difference.
===============================================================================
*/
#include "oware_search.h"
#include <string.h>
#include <time.h>

namespace oware {

static const DifficultySettings DIFFS[DIFF_COUNT] = {
    { "Simple",     3,  300, 30 },
    { "Normal",     7,  800,  8 },
    { "Difficile", 12, 2500,  0 },
};
const DifficultySettings& difficulty_settings(Difficulty d) {
    return DIFFS[(d < DIFF_COUNT) ? d : DIFF_NORMAL];
}

static uint32_t default_clock() { return (uint32_t)((uint64_t)clock() * 1000ULL / CLOCKS_PER_SEC); }
static ClockFn g_clock = default_clock;
void search_set_clock(ClockFn fn) { g_clock = fn ? fn : default_clock; }

static float g_scale = 1.0f;
void search_set_time_scale(float s) { g_scale = (s > 0) ? s : 1.0f; }

static uint32_t g_rng = 0xA1B2C3D4u;
void search_seed(uint32_t s) { g_rng = s ? s : 1u; }
static inline uint32_t rnd() { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return g_rng; }
static inline uint32_t rnd_below(uint32_t n) { return n ? (rnd() % n) : 0; }

int evaluate(const Board& b) {
    const Player me  = b.side_to_move();
    const Player opp = opponent(me);

    // 1. Le score : c'est LUI qui gagne la partie.
    int s = (b.score(me) - b.score(opp)) * 100;

    // 2. Les graines de son cote : ce sont des coups a venir.
    int my_seeds = 0, opp_seeds = 0;
    int my_prey  = 0, opp_prey  = 0;   // trous a 1 ou 2 graines : recoltables bientot

    for (int i = 0; i < PITS; ++i) {
        const int n = b.seeds(i);
        if (owns(me, i)) {
            my_seeds += n;
            if (n == 1 || n == 2) my_prey++;      // MES trous vulnerables
        } else {
            opp_seeds += n;
            if (n == 1 || n == 2) opp_prey++;     // SES trous vulnerables
        }
    }

    s += (my_seeds - opp_seeds) * 3;

    // 3. La vulnerabilite. Ses trous a 1-2 graines sont des proies ; les miens
    //    sont des offrandes.
    s += (opp_prey - my_prey) * 8;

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

    // La partie peut se terminer par la MAJORITE ABSOLUE (25 graines) a tout
    // moment : on le teste avant la profondeur, sinon on evalue une position deja
    // gagnee comme si elle etait en cours.
    const GameResult r = b.result();
    if (r != RESULT_ONGOING) {
        const Player me = b.side_to_move();
        if (r == RESULT_DRAW) return 0;
        const bool i_win = (r == RESULT_NORTH_WINS) == (me == NORTH);
        return i_win ? (30000 - b.seeds_in_play()) : (-30000 + b.seeds_in_play());
    }
    if (depth <= 0) return evaluate(b);

    MoveList l;
    b.generate_moves(l);
    if (l.count == 0) return evaluate(b);

    // Tri : les coups qui recoltent le plus, d'abord.
    int8_t ord[MAX_MOVES];
    for (int i = 0; i < l.count; ++i) ord[i] = (int8_t)b.harvest_preview(l[i]);

    int best = -32000;
    UndoInfo u;

    for (int i = 0; i < l.count; ++i) {
        int bi = i;
        for (int j = i + 1; j < l.count; ++j) if (ord[j] > ord[bi]) bi = j;
        if (bi != i) {
            Move t = l.moves[i]; l.moves[i] = l.moves[bi]; l.moves[bi] = t;
            int8_t s2 = ord[i]; ord[i] = ord[bi]; ord[bi] = s2;
        }

        b.make_move(l[i], u);
        const int s = -negamax(b, depth - 1, -beta, -alpha);
        b.unmake_move(u);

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

    int  best_score = -32001;
    Move best = l[0];
    UndoInfo u;

    for (int i = 0; i < l.count; ++i) {
        b.make_move(l[i], u);
        const int s = -negamax(b, cfg.max_depth - 1, -32000, 32000);
        b.unmake_move(u);
        if (g_stopped) break;
        if (s > best_score) { best_score = s; best = l[i]; }
    }

    res.best  = best;
    res.score = best_score;
    res.depth = cfg.max_depth;
    res.nodes = g_nodes;
    return res;
}

} // namespace oware
