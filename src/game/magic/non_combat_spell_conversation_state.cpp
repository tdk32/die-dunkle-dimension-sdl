#include "game/magic/non_combat_spell_conversation_state.h"

namespace ddd {

static const ClassBinder<NonCombatSpellConversationState> binder_NonCombatSpellConversationState(
    "NonCombatSpellConversationState", "res://scripts/magic/non_combat_spell_conversation_state.gd", [](ClassInfo& c) {
        c.field("mode", &NonCombatSpellConversationState::mode);
        c.field("usage_context", &NonCombatSpellConversationState::usage_context);
        c.field("selected_spell_id", &NonCombatSpellConversationState::selected_spell_id);
        c.field("input_buffer", &NonCombatSpellConversationState::input_buffer);
        c.field("variable_amount", &NonCombatSpellConversationState::variable_amount);
        c.field("last_quote", &NonCombatSpellConversationState::last_quote);
        c.field("last_result", &NonCombatSpellConversationState::last_result);
        c.field("pending_echo", &NonCombatSpellConversationState::pending_echo);
    });

}  // namespace ddd
