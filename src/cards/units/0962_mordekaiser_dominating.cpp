#include "cards/card.h"
#include "cards/card_helpers.h"
#include "cards/card_registry.h"
#include "core/game_state.h"
#include "core/events.h"
#include "engine/effect_executor.h"
#include <algorithm>

namespace riftbound {
namespace {

class MordekaiserDominating : public UnitCard {
public:
    const CardDef& def() const override { return def_; }
    // When you play me or when I attack, you may discard 1 to kill a unit or gear.
    unsigned choicesAtFinalization() const override { return kFinalizeTrigger; }
    std::vector<TriggerType> triggerTypes() const override {
        return {TriggerType::WhenYouPlayMe, TriggerType::WhenIAttack};
    }
    void onTrigger(CardContext& ctx, const std::vector<GameObjectId>&) override {
        auto targets = [&]() {
            std::vector<GameObjectId> out;
            for (auto& [id, obj] : ctx.state.objects.onBoard()) {
                if ((!obj.isUnit() && !obj.isGear()) || !obj.location.has_value() || obj.is_hidden) continue;
                if (obj.controller != ctx.controller && obj.untargetable_by_enemy) continue;
                out.push_back(id);
            }
            return out;
        };
        int conf = confirmOptional(ctx, "Mordekaiser: discard 1 to kill a unit or gear?", [&]() {
            return !ctx.state.player(ctx.controller).hand.empty() && !targets().empty();
        });
        if (conf <= 0) return;
        GameObjectId target = pickTarget(ctx, "Mordekaiser: choose what to kill", targets());
        if (finalizingChoices(ctx)) return;
        if (target == kInvalidId || !ctx.state.objectExists(target)) return;
        auto hand = ctx.state.player(ctx.controller).hand;
        if (hand.empty()) return;
        auto card = selectObject(ctx, "Mordekaiser: discard 1",
                                 std::vector<GameObjectId>(hand.begin(), hand.end()), 9, false,
                                 std::source_location::current(), PromptKind::Discard);
        if (!card.has_value() || *card == kInvalidId) return;
        ctx.executor.applyDiscard(ctx.controller, *card);
        if (ctx.state.objectExists(target)) ctx.executor.killObject(target);
    }
private:
    const CardDef def_ = [] {
        CardDef d;
        d.id = 962;
        d.def_id = "rad-137-167";
        d.name = "Mordekaiser, Dominating";
        d.set_code = "RAD";
        d.set_name = "Radiance";
        d.public_code = "RAD-137/167";
        d.collector_number = 137;
        d.card_type = CardType::Unit;
        d.domains = {Domain::Order};
        d.energy_cost = 9;
        d.super_type = SuperType::Champion;
        d.power_cost = 2;
        d.might = 8;
        d.tags = {"Noxus", "Mordekaiser"};
        d.ability_text = R"RB(When you play me or when I attack, you may discard 1 to kill a unit or gear.)RB";
        return d;
    }();
};

}  // anonymous namespace

void register_card_962(CardRegistry& r) { r.registerCard(962, std::make_unique<MordekaiserDominating>()); }

}  // namespace riftbound
