// Uebersetzt aus scripts/loot/loot_table_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class LootEntryData;

// Beuteregeln fuer eine Gegnerkategorie (Aufgabenstufe 2, siehe
// docs/combat_loot_analysis.md Abschnitt 3/9/11). Reine Datenklasse, von
// LootCatalog aus data/loot/enemy_loot_tables.json geladen.
//
// `item_rolls` ist die EINZIGE gespeicherte Item-Rollliste (siehe
// LootEntryData.guaranteed) -- `guaranteed_items()`/`weighted_items()`
// sind reine Filtermethoden statt paralleler Speicherfelder, damit beide
// Sichten nie auseinanderlaufen koennen (kein doppelt gepflegter Zustand,
// siehe AGENTS.md "keine grosse God-Klasse").
class LootTableData : public RefCounted {
    DDD_CLASS(LootTableData, RefCounted)
public:
    String id;
    // CombatEnemyStats-Tabellenindex (identisch zu
    // CombatActorState.metadata["combat_index"]), oder -1 fuer eine generische,
    // kategoriebasierte Tabelle (siehe `category`). Siehe
    // data/loot/loot_manifest.json "known_uncertainties" fuer die Abgrenzung
    // zu WorldEncounterData.enemy_original_id.
    Int enemy_id = -1;
    // 0=Tier, 1=Monster (identisch zu CombatEnemyStats.category, siehe
    // docs/combat_loot_analysis.md Abschnitt 2.7) -- bestimmt bei
    // `enemy_id == -1` die Tabellenauswahl.
    Int category = 1;
    String encounter_type = "random"_s;
    // Formelbeschreibung fuer GoldService.roll_gold() -- Original hat nur
    // einen Formeltyp ("level_group_formula", docs/combat_loot_analysis.md
    // Abschnitt 3), `eligible=false` bildet die Tier-Ausnahme ab (kein Gold).
    Dictionary gold_rule;
    TypedArray<Ref<LootEntryData>> item_rolls;
    Int maximum_drops = 0;
    bool allow_duplicates = false;
    bool applies_on_victory_only = true;
    String source_reference;
    String confidence = "unresolved"_s;

    LootTableData();
    static Ref<LootTableData> from_dict(Dictionary data);
    TypedArray<Ref<LootEntryData>> guaranteed_items();
    TypedArray<Ref<LootEntryData>> weighted_items();
    bool is_gold_eligible();
};

}  // namespace ddd
