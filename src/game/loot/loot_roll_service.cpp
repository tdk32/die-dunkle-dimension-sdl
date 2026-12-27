#include "game/loot/loot_roll_service.h"

#include "game/combat/combat_actor_state.h"
#include "game/loot/combat_loot_result.h"
#include "game/loot/gold_service.h"
#include "game/loot/loot_catalog.h"
#include "game/loot/loot_entry_data.h"
#include "game/loot/loot_item_result.h"
#include "game/loot/loot_roll_result.h"
#include "game/loot/loot_table_data.h"

namespace ddd {

// Itemwuerfe fuer EINEN Gegner (siehe LootTableData.item_rolls). KEIN
// Originalvorbild (docs/combat_loot_analysis.md Abschnitt 0/9) -- reine,
// dokumentierte Infrastruktur, aktuell nur ueber Testtabellen erreichbar
// (Produktionstabellen haben immer ein leeres item_rolls, siehe
// data/loot/enemy_loot_tables.json). Reihenfolge: garantierte Eintraege
// zuerst, danach gewichtete Eintraege (`weight` als Trefferwahrscheinlichkeit
// 0..1), bis `maximum_drops` erreicht ist (`0` = keine Grenze).
Ref<LootRollResult> LootRollService::roll_enemy_loot(
    Ref<CombatActorState> enemy, Ref<LootTableData> loot_table, Ref<RandomNumberGenerator> rng) {
    Ref<LootRollResult> result = make<LootRollResult>();
    if (enemy == nullptr || loot_table == nullptr || rng == nullptr) {
        result->errors.append("Gegner/Loottabelle/RNG fehlt -- kein Itemwurf moeglich."_s);
        return result;
    }
    result->enemy_id = enemy->actor_instance_id;
    result->table_id = loot_table->id;
    result->valid = true;
    TypedArray<Ref<LootItemResult>> picked;
    TypedArray<Int> picked_item_ids;
    for (Ref<LootEntryData> entry : loot_table->guaranteed_items()) {
        _maybe_add_item(entry, loot_table, enemy, picked, picked_item_ids, result->roll_values);
    }
    for (Ref<LootEntryData> entry : loot_table->weighted_items()) {
        if (loot_table->maximum_drops > 0 && picked.size() >= loot_table->maximum_drops) {
            break;
        }
        double roll = rng->randf();
        result->roll_values.append(roll);
        if (roll < entry->weight) {
            _maybe_add_item(entry, loot_table, enemy, picked, picked_item_ids, result->roll_values, rng);
        }
    }
    result->item_results = picked;
    return result;
}

void LootRollService::_maybe_add_item(
    Ref<LootEntryData> entry, Ref<LootTableData> loot_table, Ref<CombatActorState> enemy, TypedArray<Ref<LootItemResult>> picked,
    TypedArray<Int> picked_item_ids, Array roll_values, Ref<RandomNumberGenerator> rng) {
    if (loot_table->maximum_drops > 0 && picked.size() >= loot_table->maximum_drops) {
        return;
    }
    if (!loot_table->allow_duplicates && picked_item_ids.has(entry->item_id)) {
        return;
    }
    Ref<LootItemResult> item = make<LootItemResult>();
    item->item_id = entry->item_id;
    item->category = entry->category;
    item->amount = entry->minimum_amount;
    if (rng != nullptr && entry->maximum_amount > entry->minimum_amount) {
        item->amount = rng->randi_range(entry->minimum_amount, entry->maximum_amount);
    }
    item->source_enemy_id = enemy->actor_instance_id;
    item->source_table_id = loot_table->id;
    item->guaranteed = entry->guaranteed;
    item->unique = entry->unique;
    item->supported = LootCatalog::is_item_supported(entry->category);
    picked.append(item);
    picked_item_ids.append(entry->item_id);
}

// Hauptaufrufpunkt (Aufgabenstufe 2, siehe docs/combat_loot_analysis.md
// Abschnitt 3): wird von CombatState.initialize_from_encounter()
// aufgerufen, ZEITGLEICH zum Original-Goldwurf (Z. 70), also VOR dem
// ersten Spielerzug -- Gold-Berechtigung und Gruppengroesse werden zu
// diesem Zeitpunkt fixiert, unabhaengig vom spaeteren Kampfausgang.
// `enemy_actors` muss der vollstaendige, noch ungekuerzte Anfangsbestand
// sein (Original: `M(0)` ist der erste Slot VOR jeder Toetung).
Ref<CombatLootResult> LootRollService::roll_combat_loot(
    TypedArray<Ref<CombatActorState>> enemy_actors, Int character_level, Int group_size, Ref<RandomNumberGenerator> rng) {
    Ref<CombatLootResult> result = make<CombatLootResult>();
    if (enemy_actors.is_empty() || rng == nullptr) {
        result->errors.append("Keine Gegner/kein RNG -- kein Beutewurf moeglich."_s);
        return result;
    }
    TypedArray<String> eligible_ids;
    for (Ref<CombatActorState> enemy : enemy_actors) {
        eligible_ids.append(enemy->actor_instance_id);
    }
    result->eligible_enemy_ids = eligible_ids;
    Ref<CombatActorState> first_enemy = enemy_actors[0];
    Int enemy_id = to_int(first_enemy->metadata.get("combat_index"_s, -1));
    Ref<LootTableData> loot_table = LootCatalog::get_loot_table_for_enemy(enemy_id);
    if (loot_table == nullptr) {
        result->errors.append("Keine Loot-Tabelle fuer Gegner-Index %d gefunden."_s % enemy_id);
        return result;
    }
    result->gold_total = GoldService::roll_gold(loot_table->gold_rule, character_level, group_size, rng);
    for (Ref<CombatActorState> enemy : enemy_actors) {
        Ref<LootTableData> enemy_table = LootCatalog::get_loot_table_for_enemy(to_int(enemy->metadata.get("combat_index"_s, -1)));
        if (enemy_table == nullptr) {
            continue;
        }
        Ref<LootRollResult> enemy_result = roll_enemy_loot(enemy, enemy_table, rng);
        result->item_results.append_array(enemy_result->item_results);
    }
    result->generation_processed = true;
    return result;
}

// Original-Beleg (ddd.twnm.prg Zeile 1710/ddd.twnp.prg analog): Dungeon-
// Zufallskaempfe wuerfeln Gold UNABHAENGIG vom besiegten Monster, allein
// nach Dungeon-Ebene: `G = FNR(Ebene*4)+1` (Ebene = 1-basierte
// Gewoelbenummer). Kein Item-Loot -- im Original nicht belegt (siehe
// docs/dungeon_monster_to_combat_entry_mapping.md, keine
// Item-Drop-Tabelle in ddd.assm.prg gefunden). Bewusst KEIN neues
// Lootsystem -- eine eigene, kleine Original-Formel, getrennt von
// GoldService.roll_gold() (Weltkarten-Formel, strukturell anders).
// Der Goldwurf des Dungeonkampfes, `twnm`/`twnp` Z. 1710:
//
//     1710  G=FNR(INT((P-6178)/144)*4)+1
//     11004 DEFFNR(X)=INT(X*RND(TI)+1)          also 1..X
//
// Mit dem `+1` dahinter liegt das Ergebnis zwischen **2 und Stufe*4+1**. Die
// Stufe `INT((P-6178)/144)` liefert dungeon_gold_level(); in der Schatzhoehle
// ist sie die Ebenennummer, in Burg Kroloc nicht (Nr. 531). Eigene, minimale Funktion statt
// Wiederverwendung von GoldService.roll_gold() (dortige Formel
// `random_span_constant + level*(1+group_size/divisor)` ist eine
// strukturell andere, Weltkarten-spezifische Original-Formel).
//
// **Einzige Umsetzung dieser Formel im Projekt.** Bis zum 2026-08-21 gab es
// zwei: diese hier (nur vom inzwischen entfernten Kampffeldzweig gerufen,
// Abweichung Nr. 127) und eine zweite, inline in
// DungeonCombatState._finish_victory() -- der der `+1` fehlte
// (Abweichung Nr. 126). Der tote Pfad rechnete richtig, der lebende falsch.
// Deshalb ruft der Dungeonkampf jetzt hierher, statt selbst zu wuerfeln.
Int LootRollService::roll_dungeon_gold(Int gold_level, Ref<RandomNumberGenerator> rng) {
    Int span = maxi(gold_level, 1) * 4;
    return rng->randi_range(1, span) + 1;
}

Int LootRollService::dungeon_gold_level(Int cell_index) {
    return floori(double(cell_index + GOLD_LEVEL_OFFSET) / GOLD_LEVEL_CELLS);
}

static const ClassBinder<LootRollService> binder_LootRollService(
    "LootRollService", "res://scripts/loot/loot_roll_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
