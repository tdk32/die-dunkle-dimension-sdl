#include "game/herbalist/herbalist_catalog.h"

#include "game/herbalist/herbalist_data.h"

namespace ddd {

Dictionary HerbalistCatalog::load_data(String data_file_path) {
    if (!FileAccess::file_exists(data_file_path)) {
        push_error("HerbalistCatalog: Datendatei nicht gefunden: %s"_s % data_file_path);
        return Dictionary();
    }
    Ref<FileAccess> file = FileAccess::open(data_file_path, FileAccess::READ);
    if (file == nullptr) {
        push_error("HerbalistCatalog: Datendatei konnte nicht geoeffnet werden: %s"_s % data_file_path);
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        push_error("HerbalistCatalog: Ungueltiges JSON-Format in %s"_s % data_file_path);
        return Dictionary();
    }
    return parsed.to<Dictionary>();
}

TypedArray<Ref<HerbalistData>> HerbalistCatalog::build(String data_file_path) {
    TypedArray<Ref<HerbalistData>> result;
    for (Variant entry : each<Variant>(load_data(data_file_path).get("herbalists"_s, Array()))) {
        result.append(HerbalistData::from_dictionary(entry.to<Dictionary>()));
    }
    return result;
}

Ref<HerbalistData> HerbalistCatalog::get_by_id(String herbalist_id, String data_file_path) {
    for (Ref<HerbalistData> entry : build(data_file_path)) {
        if (entry->id == herbalist_id) {
            return entry;
        }
    }
    push_error("HerbalistCatalog: Unbekannte Kraeuterfrau-ID: %s"_s % herbalist_id);
    return nullptr;
}

Ref<HerbalistData> HerbalistCatalog::get_for_city(String city_id, String data_file_path) {
    for (Ref<HerbalistData> entry : build(data_file_path)) {
        if (entry->city_id == city_id) {
            return entry;
        }
    }
    // Kein Fehler: Worthal hat im Original nachweislich keine Kraeuterfrau.
    return nullptr;
}

Int HerbalistCatalog::price_gold(String data_file_path) {
    return to_int(load_data(data_file_path).get("price_gold_per_purchase"_s, 1));
}

Int HerbalistCatalog::maximum_quantity(String data_file_path) {
    return to_int(load_data(data_file_path).get("maximum_quantity"_s, 99));
}

// Die vier Auswahlbuchstaben mit Zutat und Packungsgroesse. Slot D wird aus
// der uebergebenen Kraeuterfrau gefuellt.
TypedArray<Dictionary> HerbalistCatalog::offer_slots(Ref<HerbalistData> herbalist, String data_file_path) {
    TypedArray<Dictionary> result;
    Array slots = load_data(data_file_path).get("offer_slots"_s, Array()).to<Array>();
    for (Int index = 0, index_end = slots.size(); index < index_end; ++index) {
        Dictionary slot = slots[index].to<Dictionary>();
        Int ingredient_id = -1;
        if (index == FOURTH_SLOT_INDEX) {
            ingredient_id = herbalist != nullptr ? herbalist->fourth_ingredient_id : -1;
        } else if (slot.get("ingredient_id"_s) != nullptr) {
            ingredient_id = to_int(slot["ingredient_id"_s]);
        }
        result.append(dict(
            {{"letter"_s, to_string(slot.get("letter"_s, ""_s))},
             {"ingredient_id"_s, ingredient_id},
             {"quantity"_s, to_int(slot.get("quantity"_s, 1))}}));
    }
    return result;
}

static const ClassBinder<HerbalistCatalog> binder_HerbalistCatalog(
    "HerbalistCatalog", "res://scripts/herbalist/herbalist_catalog.gd", [](ClassInfo& c) {
        c.method("maximum_quantity", &HerbalistCatalog::maximum_quantity, [] { return array({HerbalistCatalog::DATA_FILE_PATH}); });
        c.method("offer_slots", &HerbalistCatalog::offer_slots, [] { return array({HerbalistCatalog::DATA_FILE_PATH}); });
    });

}  // namespace ddd
