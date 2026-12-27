#include "game/magic/spell_learning_conversation_state.h"

namespace ddd {

static const ClassBinder<SpellLearningConversationState> binder_SpellLearningConversationState(
    "SpellLearningConversationState", "res://scripts/magic/spell_learning_conversation_state.gd", [](ClassInfo& c) {
        c.field("teacher_id", &SpellLearningConversationState::teacher_id);
        c.field("magic_order_id", &SpellLearningConversationState::magic_order_id);
        c.field("npc_id", &SpellLearningConversationState::npc_id);
        c.field("mode", &SpellLearningConversationState::mode);
        c.field("selected_spell_id", &SpellLearningConversationState::selected_spell_id);
        c.field("last_quote", &SpellLearningConversationState::last_quote);
        c.field("last_result", &SpellLearningConversationState::last_result);
        c.field("completed", &SpellLearningConversationState::completed);
        c.field("cancelled", &SpellLearningConversationState::cancelled);
    });

}  // namespace ddd
