#include "cards/card.h"
#include "cards/card_helpers.h"
#include "cards/card_registry.h"
#include "core/game_state.h"
#include "core/events.h"
#include "engine/effect_executor.h"
#include <algorithm>

namespace riftbound {
namespace {

class TrifarianCaptain : public UnitCard {
public:
    const CardDef& def() const override { return def_; }
    // Look at the top 4; may draw a unit or gear costing <= [3] and <= [A]; recycle the rest.
    TriggerType triggerType() const override { return TriggerType::WhenYouPlayMe; }
    static std::vector<GameObjectId> topFour(CardContext& ctx) {
        const auto& deck = ctx.state.player(ctx.controller).main_deck;
        std::vector<GameObjectId> out;
        for (auto it = deck.rbegin(); it != deck.rend() && out.size() < 4; ++it)
            if (ctx.state.objectExists(*it)) out.push_back(*it);
        return out;
    }
    void onTrigger(CardContext& ctx, const std::vector<GameObjectId>&) override {
        const auto top = topFour(ctx);
        for (auto id : top) knowledge::shown(ctx.state, id, knowledge::only(ctx.controller));
        std::vector<GameObjectId> ok;
        for (auto id : top) {
            const auto& o = ctx.state.getObject(id);
            if (!o.isUnit() && !o.isGear()) continue;
            const auto& d = ctx.executor.cardDB().get(o.card_def_id);
            if (d.energy_cost <= 3 && d.power_cost <= 1) ok.push_back(id);
        }
        auto picked = selectObject(ctx, "Trifarian Captain: draw a card from the top 4", ok,
                                   7, /*may_decline=*/true);
        if (!picked.has_value()) return;
        const GameObjectId drawn = *picked;
        if (drawn != kInvalidId) {
            const auto& o = ctx.state.getObject(drawn);
            ctx.events.emit(CardRevealedEvent{drawn, o.card_def_id, o.owner, true,
                                              ctx.controller, ZoneType::MainDeck});
            deck::take(ctx.state, drawn, deck::Place::Held, knowledge::everyone(), false);
            ctx.executor.drawHeldCard(ctx.controller, drawn, true);
        }
        std::vector<GameObjectId> rest;
        for (auto id : top) {
            if (id == drawn) continue;
            deck::take(ctx.state, id, deck::Place::Held, knowledge::only(ctx.controller), false);
            rest.push_back(id);
        }
        if (!rest.empty()) ctx.executor.recycleCards(ctx.controller, rest);
    }
private:
    const CardDef def_ = [] {
        CardDef d;
        d.id = 961;
        d.def_id = "rad-129-167";
        d.name = "Trifarian Captain";
        d.set_code = "RAD";
        d.set_name = "Radiance";
        d.public_code = "RAD-129/167";
        d.collector_number = 129;
        d.card_type = CardType::Unit;
        d.domains = {Domain::Order};
        d.energy_cost = 2;
        d.might = 1;
        d.ability_text = R"RB(When you play me, look at the top 4 cards of your Main Deck. You may reveal from among them a unit or gear with Energy cost no more than [3] and with Power cost no more than [A] and draw it. Recycle the rest.)RB";
        return d;
    }();
};

}  // anonymous namespace

void register_card_961(CardRegistry& r) { r.registerCard(961, std::make_unique<TrifarianCaptain>()); }

}  // namespace riftbound
