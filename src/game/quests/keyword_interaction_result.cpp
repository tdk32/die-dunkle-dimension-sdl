#include "game/quests/keyword_interaction_result.h"

namespace ddd {

Ref<KeywordInteractionResult> KeywordInteractionResult::block(String reason) {
    success = false;
    blocked_reason = reason;
    errors.append(reason);
    return Ref<KeywordInteractionResult>(this);
}

static const ClassBinder<KeywordInteractionResult> binder_KeywordInteractionResult(
    "KeywordInteractionResult", "res://scripts/quests/keyword_interaction_result.gd", [](ClassInfo& c) {
        c.field("success", &KeywordInteractionResult::success);
        c.field("npc_id", &KeywordInteractionResult::npc_id);
        c.field("location_id", &KeywordInteractionResult::location_id);
        c.field("keyword_id", &KeywordInteractionResult::keyword_id);
        c.field("echo", &KeywordInteractionResult::echo);
        c.field("messages", &KeywordInteractionResult::messages);
        c.field("message_page_breaks", &KeywordInteractionResult::message_page_breaks);
        c.field("echo_backspaces", &KeywordInteractionResult::echo_backspaces);
        c.field("echo_keeps_cursor", &KeywordInteractionResult::echo_keeps_cursor);
        c.field("flags_before", &KeywordInteractionResult::flags_before);
        c.field("flags_after", &KeywordInteractionResult::flags_after);
        c.field("granted_equipment", &KeywordInteractionResult::granted_equipment);
        c.field("rewards", &KeywordInteractionResult::rewards);
        c.field("map_mutations", &KeywordInteractionResult::map_mutations);
        c.field("quest_step_before", &KeywordInteractionResult::quest_step_before);
        c.field("quest_step_after", &KeywordInteractionResult::quest_step_after);
        c.field("repeat_blocked", &KeywordInteractionResult::repeat_blocked);
        c.field("blocked_reason", &KeywordInteractionResult::blocked_reason);
        c.field("ends_conversation", &KeywordInteractionResult::ends_conversation);
        c.field("cost", &KeywordInteractionResult::cost);
        c.field("cost_decline_ends_conversation", &KeywordInteractionResult::cost_decline_ends_conversation);
        c.field("cost_decline_messages", &KeywordInteractionResult::cost_decline_messages);
        c.field("quiz", &KeywordInteractionResult::quiz);
        c.field("confirm_gates", &KeywordInteractionResult::confirm_gates);
        c.field("quantity_prompt", &KeywordInteractionResult::quantity_prompt);
    });

}  // namespace ddd
