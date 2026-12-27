// Uebersetzt aus scripts/quests/game_flag_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class WorldFlagCatalog;

class GameFlagState : public RefCounted {
    DDD_CLASS(GameFlagState, RefCounted)
public:
    Signal world_flag_changed{this, "world_flag_changed"_s};  // flag_id, old_value, new_value

    Ref<WorldFlagCatalog> catalog;
    Dictionary values;
    String last_error;

    bool configure(Ref<WorldFlagCatalog> flag_catalog);
    bool has_flag(String flag_id);
    Variant get_value(String flag_id);
    bool set_flag(String flag_id, bool value = true);
    bool set_value(String flag_id, Variant value);
    bool increment_value(String flag_id, Int amount);
    bool reset_flag(String flag_id);
    Dictionary snapshot(TypedArray<String> flag_ids = TypedArray<String>());
    bool _is_known(String flag_id);
};

}  // namespace ddd
