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

class LingeringAnimus : public UnitCard {
public:
    const CardDef& def() const override { return def_; }
    // I enter ready if a friendly unit or gear died this turn.
    bool entersReadyOnPlay(const GameState& state, PlayerId controller) const override {
        const auto& ps = state.player(controller);
        return ps.unit_died_this_turn || ps.gear_died_this_turn;
    }
private:
    const CardDef def_ = [] {
        CardDef d;
        d.id = 964;
        d.def_id = "rad-005-167";
        d.name = "Lingering Animus";
        d.set_code = "RAD";
        d.set_name = "Radiance";
        d.public_code = "RAD-005/167";
        d.collector_number = 5;
        d.card_type = CardType::Unit;
        d.domains = {Domain::Fury};
        d.energy_cost = 2;
        d.might = 2;
        d.tags = {"Shadow Isles", "Spirit"};
        d.ability_text = R"RB(I enter ready if a friendly unit or gear died this turn.)RB";
        return d;
    }();
};

}  // anonymous namespace

void register_card_964(CardRegistry& r) { r.registerCard(964, std::make_unique<LingeringAnimus>()); }

}  // namespace riftbound
