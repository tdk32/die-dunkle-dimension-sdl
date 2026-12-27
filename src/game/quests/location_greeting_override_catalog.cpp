#include "game/quests/location_greeting_override_catalog.h"

#include "game/quests/game_flag_state.h"

namespace ddd {

Array LocationGreetingOverrideCatalog::_load(String path) {
    if (!FileAccess::file_exists(path)) {
        push_error("LocationGreetingOverrideCatalog: Datendatei nicht gefunden: %s"_s % path);
        return Array();
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        push_error("LocationGreetingOverrideCatalog: Datendatei konnte nicht geoeffnet werden: %s"_s % path);
        return Array();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        push_error("LocationGreetingOverrideCatalog: Ungueltiges JSON-Format in %s"_s % path);
        return Array();
    }
    return parsed.to<Dictionary>().get("overrides"_s, Array()).to<Array>();
}

// Die greifende Ueberschreibung eines Ortes -- leer, wenn keine gilt.
Dictionary LocationGreetingOverrideCatalog::get_override(String location_id, Ref<GameFlagState> flag_state, String path) {
    if (location_id.is_empty() || flag_state == nullptr) {
        return Dictionary();
    }
    for (Variant entry : _load(path)) {
        if (typeof_(entry) != TYPE_DICTIONARY) {
            continue;
        }
        Dictionary override = entry.to<Dictionary>();
        if (to_string(override.get("location_id"_s, ""_s)) != location_id) {
            continue;
        }
        if (!flag_state->has_flag(to_string(override.get("flag_id"_s, ""_s)))) {
            continue;
        }
        return override;
    }
    return Dictionary();
}

TypedArray<String> LocationGreetingOverrideCatalog::messages_of(Dictionary override) {
    TypedArray<String> out;
    for (Variant line : each<Variant>(override.get("messages"_s, Array()))) {
        out.append(to_string(line));
    }
    return out;
}

TypedArray<Int> LocationGreetingOverrideCatalog::page_breaks_of(Dictionary override) {
    TypedArray<Int> out;
    for (Variant index : each<Variant>(override.get("messages_page_break_after"_s, Array()))) {
        out.append(to_int(index));
    }
    return out;
}

static const ClassBinder<LocationGreetingOverrideCatalog> binder_LocationGreetingOverrideCatalog(
    "LocationGreetingOverrideCatalog", "res://scripts/quests/location_greeting_override_catalog.gd", [](ClassInfo&) {

    });

}  // namespace ddd
