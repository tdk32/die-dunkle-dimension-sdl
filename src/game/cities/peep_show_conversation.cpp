#include "game/cities/peep_show_conversation.h"

#include "game/cities/peep_show_service.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/loot/gold_service.h"

namespace ddd {

const TypedArray<String>& PeepShowConversation::MSG_ASK_COIN() {
    static const TypedArray<String> value = array_of<String>({"WILLST DU EINE"_s, "MÜNZE EIN-"_s, "WERFEN?"_s});
    return value;
}

// Z. 1110-1111: drei gelbe Zeilen, dann die J/N-Abfrage.
TypedArray<Ref<LocationDialogueStep>> PeepShowConversation::start() {
    mode = Mode::COIN_CONFIRM;
    view_granted = false;
    last_gold_result = nullptr;
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String line : MSG_ASK_COIN()) {
        steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::NARRATOR));
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
    return steps;
}

bool PeepShowConversation::is_active() {
    return mode != Mode::CLOSED;
}

// Z. 1111/1112. "N" und "kein Gold" fuehren auf dieselbe Zeile und geben
// keinen Text aus -- das Original springt kommentarlos auf 100 zurueck.
TypedArray<Ref<LocationDialogueStep>> PeepShowConversation::handle_yes_no(bool is_yes) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (mode != Mode::COIN_CONFIRM) {
        return steps;
    }
    mode = Mode::CLOSED;
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, is_yes ? "J"_s : "N"_s));
    // Nr. 478: `GOSUB970` endet auf Z. 999, zwei `SYS5681` -- und sowohl
    // Z. 1112 als auch Z. 105 bringen ihren Zeilenwechsel selbst mit.
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::blank());
    if (!is_yes || !PeepShowService::can_insert_coin(_character())) {
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::END));
        return steps;
    }
    last_gold_result = GoldService::remove_gold(_character(), PeepShowService::COIN_PRICE);
    view_granted = true;
    steps.append(LocationDialogueStep::line(MSG_TEN_SECONDS, LocationDialogueStep::Role::NARRATOR));
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::END));
    return steps;
}

// Meldet einmalig, dass der Bildaufbau faellig ist.
bool PeepShowConversation::consume_view_grant() {
    bool granted = view_granted;
    view_granted = false;
    return granted;
}

Ref<CharacterData> PeepShowConversation::_character() {
    if (character_override != nullptr) {
        return character_override;
    }
    Ref<GameStateData> game_state = _game_state();
    return game_state != nullptr ? game_state->character : Ref<CharacterData>(nullptr);
}

Ref<GameStateData> PeepShowConversation::_game_state() {
    Ref<SceneTree> tree = cast<SceneTree>(Engine::get_main_loop());
    if (tree == nullptr) {
        return nullptr;
    }
    return cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
}

static const ClassBinder<PeepShowConversation> binder_PeepShowConversation(
    "PeepShowConversation", "res://scripts/cities/peep_show_conversation.gd", [](ClassInfo& c) {
        c.constant("MSG_ASK_COIN", [] { return Variant(PeepShowConversation::MSG_ASK_COIN()); });
        c.constant("MSG_TEN_SECONDS", [] { return Variant(PeepShowConversation::MSG_TEN_SECONDS); });
        c.field("mode", &PeepShowConversation::mode);
        c.method("start", &PeepShowConversation::start);
        c.method("is_active", &PeepShowConversation::is_active);
    });

}  // namespace ddd
