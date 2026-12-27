#include "game/quests/world_flag_catalog.h"

namespace ddd {

bool WorldFlagCatalog::load_default(String path) {
    definitions.clear();
    last_error = ""_s;
    Variant root = _load_json(path);
    if (!is<Dictionary>(root)) {
        return false;
    }
    for (Variant entry : each<Variant>(root.to<Dictionary>().get("flags"_s, Array()))) {
        if (!is<Dictionary>(entry)) {
            continue;
        }
        String flag_id = to_string(entry.to<Dictionary>().get("flag_id"_s, ""_s));
        if (flag_id.is_empty()) {
            last_error = "WorldFlagCatalog: Flag ohne ID."_s;
            return false;
        }
        if (definitions.has(flag_id)) {
            last_error = "WorldFlagCatalog: Doppelte Flag-ID %s."_s % flag_id;
            return false;
        }
        definitions.set(flag_id, entry);
    }
    return true;
}

bool WorldFlagCatalog::has_flag(String flag_id) {
    return definitions.has(flag_id);
}

Dictionary WorldFlagCatalog::get_definition(String flag_id) {
    return definitions.get(flag_id, Dictionary()).to<Dictionary>();
}

Variant WorldFlagCatalog::get_default_value(String flag_id) {
    Dictionary definition = get_definition(flag_id);
    return definition.get("default_value"_s, false);
}

String WorldFlagCatalog::get_value_type(String flag_id) {
    return to_string(get_definition(flag_id).get("value_type"_s, "bool"_s));
}

// Der Deckel eines Zaehlerflags. Original-Gegenstueck ist die
// Bereichspruefung der jeweiligen Kaufroutine (`ddd.twni.prg` Z. 1138
// `IFI>99THENI=99`), nicht `validate_value` -- das Original kappt, es
// lehnt nicht ab.
Int WorldFlagCatalog::get_maximum(String flag_id) {
    return to_int(get_definition(flag_id).get("maximum"_s, 2147483647));
}

String WorldFlagCatalog::validate_value(String flag_id, Variant value) {
    if (!has_flag(flag_id)) {
        return "unknown_flag:%s"_s % flag_id;
    }
    String value_type = get_value_type(flag_id);
    if (value_type == "bool"_s) {
        if (typeof_(value) != TYPE_BOOL) {
            return "invalid_bool:%s"_s % flag_id;
        }
    } else if (value_type == "int"_s) {
        if (typeof_(value) != TYPE_INT) {
            return "invalid_int:%s"_s % flag_id;
        }
        Int minimum = to_int(get_definition(flag_id).get("minimum"_s, -Int(2147483648)));
        Int maximum = to_int(get_definition(flag_id).get("maximum"_s, 2147483647));
        if (to_int(value) < minimum || to_int(value) > maximum) {
            return "out_of_range:%s"_s % flag_id;
        }
    } else if (value_type == "string"_s) {
        if (typeof_(value) != TYPE_STRING) {
            return "invalid_string:%s"_s % flag_id;
        }
    } else {
        return "unsupported_type:%s:%s"_s % array({flag_id, value_type});
    }
    return ""_s;
}

Variant WorldFlagCatalog::_load_json(String path) {
    if (!FileAccess::file_exists(path)) {
        last_error = "Datei nicht gefunden: %s"_s % path;
        return Variant();
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        last_error = "Datei konnte nicht geoeffnet werden: %s"_s % path;
        return Variant();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (parsed == nullptr) {
        last_error = "JSON konnte nicht gelesen werden: %s"_s % path;
    }
    return parsed;
}

static const ClassBinder<WorldFlagCatalog> binder_WorldFlagCatalog(
    "WorldFlagCatalog", "res://scripts/quests/world_flag_catalog.gd", [](ClassInfo& c) {
        c.field("definitions", &WorldFlagCatalog::definitions);
        c.method("has_flag", &WorldFlagCatalog::has_flag);
        c.method("get_maximum", &WorldFlagCatalog::get_maximum);
    });

}  // namespace ddd
