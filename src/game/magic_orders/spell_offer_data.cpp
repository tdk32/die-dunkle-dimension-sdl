#include "game/magic_orders/spell_offer_data.h"

namespace ddd {

Ref<SpellOfferData> SpellOfferData::from_dict(Dictionary entry) {
    Ref<SpellOfferData> data = make<SpellOfferData>();
    data->offer_id = to_string(entry.get("offer_id"_s, ""_s));
    data->teacher_id = to_string(entry.get("teacher_id"_s, ""_s));
    data->spell_id = to_int(entry.get("spell_id"_s, -1));
    data->gold_cost = to_int(entry.get("gold_cost"_s, 0));
    data->prerequisite_rule_id = to_string(entry.get("prerequisite_rule_id"_s, ""_s));
    data->intelligence_requirement = to_int(entry.get("intelligence_requirement"_s, 0));
    data->selection_key = to_string(entry.get("selection_key"_s, ""_s));
    data->source_reference = to_string(entry.get("source_reference"_s, ""_s));
    data->confidence = to_string(entry.get("confidence"_s, "unresolved"_s));
    return data;
}

static const ClassBinder<SpellOfferData> binder_SpellOfferData(
    "SpellOfferData", "res://scripts/magic_orders/spell_offer_data.gd", [](ClassInfo& c) {
        c.field("offer_id", &SpellOfferData::offer_id);
        c.field("teacher_id", &SpellOfferData::teacher_id);
        c.field("spell_id", &SpellOfferData::spell_id);
        c.field("gold_cost", &SpellOfferData::gold_cost);
        c.field("prerequisite_rule_id", &SpellOfferData::prerequisite_rule_id);
        c.field("intelligence_requirement", &SpellOfferData::intelligence_requirement);
        c.field("selection_key", &SpellOfferData::selection_key);
        c.field("source_reference", &SpellOfferData::source_reference);
        c.field("confidence", &SpellOfferData::confidence);
    });

}  // namespace ddd
