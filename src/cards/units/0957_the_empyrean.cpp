#include "cards/card.h"
#include "cards/card_helpers.h"
#include "cards/card_registry.h"
#include "core/game_state.h"
#include "core/events.h"
#include "engine/effect_executor.h"
#include <algorithm>

namespace riftbound {
namespace {

class TheEmpyrean : public UnitCard {
public:
    const CardDef& def() const override { return def_; }
    // [Show Off] a card. When you play me, if you showed off, [Predict] equal to
    // its Power cost, then draw 2. Simplification: the highest Power cost card
    // available is shown automatically, as the ability resolves.
    TriggerType triggerType() const override { return TriggerType::WhenYouPlayMe; }
    void onTrigger(CardContext& ctx, const std::vector<GameObjectId>&) override {
        GameObjectId best = kInvalidId;
        int power = -1;
        auto consider = [&](GameObjectId id) {
            if (id == ctx.source || !ctx.state.objectExists(id)) return;
            const auto def = ctx.state.getObject(id).card_def_id;
            const int p = def == kInvalidId ? 0 : ctx.executor.cardDB().get(def).power_cost;
            if (p > power) { power = p; best = id; }
        };
        for (auto id : ctx.state.player(ctx.controller).hand) consider(id);
        for (const auto& [id, obj] : ctx.state.objects.onBoard())
            if (obj.controller == ctx.controller && (obj.isUnit() || obj.isGear())) consider(id);
        if (best == kInvalidId) return;
        if (power > 0) ctx.executor.predict(ctx.controller, power);
        ctx.executor.drawCards(ctx.controller, 2);
    }
private:
    const CardDef def_ = [] {
        CardDef d;
        d.id = 957;
        d.def_id = "rad-060-167";
        d.name = "The Empyrean";
        d.set_code = "RAD";
        d.set_name = "Radiance";
        d.public_code = "RAD-060/167";
        d.collector_number = 60;
        d.card_type = CardType::Unit;
        d.domains = {Domain::Mind};
        d.energy_cost = 8;
        d.might = 8;
        d.tags = {"Dragon"};
        d.ability_text = R"RB([Show Off] a card. (As you play me, you may reveal a card from hand or pick another friendly one.)
When you play me, if you showed off a card, [Predict] equal to its Power cost, then draw 2. (Look at that many cards from your Main Deck. Recycle any of them and put the rest back in any order.))RB";
        return d;
    }();
};

}  // anonymous namespace

void register_card_957(CardRegistry& r) { r.registerCard(957, std::make_unique<TheEmpyrean>()); }

}  // namespace riftbound
