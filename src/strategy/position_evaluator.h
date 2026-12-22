#pragma once
// Position evaluator v2a: a small set of board features instead of the score alone.
//
//   value(p) = tanh( sum_i w_i * f_i ),   every f_i = (p's feature) - (opponent's feature)
//
// Features: score, steps, match_point, hold_next, base_might, board, hand.
// Because each feature is "mine minus theirs" and tanh is odd, value(opponent) is exactly
// -value(p): the evaluation is zero-sum by construction.
//
// Weights come from a logistic fit on recorded games (see plans/V2A_Evaluator_Plan.md) and are
// a starting point, not tuned for strength. No card names, no deck-specific logic, and it reads
// only the state it is given (a sampled world during search), never hidden cards of the live game.
#include "core/game_state.h"

namespace riftbound {

struct PositionFeatures {
    double score = 0, steps = 0, match_point = 0, hold_next = 0, base_might = 0, board = 0, hand = 0;
};

struct PositionWeights {
    double score = 0.59, steps = 0.58, match_point = 0.35, hold_next = 0.07,
           base_might = 0.16, board = 0.58, hand = 0.24;
};

class PositionEvaluator {
public:
    /// Features of `self` minus the opponent's, scaled as in the fit.
    static PositionFeatures features(const GameState& s, PlayerId self);
    /// tanh of the weighted features: in (-1, 1), exactly negated for the other player.
    static double value(const GameState& s, PlayerId self,
                        const PositionWeights& w = PositionWeights{});
};

}  // namespace riftbound
