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

class ShimmeringSwimmer : public UnitCard {
public:
    const CardDef& def() const override { return def_; }
    // You may kill a friendly unit or gear as an additional cost to play me.
    // When you play me, if you paid the additional cost, deal 2 to a unit.
    static std::vector<GameObjectId> fodder(const GameState& state, PlayerId player,
                                            GameObjectId self) {
        std::vector<GameObjectId> out;
        for (const auto& [id, o] : state.objects.onBoard())
            if (id != self && o.controller == player && o.location.has_value() &&
                (o.isUnit() || o.isGear()))
                out.push_back(id);
        std::sort(out.begin(), out.end());
        return out;
    }
    AdditionalPlayCost additionalPlayCost(const GameState& state, const CardDB&,
                                          PlayerId player, GameObjectId self) const override {
        AdditionalPlayCost c;
        c.exists = true;
        c.payable = !fodder(state, player, self).empty();
        return c;
    }
    PlayCostAdjust payAdditionalPlayCost(
        CardContext& ctx, const std::function<bool(const PlayCostAdjust&)>&) override {
        ctx.state.getObject(ctx.source).card_counters[kAdditionalCostPaid] = 0;
        const auto options = fodder(ctx.state, ctx.controller, ctx.source);
        if (options.empty() ||
            !ctx.executor.confirmNow(ctx.controller,
                                     "Shimmering Swimmer: kill a friendly unit or gear"))
            return {};
        const auto victim = ctx.executor.chooseObjectNow(ctx.controller, options);
        if (victim == kInvalidId) return {};
        ctx.executor.killObject(victim);
        ctx.state.getObject(ctx.source).card_counters[kAdditionalCostPaid] = 1;
        return {};
    }
    TriggerType triggerType() const override { return TriggerType::WhenYouPlayMe; }
    bool triggerCondition(const GameState& state, GameObjectId source, PlayerId,
                          TriggerType, GameObjectId) const override {
        if (!state.objectExists(source)) return false;
        const auto& c = state.getObject(source).card_counters;
        const auto it = c.find(kAdditionalCostPaid);
        return it != c.end() && it->second == 1;
    }
    void onTrigger(CardContext& ctx, const std::vector<GameObjectId>&) override {
        std::vector<GameObjectId> units;
        for (const auto& [id, u] : ctx.state.objects.onBoard())
            if (u.isUnit() && u.location.has_value() &&
                !(u.controller != ctx.controller && u.untargetable_by_enemy))
                units.push_back(id);
        const auto picked = selectObject(ctx, "Shimmering Swimmer: deal 2 to a unit", units);
        if (!picked.has_value() || *picked == kInvalidId ||
            !ctx.state.objectExists(*picked)) return;
        ctx.executor.dealDamage(*picked, 2, ctx.source);
        if (ctx.state.objectExists(*picked) && ctx.state.getObject(*picked).hasLethalDamage())
            ctx.executor.killObject(*picked);
    }
private:
    const CardDef def_ = [] {
        CardDef d;
        d.id = 965;
        d.def_id = "rad-014-167";
        d.name = "Shimmering Swimmer";
        d.set_code = "RAD";
        d.set_name = "Radiance";
        d.public_code = "RAD-014/167";
        d.collector_number = 14;
        d.card_type = CardType::Unit;
        d.domains = {Domain::Fury};
        d.energy_cost = 3;
        d.might = 3;
        d.tags = {"Bilgewater"};
        d.ability_text = R"RB(You may kill a friendly unit or gear as an additional cost to play me.
When you play me, if you paid the additional cost, deal 2 to a unit.)RB";
        return d;
    }();
};

}  // anonymous namespace

void register_card_965(CardRegistry& r) { r.registerCard(965, std::make_unique<ShimmeringSwimmer>()); }

}  // namespace riftbound
