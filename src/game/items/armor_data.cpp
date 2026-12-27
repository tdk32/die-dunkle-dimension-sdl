#include "game/items/armor_data.h"

namespace ddd {

Ref<ArmorData> ArmorData::from_dict(Dictionary entry) {
    Ref<ArmorData> armor = make<ArmorData>();
    armor->index = to_int(entry.get("index"_s, -1));
    armor->item_name = to_string(entry.get("name"_s, ""_s));
    armor->minimum_strength = to_int(entry.get("minimum_strength"_s, 0));
    armor->armor_value = to_int(entry.get("armor_value"_s, 0));
    armor->minimum_strength_override = to_int(entry.get("minimum_strength_override"_s, -1));
    armor->source_reference = to_string(entry.get("source_reference"_s, ""_s));
    armor->confidence = to_string(entry.get("confidence"_s, "unresolved"_s));
    return armor;
}

// Original `twna` Z. 251 (siehe Analyse Abschnitt 2): Sonderregel nur fuer
// die Magische Ruestung, sonst regulaerer Mindeststaerke-Vergleich.
//
// `allow_override=false` schaltet die Ausnahme ab -- fuer die beiden
// Dungeontreiber, deren Fassung des Unterprogramms sie nicht kennt (siehe
// minimum_strength_override).
bool ArmorData::meets_strength_requirement(Int strength, bool allow_override) {
    if (allow_override && minimum_strength_override >= 0 && strength > minimum_strength_override) {
        return true;
    }
    return strength >= minimum_strength;
}

static const ClassBinder<ArmorData> binder_ArmorData("ArmorData", "res://scripts/items/armor_data.gd", [](ClassInfo& c) {
    c.field("index", &ArmorData::index);
    c.field("minimum_strength", &ArmorData::minimum_strength);
    c.field("armor_value", &ArmorData::armor_value);
    c.field("minimum_strength_override", &ArmorData::minimum_strength_override);
    c.field("source_reference", &ArmorData::source_reference);
    c.field("confidence", &ArmorData::confidence);
});

}  // namespace ddd
