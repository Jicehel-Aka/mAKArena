/*
  othello_eval.h — Evaluation statique (AKA Games)
  Score en centiemes, du point de vue du CAMP AU TRAIT (convention negamax).
*/
#pragma once
#include "othello_board.h"

namespace othello {
int evaluate(const Board& b);
}
