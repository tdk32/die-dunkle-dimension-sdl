#include "game/items/inventory_entry_view_data.h"

namespace ddd {

static const ClassBinder<InventoryEntryViewData> binder_InventoryEntryViewData(
    "InventoryEntryViewData", "res://scripts/items/inventory_entry_view_data.gd", [](ClassInfo& c) {
        c.field("item_id", &InventoryEntryViewData::item_id);
        c.field("display_name", &InventoryEntryViewData::display_name);
        c.field("category", &InventoryEntryViewData::category);
        c.field("amount", &InventoryEntryViewData::amount);
        c.field("source_index", &InventoryEntryViewData::source_index);
    });

}  // namespace ddd
