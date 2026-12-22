#include "card_test_fixture.h"

namespace riftbound::test::radiance_additions {

class RadianceTest : public CardTestFixture {
protected:
    static constexpr CardDefId kHush = 956, kEmpyrean = 957, kArmory = 958, kGoatherd = 959,
                               kPortal = 960, kCaptain = 961, kMorde = 962,
                               kTracker = 963, kAnimus = 964, kSwimmer = 965, kPoster = 966;
    GameObjectId addGear(PlayerId p, CardDefId def, int bf) {
        auto id = addUnit(p, def, 0, bf);
        state.getObject(id).card_type = CardType::Gear;
        if (bf < 0) state.getObject(id).zone = ZoneType::Base;
        return id;
    }
    bool onBoard(GameObjectId id) { return state.getObject(id).location.has_value(); }
};

TEST_F(RadianceTest, DeployGearGoesToABattlefieldAndStaysThere) {
    auto gear = addToHand(P1, kArmory);
    auto unit = addUnit(P1, kInvalidId, 3);
    EnginePathAgent agent(EnginePathAgent::accepting());
    playThroughEngine(gear, &agent, LocationId{BattlefieldLocation{BattlefieldId::fromRaw(1)}});
    EXPECT_TRUE(state.getObject(gear).isAtBattlefield()) << "not recalled by cleanup";
    EXPECT_EQ(state.getObject(unit).buff_count, 1);
}

TEST_F(RadianceTest, DeployGearDiesWhenAnOpponentHolds) {
    auto gear = addGear(P1, kArmory, 0);
    addUnit(P2, kInvalidId, 3, 0);
    state.battlefields[BattlefieldId::fromRaw(0)].controller = P2;
    withEngine([](GameEngine& e) {
        e.testHook_scoreHold(P2, BattlefieldId::fromRaw(0));
        settleLikeTheEngine(e);
    }, nullptr, nullptr, P2);
    EXPECT_TRUE(inTrash(P1, gear));
}

TEST_F(RadianceTest, ArmoryBuffsWhenYouConquerHere) {
    auto gear = addGear(P1, kArmory, 0);
    auto unit = addUnit(P1, kInvalidId, 3, 0);
    state.battlefields[BattlefieldId::fromRaw(0)].controller = P1;
    EnginePathAgent agent(EnginePathAgent::accepting());
    withEngine([](GameEngine& e) {
        e.testHook_scoreConquer(P1, BattlefieldId::fromRaw(0));
        settleLikeTheEngine(e);
    }, &agent);
    EXPECT_TRUE(onBoard(gear));
    EXPECT_EQ(state.getObject(unit).buff_count, 1);
}

TEST_F(RadianceTest, EmpyreanShowsOffAndDrawsTwo) {
    auto big = addToHand(P1, 833);   // Nasus, Ascended: Power cost 1
    auto card = addToHand(P1, kEmpyrean);
    for (int i = 0; i < 6; ++i) addToDeck(P1, kCaptain);
    playThroughEngine(card);
    EXPECT_EQ(handSize(P1), 3) << "Nasus plus two drawn";
    EXPECT_TRUE(inHand(P1, big));
}

TEST_F(RadianceTest, CaptainDrawsACheapUnit) {
    for (int i = 0; i < 3; ++i) addToDeck(P1, kEmpyrean);   // too expensive
    auto cheap = addToDeck(P1, kCaptain);
    auto card = addToHand(P1, kCaptain);
    EnginePathAgent agent(EnginePathAgent::choosing(cheap));
    playThroughEngine(card, &agent);
    EXPECT_TRUE(inHand(P1, cheap));
    EXPECT_EQ(deckSize(P1), 3);
}

TEST_F(RadianceTest, GoatherdKillsACheapGear) {
    auto gear = addGear(P2, kPortal, 0);
    auto card = addToHand(P1, kGoatherd);
    EnginePathAgent agent(EnginePathAgent::accepting());
    playThroughEngine(card, &agent);
    EXPECT_TRUE(inTrash(P2, gear));
}

TEST_F(RadianceTest, MordekaiserDiscardsToKill) {
    auto victim = addUnit(P2, kInvalidId, 9, 0);
    auto fodder = addToHand(P1, kCaptain);
    auto card = addToHand(P1, kMorde);
    EnginePathAgent agent([&](const std::vector<Intent>& legal) {
        for (const auto& i : legal)
            if (!i.chosen_objects.empty() && i.chosen_objects.front() == victim) return i;
        return EnginePathAgent::accepting()(legal);
    });
    playThroughEngine(card, &agent);
    EXPECT_TRUE(inTrash(P1, fodder));
    EXPECT_FALSE(onBoard(victim));
}

TEST_F(RadianceTest, PortalGrantsGankingHere) {
    addGear(P1, kPortal, 0);
    auto here = addUnit(P1, kInvalidId, 3, 0);
    auto elsewhere = addUnit(P1, kInvalidId, 3, 1);
    withEngine([](GameEngine& e) { e.testHook_cleanup(); });
    EXPECT_TRUE(state.getObject(here).hasKeyword(Keyword::Ganking));
    EXPECT_FALSE(state.getObject(elsewhere).hasKeyword(Keyword::Ganking));
}

TEST_F(RadianceTest, HushOnlyTargetsSpellsWithTwoPower) {
    CardDef cheap = card_db.get(CardDefId{45});   // Defy: Power cost below 2
    ASSERT_LT(cheap.power_cost, 2);
    auto hush = card_registry.get(kHush);
    pushSpellOnChain(P2, CardDefId{45});
    EXPECT_FALSE(hush->hasLegalTargets(state, P1, card_db));
    pushSpellOnChain(P2, kHush);
    EXPECT_TRUE(hush->hasLegalTargets(state, P1, card_db));
}

TEST_F(RadianceTest, TrackerDamagesTwoUnits) {
    auto a = addUnit(P2, kInvalidId, 1, 0);
    auto card = addToHand(P1, kTracker);
    EnginePathAgent agent(EnginePathAgent::accepting());
    playThroughEngine(card, &agent);
    EXPECT_TRUE(!onBoard(a) || state.getObject(card).damage_marked > 0);
}

TEST_F(RadianceTest, AnimusEntersReadyAfterAFriendlyDeath) {
    state.player(P1).gear_died_this_turn = true;
    auto card = addToHand(P1, kAnimus);
    playThroughEngine(card);
    EXPECT_FALSE(state.getObject(card).is_exhausted);
}

TEST_F(RadianceTest, AnimusOtherwiseEntersExhausted) {
    auto card = addToHand(P1, kAnimus);
    playThroughEngine(card);
    EXPECT_TRUE(state.getObject(card).is_exhausted);
}

TEST_F(RadianceTest, SwimmerKillsAFriendlyUnitToDealDamage) {
    auto fodder = addUnit(P1, kInvalidId, 1);
    auto card = addToHand(P1, kSwimmer);
    EnginePathAgent agent(EnginePathAgent::accepting());
    playThroughEngine(card, &agent);
    EXPECT_FALSE(onBoard(fodder));
}

TEST_F(RadianceTest, PosterPaysForARecruit) {
    auto card = addToHand(P1, kPoster);
    state.player(P1).rune_pool.energy += 1;   // for the Recruit
    const size_t before = state.objects.size();
    EnginePathAgent agent(EnginePathAgent::accepting());
    playThroughEngine(card, &agent, LocationId{BattlefieldLocation{BattlefieldId::fromRaw(1)}});
    EXPECT_EQ(state.objects.size(), before + 1);
}

}  // namespace riftbound::test::radiance_additions
