#include "game/training/training_service.h"

#include "game/character/character_data.h"
#include "game/training/trainer_catalog.h"
#include "game/training/trainer_data.h"
#include "game/training/training_request.h"
#include "game/training/training_result.h"
#include "game/training/training_rule_data.h"

namespace ddd {

TypedArray<Ref<TrainingRuleData>> TrainingService::get_available_rules(String trainer_id, Ref<CharacterData> character) {
    TypedArray<Ref<TrainingRuleData>> available;
    if (character == nullptr) {
        return available;
    }
    for (Ref<TrainingRuleData> rule : TrainerCatalog::get_training_rules(trainer_id)) {
        available.append(rule);
    }
    return available;
}

// Prueft, ob `request` derzeit angewendet werden koennte, ohne CharacterData
// zu veraendern. Gibt bei Blockade einen Kurzgrund zurueck (siehe
// `*_REASON`-Konstanten), sonst einen leeren String.
String TrainingService::can_train(Ref<TrainingRequest> request, Ref<CharacterData> character) {
    String trainer_error = _validate_trainer_and_rule(request, character);
    if (!trainer_error.is_empty()) {
        return trainer_error;
    }
    Ref<TrainingRuleData> rule = TrainerCatalog::get_rule(request->rule_id);
    Int current_value = character->get_trainable_stat(rule->target_stat);
    bool has_points = character->get_training_points(rule->point_type) >= rule->point_cost;
    if (!has_points && current_value != rule->refusal_gate_value) {
        return NO_TRAINING_POINTS_REASON;
    }
    if (current_value >= rule->maximum_value) {
        return CAPPED_REASON;
    }
    if (!has_points) {
        return NO_TRAINING_POINTS_REASON;
    }
    if (rule->gold_cost > 0 && character->gold < rule->gold_cost) {
        return NO_GOLD_REASON;
    }
    return ""_s;
}

Ref<TrainingResult> TrainingService::apply_training(
    Ref<TrainingRequest> request, Ref<CharacterData> character, Ref<RandomNumberGenerator> _rng) {
    Ref<TrainingResult> result = make<TrainingResult>();
    result->trainer_id = request != nullptr ? request->trainer_id : ""_s;
    result->rule_id = request != nullptr ? request->rule_id : ""_s;
    String trainer_error = _validate_trainer_and_rule(request, character);
    if (!trainer_error.is_empty()) {
        result->add_error(trainer_error);
        return result;
    }
    Ref<TrainerData> trainer = TrainerCatalog::get_trainer(request->trainer_id);
    Ref<TrainingRuleData> rule = TrainerCatalog::get_rule(request->rule_id);
    if (trainer->id != request->trainer_id || rule->trainer_id != trainer->id) {
        result->add_error("Trainingsregel passt nicht zum Trainer."_s);
        return result;
    }
    result->target_stat = rule->target_stat;
    result->point_type = rule->point_type;
    result->value_before = character->get_trainable_stat(rule->target_stat);
    result->value_after = result->value_before;
    result->points_before = character->get_training_points(rule->point_type);
    result->points_after = result->points_before;
    result->gold_before = character->gold;
    result->gold_after = character->gold;
    // Die Torzeile (Z. 1084/1086): ohne Kampfpunkt kommt nur herein, wer
    // genau auf dem Torliteral steht. Alle anderen bekommen den
    // Erfahrungssatz -- auch dann, wenn sie laengst am Cap sind.
    bool has_points = result->points_before >= rule->point_cost;
    if (!has_points && result->value_before != rule->refusal_gate_value) {
        result->add_error(NO_TRAINING_POINTS_REASON);
        return result;
    }
    if (result->value_before >= rule->maximum_value) {
        result->capped = true;
        result->add_error(CAPPED_REASON);
        return result;
    }
    // **Bewusste Abweichung.** Hier steht genau ein Fall offen: Parade auf
    // 17 ohne Kampfpunkt. Das Original faellt durch die Torzeile (17 ist
    // das Literal), traegt in Z. 1083 einen **freien** Punkt ein und stirbt
    // danach in Z. 1079 an `POKE49344,-1` mit `?ILLEGAL QUANTITY ERROR`.
    // Der Port schenkt den Punkt nicht und stuerzt nicht ab, sondern sagt
    // ab wie ueberall sonst. Aus dem Programmtext hergeleitet, am Geraet
    // noch nicht nachgestellt.
    if (!has_points) {
        result->add_error(NO_TRAINING_POINTS_REASON);
        return result;
    }
    if (rule->gold_cost > 0 && character->gold < rule->gold_cost) {
        result->add_error(NO_GOLD_REASON);
        return result;
    }
    if (!character->spend_training_points(rule->point_type, rule->point_cost)) {
        result->add_error("Trainingspunkte konnten nicht verbraucht werden."_s);
        return result;
    }
    if (rule->gold_cost > 0) {
        character->gold -= rule->gold_cost;
    }
    Int new_value = mini(result->value_before + rule->get_increment_amount(), rule->maximum_value);
    character->set_trainable_stat(rule->target_stat, new_value);
    result->value_after = new_value;
    result->points_after = character->get_training_points(rule->point_type);
    result->gold_after = character->gold;
    result->success = true;
    result->messages.append("Training erfolgreich."_s);
    return result;
}

String TrainingService::_validate_trainer_and_rule(Ref<TrainingRequest> request, Ref<CharacterData> character) {
    if (character == nullptr) {
        return "Kein Charakter fuer Training vorhanden."_s;
    }
    if (request == nullptr) {
        return "Keine Traininganfrage vorhanden."_s;
    }
    Ref<TrainerData> trainer = TrainerCatalog::get_trainer(request->trainer_id);
    if (trainer == nullptr) {
        return "Unbekannter Trainer: %s"_s % request->trainer_id;
    }
    if (trainer->city_id != request->city_id || trainer->npc_id != request->npc_id) {
        return "Traininganfrage passt nicht zu Stadt oder NPC."_s;
    }
    Ref<TrainingRuleData> rule = TrainerCatalog::get_rule(request->rule_id);
    if (rule == nullptr) {
        return "Unbekannte Trainingsregel: %s"_s % request->rule_id;
    }
    if (rule->trainer_id != trainer->id) {
        return "Trainingsregel %s gehoert nicht zu Trainer %s."_s % array({request->rule_id, trainer->id});
    }
    if (!trainer->training_rule_ids.has(rule->rule_id)) {
        return "Trainingsregel %s ist bei Trainer %s nicht gelistet."_s % array({request->rule_id, trainer->id});
    }
    return ""_s;
}

static const ClassBinder<TrainingService> binder_TrainingService(
    "TrainingService", "res://scripts/training/training_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
