#include "../cards/card_test_fixture.h"
#include "strategy/position_evaluator.h"

#include <cmath>

namespace riftbound::test::position_evaluator {

class EvalTest : public CardTestFixture {
protected:
    double v(PlayerId p) { return PositionEvaluator::value(state, p); }
};

TEST_F(EvalTest, TheOpponentsValueIsExactlyTheNegative) {
    state.player(P1).score = 3;
    state.player(P2).score = 1;
    addUnit(P1, kInvalidId, 4);
    addUnit(P2, kInvalidId, 2, 0);
    addToHand(P1, 956);
    EXPECT_DOUBLE_EQ(v(P1), -v(P2));
    EXPECT_NE(v(P1), 0.0);
}

TEST_F(EvalTest, AnEvenPositionIsZero) {
    EXPECT_DOUBLE_EQ(v(P1), 0.0);
    EXPECT_DOUBLE_EQ(v(P2), 0.0);
}

TEST_F(EvalTest, MoreMightOnTheBoardIsBetter) {
    const double before = v(P1);
    addUnit(P1, kInvalidId, 5);
    EXPECT_GT(v(P1), before);
}

TEST_F(EvalTest, MoreMightHasDiminishingReturns) {
    addUnit(P1, kInvalidId, 4);
    const double a = v(P1);
    addUnit(P1, kInvalidId, 4);
    const double b = v(P1);
    addUnit(P1, kInvalidId, 4);
    const double c = v(P1);
    EXPECT_GT(b - a, c - b);
}

TEST_F(EvalTest, ClosertoWinningIsBetter) {
    state.player(P1).score = 5;
    const double five = v(P1);
    state.player(P1).score = 6;
    const double six = v(P1);
    state.player(P1).score = 7;
    const double seven = v(P1);
    EXPECT_GT(six, five);
    EXPECT_GT(seven, six);
    EXPECT_GT(seven - six, 0.0);
}

TEST_F(EvalTest, MatchPointAddsABonusBeyondTheScoreGap) {
    // 6 vs 5 and 7 vs 6 have the same one-point gap; only the second is at match point.
    state.player(P1).score = 6; state.player(P2).score = 5;
    const double gap_before = v(P1);
    state.player(P1).score = 7; state.player(P2).score = 6;
    EXPECT_GT(v(P1), gap_before);
}

TEST_F(EvalTest, HoldingABattlefieldIsBetter) {
    const double before = v(P1);
    state.battlefields[BattlefieldId::fromRaw(0)].controller = P1;
    EXPECT_GT(v(P1), before);
    EXPECT_LT(v(P2), 0.0);
}

TEST_F(EvalTest, MoreCardsInHandIsBetterWithDiminishingReturns) {
    const double none = v(P1);
    addToHand(P1, 956);
    const double one = v(P1);
    addToHand(P1, 956);
    const double two = v(P1);
    EXPECT_GT(one, none);
    EXPECT_GT(two, one);
    EXPECT_GT(one - none, two - one);
}

TEST_F(EvalTest, StaysStrictlyInsideMinusOneAndOne) {
    for (int i = 0; i < 12; ++i) addUnit(P1, kInvalidId, 9);
    state.player(P1).score = 7;
    EXPECT_LT(v(P1), 1.0);
    EXPECT_GT(v(P1), 0.0);
    EXPECT_GT(v(P2), -1.0);
}

}  // namespace riftbound::test::position_evaluator
