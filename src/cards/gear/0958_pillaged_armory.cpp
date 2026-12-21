#include "cards/card.h"
#include "cards/card_helpers.h"
#include "cards/card_registry.h"
#include "core/game_state.h"
#include "core/events.h"
#include "engine/effect_executor.h"
#include <algorithm>

namespace riftbound {
namespace {

class PillagedArmory : public GearCard {
public:
    const CardDef& def() const override { return def_; }
    // [Deploy] When you play this or when you conquer here, [Buff] a friendly unit.
    bool isDeploy() const override { return true; }
    std::vector<TriggerType> triggerTypes() const override {
        return {TriggerType::WhenYouPlayMe, TriggerType::WhenIConquer, TriggerType::WhenIHold};
    }
    void onTrigger(CardContext& ctx, const std::vector<GameObjectId>&) override {
        // WhenIHold reaches a Deploy gear only when an opponent holds here.
        if (ctx.firing_trigger == TriggerType::WhenIHold) {
            if (ctx.state.objectExists(ctx.source)) ctx.executor.killObject(ctx.source);
            return;
        }
        auto units = chooseableUnits(ctx.state, ctx.controller, [&](const GameObject& u) {
            return u.controller == ctx.controller && u.buff_count == 0;
        });
        if (units.empty()) return;
        GameObjectId picked = pickTarget(ctx, "Pillaged Armory: buff a friendly unit", units);
        if (picked == kInvalidId) return;
        ctx.executor.buffUnit(picked);
    }
private:
    const CardDef def_ = [] {
        CardDef d;
        d.id = 958;
        d.def_id = "rad-073-167";
        d.name = "Pillaged Armory";
        d.set_code = "RAD";
        d.set_name = "Radiance";
        d.public_code = "RAD-073/167";
        d.collector_number = 73;
        d.card_type = CardType::Gear;
        d.domains = {Domain::Body};
        d.energy_cost = 1;
        d.tags = {"Device"};
        d.ability_text = R"RB([Deploy] (Play this only to a battlefield. When an opponent holds here, kill this.)
When you play this or when you conquer here, [Buff] a friendly unit. (Give it a +1 [S] buff if it doesn't have one.))RB";
        return d;
    }();
};

}  // anonymous namespace

void register_card_958(CardRegistry& r) { r.registerCard(958, std::make_unique<PillagedArmory>()); }

}  // namespace riftbound
