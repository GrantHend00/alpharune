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

class BilgewaterTracker : public UnitCard {
public:
    const CardDef& def() const override { return def_; }
    // When you play me, deal 1 to each of up to 2 units.
    TriggerType triggerType() const override { return TriggerType::WhenYouPlayMe; }
    void onTrigger(CardContext& ctx, const std::vector<GameObjectId>&) override {
        auto units = [&](GameObjectId except) {
            std::vector<GameObjectId> out;
            for (const auto& [id, u] : ctx.state.objects.onBoard())
                if (u.isUnit() && u.location.has_value() && id != except &&
                    !(u.controller != ctx.controller && u.untargetable_by_enemy))
                    out.push_back(id);
            return out;
        };
        auto first = selectObject(ctx, "Bilgewater Tracker: deal 1 to a unit",
                                  units(kInvalidId), 7, /*may_decline=*/true);
        if (!first.has_value() || *first == kInvalidId) return;
        auto second = selectObject(ctx, "Bilgewater Tracker: deal 1 to another unit",
                                   units(*first), 11, /*may_decline=*/true);
        if (!second.has_value()) return;
        std::vector<GameObjectId> hit{*first};
        if (*second != kInvalidId) hit.push_back(*second);
        for (auto t : hit)
            if (ctx.state.objectExists(t)) ctx.executor.dealDamage(t, 1, ctx.source);
        for (auto t : hit)
            if (ctx.state.objectExists(t) && ctx.state.getObject(t).location.has_value() &&
                ctx.state.getObject(t).hasLethalDamage())
                ctx.executor.killObject(t);
    }
private:
    const CardDef def_ = [] {
        CardDef d;
        d.id = 963;
        d.def_id = "rad-003-167";
        d.name = "Bilgewater Tracker";
        d.set_code = "RAD";
        d.set_name = "Radiance";
        d.public_code = "RAD-003/167";
        d.collector_number = 3;
        d.card_type = CardType::Unit;
        d.domains = {Domain::Fury};
        d.energy_cost = 3;
        d.might = 3;
        d.ability_text = R"RB(When you play me, deal 1 to each of up to 2 units.)RB";
        return d;
    }();
};

}  // anonymous namespace

void register_card_963(CardRegistry& r) { r.registerCard(963, std::make_unique<BilgewaterTracker>()); }

}  // namespace riftbound
