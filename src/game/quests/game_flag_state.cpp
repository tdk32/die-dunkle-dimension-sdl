#include "game/quests/game_flag_state.h"

#include "game/quests/world_flag_catalog.h"

namespace ddd {

bool GameFlagState::configure(Ref<WorldFlagCatalog> flag_catalog) {
    catalog = flag_catalog;
    values.clear();
    last_error = ""_s;
    if (catalog == nullptr) {
        last_error = "GameFlagState: WorldFlagCatalog fehlt."_s;
        return false;
    }
    for (Variant flag_id : catalog->definitions.keys()) {
        values.set(flag_id, catalog->get_default_value(flag_id.to<String>()));
    }
    return true;
}

// Unbekannte IDs liefern false statt zu stuerzen: `get_value()` gibt fuer
// sie `null` zurueck, und `bool(null)` ist in Godot 4 ein Laufzeitfehler.
bool GameFlagState::has_flag(String flag_id) {
    Variant value = get_value(flag_id);
    if (value == nullptr) {
        return false;
    }
    return truthy(value);
}

Variant GameFlagState::get_value(String flag_id) {
    if (!_is_known(flag_id)) {
        return Variant();
    }
    return values.get(flag_id, catalog->get_default_value(flag_id));
}

bool GameFlagState::set_flag(String flag_id, bool value) {
    return set_value(flag_id, value);
}

bool GameFlagState::set_value(String flag_id, Variant value) {
    if (!_is_known(flag_id)) {
        return false;
    }
    String error = catalog->validate_value(flag_id, value);
    if (!error.is_empty()) {
        last_error = error;
        return false;
    }
    Variant old_value = values.get(flag_id, catalog->get_default_value(flag_id));
    if (old_value == value) {
        return true;
    }
    values.set(flag_id, value);
    world_flag_changed.emit(flag_id, old_value, value);
    return true;
}

bool GameFlagState::increment_value(String flag_id, Int amount) {
    if (!_is_known(flag_id)) {
        return false;
    }
    if (catalog->get_value_type(flag_id) != "int"_s) {
        last_error = "not_integer:%s"_s % flag_id;
        return false;
    }
    return set_value(flag_id, to_int(get_value(flag_id)) + amount);
}

bool GameFlagState::reset_flag(String flag_id) {
    if (!_is_known(flag_id)) {
        return false;
    }
    return set_value(flag_id, catalog->get_default_value(flag_id));
}

Dictionary GameFlagState::snapshot(TypedArray<String> flag_ids) {
    Dictionary result;
    TypedArray<String> ids;
    if (flag_ids.is_empty()) {
        for (Variant key : values.keys()) {
            ids.append(to_string(key));
        }
    } else {
        ids = flag_ids.duplicate();
    }
    for (String flag_id : ids) {
        result.set(flag_id, get_value(flag_id));
    }
    return result;
}

bool GameFlagState::_is_known(String flag_id) {
    if (catalog == nullptr || !catalog->has_flag(flag_id)) {
        last_error = "unknown_flag:%s"_s % flag_id;
        return false;
    }
    return true;
}

static const ClassBinder<GameFlagState> binder_GameFlagState("GameFlagState", "res://scripts/quests/game_flag_state.gd", [](ClassInfo& c) {
    c.field("catalog", &GameFlagState::catalog);
    c.field("values", &GameFlagState::values);
    c.method("has_flag", &GameFlagState::has_flag);
    c.method("get_value", &GameFlagState::get_value);
    c.method("set_flag", &GameFlagState::set_flag, [] { return array({true}); });
    c.method("set_value", &GameFlagState::set_value);
    c.method("snapshot", &GameFlagState::snapshot, [] { return array({TypedArray<String>()}); });
});

}  // namespace ddd
