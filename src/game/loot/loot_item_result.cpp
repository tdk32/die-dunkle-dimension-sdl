#include "game/loot/loot_item_result.h"

namespace ddd {

static const ClassBinder<LootItemResult> binder_LootItemResult(
    "LootItemResult", "res://scripts/loot/loot_item_result.gd", [](ClassInfo& c) {
        c.field("item_id", &LootItemResult::item_id);
        c.field("category", &LootItemResult::category);
        c.field("amount", &LootItemResult::amount);
        c.field("guaranteed", &LootItemResult::guaranteed);
        c.field("unique", &LootItemResult::unique);
        c.field("blocked_reason", &LootItemResult::blocked_reason);
    });

}  // namespace ddd
