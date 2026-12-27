#include "game/audio/sound_effect_event_catalog.h"

#include "game/core/original_timing.h"

namespace ddd {

bool SoundEffectEventCatalog::load_from_file(String path) {
    _events.clear();
    _order = PackedStringArray();
    _metadata = Dictionary();
    last_error = ""_s;
    if (!FileAccess::file_exists(path)) {
        last_error = "Ereigniszuordnung nicht gefunden: %s"_s % path;
        return false;
    }
    String text = FileAccess::get_file_as_string(path);
    Variant parsed = JSON::parse_string(text);
    if (!is<Dictionary>(parsed)) {
        last_error = "Ereigniszuordnung ist kein JSON-Objekt: %s"_s % path;
        return false;
    }
    Dictionary root = parsed.to<Dictionary>();
    for (Variant key : root.keys()) {
        if (key != "events"_s && key != "uncovered_sites"_s) {
            _metadata.set(key, root[key]);
        }
    }
    for (Variant entry : each<Variant>(root.get("events"_s, Array()))) {
        if (!is<Dictionary>(entry)) {
            continue;
        }
        Dictionary event = entry.to<Dictionary>();
        String event_id = to_string(event.get("event_id"_s, ""_s));
        if (event_id.is_empty()) {
            continue;
        }
        _events.set(event_id, event);
        _order.append(event_id);
    }
    if (_events.is_empty()) {
        last_error = "Ereigniszuordnung enthaelt keine Ereignisse: %s"_s % path;
        return false;
    }
    return true;
}

bool SoundEffectEventCatalog::has_event(String event_id) {
    return _events.has(event_id);
}

Dictionary SoundEffectEventCatalog::get_event(String event_id) {
    return _events.get(event_id, Dictionary()).to<Dictionary>();
}

PackedStringArray SoundEffectEventCatalog::get_event_ids() {
    return _order;
}

Int SoundEffectEventCatalog::get_event_count() {
    return _events.size();
}

Dictionary SoundEffectEventCatalog::get_metadata() {
    return _metadata;
}

// Alle Klangstellen eines Ereignisses, in Aufrufreihenfolge.
PackedStringArray SoundEffectEventCatalog::get_effect_ids(String event_id) {
    Dictionary event = get_event(event_id);
    PackedStringArray ids;
    for (Variant effect_id : each<Variant>(event.get("effect_ids"_s, Array()))) {
        ids.append(to_string(effect_id));
    }
    return ids;
}

// Abstand zweier Anschlaege, wenn das Original dieses Ereignis in einer
// `FOR...GOSUB...NEXT`-Schleife wiederholt (Nr. 400): jeder Anschlag schneidet
// den vorigen ab, der Takt ist der Schleifendurchlauf und nicht die
// Klangdauer. Am laufenden `twnp` gemessen, `strike_jiffies` in den Daten.
// 0 = keine Schleife, der Klang klingt aus.
double SoundEffectEventCatalog::get_strike_seconds(String event_id) {
    return to_float(get_event(event_id).get("strike_jiffies"_s, 0.0)) * OriginalTiming::JIFFY_SECONDS;
}

// Die erste Klangstelle eines Ereignisses, "" wenn unbekannt.
String SoundEffectEventCatalog::get_effect_id(String event_id) {
    PackedStringArray ids = get_effect_ids(event_id);
    return ids.size() > 0 ? ids[0] : ""_s;
}

// Die `index`-te Klangstelle -- fuer die Sprunglisten des Originals, wo die
// Reihenfolge der Eintraege die Verteilungstabelle IST (`twna` Z. 582:
// `ONPEEK(49157)GOSUB584,585,585,586,584`, Index = Reisemodus - 1).
//
// Ein Index ausserhalb der Liste liefert "" statt zu klemmen: er waere ein
// Zeichen dafuer, dass die Aufrufseite von einer anderen Listenlaenge ausgeht
// als die Daten hergeben, und das soll auffallen statt still den falschen
// Klang zu spielen.
String SoundEffectEventCatalog::get_effect_id_at(String event_id, Int index) {
    PackedStringArray ids = get_effect_ids(event_id);
    if (index < 0 || index >= ids.size()) {
        return ""_s;
    }
    return ids[index];
}

// Die Originalzeile, die das Ereignis ausloest -- der Beleg, ohne den ein
// Ereignisname nur eine Behauptung waere.
String SoundEffectEventCatalog::get_source_line(String event_id) {
    Dictionary event = get_event(event_id);
    if (event.is_empty()) {
        return ""_s;
    }
    return "%s Z. %d"_s % array({to_string(event.get("driver"_s, "?"_s)), to_int(event.get("line"_s, 0))});
}

static const ClassBinder<SoundEffectEventCatalog> binder_SoundEffectEventCatalog(
    "SoundEffectEventCatalog", "res://scripts/audio/sound_effect_event_catalog.gd", [](ClassInfo& c) {
        c.method("load_from_file", &SoundEffectEventCatalog::load_from_file, [] { return array({SoundEffectEventCatalog::DEFAULT_PATH}); });
        c.method("has_event", &SoundEffectEventCatalog::has_event);
        c.method("get_event", &SoundEffectEventCatalog::get_event);
    });

}  // namespace ddd
