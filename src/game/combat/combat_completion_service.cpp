#include "game/combat/combat_completion_service.h"

#include "game/character/character_data.h"
#include "game/combat/combat_completion_result.h"
#include "game/combat/combat_state.h"
#include "game/loot/combat_loot_result.h"
#include "game/loot/gold_result.h"
#include "game/loot/loot_collection_service.h"
#include "game/loot/loot_item_result.h"
#include "game/progression/experience_result.h"
#include "game/progression/progression_catalog.h"

namespace ddd {

// Verarbeitet `combat` genau einmal. Wiederholte Aufrufe fuer denselben
// Kampf liefern weiterhin ein gueltiges Ergebnis (Rueckkehr bleibt erlaubt),
// aber `progression_processed=false` und ohne erneute Meldungsausgabe
// (siehe docs/combat_completion_analysis.md Abschnitt 4).
Ref<CombatCompletionResult> CombatCompletionService::complete(Ref<CombatState> combat) {
    Ref<CombatCompletionResult> result = make<CombatCompletionResult>();
    if (combat == nullptr || !combat->combat_finished) {
        result->errors.append("Kampf ist nicht abgeschlossen -- kein Abschluss moeglich."_s);
        return result;
    }
    result->victory = combat->victory;
    result->defeat = combat->defeat;
    result->escaped = combat->escaped;
    if (combat->victory) {
        result->outcome = CombatCompletionResult::Outcome::VICTORY;
    } else if (combat->defeat) {
        result->outcome = CombatCompletionResult::Outcome::DEFEAT;
    } else {
        result->outcome = CombatCompletionResult::Outcome::ESCAPED;
    }
    result->defeated_enemy_count = combat->defeated_enemy_ids.size();
    result->world_position = combat->return_world_position;
    result->character_alive = combat->character != nullptr && combat->character->vitality > 0;
    result->return_allowed = true;
    if (combat->progression_processed) {
        return result;
    }
    combat->progression_processed = true;
    result->progression_processed = true;
    result->experience_result = _build_experience_summary(combat);
    _process_loot(combat);
    result->loot_result = combat->loot_result;
    result->messages = _build_messages(combat);
    result->loot_messages = _build_loot_messages(combat);
    return result;
}

// Uebernimmt die bei Kampfbeginn bereits gewuerfelte Beute
// (`combat.loot_result`, siehe LootRollService.roll_combat_loot()-
// Klassendoku) in CharacterData -- NUR bei Sieg, exakt einmal (Aufgabenstufe
// 3, siehe docs/combat_loot_analysis.md Abschnitt 2.2/2.4/2.5). Bei Flucht
// oder Niederlage wird der bereits gewuerfelte Betrag verworfen, niemals
// gutgeschrieben (Original erreicht Z. 255-261 in beiden Faellen nicht).
// Items werden automatisch uebernommen (kein Original-Bestaetigungspfad,
// siehe docs/combat_loot_analysis.md Abschnitt 6/8) -- eine kuenftige UI
// kann `LootCollectionService.collect_items()` mit `rejected_indices`
// erneut aufrufen, sobald ein Original-Vorbild fuer Ablehnung existiert.
void CombatCompletionService::_process_loot(Ref<CombatState> combat) {
    if (combat->loot_collection_processed) {
        return;
    }
    combat->loot_collection_processed = true;
    Ref<CombatLootResult> loot = combat->loot_result;
    if (loot == nullptr) {
        return;
    }
    loot->outcome = combat->victory  ? CombatLootResult::Outcome::VICTORY
                    : combat->defeat ? CombatLootResult::Outcome::DEFEAT
                                     : CombatLootResult::Outcome::ESCAPED;
    loot->victory = combat->victory;
    if (!combat->victory || combat->character == nullptr) {
        loot->collection_processed = true;
        return;
    }
    Ref<GoldResult> gold_result = LootCollectionService::collect_gold(combat->character, loot->gold_total);
    loot->gold_collected = gold_result->gold_added;
    loot->messages.append_array(gold_result->messages);
    combat->gold_awarded = gold_result->applied;
    if (!loot->item_results.is_empty()) {
        TypedArray<Ref<LootItemResult>> processed = LootCollectionService::collect_items(combat->character, loot->item_results);
        for (Ref<LootItemResult> item : processed) {
            if (item->accepted) {
                loot->item_collection_results.append(item);
            } else if (item->blocked_reason == "inventory_full"_s) {
                loot->inventory_full_items.append(item);
            } else {
                loot->rejected_items.append(item);
            }
        }
    }
    loot->collection_processed = true;
}

// Liest ausschliesslich bereits vorhandenen Zustand (`total_experience_
// awarded`, `character.level`/`experience` via ProgressionCatalog) --
// wendet keinen Stufenaufstieg an (docs/progression_system_analysis.md
// Abschnitt 3). `level_before`/`level_after` bleiben deshalb identisch,
// `level_up_available`/`available_level_ups` zeigen nur die Moeglichkeit an.
Ref<ExperienceResult> CombatCompletionService::_build_experience_summary(Ref<CombatState> combat) {
    Ref<ExperienceResult> summary = make<ExperienceResult>();
    Ref<CharacterData> character = combat->character;
    if (character == nullptr) {
        return summary;
    }
    // Nettoeffekt aus Gutschrift (bereits getoetete Gegner) und Fluchtstrafe
    // (docs/combat_escape_analysis.md Abschnitt 4.1/11): bei Flucht ist
    // total_experience_penalty > 0 und der Nettoeffekt kann negativ werden --
    // experience_gained spiegelt das korrekt wider, statt Gewinn und Verlust
    // getrennt auszuweisen.
    Int net_experience_change = combat->total_experience_awarded - combat->total_experience_penalty;
    summary->experience_gained = net_experience_change;
    summary->experience_after = character->experience;
    summary->experience_before = character->experience - net_experience_change;
    summary->level_before = character->level;
    summary->level_after = character->level;
    summary->available_level_ups = ProgressionCatalog::get_available_level_ups(character);
    summary->level_up_available = summary->available_level_ups > 0;
    summary->next_level_threshold = ProgressionCatalog::get_next_level_threshold(character->level);
    // Bezieht sich auf die durch `experience` erreichbare Stufe, nicht auf
    // `character.level` (siehe ProgressionService.grant_experience()).
    summary->reached_max_level = ProgressionCatalog::is_max_level(ProgressionCatalog::get_level_for_experience(character->experience));
    summary->applied = true;
    return summary;
}

// Siegzeile plus die im Original unmittelbar folgende Leerzeile (Z. 157:
// "SYS5681:PRINT"----- SIEG -----":...:SYS5681" -- der zweite SYS5681
// zusammen mit dem ersten in Z. 256 ergibt genau EINE Leerzeile vor dem
// Beuteblock).
//
// **KEINE Erfahrungsmeldung** (Korrektur 2026-08-06, Nutzerhinweis + Live-
// VICE-Bildschirmspeicherauslesung, siehe
// docs/combat_message_flow_analysis.md Abschnitt 12): das Original gibt die
// Erfahrung ausschliesslich unmittelbar beim Tod jedes einzelnen Gegners aus
// ("DU ERHÄLST" / "<n> PUNKTE.", GOSUB535) und wiederholt sie beim
// Kampfabschluss NICHT. Der Codepfad Z. 157 -> 255-258 enthaelt keinerlei
// Erfahrungsausgabe. Die frueher hier erzeugte Zeile "ERFAHRUNG: n PUNKTE."
// war eine Erfindung ohne Originalbeleg.
//
// Die Erfahrungswerte bleiben im Ergebnisobjekt (`experience_result`)
// erhalten -- sie werden nur nicht mehr als Bildschirmzeile ausgegeben.
TypedArray<String> CombatCompletionService::_build_messages(Ref<CombatState> combat) {
    TypedArray<String> messages;
    if (combat->victory) {
        // `twna` Z. 157, `twnm`/`twnp` Z. 3200 -- exakt 16 Zeichen, die volle
        // Fensterbreite.
        messages.append("----- SIEG -----"_s);
        messages.append(""_s);
    }
    // **Zur Niederlage gibt es KEIN Gegenstueck** (Abweichung Nr. 136). Hier
    // stand `"----- NIEDERLAGE -----"` -- 22 Zeichen, erfunden: `NIEDERLAGE`
    // kommt in keiner der 65 detokenisierten Dateien vor. Das Original kennt
    // den Fall gar nicht als Kampfausgang: sinkt HP unter 1, springt es nach
    // `twna` Z. 530 und baut den Todesbildschirm auf.
    //
    // Der Port macht es genauso -- `CombatFieldController` (Z. 1247) kehrt
    // bei `combat.defeat` zurueck, BEVOR es die Meldungen anzeigt. Die Zeile
    // war also nicht nur erfunden, sondern auch unerreichbar. Ein Test hat
    // sie trotzdem eingefordert.
    // Flucht (docs/combat_escape_analysis.md Abschnitt 8/11) zeigt HIER
    // bewusst KEINEN eigenen Banner -- "-- DU FLIEHST --" und die
    // Strafmeldung wurden bereits live beim Fluchtschritt selbst gezeigt
    // (CombatEscapeService.resolve_escape()), das Original kennt keinen
    // zusaetzlichen Abschlusstext nach der Flucht.
    return messages;
}

// Beuteblock (Z. 255-257): "DU ERBEUTEST" / "<n> GOLDSTÜCKE!" plus eine
// abschliessende Leerzeile (Z. 257 beginnt mit SYS5681). Nur bei Sieg UND
// tatsaechlich gewuerfeltem Betrag -- Z. 255 "IFG=.GOTO3" ueberspringt den
// gesamten Block bei G=0, dann folgt auf die Siegzeile direkt die Rueckkehr.
TypedArray<String> CombatCompletionService::_build_loot_messages(Ref<CombatState> combat) {
    TypedArray<String> messages;
    if (!combat->victory || combat->loot_result == nullptr || combat->loot_result->gold_total <= 0) {
        return messages;
    }
    messages.append_array(combat->loot_result->messages);
    messages.append(""_s);
    return messages;
}

static const ClassBinder<CombatCompletionService> binder_CombatCompletionService(
    "CombatCompletionService", "res://scripts/combat/combat_completion_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
