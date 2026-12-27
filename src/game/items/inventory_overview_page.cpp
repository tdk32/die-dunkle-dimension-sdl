#include "game/items/inventory_overview_page.h"

namespace ddd {

static const ClassBinder<InventoryOverviewPage> binder_InventoryOverviewPage(
    "InventoryOverviewPage", "res://scripts/items/inventory_overview_page.gd", [](ClassInfo& c) {
        c.field("page_id", &InventoryOverviewPage::page_id);
        c.field("title", &InventoryOverviewPage::title);
        c.field("lines", &InventoryOverviewPage::lines);
    });

}  // namespace ddd
