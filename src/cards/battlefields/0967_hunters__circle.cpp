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

class HuntersCircle : public BattlefieldCard {
public:
    const CardDef& def() const override { return def_; }
    // For each player, the first unit or gear they play here on their turn
    // costs [1] less.
    void applyPassiveAura(GameState& state, PlayerId) const override {
        for (auto& bf : state.battlefields) {
            if (!state.objectExists(bf.card_object_id)) continue;
            if (state.getObject(bf.card_object_id).card_def_id != cardDefId()) continue;
            bf.first_play_discount = 1;
        }
    }
private:
    const CardDef def_ = [] {
        CardDef d;
        d.id = 967;
        d.def_id = "rad-163-167";
        d.name = "Hunters' Circle";
        d.set_code = "RAD";
        d.set_name = "Radiance";
        d.public_code = "RAD-163/167";
        d.collector_number = 163;
        d.card_type = CardType::Battlefield;
        d.ability_text = R"RB(For each player, the first unit or gear they play here on their turn costs [1] less.)RB";
        return d;
    }();
};

}  // anonymous namespace

void register_card_967(CardRegistry& r) { r.registerCard(967, std::make_unique<HuntersCircle>()); }

}  // namespace riftbound
