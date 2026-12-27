#include "game/quests/keyword_interaction_request.h"

namespace ddd {

static const ClassBinder<KeywordInteractionRequest> binder_KeywordInteractionRequest(
    "KeywordInteractionRequest", "res://scripts/quests/keyword_interaction_request.gd", [](ClassInfo& c) {
        c.field("npc_id", &KeywordInteractionRequest::npc_id);
        c.field("location_id", &KeywordInteractionRequest::location_id);
        c.field("keyword_text", &KeywordInteractionRequest::keyword_text);
        c.field("normalized_keyword", &KeywordInteractionRequest::normalized_keyword);
        c.field("followup_text", &KeywordInteractionRequest::followup_text);
        c.field("character_state", &KeywordInteractionRequest::character_state);
        c.field("flag_state", &KeywordInteractionRequest::flag_state);
        c.field("quest_item_state", &KeywordInteractionRequest::quest_item_state);
        c.field("travel_state", &KeywordInteractionRequest::travel_state);
        c.field("interaction_id", &KeywordInteractionRequest::interaction_id);
        c.field("confirmed", &KeywordInteractionRequest::confirmed);
        c.field("gates_confirmed", &KeywordInteractionRequest::gates_confirmed);
        c.field("quantity", &KeywordInteractionRequest::quantity);
        c.field("quantity_supplied", &KeywordInteractionRequest::quantity_supplied);
    });

}  // namespace ddd
