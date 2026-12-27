#include "game/kings/king_dragon_claw_reward_service.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"

namespace ddd {

const TypedArray<String>& KingDragonClawRewardService::MSG_REWARD_LINES() {
    static const TypedArray<String> value = array_of<String>(
        {"DU HAST DEN"_s, "RIESENLINDWURM"_s, "GETÖTET UND"_s, "MEINE TOCHTER"_s, "SHEILA GERETTET."_s, "ZUM DANK DAFÜR"_s,
         "SCHENKE ICH DIR"_s, "1OOO GOLDSTÜCKE."_s});
    return value;
}

const TypedArray<Int>& KingDragonClawRewardService::MSG_REWARD_PAGE_BREAK_AFTER() {
    static const TypedArray<Int> value = array_of<Int>({4});
    return value;
}

TypedArray<String> KingDragonClawRewardService::_reward_messages() {
    return MSG_REWARD_LINES().duplicate();
}

// Liefert die Belohnungsmeldungen (leer, falls die Bedingung nicht
// erfuellt ist) und mutiert bei Erfolg `character.gold` sowie das
// Erledigt-Flag in `game_state`. Ohne Charakter/GameState: keine Aktion.
TypedArray<String> KingDragonClawRewardService::try_claim(Ref<CharacterData> character, Ref<GameStateData> game_state) {
    TypedArray<String> no_reward;
    if (character == nullptr || game_state == nullptr) {
        return no_reward;
    }
    Ref<QuestItemState> quest_item_state = game_state->quest_item_state;
    Ref<GameFlagState> flag_state = game_state->game_flag_state;
    if (quest_item_state == nullptr || flag_state == nullptr) {
        return no_reward;
    }
    if (!quest_item_state->has_quest_item(DRAGON_CLAW_ITEM)) {
        return no_reward;
    }
    if (flag_state->has_flag(REWARD_CLAIMED_FLAG)) {
        return no_reward;
    }
    character->gold += REWARD_GOLD_AMOUNT;
    flag_state->set_flag(REWARD_CLAIMED_FLAG, true);
    game_state->character_updated.emit(character);
    return _reward_messages();
}

static const ClassBinder<KingDragonClawRewardService> binder_KingDragonClawRewardService(
    "KingDragonClawRewardService", "res://scripts/kings/king_dragon_claw_reward_service.gd", [](ClassInfo& c) {
        c.constant("MSG_REWARD_LINES", [] { return Variant(KingDragonClawRewardService::MSG_REWARD_LINES()); });
        c.constant("MSG_REWARD_PAGE_BREAK_AFTER", [] { return Variant(KingDragonClawRewardService::MSG_REWARD_PAGE_BREAK_AFTER()); });
        c.constant("MSG_REWARD_GOLD_TYPO", [] { return Variant(KingDragonClawRewardService::MSG_REWARD_GOLD_TYPO); });
    });

}  // namespace ddd
