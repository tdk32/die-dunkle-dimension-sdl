#include "game/magic_orders/spell_teacher_data.h"

namespace ddd {

Ref<SpellTeacherData> SpellTeacherData::from_dict(Dictionary entry) {
    Ref<SpellTeacherData> data = make<SpellTeacherData>();
    data->id = to_string(entry.get("id"_s, ""_s));
    data->display_name = to_string(entry.get("display_name"_s, ""_s));
    data->magic_order_id = to_string(entry.get("magic_order_id"_s, ""_s));
    data->npc_id = to_string(entry.get("npc_id"_s, ""_s));
    TypedArray<String> offer_ids;
    for (Variant offer_id : each<Variant>(entry.get("spell_offer_ids"_s, Array()))) {
        offer_ids.append(to_string(offer_id));
    }
    data->spell_offer_ids = offer_ids;
    data->keyword = to_string(entry.get("keyword"_s, ""_s));
    TypedArray<String> keys;
    for (Variant key : each<Variant>(entry.get("dialogue_keys"_s, Array()))) {
        keys.append(to_string(key));
    }
    data->dialogue_keys = keys;
    data->source_reference = to_string(entry.get("source_reference"_s, ""_s));
    data->confidence = to_string(entry.get("confidence"_s, "unresolved"_s));
    return data;
}

bool SpellTeacherData::is_spell_master() {
    return spell_offer_ids.is_empty();
}

static const ClassBinder<SpellTeacherData> binder_SpellTeacherData(
    "SpellTeacherData", "res://scripts/magic_orders/spell_teacher_data.gd", [](ClassInfo& c) {
        c.field("id", &SpellTeacherData::id);
        c.field("display_name", &SpellTeacherData::display_name);
        c.field("magic_order_id", &SpellTeacherData::magic_order_id);
        c.field("npc_id", &SpellTeacherData::npc_id);
        c.field("spell_offer_ids", &SpellTeacherData::spell_offer_ids);
        c.field("keyword", &SpellTeacherData::keyword);
        c.field("dialogue_keys", &SpellTeacherData::dialogue_keys);
        c.field("source_reference", &SpellTeacherData::source_reference);
        c.field("confidence", &SpellTeacherData::confidence);
    });

}  // namespace ddd
