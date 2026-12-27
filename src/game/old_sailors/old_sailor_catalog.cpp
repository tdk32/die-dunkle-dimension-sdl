#include "game/old_sailors/old_sailor_catalog.h"

#include "game/old_sailors/old_sailor_data.h"

namespace ddd {

Dictionary OldSailorCatalog::load_data(String data_file_path) {
    if (!FileAccess::file_exists(data_file_path)) {
        push_error("OldSailorCatalog: Datendatei nicht gefunden: %s"_s % data_file_path);
        return Dictionary();
    }
    Ref<FileAccess> file = FileAccess::open(data_file_path, FileAccess::READ);
    if (file == nullptr) {
        push_error("OldSailorCatalog: Datendatei konnte nicht geoeffnet werden: %s"_s % data_file_path);
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        push_error("OldSailorCatalog: Ungueltiges JSON-Format in %s"_s % data_file_path);
        return Dictionary();
    }
    return parsed.to<Dictionary>();
}

TypedArray<Ref<OldSailorData>> OldSailorCatalog::build(String data_file_path) {
    TypedArray<Ref<OldSailorData>> result;
    for (Variant entry : each<Variant>(load_data(data_file_path).get("old_sailors"_s, Array()))) {
        result.append(OldSailorData::from_dictionary(entry.to<Dictionary>()));
    }
    return result;
}

Ref<OldSailorData> OldSailorCatalog::get_by_id(String old_sailor_id, String data_file_path) {
    for (Ref<OldSailorData> entry : build(data_file_path)) {
        if (entry->id == old_sailor_id) {
            return entry;
        }
    }
    push_error("OldSailorCatalog: Unbekannte Seebaeren-ID: %s"_s % old_sailor_id);
    return nullptr;
}

// Bindung Stadt+NPC -> Seebaer, analog HealerCatalog.get_healer_for_npc().
// Gibt `null` ohne Fehlermeldung zurueck, wenn der NPC keiner ist -- die
// sieben uebrigen Staedte haben nachweislich keinen Seebaeren (Z. 806).
Ref<OldSailorData> OldSailorCatalog::get_for_npc(String city_id, String npc_id, String data_file_path) {
    for (Ref<OldSailorData> entry : build(data_file_path)) {
        if (entry->city_id == city_id && entry->npc_id == npc_id) {
            return entry;
        }
    }
    return nullptr;
}

// Z. 1123: das Bier kostet pauschal 2 Gold.
Int OldSailorCatalog::beer_price_gold(String data_file_path) {
    return to_int(load_data(data_file_path).get("beer_price_gold"_s, 2));
}

// Z. 1131: `Z=420-CHR*10`.
Int OldSailorCatalog::sextant_price_base_gold(String data_file_path) {
    return to_int(load_data(data_file_path).get("sextant_price_base_gold"_s, 420));
}

Int OldSailorCatalog::sextant_price_gold_per_charisma(String data_file_path) {
    return to_int(load_data(data_file_path).get("sextant_price_gold_per_charisma"_s, 10));
}

// Speicherzelle 49347 als Weltflag (siehe data/quests/world_flags.json).
String OldSailorCatalog::sextant_flag_id(String data_file_path) {
    return to_string(load_data(data_file_path).get("sextant_flag_id"_s, "original_49347_sextant_obtained"_s));
}

static const ClassBinder<OldSailorCatalog> binder_OldSailorCatalog(
    "OldSailorCatalog", "res://scripts/old_sailors/old_sailor_catalog.gd", [](ClassInfo& c) {
        c.method("beer_price_gold", &OldSailorCatalog::beer_price_gold, [] { return array({OldSailorCatalog::DATA_FILE_PATH}); });
        c.method("sextant_price_base_gold", &OldSailorCatalog::sextant_price_base_gold, [] {
            return array({OldSailorCatalog::DATA_FILE_PATH});
        });
        c.method("sextant_price_gold_per_charisma", &OldSailorCatalog::sextant_price_gold_per_charisma, [] {
            return array({OldSailorCatalog::DATA_FILE_PATH});
        });
        c.method("sextant_flag_id", &OldSailorCatalog::sextant_flag_id, [] { return array({OldSailorCatalog::DATA_FILE_PATH}); });
    });

}  // namespace ddd
