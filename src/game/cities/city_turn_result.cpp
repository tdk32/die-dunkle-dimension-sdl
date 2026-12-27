#include "game/cities/city_turn_result.h"

namespace ddd {

static const ClassBinder<CityTurnResult> binder_CityTurnResult(
    "CityTurnResult", "res://scripts/cities/city_turn_result.gd", [](ClassInfo& c) { c.field("messages", &CityTurnResult::messages); });

}  // namespace ddd
