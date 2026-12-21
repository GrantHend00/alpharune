#include "cards/card.h"
#include "cards/card_helpers.h"
#include "cards/card_registry.h"
#include "core/game_state.h"
#include "core/events.h"
#include "engine/effect_executor.h"
#include <algorithm>

namespace riftbound {
namespace {

class PortablePortal : public GearCard {
public:
    const CardDef& def() const override { return def_; }
    // [Deploy] When you play this, you may pay [C] to ready a unit here.
    // Friendly units here have [Ganking].
    bool isDeploy() const override { return true; }
    std::vector<TriggerType> triggerTypes() const override {
        return {TriggerType::WhenYouPlayMe, TriggerType::WhenIHold};
    }
    void applyPassiveAura(GameState& state, PlayerId controller) const override {
        for (const auto& [gid, gear] : state.objects.onBoard()) {
            if (gear.card_def_id != cardDefId() || gear.controller != controller) continue;
            if (!gear.location.has_value()) continue;
            for (auto& [uid, u] : state.objects.onBoard())
                if (u.isUnit() && u.controller == controller && u.location.has_value() &&
                    *u.location == *gear.location)
                    auraKeyword(u, gid, Keyword::Ganking);
        }
    }
    void onTrigger(CardContext& ctx, const std::vector<GameObjectId>&) override {
        if (!ctx.state.objectExists(ctx.source)) return;
        if (ctx.firing_trigger == TriggerType::WhenIHold) {
            ctx.executor.killObject(ctx.source);
            return;
        }
        auto units = [&]() {
            std::vector<GameObjectId> out;
            const auto& self = ctx.state.getObject(ctx.source);
            if (!self.location.has_value() ||
                !payableOnePower(ctx.state, ctx.controller, Domain::Body)) return out;
            for (const auto& [id, u] : ctx.state.objects.onBoard())
                if (u.isUnit() && u.controller == ctx.controller && u.is_exhausted &&
                    u.location.has_value() && *u.location == *self.location)
                    out.push_back(id);
            return out;
        };
        auto picked = selectObject(ctx, "Portable Portal: pay to ready a unit here", units(),
                                   7, /*may_decline=*/true);
        if (!picked.has_value() || *picked == kInvalidId) return;
        if (!payOnePower(ctx, ctx.controller, Domain::Body)) return;
        ctx.executor.readyObject(*picked);
    }
private:
    const CardDef def_ = [] {
        CardDef d;
        d.id = 960;
        d.def_id = "rad-087-167";
        d.name = "Portable Portal";
        d.set_code = "RAD";
        d.set_name = "Radiance";
        d.public_code = "RAD-087/167";
        d.collector_number = 87;
        d.card_type = CardType::Gear;
        d.domains = {Domain::Body};
        d.energy_cost = 2;
        d.tags = {"Device"};
        d.ability_text = R"RB([Deploy] (Play this only to a battlefield. When an opponent holds here, kill this.)
When you play this, you may pay [C] to ready a unit here.
Friendly units here have [Ganking]. (They can move from battlefield to battlefield.))RB";
        return d;
    }();
};

}  // anonymous namespace

void register_card_960(CardRegistry& r) { r.registerCard(960, std::make_unique<PortablePortal>()); }

}  // namespace riftbound
