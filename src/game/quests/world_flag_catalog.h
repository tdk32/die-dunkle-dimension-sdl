// Uebersetzt aus scripts/quests/world_flag_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class WorldFlagCatalog : public RefCounted {
    DDD_CLASS(WorldFlagCatalog, RefCounted)
public:
    inline static const String DEFAULT_PATH = "res://data/quests/world_flags.json"_s;

    Dictionary definitions;
    String last_error;

    bool load_default(String path = DEFAULT_PATH);
    bool has_flag(String flag_id);
    Dictionary get_definition(String flag_id);
    Variant get_default_value(String flag_id);
    String get_value_type(String flag_id);
    Int get_maximum(String flag_id);
    String validate_value(String flag_id, Variant value);
    Variant _load_json(String path);
};

}  // namespace ddd
