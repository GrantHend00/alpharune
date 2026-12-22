#include "strategy/position_evaluator.h"

#include <algorithm>
#include <cmath>

namespace riftbound {
namespace {

struct Side {
    int score = 0;
    double base_might = 0.0, total_might = 0.0;
    int bf_held = 0;
    size_t hand = 0;
};

Side sideOf(const GameState& s, PlayerId p) {
    Side out;
    const auto& ps = s.player(p);
    out.score = ps.score;
    out.hand = ps.hand.size();
    for (auto uid : s.allUnitsControlledBy(p)) {
        const auto& o = s.getObject(uid);
        const double might = std::max(0, static_cast<int>(o.current_might));
        out.total_might += might;
        if (!o.isAtBattlefield()) out.base_might += might;
    }
    for (const auto& bf : s.battlefields)
        if (bf.controller.has_value() && *bf.controller == p) ++out.bf_held;
    return out;
}

// Scoring turns left: each turn can add about two points (a conquest and a hold).
double stepsLeft(int score, int W) { return std::ceil(std::max(0, W - score) / 2.0); }

}  // namespace

PositionFeatures PositionEvaluator::features(const GameState& s, PlayerId self) {
    const PlayerId other = (self == PlayerId::Player1) ? PlayerId::Player2 : PlayerId::Player1;
    const int W = std::max(1, s.effectiveVictoryScore());
    const Side me = sideOf(s, self), op = sideOf(s, other);
    PositionFeatures f;
    f.score = static_cast<double>(me.score - op.score) / W;
    f.steps = -(stepsLeft(me.score, W) - stepsLeft(op.score, W)) / 4.0;
    f.match_point = (me.score >= W - 1 ? 1.0 : 0.0) - (op.score >= W - 1 ? 1.0 : 0.0);
    f.hold_next = static_cast<double>(me.bf_held - op.bf_held);
    f.base_might = (me.base_might - op.base_might) / 10.0;
    f.board = (std::sqrt(me.total_might) - std::sqrt(op.total_might)) / 3.0;
    f.hand = std::log1p(static_cast<double>(me.hand)) - std::log1p(static_cast<double>(op.hand));
    return f;
}

double PositionEvaluator::value(const GameState& s, PlayerId self, const PositionWeights& w) {
    const PositionFeatures f = features(s, self);
    const double z = w.score * f.score + w.steps * f.steps + w.match_point * f.match_point +
                     w.hold_next * f.hold_next + w.base_might * f.base_might +
                     w.board * f.board + w.hand * f.hand;
    return std::tanh(z);
}

}  // namespace riftbound
