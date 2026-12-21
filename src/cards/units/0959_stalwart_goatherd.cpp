#include "cards/card.h"
#include "cards/card_helpers.h"
#include "cards/card_registry.h"
#include "core/game_state.h"
#include "core/events.h"
#include "engine/effect_executor.h"
#include <algorithm>

namespace riftbound {
namespace {

class StalwartGoatherd : public UnitCard {
public:
    const CardDef& def() const override { return def_; }
    // [Shield 2]. When you play me, you may kill a gear with Energy cost [4] or less.
    unsigned choicesAtFinalization() const override { return kFinalizeTrigger; }
    TriggerType triggerType() const override { return TriggerType::WhenYouPlayMe; }
    void onTrigger(CardContext& ctx, const std::vector<GameObjectId>&) override {
        auto candidates = [&]() {
            std::vector<GameObjectId> out;
            for (auto& [id, obj] : ctx.state.objects.onBoard()) {
                if (!obj.isGear() || !obj.location.has_value()) continue;
                if (obj.controller != ctx.controller && obj.untargetable_by_enemy) continue;
                if (obj.card_def_id != kInvalidId &&
                    ctx.executor.cardDB().get(obj.card_def_id).energy_cost > 4) continue;
                out.push_back(id);
            }
            return out;
        };
        int conf = confirmOptional(ctx, "Stalwart Goatherd: kill a gear?",
                                   [&]() { return !candidates().empty(); });
        if (conf <= 0) return;
        GameObjectId gear = pickTarget(ctx, "Stalwart Goatherd: choose a gear", candidates());
        if (finalizingChoices(ctx)) return;
        if (gear == kInvalidId || !ctx.state.objectExists(gear)) return;
        ctx.executor.killObject(gear);
    }
private:
    const CardDef def_ = [] {
        CardDef d;
        d.id = 959;
        d.def_id = "rad-083-167";
        d.name = "Stalwart Goatherd";
        d.set_code = "RAD";
        d.set_name = "Radiance";
        d.public_code = "RAD-083/167";
        d.collector_number = 83;
        d.card_type = CardType::Unit;
        d.domains = {Domain::Body};
        d.energy_cost = 4;
        d.might = 2;
        d.keywords.set(Keyword::Shield);
        d.shield_value = 2;
        d.ability_text = R"RB([Shield 2] (+2 [S] while I'm a defender.)
When you play me, you may kill a gear with Energy cost [4] or less.)RB";
        return d;
    }();
};

}  // anonymous namespace

void register_card_959(CardRegistry& r) { r.registerCard(959, std::make_unique<StalwartGoatherd>()); }

}  // namespace riftbound
