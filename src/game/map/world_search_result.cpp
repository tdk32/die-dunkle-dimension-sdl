#include "game/map/world_search_result.h"

namespace ddd {

static const ClassBinder<WorldSearchResult> binder_WorldSearchResult(
    "WorldSearchResult", "res://scripts/map/world_search_result.gd",
    [](ClassInfo& c) { c.field("messages", &WorldSearchResult::messages); });

}  // namespace ddd
