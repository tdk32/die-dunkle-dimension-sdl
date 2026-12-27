// Uebersetzt aus scripts/quests/quest_state_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class GameFlagState;
class QuestCatalog;

class QuestStateService : public RefCounted {
    DDD_CLASS(QuestStateService, RefCounted)
public:
    Signal quest_step_changed{this, "quest_step_changed"_s};  // quest_id, old_step_id, new_step_id
    Signal quest_completed{this, "quest_completed"_s};        // quest_id

    Ref<QuestCatalog> catalog;
    Dictionary completed;
    Dictionary current_steps;

    void _init(Ref<QuestCatalog> quest_catalog = nullptr);
    String get_current_step(String quest_id, Ref<GameFlagState> flag_state);
    bool mark_step(String quest_id, String step_id);
    bool mark_completed(String quest_id);
    bool is_completed(String quest_id);
    bool are_start_conditions_met(String quest_id, Ref<GameFlagState> flag_state);
    bool are_completion_conditions_met(String quest_id, Ref<GameFlagState> flag_state);
    bool _has_step(String quest_id, String step_id);
    bool _conditions_met(Variant conditions, Ref<GameFlagState> flag_state);
};

}  // namespace ddd
