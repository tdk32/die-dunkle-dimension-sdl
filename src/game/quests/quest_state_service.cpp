#include "game/quests/quest_state_service.h"

#include "game/quests/game_flag_state.h"
#include "game/quests/quest_catalog.h"

namespace ddd {

void QuestStateService::_init(Ref<QuestCatalog> quest_catalog) {
    catalog = quest_catalog != nullptr ? quest_catalog : make<QuestCatalog>();
    if (catalog->quests.is_empty()) {
        catalog->load_default();
    }
}

String QuestStateService::get_current_step(String quest_id, Ref<GameFlagState> flag_state) {
    Dictionary quest = catalog->get_quest(quest_id);
    if (quest.is_empty()) {
        return ""_s;
    }
    for (Variant step : each<Variant>(quest.get("steps"_s, Array()))) {
        if (!is<Dictionary>(step)) {
            continue;
        }
        String complete_flag = to_string(step.to<Dictionary>().get("completion_flag_id"_s, ""_s));
        if (!complete_flag.is_empty() && flag_state != nullptr && flag_state->has_flag(complete_flag)) {
            current_steps.set(quest_id, to_string(step.to<Dictionary>().get("step_id"_s, ""_s)));
        }
    }
    return to_string(current_steps.get(quest_id, ""_s));
}

bool QuestStateService::mark_step(String quest_id, String step_id) {
    if (completed.has(quest_id) || !_has_step(quest_id, step_id)) {
        return false;
    }
    String old_step = to_string(current_steps.get(quest_id, ""_s));
    if (old_step == step_id) {
        return true;
    }
    current_steps.set(quest_id, step_id);
    quest_step_changed.emit(quest_id, old_step, step_id);
    return true;
}

bool QuestStateService::mark_completed(String quest_id) {
    if (completed.has(quest_id) || catalog->get_quest(quest_id).is_empty()) {
        return false;
    }
    completed.set(quest_id, true);
    quest_completed.emit(quest_id);
    return true;
}

bool QuestStateService::is_completed(String quest_id) {
    return completed.has(quest_id);
}

bool QuestStateService::are_start_conditions_met(String quest_id, Ref<GameFlagState> flag_state) {
    Dictionary quest = catalog->get_quest(quest_id);
    if (quest.is_empty()) {
        return false;
    }
    return _conditions_met(quest.get("start_conditions"_s, Array()), flag_state);
}

bool QuestStateService::are_completion_conditions_met(String quest_id, Ref<GameFlagState> flag_state) {
    Dictionary quest = catalog->get_quest(quest_id);
    if (quest.is_empty()) {
        return false;
    }
    return _conditions_met(quest.get("completion_conditions"_s, Array()), flag_state);
}

bool QuestStateService::_has_step(String quest_id, String step_id) {
    Dictionary quest = catalog->get_quest(quest_id);
    if (quest.is_empty() || step_id.is_empty()) {
        return false;
    }
    for (Variant step : each<Variant>(quest.get("steps"_s, Array()))) {
        if (is<Dictionary>(step) && to_string(step.to<Dictionary>().get("step_id"_s, ""_s)) == step_id) {
            return true;
        }
    }
    return false;
}

bool QuestStateService::_conditions_met(Variant conditions, Ref<GameFlagState> flag_state) {
    if (!is<Array>(conditions)) {
        return true;
    }
    for (Variant condition : each<Variant>(conditions)) {
        if (!is<Dictionary>(condition)) {
            continue;
        }
        String flag_id = to_string(condition.to<Dictionary>().get("flag_id"_s, ""_s));
        Variant expected = condition.to<Dictionary>().get("value"_s, true);
        if (flag_id.is_empty() || flag_state == nullptr || flag_state->get_value(flag_id) != expected) {
            return false;
        }
    }
    return true;
}

static const ClassBinder<QuestStateService> binder_QuestStateService(
    "QuestStateService", "res://scripts/quests/quest_state_service.gd", [](ClassInfo& c) {
        c.field("catalog", &QuestStateService::catalog);
        c.field("completed", &QuestStateService::completed);
        c.field("current_steps", &QuestStateService::current_steps);
    });

}  // namespace ddd
