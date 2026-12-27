#include "game/quests/generic_npc_reply_catalog.h"

#include "game/quests/game_flag_state.h"

namespace ddd {

const Dictionary& GenericNpcReplyCatalog::ECHOES() {
    static const Dictionary value = dict({{"NAME"_s, "?"_s}, {"BERU"_s, "F?"_s}, {"GESU"_s, "NDHEIT?"_s}, {"WIED"_s, "ERSEHEN."_s}});
    return value;
}

const TypedArray<String>& GenericNpcReplyCatalog::LOCATIONS_WITHOUT_GOLD() {
    static const TypedArray<String> value = array_of<String>({"white_circle"_s, "black_tower"_s});
    return value;
}

const TypedArray<String>& GenericNpcReplyCatalog::GOLD_LINES() {
    static const TypedArray<String> value = array_of<String>({"JA, GOLD HÄTTE"_s, "ICH AUCH GERN!"_s});
    return value;
}

const TypedArray<String>& GenericNpcReplyCatalog::KEYWORDS() {
    static const TypedArray<String> value = array_of<String>({"GOLD"_s, "NAME"_s, "BERU"_s, "GESU"_s});
    return value;
}

const Dictionary& GenericNpcReplyCatalog::FIELD_OF_KEYWORD() {
    static const Dictionary value = dict({{"NAME"_s, "name_lines"_s}, {"BERU"_s, "profession_lines"_s}, {"GESU"_s, "health_lines"_s}});
    return value;
}

Dictionary GenericNpcReplyCatalog::load_data(String data_file_path) {
    if (!FileAccess::file_exists(data_file_path)) {
        push_error("GenericNpcReplyCatalog: Datendatei nicht gefunden: %s"_s % data_file_path);
        return Dictionary();
    }
    Ref<FileAccess> file = FileAccess::open(data_file_path, FileAccess::READ);
    if (file == nullptr) {
        push_error("GenericNpcReplyCatalog: Datendatei konnte nicht geoeffnet werden: %s"_s % data_file_path);
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        push_error("GenericNpcReplyCatalog: Ungueltiges JSON-Format in %s"_s % data_file_path);
        return Dictionary();
    }
    return parsed.to<Dictionary>();
}

Dictionary GenericNpcReplyCatalog::get_entry(String location_id, String npc_id, String data_file_path) {
    for (Variant entry : each<Variant>(load_data(data_file_path).get("replies"_s, Array()))) {
        if (!is<Dictionary>(entry)) {
            continue;
        }
        if (to_string(entry.to<Dictionary>().get("location_id"_s, ""_s)) != location_id) {
            continue;
        }
        if (to_string(entry.to<Dictionary>().get("npc_id"_s, ""_s)) == npc_id) {
            return entry.to<Dictionary>();
        }
    }
    // Kein push_error: die vier beweglichen Statisten je Stadt haben im
    // Original gar keine Rollennummer (`ddd.twnd.prg` Z. 279 `IFH=.THEN
    // "KEINE ANTWORT!"`) und stehen deshalb nicht in der Tabelle.
    return Dictionary();
}

bool GenericNpcReplyCatalog::has_entry(String location_id, String npc_id, String data_file_path) {
    return !get_entry(location_id, npc_id, data_file_path).is_empty();
}

// Die vier Antwortfelder eines NPC, aufgeloest gegen den Weltzustand.
// `flag_state` darf null sein -- dann gilt die Grundfassung.
TypedArray<String> GenericNpcReplyCatalog::lines_for(Dictionary entry, String field, Ref<GameFlagState> flag_state) {
    TypedArray<String> lines = _string_array(entry.get(field, Array()));
    // Z. 852/892 `IFH=14ANDPEEK(49358)=.`: die Koenigin antwortet anders,
    // sobald die Drachenkralle geholt ist. Die Grundfassung gilt fuer das
    // leere Flag, die Variante fuer das gesetzte.
    for (Variant variant : each<Variant>(entry.get("when_flag_set"_s, Array()))) {
        if (!is<Dictionary>(variant)) {
            continue;
        }
        String flag_id = to_string(variant.to<Dictionary>().get("flag_id"_s, ""_s));
        if (flag_state == nullptr || !flag_state->has_flag(flag_id)) {
            continue;
        }
        Dictionary overrides = variant.to<Dictionary>().get("lines"_s, Dictionary()).to<Dictionary>();
        if (overrides.has(field)) {
            lines = _string_array(overrides.get(field, Array()));
        }
    }
    return lines;
}

TypedArray<String> GenericNpcReplyCatalog::keyword_lines(Dictionary entry, String keyword, Ref<GameFlagState> flag_state) {
    if (keyword == "GOLD"_s) {
        // Nr. 441: `GOLD` steht im Verteiler der acht Stadttreiber (Z. 403),
        // nicht in dem der beiden Orden.
        if (LOCATIONS_WITHOUT_GOLD().has(to_string(entry.get("location_id"_s, ""_s)))) {
            return _string_array(Array());
        }
        return _string_array(GOLD_LINES());
    }
    String field = to_string(FIELD_OF_KEYWORD().get(keyword, ""_s));
    if (field.is_empty()) {
        TypedArray<String> empty;
        return empty;
    }
    return lines_for(entry, field, flag_state);
}

TypedArray<String> GenericNpcReplyCatalog::farewell_lines(Dictionary entry, Ref<GameFlagState> flag_state) {
    return lines_for(entry, "farewell_lines"_s, flag_state);
}

// Z. 298 `IFH=13ORRND(TI)<.5GOTO400`: mit 50 % Wahrscheinlichkeit stellt sich
// der NPC ungefragt vor. H=13 tut das nie -- das ist die einzige Rolle mit
// einer festen Ausnahme.
bool GenericNpcReplyCatalog::introduces_itself(Dictionary entry) {
    return truthy(entry.get("self_introduction"_s, false));
}

TypedArray<String> GenericNpcReplyCatalog::_string_array(Variant value) {
    TypedArray<String> out;
    if (is<Array>(value)) {
        for (Variant item : each<Variant>(value)) {
            out.append(to_string(item));
        }
    }
    return out;
}

static const ClassBinder<GenericNpcReplyCatalog> binder_GenericNpcReplyCatalog(
    "GenericNpcReplyCatalog", "res://scripts/quests/generic_npc_reply_catalog.gd",
    [](ClassInfo& c) { c.method("farewell_lines", &GenericNpcReplyCatalog::farewell_lines, [] { return array({nullptr}); }); });

}  // namespace ddd
