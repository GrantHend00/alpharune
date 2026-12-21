#include "cards/card.h"
#include "cards/card_helpers.h"
#include "cards/card_registry.h"
#include "core/game_state.h"
#include "core/events.h"
#include "engine/effect_executor.h"
#include <algorithm>

namespace riftbound {
namespace {

class Hush : public SpellCard {
public:
    const CardDef& def() const override { return def_; }
    // [Reaction] Counter a spell with Power cost [A][A] or more.
    unsigned choicesAtFinalization() const override { return kFinalizeResolve; }
    FinalizeChoice mayChooseAtFinalization(const GameState&, PlayerId, GameObjectId) const override {
        return FinalizeChoice::No;
    }
    static bool qualifies(const ChainItem& ci, const CardDB& db) {
        return ci.is_spell && ci.card_def_id != kInvalidId && db.get(ci.card_def_id).power_cost >= 2;
    }
    bool hasLegalTargets(const GameState& state, PlayerId, const CardDB& db) const override {
        return anyChainItem(state, [&](const ChainItem& ci) { return qualifies(ci, db); });
    }
    bool hasLegalTargets(const GameState& state, PlayerId) const override {
        return anyChainItem(state, [](const ChainItem& ci) { return ci.is_spell; });
    }
    void onResolve(CardContext& ctx, const std::vector<GameObjectId>&) override {
        const CardDB& db = ctx.executor.cardDB();
        const auto spell = pickChainItem(ctx, "Hush: counter a spell with Power cost 2+",
            chainItemChoices(ctx, [&](const ChainItem& ci) { return qualifies(ci, db); }));
        if (!spell.has_value() || finalizingChoices(ctx)) return;
        if (*spell != kInvalidId) counterChosenItem(ctx, *spell);
    }
private:
    const CardDef def_ = [] {
        CardDef d;
        d.id = 956;
        d.def_id = "rad-041-167";
        d.name = "Hush";
        d.set_code = "RAD";
        d.set_name = "Radiance";
        d.public_code = "RAD-041/167";
        d.collector_number = 41;
        d.card_type = CardType::Spell;
        d.domains = {Domain::Calm};
        d.energy_cost = 1;
        d.power_cost = 2;
        d.keywords.set(Keyword::Reaction);
        d.ability_text = R"RB([Reaction] (Play any time, even before spells and abilities resolve.)
Counter a spell with Power cost [A][A] or more.)RB";
        return d;
    }();
};

}  // anonymous namespace

void register_card_956(CardRegistry& r) { r.registerCard(956, std::make_unique<Hush>()); }

}  // namespace riftbound
