#include "game/audio/original_sound_effect_catalog.h"

namespace ddd {

bool OriginalSoundEffectCatalog::load_from_file(String path) {
    _effects.clear();
    _order = PackedStringArray();
    _metadata = Dictionary();
    last_error = ""_s;
    if (!FileAccess::file_exists(path)) {
        last_error = "Klangkatalog nicht gefunden: %s"_s % path;
        return false;
    }
    String text = FileAccess::get_file_as_string(path);
    if (text.is_empty()) {
        last_error = "Klangkatalog ist leer: %s"_s % path;
        return false;
    }
    Variant parsed = JSON::parse_string(text);
    if (!is<Dictionary>(parsed)) {
        last_error = "Klangkatalog ist kein JSON-Objekt: %s"_s % path;
        return false;
    }
    Dictionary root = parsed.to<Dictionary>();
    for (Variant key : root.keys()) {
        if (key != "effects"_s) {
            _metadata.set(key, root[key]);
        }
    }
    for (Variant entry : each<Variant>(root.get("effects"_s, Array()))) {
        if (!is<Dictionary>(entry)) {
            continue;
        }
        Dictionary effect = entry.to<Dictionary>();
        String effect_id = to_string(effect.get("effect_id"_s, ""_s));
        if (effect_id.is_empty()) {
            continue;
        }
        _effects.set(effect_id, effect);
        _order.append(effect_id);
    }
    if (_effects.is_empty()) {
        last_error = "Klangkatalog enthaelt keine Klangstellen: %s"_s % path;
        return false;
    }
    return true;
}

bool OriginalSoundEffectCatalog::has_effect(String effect_id) {
    return _effects.has(effect_id);
}

Dictionary OriginalSoundEffectCatalog::get_effect(String effect_id) {
    return _effects.get(effect_id, Dictionary()).to<Dictionary>();
}

PackedStringArray OriginalSoundEffectCatalog::get_effect_ids() {
    return _order;
}

Int OriginalSoundEffectCatalog::get_effect_count() {
    return _effects.size();
}

Dictionary OriginalSoundEffectCatalog::get_metadata() {
    return _metadata;
}

// Alle Klangstellen eines Treibers, z.B. "twna".
TypedArray<Dictionary> OriginalSoundEffectCatalog::get_effects_for_driver(String driver) {
    TypedArray<Dictionary> matches;
    for (String effect_id : _order) {
        Dictionary effect = _effects[effect_id].to<Dictionary>();
        if (to_string(effect.get("driver"_s, ""_s)) == driver) {
            matches.append(effect);
        }
    }
    return matches;
}

// Klangunterroutinen, nach Aufrufzahl absteigend. Die Aufrufzahl ist das
// belastbarste Mass dafuer, wie zentral eine Stelle ist -- die drei
// Kampfunterroutinen (twna Z. 590/591/592 und ihre Kopien in twnm/twnp
// Z. 30050/30052/30054) tragen zusammen ueber 70 Aufrufe.
TypedArray<Dictionary> OriginalSoundEffectCatalog::get_subroutines_by_caller_count(Int minimum_callers) {
    TypedArray<Dictionary> matches;
    for (String effect_id : _order) {
        Dictionary effect = _effects[effect_id].to<Dictionary>();
        if (!truthy(effect.get("is_subroutine"_s, false))) {
            continue;
        }
        if (to_int(effect.get("caller_count"_s, 0)) < minimum_callers) {
            continue;
        }
        matches.append(effect);
    }
    matches.sort_custom(lambda(this, [=, this](Dictionary a, Dictionary b) mutable -> bool {
        return to_int(a.get("caller_count"_s, 0)) > to_int(b.get("caller_count"_s, 0));
    }));
    return matches;
}

static const ClassBinder<OriginalSoundEffectCatalog> binder_OriginalSoundEffectCatalog(
    "OriginalSoundEffectCatalog", "res://scripts/audio/original_sound_effect_catalog.gd", [](ClassInfo& c) {
        c.method("load_from_file", &OriginalSoundEffectCatalog::load_from_file, [] {
            return array({OriginalSoundEffectCatalog::DEFAULT_CATALOG_PATH});
        });
    });

}  // namespace ddd
