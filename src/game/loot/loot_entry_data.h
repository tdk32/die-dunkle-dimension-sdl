// Uebersetzt aus scripts/loot/loot_entry_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Einzelner Gegenstands-Dropeintrag innerhalb einer LootTableData
// (Aufgabenstufe 2, siehe docs/combat_loot_analysis.md). Reine Datenklasse.
//
// KEIN Originalvorbild fuer Kampf-Itemdrops (docs/combat_loot_analysis.md
// Abschnitt 0/9): das Original kennt ausschliesslich Goldbeute nach Kampf.
// Diese Klasse existiert als datengetriebene Infrastruktur fuer eine
// kuenftige Aufgabenstufe (Schatztruhen/feste Gegner) und wird aktuell nur
// ueber Debug-Testtabellen ausgeloest (nie durch Produktionsgegner, siehe
// data/loot/enemy_loot_tables.json -- item_rolls bleibt dort leer).
class LootEntryData : public RefCounted {
    DDD_CLASS(LootEntryData, RefCounted)
public:
    Int item_id = -1;
    // "weapon" | "armor" | "shield" -- identisch zu EquipmentService.SLOT_*,
    // bestimmt welcher EquipmentCatalog/welches Besitzarray beim Einsammeln
    // angesprochen wird (siehe LootCollectionService). Andere Kategorien
    // (z.B. Verbrauchsguter) sind vom aktuellen Inventarmodell nicht gehalten
    // (docs/inventory_system_analysis.md Abschnitt 5) und werden als
    // `unsupported` markiert, nie stillschweigend verworfen.
    String category;
    double weight = 0.0;
    Int minimum_amount = 1;
    Int maximum_amount = 1;
    bool guaranteed = false;
    bool unique = false;
    Dictionary conditions;
    String source_reference;
    String confidence = "unresolved"_s;

    static Ref<LootEntryData> from_dict(Dictionary data);
};

}  // namespace ddd
