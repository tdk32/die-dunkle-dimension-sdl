// Uebersetzt aus scripts/loot/loot_item_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis eines einzelnen gewuerfelten/eingesammelten Gegenstands
// (Aufgabenstufe 2/3, siehe docs/combat_loot_analysis.md). Reine
// Datenklasse -- LootRollService befuellt item_id/amount/source_*/
// guaranteed/unique/supported, LootCollectionService befuellt danach
// accepted/rejected/blocked_reason.
class LootItemResult : public RefCounted {
    DDD_CLASS(LootItemResult, RefCounted)
public:
    Int item_id = -1;
    // "weapon" | "armor" | "shield" (siehe LootEntryData.category) --
    // uebernommen aus dem urspruenglichen LootEntryData, damit
    // LootCollectionService weiss, welches EquipmentCatalog-Besitzarray
    // anzusprechen ist. Ueber die Aufgabenstellung-Mindestfelder hinaus
    // ergaenzt (dort nicht gefordert, aber ohne dieses Feld nicht auswertbar).
    String category;
    Int amount = 1;
    String source_enemy_id;
    String source_table_id;
    bool guaranteed = false;
    bool unique = false;
    // false, wenn die Kategorie des Eintrags vom aktuellen Inventarmodell
    // nicht gehalten werden kann (docs/combat_loot_analysis.md Abschnitt
    // "1.10"/Aufgabenstellung 2.12) -- niemals stillschweigend verloren,
    // sondern hier sichtbar dokumentiert.
    bool supported = true;
    bool accepted = false;
    bool rejected = false;
    String blocked_reason;
};

}  // namespace ddd
