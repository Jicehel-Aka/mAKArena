/*
===============================================================================
  gomoku_search.cpp — Gomoku (mAKArena)
-------------------------------------------------------------------------------
  L'EVALUATION DU GOMOKU tient en une idee : on compte les MENACES.

  Une menace, c'est un alignement partiel. Sa valeur depend de deux choses :
    - sa LONGUEUR (2, 3, 4 pierres)
    - si elle est OUVERTE (libre aux deux bouts) ou FERMEE (bloquee d'un cote)

  Un « quatre ouvert » (.XXXX.) est une victoire forcee : l'adversaire ne peut
  boucher qu'un cote. Un « trois ouvert » (.XXX.) menace de devenir un quatre
  ouvert. Ce sont ces deux motifs qui decident toutes les parties.

  D'ou l'echelle, volontairement TRES etalee : un quatre ouvert vaut cent fois un
  trois ouvert, qui vaut cent fois une paire. Une echelle plate ferait echanger un
  quatre ouvert contre trois paires — ce qui perd la partie.
===============================================================================
*/
#include "gomoku_search.h"
#include <string.h>
#include <stdlib.h>
#include <time.h>

namespace gomoku {

static const DifficultySettings DIFFS[DIFF_COUNT] = {
    { "Simple",   2,  300, 30 },   // profondeur 2 : il ne voit pas les menaces a deux coups
    { "Normal",   4,  800,  8 },
    { "Difficile",6, 2500,  0 },
};
const DifficultySettings& difficulty_settings(Difficulty d) {
    return DIFFS[(d < DIFF_COUNT) ? d : DIFF_NORMAL];
}

static uint32_t default_clock() { return (uint32_t)((uint64_t)clock() * 1000ULL / CLOCKS_PER_SEC); }
static ClockFn g_clock = default_clock;
void search_set_clock(ClockFn fn) { g_clock = fn ? fn : default_clock; }

static float g_scale = 1.0f;
void search_set_time_scale(float s) { g_scale = (s > 0) ? s : 1.0f; }

static uint32_t g_rng = 0x1BADB002u;
void search_seed(uint32_t s) { g_rng = s ? s : 1u; }
static inline uint32_t rnd() { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return g_rng; }
static inline uint32_t rnd_below(uint32_t n) { return n ? (rnd() % n) : 0; }

// -----------------------------------------------------------------------------
// Valeur des motifs. L'ecart entre les paliers est ENORME, et c'est voulu :
// un quatre ouvert gagne la partie, aucune accumulation de paires ne le compense.
// -----------------------------------------------------------------------------
constexpr int V_FIVE        = 1000000;
constexpr int V_OPEN_FOUR   =  100000;
constexpr int V_FOUR        =   10000;   // quatre ferme : force la parade, ne gagne pas seul
constexpr int V_OPEN_THREE  =    5000;
constexpr int V_THREE       =     500;
constexpr int V_OPEN_TWO    =     100;
constexpr int V_TWO         =      10;

static const int DX[4] = { 1, 0, 1,  1 };
static const int DY[4] = { 0, 1, 1, -1 };

// Score de toutes les menaces de la couleur `c`.
static int score_color(const Board& b, Color c) {
    int total = 0;

    for (int y = 0; y < SIZE; ++y) {
        for (int x = 0; x < SIZE; ++x) {
            if (b.at(x, y) != c) continue;

            for (int d = 0; d < 4; ++d) {
                // On ne compte l'alignement qu'une fois : seulement si la case
                // PRECEDENTE dans cette direction n'est pas de la meme couleur.
                const int px = x - DX[d], py = y - DY[d];
                if (px >= 0 && px < SIZE && py >= 0 && py < SIZE && b.at(px, py) == c)
                    continue;

                int n = 0;
                int cx = x, cy = y;
                while (cx >= 0 && cx < SIZE && cy >= 0 && cy < SIZE && b.at(cx, cy) == c) {
                    n++;
                    cx += DX[d];
                    cy += DY[d];
                }

                // Les deux extremites sont-elles libres ?
                const bool open_after = (cx >= 0 && cx < SIZE && cy >= 0 && cy < SIZE
                                         && b.at(cx, cy) == EMPTY);
                const bool open_before = (px >= 0 && px < SIZE && py >= 0 && py < SIZE
                                          && b.at(px, py) == EMPTY);
                const int open = (open_after ? 1 : 0) + (open_before ? 1 : 0);

                if (n >= 5)      total += V_FIVE;
                else if (n == 4) total += (open == 2) ? V_OPEN_FOUR : (open == 1 ? V_FOUR : 0);
                else if (n == 3) total += (open == 2) ? V_OPEN_THREE : (open == 1 ? V_THREE : 0);
                else if (n == 2) total += (open == 2) ? V_OPEN_TWO : (open == 1 ? V_TWO : 0);
            }
        }
    }
    return total;
}

int evaluate(const Board& b) {
    const Color me = b.side_to_move();
    // On accorde un poids un peu superieur a l'adversaire : au gomoku, la defense
    // prime. Ne pas voir la menace adverse, c'est perdre — voir une menace de
    // moins chez soi, c'est juste jouer moins bien.
    return score_color(b, me) - (score_color(b, opponent(me)) * 11 / 10);
}

// =============================================================================
static uint32_t g_nodes = 0;
static uint32_t g_start = 0, g_limit = 0;
static bool     g_stopped = false;
static volatile bool* g_ext = nullptr;

static inline bool time_up() {
    if ((g_nodes & 255u) != 0) return g_stopped;
    if (g_ext && *g_ext) { g_stopped = true; return true; }
    if (g_limit && (g_clock() - g_start) >= g_limit) { g_stopped = true; return true; }
    return g_stopped;
}

static int negamax(Board& b, int depth, int alpha, int beta) {
    g_nodes++;
    if (time_up()) return 0;

    if (b.last_move_won()) return -V_FIVE + b.stones();   // l'adversaire vient de gagner
    if (b.is_full())       return 0;
    if (depth <= 0)        return evaluate(b);

    MoveList l;
    b.generate_moves(l);
    if (l.count == 0) return 0;

    // Tri : un coup gagnant d'abord, puis les coups qui creent le plus de menaces.
    int16_t ord[MAX_MOVES];
    for (int i = 0; i < l.count; ++i) {
        if (b.is_winning_move(l[i])) { ord[i] = 30000; continue; }
        b.play(l[i]);
        ord[i] = (int16_t)(-evaluate(b) / 64);          // heuristique bon marche
        b.undo(l[i]);
    }

    int best = -V_FIVE * 2;
    for (int i = 0; i < l.count; ++i) {
        int bi = i;
        for (int j = i + 1; j < l.count; ++j) if (ord[j] > ord[bi]) bi = j;
        if (bi != i) {
            Move t = l.moves[i]; l.moves[i] = l.moves[bi]; l.moves[bi] = t;
            int16_t s = ord[i]; ord[i] = ord[bi]; ord[bi] = s;
        }

        b.play(l[i]);
        const int s = -negamax(b, depth - 1, -beta, -alpha);
        b.undo(l[i]);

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

    // 1. Gagner tout de suite.
    for (int i = 0; i < l.count; ++i)
        if (b.is_winning_move(l[i])) { res.best = l[i]; res.score = V_FIVE; return res; }

    // 2. Bloquer une victoire adverse immediate.
    //    Le niveau SIMPLE le fait aussi : ne PAS bloquer un quatre serait
    //    grotesque, meme pour un debutant. Ce qu'il ne voit pas, lui, ce sont les
    //    menaces a DEUX coups — et ca, c'est la profondeur qui s'en charge.
    for (int i = 0; i < l.count; ++i)
        if (b.opponent_would_win(l[i])) { res.best = l[i]; res.score = 0; return res; }

    if (cfg.blunder_pct > 0 && (int)rnd_below(100) < cfg.blunder_pct) {
        res.best = l[rnd_below((uint32_t)l.count)];
        return res;
    }

    // 3. Recherche.
    int  best_score = -V_FIVE * 2;
    Move best = l[0];
    for (int i = 0; i < l.count; ++i) {
        b.play(l[i]);
        const int s = -negamax(b, cfg.max_depth - 1, -V_FIVE * 2, V_FIVE * 2);
        b.undo(l[i]);
        if (g_stopped) break;
        if (s > best_score) { best_score = s; best = l[i]; }
    }

    res.best  = best;
    res.score = best_score;
    res.depth = cfg.max_depth;
    res.nodes = g_nodes;
    return res;
}

} // namespace gomoku
