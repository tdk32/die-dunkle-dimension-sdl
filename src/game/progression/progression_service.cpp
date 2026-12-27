#include "game/progression/progression_service.h"

#include "game/character/character_data.h"
#include "game/kings/king_catalog.h"
#include "game/kings/king_data.h"
#include "game/kings/king_level_up_request.h"
#include "game/kings/king_level_up_result.h"
#include "game/progression/experience_result.h"
#include "game/progression/level_up_result.h"
#include "game/progression/level_up_rule_data.h"
#include "game/progression/progression_catalog.h"

namespace ddd {

// Schreibt `amount` Erfahrungspunkte gut (docs/progression_system_analysis.md
// Abschnitt 1.1: sofortige Gutschrift pro Toetung). Erkennt einen dadurch
// moeglicherweise verfuegbar gewordenen Stufenaufstieg (`level_up_available`/
// `available_level_ups`), wendet ihn aber nicht an -- `character.level`
// bleibt unveraendert. Lehnt negative Betraege ab (kein Originalbeleg fuer
// eine generische negative Gutschrift ueber diese API -- Tierkategorie-Abzug
// wird vom Aufrufer gesondert behandelt, siehe
// combat_state.gd::_kill_enemy()).
Ref<ExperienceResult> ProgressionService::grant_experience(Ref<CharacterData> character, Int amount) {
    Ref<ExperienceResult> result = make<ExperienceResult>();
    result->experience_before = character != nullptr ? character->experience : 0;
    result->level_before = character != nullptr ? character->level : 0;
    result->level_after = result->level_before;
    if (character == nullptr) {
        result->messages.append("Kein Charakter fuer Erfahrungsgutschrift vorhanden."_s);
        return result;
    }
    if (amount < 0) {
        result->applied = false;
        result->messages.append("Negative Erfahrung wird abgelehnt."_s);
        return result;
    }
    result->experience_gained = amount;
    character->experience = clampi(character->experience + amount, 0, MAX_EXPERIENCE);
    result->experience_after = character->experience;
    result->applied = true;
    result->available_level_ups = ProgressionCatalog::get_available_level_ups(character);
    result->level_up_available = result->available_level_ups > 0;
    result->next_level_threshold = ProgressionCatalog::get_next_level_threshold(character->level);
    // Bezieht sich auf die durch `experience` erreichbare Stufe, NICHT auf
    // `character.level` (das im Kampf unveraendert bleibt, siehe
    // docs/progression_system_analysis.md Abschnitt 3) -- sonst waere dieses
    // Feld im normalen Spiel praktisch immer false.
    result->reached_max_level = ProgressionCatalog::is_max_level(ProgressionCatalog::get_level_for_experience(character->experience));
    return result;
}

Int ProgressionService::calculate_level_for_experience(Int experience) {
    return ProgressionCatalog::get_level_for_experience(experience);
}

// Fluchtstrafe (docs/combat_escape_analysis.md Abschnitt 4.1, Z. 537:
// "EF=EF+L:IFEF<.THENEF=." mit bereits negativem L) -- zieht `amount`
// (positiver Wert) von character.experience ab, Untergrenze 0. Bewusst
// eigenstaendig statt grant_experience(-amount): Letzteres lehnt negative
// Betraege grundsaetzlich ab (kein Originalbeleg fuer eine generische
// negative Gutschrift ueber diese API).
void ProgressionService::penalize_experience(Ref<CharacterData> character, Int amount) {
    if (character == nullptr || amount <= 0) {
        return;
    }
    character->experience = maxi(character->experience - amount, 0);
}

// Wendet den belegten Koenigs-Levelaufstieg an. Originalquelle:
// `ddd.twnc.prg` Z. 1204-1211. Der Koenig vergibt alle durch Erfahrung
// erreichbaren Stufen in einem Besuch, setzt das Vitalitaetsmaximum auf
// `54 + 45 * level`, laesst Erfahrung, aktuelle Vitalitaet, Astralenergie
// und direkte Attribute unveraendert und erhoeht nur die Trainerpunkte.
Ref<KingLevelUpResult> ProgressionService::apply_level_up_at_king(
    Ref<CharacterData> character, Ref<KingData> king, Ref<KingLevelUpRequest> request, Ref<RandomNumberGenerator> rng) {
    Ref<KingLevelUpResult> result = make<KingLevelUpResult>();
    result->king_id = king != nullptr ? king->id : ""_s;
    result->level_before = character != nullptr ? character->level : 0;
    result->level_after = result->level_before;
    result->experience_before = character != nullptr ? character->experience : 0;
    result->experience_after = result->experience_before;
    String validation_error = _validate_level_up_request(character, king, request);
    if (!validation_error.is_empty()) {
        result->add_error(validation_error);
        return result;
    }
    Ref<LevelUpRuleData> rule = KingCatalog::get_level_up_rule(king->level_up_rule_id);
    if (rule == nullptr) {
        result->add_error("Level-up-Regel nicht gefunden: %s"_s % king->level_up_rule_id);
        return result;
    }
    String rule_error = _validate_level_up_rule(rule);
    if (!rule_error.is_empty()) {
        result->add_error(rule_error);
        return result;
    }
    result->available_before = ProgressionCatalog::get_available_level_ups(character);
    if (ProgressionCatalog::is_max_level(character->level)) {
        result->max_level_reached = true;
        // Z. 1220/1221. Der Grund ist ein **maschineller Schluessel**, kein
        // Anzeigetext: KingConversation hat fuer beide Absagen eigene
        // Konstanten (MAX_LEVEL_LINES/NOT_ENOUGH_EXPERIENCE_LINES, dort an
        // den Original-PRINT-Grenzen viergeteilt) und nimmt von hier nur
        // `max_level_reached` bzw. `available_before`.
        //
        // Bis zum 2026-08-21 stand hier der ganze Satz -- die zweite Fassung
        // derselben Originalzeilen, ungelesen und deshalb abgedriftet: erst
        // "DAS BOESE" in ASCII-Umschrift (Nr. 131), dann die verlorene
        // Zeilenaufteilung (Nr. 133). Ein Grund, der wie ein Anzeigetext
        // aussieht, wird irgendwann als einer benutzt.
        result->add_error(MAX_LEVEL_REASON);
        return result;
    }
    if (result->available_before <= 0) {
        // Z. 1222/1223, siehe oben.
        result->add_error(NOT_ENOUGH_EXPERIENCE_REASON);
        return result;
    }
    Int target_level = _determine_target_level(character, rule);
    TypedArray<Ref<LevelUpResult>> prepared = _prepare_level_up_results(character, target_level, rule, rng);
    if (prepared.is_empty()) {
        result->add_error("Kein anwendbarer Stufenaufstieg vorbereitet."_s);
        return result;
    }
    _apply_prepared_level_ups(character, prepared);
    result->success = true;
    result->level_up_results = prepared;
    result->levels_applied = prepared.size();
    result->level_after = character->level;
    result->experience_after = character->experience;
    result->available_after = ProgressionCatalog::get_available_level_ups(character);
    result->max_level_reached = ProgressionCatalog::is_max_level(character->level);
    result->messages.append_array(_build_king_level_messages(character->level));
    return result;
}

String ProgressionService::_validate_level_up_request(Ref<CharacterData> character, Ref<KingData> king, Ref<KingLevelUpRequest> request) {
    if (character == nullptr) {
        return "Kein Charakter fuer Koenigsaufstieg vorhanden."_s;
    }
    if (king == nullptr) {
        return "Kein Koenig fuer Stufenaufstieg angegeben."_s;
    }
    if (!king->level_up_enabled) {
        return "Dieser Koenig bietet keinen Stufenaufstieg an."_s;
    }
    if (character->experience < 0) {
        return "Negative Erfahrung ist ungueltig."_s;
    }
    if (request != nullptr) {
        if (request->king_id != king->id) {
            return "Koenigsanfrage passt nicht zur Koenigs-ID."_s;
        }
        if (request->city_id != king->city_id || request->npc_id != king->npc_id) {
            return "Koenigsanfrage passt nicht zu Stadt oder NPC."_s;
        }
    }
    return ""_s;
}

String ProgressionService::_validate_level_up_rule(Ref<LevelUpRuleData> rule) {
    if (rule->rule_id.is_empty()) {
        return "Level-up-Regel ohne ID."_s;
    }
    if (rule->multiple_level_policy != "all_available"_s) {
        return "Nicht belegte Mehrfachaufstiegspolitik: %s"_s % rule->multiple_level_policy;
    }
    if (to_string(rule->vitality_rule.get("mode"_s, ""_s)) != "absolute_linear_by_level"_s) {
        return "Nicht belegte Vitalitaetsregel: %s"_s % to_string(rule->vitality_rule.get("mode"_s, ""_s));
    }
    if (to_string(rule->astral_rule.get("mode"_s, ""_s)) != "unchanged"_s) {
        return "Nicht belegte Astralregel: %s"_s % to_string(rule->astral_rule.get("mode"_s, ""_s));
    }
    return ""_s;
}

Int ProgressionService::_determine_target_level(Ref<CharacterData> character, Ref<LevelUpRuleData> rule) {
    Int max_level = to_int(rule->maximum_values.get("level"_s, ProgressionCatalog::get_max_level()));
    return mini(ProgressionCatalog::get_level_for_experience(character->experience), max_level);
}

TypedArray<Ref<LevelUpResult>> ProgressionService::_prepare_level_up_results(
    Ref<CharacterData> character, Int target_level, Ref<LevelUpRuleData> rule, Ref<RandomNumberGenerator> _rng) {
    TypedArray<Ref<LevelUpResult>> prepared;
    Int simulated_level = character->level;
    Int simulated_vitality_max = character->vitality_max;
    Int simulated_combat_points = character->pending_combat_training_points;
    Int simulated_attribute_points = character->pending_attribute_training_points;
    while (simulated_level < target_level) {
        Int next_level = simulated_level + rule->level_increment;
        Ref<LevelUpResult> entry = make<LevelUpResult>();
        _fill_before_values(entry, character, simulated_level, simulated_vitality_max, simulated_combat_points, simulated_attribute_points);
        entry->level_after = next_level;
        entry->vitality_after = character->vitality;
        entry->vitality_max_after = _calculate_vitality_max(next_level, rule);
        entry->astral_after = character->astral_energy;
        entry->astral_max_after = character->astral_energy_max;
        entry->attack_after = character->attack;
        entry->parry_after = character->defense;
        entry->strength_after = character->strength;
        entry->dexterity_after = character->dexterity;
        entry->intelligence_after = character->intelligence;
        entry->charisma_after = character->charisma;
        entry->pending_combat_training_after = simulated_combat_points + to_int(rule->attack_rule.get("points_per_level"_s, 1));
        entry->pending_attribute_training_after = simulated_attribute_points + to_int(rule->attribute_rules.get("points_per_level"_s, 2));
        entry->applied = true;
        // Hier stand bis zum 2026-08-21 die Diagnosezeile
        // "AUF STUFE %d ANGEHOBEN." -- **ein Satz, den das Original nirgends
        // sagt**: "ANGEHOBEN" kommt in keiner der 65 detokenisierten Dateien
        // vor. Der Koenig sagt `ICH HEBE DICH` / `AUF STUFE n AN`
        // (`twnc` Z. 1208), und genau das baut _build_king_level_messages().
        // Die Zeile war ungelesen (KingConversation nimmt
        // `KingLevelUpResult.messages`, nicht die der einzelnen
        // `LevelUpResult`) -- eine erfundene Formulierung, die nur darauf
        // wartete, dass jemand sie fuer belegt haelt. Die Stufe steht ohnehin
        // in `entry.level_after`. Abweichung Nr. 133.
        prepared.append(entry);
        simulated_level = next_level;
        simulated_vitality_max = entry->vitality_max_after;
        simulated_combat_points = entry->pending_combat_training_after;
        simulated_attribute_points = entry->pending_attribute_training_after;
    }
    return prepared;
}

void ProgressionService::_fill_before_values(
    Ref<LevelUpResult> entry, Ref<CharacterData> character, Int level, Int vitality_max, Int combat_points, Int attribute_points) {
    entry->level_before = level;
    entry->vitality_before = character->vitality;
    entry->vitality_after = character->vitality;
    entry->vitality_max_before = vitality_max;
    entry->astral_before = character->astral_energy;
    entry->astral_max_before = character->astral_energy_max;
    entry->attack_before = character->attack;
    entry->parry_before = character->defense;
    entry->strength_before = character->strength;
    entry->dexterity_before = character->dexterity;
    entry->intelligence_before = character->intelligence;
    entry->charisma_before = character->charisma;
    entry->pending_combat_training_before = combat_points;
    entry->pending_attribute_training_before = attribute_points;
}

Int ProgressionService::_calculate_vitality_max(Int level, Ref<LevelUpRuleData> rule) {
    return to_int(rule->vitality_rule.get("base"_s, 54)) + to_int(rule->vitality_rule.get("per_level"_s, 45)) * level;
}

void ProgressionService::_apply_prepared_level_ups(Ref<CharacterData> character, TypedArray<Ref<LevelUpResult>> prepared) {
    Ref<LevelUpResult> last = prepared[prepared.size() - 1];
    character->level = last->level_after;
    character->vitality_max = last->vitality_max_after;
    character->pending_combat_training_points = last->pending_combat_training_after;
    character->pending_attribute_training_points = last->pending_attribute_training_after;
}

// Testzugang zu den Aufstiegsmeldungen (Rangtabelle, Abweichung Nr. 131).
TypedArray<String> ProgressionService::king_level_messages_for_test(Int level) {
    return _build_king_level_messages(level);
}

TypedArray<String> ProgressionService::_build_king_level_messages(Int level) {
    return array_of<String>(
        {"ICH HEBE DICH"_s, "AUF STUFE %d AN"_s % level, "UND VERLEIHE DIR"_s, "DEN RANG EINES"_s,
         "%s MEINER ARMEE."_s % _rank_for_level(level)});
}

// Die Rangtabelle aus `ddd.twnc.prg` Z. 50000-50003 (`DIMR$(21)`,
// eingelesen in Z. 4). Die `DATA`-Zeilen sind unquotiert, tragen die
// PETSCII-Bytes aber wie ein Stringliteral: `F[HNRICHS` ist `0x5B` = Ä,
// also FÄHNRICHS -- dieselbe Falle wie bei den Gegnernamen
// (Abweichung Nr. 106).
//
// KORRIGIERT 2026-08-21 (Abweichung Nr. 131): hier stand die
// ASCII-Umschrift "FAEHNRICHS"/"OBERFAEHNRICHS". Betroffen sind genau
// diese zwei der zwanzig Raenge; die uebrigen achtzehn haben keinen
// Umlaut.
String ProgressionService::_rank_for_level(Int level) {
    Dictionary RANKS = dict({{2, "GEFREITEN"_s},        {3, "OBERGEFREITEN"_s},    {4, "HAUPTGEFREITEN"_s}, {5, "UNTEROFFIZIERS"_s},
                             {6, "FAHNENJUNKERS"_s},    {7, "STABSUNTEROFFIZ."_s}, {8, "FELDWEBELS"_s},     {9, "FÄHNRICHS"_s},
                             {10, "OBERFELDWEBELS"_s},  {11, "HAUPTFELDWEBELS"_s}, {12, "OBERFÄHNRICHS"_s}, {13, "STABSFELDWEBELS"_s},
                             {14, "LEUTNANTS"_s},       {15, "OBERLEUTNANTS"_s},   {16, "HAUPTMANNS"_s},    {17, "MAJORS"_s},
                             {18, "OBERSTLEUTNANTS"_s}, {19, "OBERST"_s},          {20, "GENERALS"_s},      {21, "FELDMARSCHALLS"_s}});
    return to_string(RANKS.get(level, "SOLDATEN"_s));
}

static const ClassBinder<ProgressionService> binder_ProgressionService(
    "ProgressionService", "res://scripts/progression/progression_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
