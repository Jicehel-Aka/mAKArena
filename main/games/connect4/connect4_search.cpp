/*
===============================================================================
  connect4_search.cpp — Puissance 4 (AKA Games)
===============================================================================
*/
#include "connect4_search.h"
#include <string.h>
#include <stdlib.h>
#include <time.h>

namespace connect4 {

// =============================================================================
//  Niveaux
// =============================================================================
//
// Le Puissance 4 est resolu : « Maitre » est litteralement imbattable si l'on
// joue second. Les niveaux inferieurs doivent donc etre GENEREUX, sinon le jeu
// n'a aucun interet.
//
// Le levier qui separe un debutant d'un joueur, ici, c'est la PROFONDEUR — et
// elle suffit. A profondeur 1, le moteur ne peut PAS voir que l'adversaire va
// aligner 4 au coup suivant : il ne bloque donc pas. C'est exactement l'erreur
// d'un debutant humain, et elle est obtenue en n'ecrivant AUCUN code special.
//
static const DifficultySettings DIFFS[DIFF_COUNT] = {
    // nom          prof  temps  gaffe
    { "Simple",       1,   200,   35 },   // profondeur 1 : il ne VOIT PAS la menace adverse
    { "Normal",       6,   800,    8 },
    { "Difficile",   42,  4000,    0 },   // 42 = jusqu'au bout : resolution EXACTE
};

const DifficultySettings& difficulty_settings(Difficulty d) {
    if (d >= DIFF_COUNT) d = DIFF_NORMAL;
    return DIFFS[d];
}

// =============================================================================
//  Horloge / alea
// =============================================================================
static uint32_t default_clock() {
    return (uint32_t)((uint64_t)clock() * 1000ULL / CLOCKS_PER_SEC);
}
static ClockFn g_clock = default_clock;
void search_set_clock(ClockFn fn) { g_clock = fn ? fn : default_clock; }

static uint32_t g_rng = 0x13572468u;
void search_seed(uint32_t s) { g_rng = s ? s : 1u; }
static inline uint32_t rnd_u32() {
    g_rng ^= g_rng << 13;  g_rng ^= g_rng >> 17;  g_rng ^= g_rng << 5;
    return g_rng;
}
static inline uint32_t rnd_below(uint32_t n) { return n ? (rnd_u32() % n) : 0; }

// =============================================================================
//  Table de transposition
// =============================================================================
struct TTEntry { uint32_t key32; int8_t score; uint8_t flag; uint8_t pad[2]; };
enum { TT_NONE = 0, TT_EXACT, TT_LOWER, TT_UPPER };

static TTEntry* g_tt      = nullptr;
static uint32_t g_tt_mask = 0;
static uint32_t g_tt_cnt  = 0;

uint32_t search_tt_entry_size() { return (uint32_t)sizeof(TTEntry); }

void search_set_tt(void* mem, uint32_t entries) {
    if (!mem || entries == 0) { g_tt = nullptr; g_tt_mask = 0; g_tt_cnt = 0; return; }
    uint32_t n = 1;
    while ((n << 1) != 0 && (n << 1) <= entries) n <<= 1;
    g_tt = (TTEntry*)mem; g_tt_cnt = n; g_tt_mask = n - 1;
    search_clear_tt();
}
void search_clear_tt() {
    if (g_tt) memset((void*)g_tt, 0, (size_t)g_tt_cnt * sizeof(TTEntry));
}

// =============================================================================
//  Recherche
// =============================================================================
static uint32_t g_nodes = 0;
static volatile bool* g_stop = nullptr;

constexpr int TOTAL = WIDTH * HEIGHT;   // 42

// Score theorique : gagner au coup n vaut (TOTAL + 1 - n) / 2.
// Gagner VITE vaut mieux que gagner tard ; perdre TARD vaut mieux que perdre vite.
static inline int win_score(int moves_played) { return (TOTAL + 1 - moves_played) / 2; }

static int negamax(Board& b, int alpha, int beta, int depth_limit) {
    g_nodes++;
    if (g_stop && *g_stop) return 0;

    if (b.is_full()) return 0;                          // nulle

    // Coup gagnant immediat : inutile de chercher plus loin, et ca elague
    // enormement. C'est LA optimisation du Puissance 4.
    for (int c = 0; c < WIDTH; ++c)
        if (b.can_play(c) && b.is_winning_move(c))
            return win_score(b.moves_played() + 1);

    if (depth_limit <= 0) return 0;                     // horizon : on ne sait pas

    // BORNE SUPERIEURE. On ne peut pas gagner avant le coup suivant (on vient de
    // verifier qu'aucun coup ne gagne tout de suite). On peut donc reduire beta
    // immediatement — et souvent couper sans rien explorer.
    const int max_possible = win_score(b.moves_played() + 2);
    if (beta > max_possible) {
        beta = max_possible;
        if (alpha >= beta) return beta;
    }

    const uint64_t key = b.key();
    if (g_tt) {
        const TTEntry& e = g_tt[(uint32_t)key & g_tt_mask];
        if (e.flag != TT_NONE && e.key32 == (uint32_t)(key >> 32)) {
            const int s = e.score;
            if (e.flag == TT_EXACT) return s;
            if (e.flag == TT_LOWER && s >= beta)  return s;
            if (e.flag == TT_UPPER && s <= alpha) return s;
        }
    }

    MoveList l;
    b.generate_moves(l);                                // deja trie centre -> bords

    int  best = -TOTAL;
    int  flag = TT_UPPER;

    for (int i = 0; i < l.count; ++i) {
        b.play(l[i]);
        const int s = -negamax(b, -beta, -alpha, depth_limit - 1);
        b.undo(l[i]);

        if (g_stop && *g_stop) return 0;

        if (s > best) {
            best = s;
            if (s > alpha) { alpha = s; flag = TT_EXACT; }
            if (alpha >= beta) { flag = TT_LOWER; break; }
        }
    }

    if (g_tt) {
        TTEntry& e = g_tt[(uint32_t)key & g_tt_mask];
        e.key32 = (uint32_t)(key >> 32);
        e.score = (int8_t)best;
        e.flag  = (uint8_t)flag;
    }
    return best;
}

int solve(Board& b, volatile bool* stop) {
    g_nodes = 0;
    g_stop  = stop;
    return negamax(b, -TOTAL, TOTAL, TOTAL);
}

// =============================================================================
//  Choix du coup
// =============================================================================
SearchResult search_best_move(Board& b, Difficulty d, volatile bool* stop) {
    const DifficultySettings& cfg = difficulty_settings(d);
    SearchResult res;

    g_nodes = 0;
    g_stop  = stop;

    MoveList l;
    b.generate_moves(l);
    if (l.count == 0) return res;
    if (l.count == 1) { res.best = l[0]; return res; }

    // --- 1. Gagner tout de suite si on peut ----------------------------------
    // Tous les niveaux le font — meme un debutant voit qu'il aligne le 4e pion.
    // Et c'est aussi ce qui garantit l'INVARIANT du solveur : negamax n'est
    // JAMAIS appele sur une position deja gagnee, puisqu'on ne joue jamais un
    // coup gagnant avant d'entrer dans la recursion.
    for (int i = 0; i < l.count; ++i)
        if (b.is_winning_move(l[i])) {
            res.best  = l[i];
            res.score = win_score(b.moves_played() + 1);
            return res;
        }

    // --- 2. Gaffe volontaire --------------------------------------------------
    if (cfg.blunder_pct > 0 && (int)rnd_below(100) < cfg.blunder_pct) {
        res.best = l[rnd_below((uint32_t)l.count)];
        return res;
    }

    // --- 3. Recherche ---------------------------------------------------------
    //
    // BLOQUER LA MENACE ADVERSE N'EST PAS CODE EN DUR, et c'est deliberé : la
    // recherche s'en charge naturellement des la profondeur 2. Le niveau
    // « Debutant » cherche a profondeur 1 : il ne PEUT donc pas voir que
    // l'adversaire va aligner 4 au coup suivant. C'est exactement l'erreur d'un
    // debutant humain, et ca n'a rien coute a coder — il suffisait de ne rien
    // ajouter.
    //
    int  best_score = -TOTAL - 1;
    int  n_best     = 0;
    Move best_moves[MAX_MOVES];

    for (int i = 0; i < l.count; ++i) {
        b.play(l[i]);
        const int s = -negamax(b, -TOTAL, TOTAL, cfg.max_depth - 1);
        b.undo(l[i]);

        if (s > best_score) {
            best_score   = s;
            n_best       = 0;
            best_moves[n_best++] = l[i];
        } else if (s == best_score && n_best < MAX_MOVES) {
            best_moves[n_best++] = l[i];
        }
    }

    // Choix ALEATOIRE parmi les coups de meme score. Sans ca, le moteur joue
    // toujours la meme partie — et a profondeur 1, ou tous les coups valent 0, il
    // jouerait invariablement la colonne centrale. Ici, il varie.
    res.best   = best_moves[rnd_below((uint32_t)(n_best > 0 ? n_best : 1))];
    res.score  = best_score;
    res.depth  = cfg.max_depth;
    res.nodes  = g_nodes;
    res.solved = (cfg.max_depth >= TOTAL);
    return res;
}

} // namespace connect4
