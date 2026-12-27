#include "game/magic/spell_data.h"

#include "game/magic/spell_target_type.h"

namespace ddd {

SpellData::SpellData() {
    target_type = SpellTargetType::Type::SELF;
}

Ref<SpellData> SpellData::from_dict(Dictionary entry) {
    Ref<SpellData> spell = make<SpellData>();
    spell->id = to_int(entry.get("id"_s, -1));
    spell->display_name = to_string(entry.get("display_name"_s, ""_s));
    spell->caster_type = to_string(entry.get("caster_type"_s, "player"_s));
    spell->context = to_string(entry.get("context"_s, "combat_only"_s));
    spell->category = to_string(entry.get("category"_s, ""_s));
    spell->astral_cost = to_int(entry.get("astral_cost"_s, 0));
    spell->target_type = SpellTargetType::from_string(to_string(entry.get("target_type"_s, "self"_s)));
    spell->minimum_range = to_int(entry.get("minimum_range"_s, 0));
    spell->maximum_range = to_int(entry.get("maximum_range"_s, -1));
    spell->requires_line_of_sight = truthy(entry.get("requires_line_of_sight"_s, false));
    spell->action_cost = to_int(entry.get("action_cost"_s, 1));
    spell->effect_type = to_string(entry.get("effect_type"_s, ""_s));
    spell->damage_min = to_int(entry.get("damage_min"_s, 0));
    spell->damage_max = to_int(entry.get("damage_max"_s, 0));
    spell->healing_min = to_int(entry.get("healing_min"_s, 0));
    spell->healing_max = to_int(entry.get("healing_max"_s, 0));
    spell->duration = to_int(entry.get("duration"_s, 0));
    spell->status_type = to_string(entry.get("status_type"_s, ""_s));
    spell->status_strength = to_int(entry.get("status_strength"_s, 0));
    spell->resist_type = to_string(entry.get("resist_type"_s, ""_s));
    spell->projectile_graphic_id = to_int(entry.get("projectile_graphic_id"_s, -1));
    spell->projectile_color_index = to_int(entry.get("projectile_color_index"_s, -1));
    TypedArray<String> keys;
    for (Variant key : each<Variant>(entry.get("message_keys"_s, Array()))) {
        keys.append(to_string(key));
    }
    spell->message_keys = keys;
    TypedArray<Int> affected;
    for (Variant index : each<Variant>(entry.get("affected_enemy_type_indices"_s, Array()))) {
        affected.append(to_int(index));
    }
    spell->affected_enemy_type_indices = affected;
    spell->source_reference = to_string(entry.get("source_reference"_s, ""_s));
    spell->confidence = to_string(entry.get("confidence"_s, "unresolved"_s));
    return spell;
}

bool SpellData::is_implemented() {
    return context != "non_combat_only"_s;
}

static const ClassBinder<SpellData> binder_SpellData("SpellData", "res://scripts/magic/spell_data.gd", [](ClassInfo& c) {
    c.field("id", &SpellData::id);
    c.field("display_name", &SpellData::display_name);
    c.field("caster_type", &SpellData::caster_type);
    c.field("context", &SpellData::context);
    c.field("category", &SpellData::category);
    c.field("astral_cost", &SpellData::astral_cost);
    c.field("target_type", &SpellData::target_type);
    c.field("minimum_range", &SpellData::minimum_range);
    c.field("maximum_range", &SpellData::maximum_range);
    c.field("requires_line_of_sight", &SpellData::requires_line_of_sight);
    c.field("action_cost", &SpellData::action_cost);
    c.field("effect_type", &SpellData::effect_type);
    c.field("damage_min", &SpellData::damage_min);
    c.field("damage_max", &SpellData::damage_max);
    c.field("healing_min", &SpellData::healing_min);
    c.field("healing_max", &SpellData::healing_max);
    c.field("duration", &SpellData::duration);
    c.field("status_type", &SpellData::status_type);
    c.field("status_strength", &SpellData::status_strength);
    c.field("resist_type", &SpellData::resist_type);
    c.field("projectile_graphic_id", &SpellData::projectile_graphic_id);
    c.field("projectile_color_index", &SpellData::projectile_color_index);
    c.field("message_keys", &SpellData::message_keys);
    c.field("affected_enemy_type_indices", &SpellData::affected_enemy_type_indices);
    c.field("source_reference", &SpellData::source_reference);
    c.field("confidence", &SpellData::confidence);
});

}  // namespace ddd
