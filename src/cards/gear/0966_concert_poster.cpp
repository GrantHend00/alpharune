#include "cards/card.h"
#include "cards/card_helpers.h"
#include "cards/card_registry.h"
#include "core/game_state.h"
#include "core/events.h"
#include "engine/effect_executor.h"
#include <algorithm>
#include <vector>

namespace riftbound {
namespace {

class ConcertPoster : public GearCard {
public:
    const CardDef& def() const override { return def_; }
    // [Deploy] When you play this or when you conquer here, you may pay [1] to
    // play a 1 [M] Recruit unit token to your base.
    bool isDeploy() const override { return true; }
    std::vector<TriggerType> triggerTypes() const override {
        return {TriggerType::WhenYouPlayMe, TriggerType::WhenIConquer, TriggerType::WhenIHold};
    }
    void onTrigger(CardContext& ctx, const std::vector<GameObjectId>&) override {
        if (ctx.firing_trigger == TriggerType::WhenIHold) {
            if (ctx.state.objectExists(ctx.source)) ctx.executor.killObject(ctx.source);
            return;
        }
        if (!canPayEnergy(ctx, ctx.controller, 1) ||
            !ctx.executor.confirmNow(ctx.controller, "Concert Poster: pay 1 for a Recruit"))
            return;
        if (!payEnergy(ctx, ctx.controller, 1)) return;
        ctx.executor.createToken(ctx.controller, CardType::Unit, "Recruit", 1, {"Recruit"},
                                 KeywordSet{}, LocationId{BaseLocation{ctx.controller}}, false);
    }
private:
    const CardDef def_ = [] {
        CardDef d;
        d.id = 966;
        d.def_id = "rad-116-167";
        d.name = "Concert Poster";
        d.set_code = "RAD";
        d.set_name = "Radiance";
        d.public_code = "RAD-116/167";
        d.collector_number = 116;
        d.card_type = CardType::Gear;
        d.domains = {Domain::Order};
        d.energy_cost = 1;
        d.tags = {"Device"};
        d.ability_text = R"RB([Deploy] (Play this only to a battlefield. When an opponent holds here, kill this.)
When you play this or when you conquer here, you may pay [1] to play a 1 [M] Recruit unit token to your base.)RB";
        return d;
    }();
};

}  // anonymous namespace

void register_card_966(CardRegistry& r) { r.registerCard(966, std::make_unique<ConcertPoster>()); }

}  // namespace riftbound
