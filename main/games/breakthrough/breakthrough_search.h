#pragma once
#include "breakthrough_board.h"
namespace breakthrough {
enum Difficulty : uint8_t { DIFF_SIMPLE = 0, DIFF_NORMAL, DIFF_HARD, DIFF_COUNT };
struct DifficultySettings { const char* name; uint8_t max_depth; uint16_t time_ms; uint8_t blunder_pct; };
const DifficultySettings& difficulty_settings(Difficulty d);
struct SearchResult { Move best {NO_MOVE}; int score {0}; int depth {0}; uint32_t nodes {0}; };
typedef uint32_t (*ClockFn)();
void search_set_clock(ClockFn fn);
void search_seed(uint32_t s);
void search_set_time_scale(float s);
int  evaluate(const Board& b);
SearchResult search_best_move(Board& b, Difficulty d, volatile bool* stop = nullptr);
}
