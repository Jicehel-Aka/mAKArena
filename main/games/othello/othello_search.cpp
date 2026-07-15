/*
===============================================================================
  othello_search.cpp — Recherche (AKA Games)
===============================================================================
*/
#include "othello_search.h"
#include "othello_eval.h"
#include <string.h>
#include <stdlib.h>
#include <time.h>

namespace othello {

// =============================================================================
//  Niveaux
// =============================================================================
//
// Les profondeurs sont plus grandes qu'aux échecs : le facteur de branchement
// d'Othello est faible (une dizaine de coups en moyenne, contre une trentaine
// aux échecs), donc on descend plus loin pour le même temps.
//
// `endgame_empties` : en dessous de ce nombre de cases vides, on cherche jusqu'à
// la FIN de la partie et le score est le décompte RÉEL. C'est ce qui donne à
// Othello sa fin de partie impitoyable — et c'est gratuit, puisqu'il ne reste
// que peu de coups.
//
// Le bruit de « Confirmé » a été porté de 25 à 45 après mesure : l'écart avec
// « Maître » n'était que de 4 points (79 % contre 83 %). Le plafond de profondeur
// de Maître (12) n'est pas atteint dans le temps imparti — la séparation ne peut
// donc PAS venir de là. Elle vient du bruit, qui, lui, produit le même écart sur
// un PC et sur la console. C'est la leçon apprise sur mAKAdames, appliquée
// d'emblée cette fois.
//
static const DifficultySettings DIFFS[DIFF_COUNT] = {
    // nom          prof  temps  bruit  gaffe  fin exacte
    { "Simple",       2,   300,   200,   30,     4 },
    { "Normal",       5,  1000,    45,    5,    10 },
    { "Difficile",   12,  3000,     0,    0,    16 },
};

const DifficultySettings& difficulty_settings(Difficulty d) {
    if (d >= DIFF_COUNT) d = DIFF_NORMAL;
    return DIFFS[d];
}

// =============================================================================
//  Horloge, aléatoire
// =============================================================================
static uint32_t default_clock() {
    return (uint32_t)((uint64_t)clock() * 1000ULL / CLOCKS_PER_SEC);
}
static ClockFn g_clock = default_clock;
void search_set_clock(ClockFn fn) { g_clock = fn ? fn : default_clock; }

static float g_time_scale = 1.0f;
void search_set_time_scale(float s) { g_time_scale = (s > 0.0f) ? s : 1.0f; }

static uint32_t g_rng = 0x2468ACE1u;
void search_seed(uint32_t s) { g_rng = s ? s : 1u; }

static inline uint32_t rnd_u32() {
    g_rng ^= g_rng << 13;  g_rng ^= g_rng >> 17;  g_rng ^= g_rng << 5;
    return g_rng;
}
static inline uint32_t rnd_below(uint32_t n) { return n ? (rnd_u32() % n) : 0; }
static inline int rnd_signed(int amp) {
    if (amp <= 0) return 0;
    return (int)rnd_below((uint32_t)(2 * amp + 1)) - amp;
}

// =============================================================================
//  Table de transposition
// =============================================================================
enum TTFlag : uint8_t { TT_NONE = 0, TT_EXACT, TT_LOWER, TT_UPPER };

struct TTEntry {
    uint32_t key32;
    int16_t  score;
    uint8_t  depth;
    uint8_t  flag;
    int8_t   best;
    uint8_t  pad[3];
};                       // 12 octets

static TTEntry* g_tt      = nullptr;
static uint32_t g_tt_mask = 0;
static uint32_t g_tt_cnt  = 0;

uint32_t search_tt_entry_size() { return (uint32_t)sizeof(TTEntry); }

void search_set_tt(void* mem, uint32_t entries) {
    if (!mem || entries == 0) { g_tt = nullptr; g_tt_mask = 0; g_tt_cnt = 0; return; }
    uint32_t n = 1;
    while ((n << 1) != 0 && (n << 1) <= entries) n <<= 1;   // puissance de 2 : l'index est un masque
    g_tt = (TTEntry*)mem;  g_tt_cnt = n;  g_tt_mask = n - 1;
    search_clear_tt();
}
void search_clear_tt() {
    if (g_tt) memset((void*)g_tt, 0, (size_t)g_tt_cnt * sizeof(TTEntry));
}

// =============================================================================
//  Espace de travail — rien de volumineux sur la pile
// =============================================================================
constexpr int MAX_PLY = 64;      // 60 coups au plus, plus les passages

struct PlyData {
    MoveList list;
    int16_t  order[MAX_MOVES];
};

struct RootMove { Move move; int score; };

struct Workspace {
    PlyData  ply[MAX_PLY];
    MoveList root_list;
    RootMove roots[MAX_MOVES];
};
// ~9 Ko seulement : Othello a un facteur de branchement bien plus faible que les
// dames (34 coups max contre 256). L'arene tient sans peine.

static Workspace* g_ws = nullptr;

uint32_t search_workspace_size()       { return (uint32_t)sizeof(Workspace); }
void     search_set_workspace(void* m) { g_ws = (Workspace*)m; }

struct Ctx {
    uint32_t nodes {0};
    uint32_t start_ms {0};
    uint32_t limit_ms {0};
    bool     stopped {false};
    volatile bool* ext_stop {nullptr};
    int      endgame_empties {0};
};
static Ctx g_ctx;

static inline bool time_up(Ctx& c) {
    if ((c.nodes & 1023u) != 0) return c.stopped;
    if (c.ext_stop && *c.ext_stop) { c.stopped = true; return true; }
    if (c.limit_ms && (g_clock() - c.start_ms) >= c.limit_ms) { c.stopped = true; return true; }
    return c.stopped;
}

// =============================================================================
//  Tri des coups
// =============================================================================
//
// À Othello, le tri est ÉNORME : bien ordonner, c'est diviser l'arbre par dix.
// Le critère numéro un est évident — LES COINS D'ABORD. Un coin est acquis pour
// toujours ; s'il est jouable, c'est presque toujours le meilleur coup.
//
// Ensuite : privilégier les coups qui retournent PEU de pions. Contre-intuitif,
// mais c'est exactement ce que dit l'évaluation — retourner beaucoup, c'est
// s'exposer.
//
static const int8_t ORDER_VALUE[64] = {
    100, -20,  10,   5,   5,  10, -20, 100,
    -20, -50,  -2,  -2,  -2,  -2, -50, -20,
     10,  -2,   5,   1,   1,   5,  -2,  10,
      5,  -2,   1,   0,   0,   1,  -2,   5,
      5,  -2,   1,   0,   0,   1,  -2,   5,
     10,  -2,   5,   1,   1,   5,  -2,  10,
    -20, -50,  -2,  -2,  -2,  -2, -50, -20,
    100, -20,  10,   5,   5,  10, -20, 100,
};

static int16_t score_move(const Board& b, Move m, Move tt_move) {
    if (m == tt_move) return 30000;
    if (m == PASS)    return -1000;
    // Position d'abord, puis « retourner peu » comme départage.
    const int flips = __builtin_popcountll(b.flips_for(b.side_to_move(), m));
    return (int16_t)(ORDER_VALUE[m] * 10 - flips);
}

static inline void pick_best(MoveList& l, int16_t* ord, int start) {
    int best = start;
    for (int i = start + 1; i < l.count; ++i)
        if (ord[i] > ord[best]) best = i;
    if (best != start) {
        Move t = l.moves[start]; l.moves[start] = l.moves[best]; l.moves[best] = t;
        int16_t s = ord[start];  ord[start] = ord[best];         ord[best] = s;
    }
}

// =============================================================================
//  Negamax
// =============================================================================
static int negamax(Board& b, int depth, int alpha, int beta, int ply, Ctx& c) {
    c.nodes++;
    if (time_up(c)) return 0;

    const int n_empty = __builtin_popcountll(b.empties());

    // --- FIN DE PARTIE RÉSOLUE EXACTEMENT ------------------------------------
    // Sous le seuil, on ne s'arrête plus à une profondeur : on va jusqu'au bout
    // de la partie et on COMPTE les pions. Le score n'est plus une estimation,
    // c'est le résultat. C'est ce qui rend la fin de partie d'Othello si
    // brutale — et ça ne coûte presque rien, il ne reste que peu de coups.
    const bool endgame = (n_empty <= c.endgame_empties);
    if (!endgame && depth <= 0) return evaluate(b);

    if (b.is_game_over()) {
        const int me   = b.count(b.side_to_move());
        const int them = b.count(opposite(b.side_to_move()));
        if (me > them)  return  SCORE_WIN - (60 - n_empty);
        if (me < them)  return -SCORE_WIN + (60 - n_empty);
        return 0;
    }

    // --- Table de transposition ---------------------------------------------
    Move tt_move = PASS;
    const uint64_t key = b.key();
    if (g_tt) {
        TTEntry& e = g_tt[(uint32_t)key & g_tt_mask];
        if (e.flag != TT_NONE && e.key32 == (uint32_t)(key >> 32)) {
            tt_move = (Move)e.best;
            if (ply > 0 && e.depth >= depth) {
                const int s = e.score;
                if (e.flag == TT_EXACT) return s;
                if (e.flag == TT_LOWER && s >= beta)  return s;
                if (e.flag == TT_UPPER && s <= alpha) return s;
            }
        }
    }

    PlyData& pd = g_ws->ply[ply];
    b.generate_moves(pd.list);
    for (int i = 0; i < pd.list.count; ++i)
        pd.order[i] = score_move(b, pd.list[i], tt_move);

    int      best      = -SCORE_INFINITE;
    Move     best_move = PASS;
    uint8_t  flag      = TT_UPPER;
    UndoInfo u;

    for (int i = 0; i < pd.list.count; ++i) {
        pick_best(pd.list, pd.order, i);
        const Move m = pd.list[i];

        b.make_move(m, u);
        // Un PASSAGE ne consomme pas de profondeur : sinon, une suite de deux
        // passages ferait « perdre » deux plies pour rien et fausserait l'horizon.
        const int nd = (m == PASS) ? depth : depth - 1;
        const int s  = -negamax(b, nd, -beta, -alpha, ply + 1, c);
        b.unmake_move(m, u);

        if (c.stopped) return 0;

        if (s > best) {
            best      = s;
            best_move = m;
            if (s > alpha) {
                alpha = s;
                flag  = TT_EXACT;
                if (s >= beta) { flag = TT_LOWER; break; }
            }
        }
    }

    if (g_tt && !c.stopped) {
        TTEntry& e = g_tt[(uint32_t)key & g_tt_mask];
        if (e.flag == TT_NONE || e.depth <= depth || e.key32 != (uint32_t)(key >> 32)) {
            e.key32 = (uint32_t)(key >> 32);
            e.score = (int16_t)best;
            e.depth = (uint8_t)(depth < 0 ? 0 : (depth > 255 ? 255 : depth));
            e.flag  = flag;
            e.best  = (int8_t)best_move;
        }
    }
    return best;
}

// =============================================================================
//  Racine
// =============================================================================
static SearchResult search_root(Board& b, int max_depth, uint32_t time_ms,
                                int noise, int blunder_pct, int endgame_empties,
                                volatile bool* stop) {
    SearchResult res;

    if (!g_ws) g_ws = (Workspace*)malloc(sizeof(Workspace));
    if (!g_ws) {                       // plus de memoire : on ne plante pas
        MoveList l; b.generate_moves(l);
        if (l.count) res.best = l[rnd_below((uint32_t)l.count)];
        return res;
    }

    g_ctx.nodes            = 0;
    g_ctx.stopped          = false;
    g_ctx.start_ms         = g_clock();
    g_ctx.limit_ms         = time_ms;
    g_ctx.ext_stop         = stop;
    g_ctx.endgame_empties  = endgame_empties;

    MoveList& legal = g_ws->root_list;
    b.generate_moves(legal);

    // Un seul coup possible (souvent un PASSAGE forcé) : rien à réfléchir.
    if (legal.count == 1) { res.best = legal[0]; res.depth = 1; return res; }

    if (blunder_pct > 0 && (int)rnd_below(100) < blunder_pct) {
        res.best  = legal[rnd_below((uint32_t)legal.count)];
        res.depth = 0;
        return res;
    }

    // Scores racine EXACTS dès qu'il y a du bruit (cf. l'en-tête).
    const bool exact_root = (noise > 0);

    RootMove* roots = g_ws->roots;
    for (int i = 0; i < legal.count; ++i) { roots[i].move = legal[i]; roots[i].score = -SCORE_INFINITE; }

    Move best_so_far = legal[0];
    int  best_score  = 0;
    int  done        = 0;
    UndoInfo u;

    const int n_empty = __builtin_popcountll(b.empties());
    // En fin de partie, on impose la profondeur necessaire pour aller jusqu'au
    // bout : le plafond du niveau ne doit pas empecher de resoudre exactement.
    const int target_depth = (n_empty <= endgame_empties) ? (n_empty + 2) : max_depth;

    for (int depth = 1; depth <= target_depth; ++depth) {
        int  alpha = -SCORE_INFINITE;
        int  lbest = -SCORE_INFINITE;
        Move lmove = roots[0].move;
        bool complete = true;

        for (int i = 0; i < legal.count; ++i) {
            b.make_move(roots[i].move, u);
            const int wa = exact_root ? -SCORE_INFINITE : alpha;
            const int nd = (roots[i].move == PASS) ? depth : depth - 1;
            const int s  = -negamax(b, nd, -SCORE_INFINITE, -wa, 1, g_ctx);
            b.unmake_move(roots[i].move, u);

            if (g_ctx.stopped) { complete = false; break; }

            roots[i].score = s;
            if (s > lbest) { lbest = s; lmove = roots[i].move; if (s > alpha) alpha = s; }
        }
        if (!complete) break;

        best_so_far = lmove;
        best_score  = lbest;
        done        = depth;

        for (int i = 1; i < legal.count; ++i) {          // tri decroissant
            RootMove t = roots[i];
            int j = i - 1;
            while (j >= 0 && roots[j].score < t.score) { roots[j + 1] = roots[j]; j--; }
            roots[j + 1] = t;
        }

        if (is_win_score(best_score)) break;
        if (time_ms && (g_clock() - g_ctx.start_ms) * 2 >= time_ms) break;
    }

    if (noise > 0 && done > 0) {
        int  bn = -SCORE_INFINITE;
        Move pick = best_so_far;
        for (int i = 0; i < legal.count; ++i) {
            if (roots[i].score == -SCORE_INFINITE) continue;
            const int s = roots[i].score + rnd_signed(noise);
            if (s > bn) { bn = s; pick = roots[i].move; }
        }
        best_so_far = pick;
    }

    res.best    = best_so_far;
    res.score   = best_score;
    res.depth   = done;
    res.nodes   = g_ctx.nodes;
    res.time_ms = g_clock() - g_ctx.start_ms;
    res.exact   = (n_empty <= endgame_empties);
    return res;
}

SearchResult search_best_move(Board& b, Difficulty d, volatile bool* stop) {
    const DifficultySettings& s = difficulty_settings(d);
    uint32_t t = (uint32_t)(s.time_ms * g_time_scale);
    if (t < 20) t = 20;
    return search_root(b, s.max_depth, t, s.eval_noise, s.blunder_pct,
                       s.endgame_empties, stop);
}

SearchResult search_analyze(Board& b, int depth, uint32_t time_ms, volatile bool* stop) {
    return search_root(b, depth, time_ms, 0, 0, 12, stop);
}

} // namespace othello
