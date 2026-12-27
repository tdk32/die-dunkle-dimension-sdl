// Uebersetzt aus scripts/items/inventory_entry_view_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reine Praesentationsdaten fuer eine Zeile der Inventaransicht (siehe
// docs/inventory_system_analysis.md Abschnitt 4, docs/inventory_ui_implementation.md).
// Enthaelt keine Spiellogik und keine Kampfberechnung -- nur, was
// InventoryMenu unveraendert anzeigen kann.
class InventoryEntryViewData : public RefCounted {
    DDD_CLASS(InventoryEntryViewData, RefCounted)
public:
    Int item_id = -1;
    String display_name;
    String category;
    Int amount = 1;
    bool equipped = false;
    bool selectable = true;
    String action_hint;
    // Originalindex im jeweiligen EquipmentCatalog-Array (Waffen/Ruestung/
    // Schild) -- identisch mit item_id fuer diese drei Katalogtypen, als
    // eigenes Feld gefuehrt, da Auftrag 2.3 beide Felder getrennt vorsieht.
    Int source_index = -1;
};

}  // namespace ddd
