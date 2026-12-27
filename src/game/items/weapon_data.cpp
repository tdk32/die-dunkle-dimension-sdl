#include "game/items/weapon_data.h"

namespace ddd {

Int WeaponData::grip_from_string(String value) {
    if (value == "one_handed"_s) {
        return Grip::ONE_HANDED;
    } else if (value == "two_handed"_s) {
        return Grip::TWO_HANDED;
    } else if (value == "ranged"_s) {
        return Grip::RANGED;
    }
    return Grip::UNARMED;
}

Ref<WeaponData> WeaponData::from_dict(Dictionary entry) {
    Ref<WeaponData> weapon = make<WeaponData>();
    weapon->index = to_int(entry.get("index"_s, -1));
    weapon->item_name = to_string(entry.get("name"_s, ""_s));
    weapon->damage_base = to_int(entry.get("damage_base"_s, 0));
    weapon->minimum_dexterity = to_int(entry.get("minimum_dexterity"_s, 0));
    weapon->grip = grip_from_string(to_string(entry.get("grip"_s, "unarmed"_s)));
    weapon->is_ranged = truthy(entry.get("is_ranged"_s, false));
    weapon->is_unarmed = truthy(entry.get("is_unarmed"_s, false));
    weapon->shield_compatible = truthy(entry.get("shield_compatible"_s, false));
    weapon->source_reference = to_string(entry.get("source_reference"_s, ""_s));
    weapon->confidence = to_string(entry.get("confidence"_s, "unresolved"_s));
    if (weapon->is_ranged) {
        weapon->ranged_type = to_string(entry.get("ranged_type"_s, ""_s));
        weapon->minimum_range = to_int(entry.get("minimum_range"_s, 0));
        weapon->maximum_range = to_int(entry.get("maximum_range"_s, -1));
        weapon->ammunition_type = to_string(entry.get("ammunition_type"_s, "none"_s));
        weapon->ammunition_per_shot = to_int(entry.get("ammunition_per_shot"_s, 0));
        weapon->reload_required = truthy(entry.get("reload_required"_s, false));
        weapon->reload_actions = to_int(entry.get("reload_actions"_s, 0));
        weapon->projectile_graphic_id = to_int(entry.get("projectile_graphic_id"_s, -1));
        weapon->ranged_damage_min = to_int(entry.get("ranged_damage_min"_s, 0));
        weapon->ranged_damage_max = to_int(entry.get("ranged_damage_max"_s, 0));
        weapon->ranged_attack_modifier = to_int(entry.get("ranged_attack_modifier"_s, 0));
        weapon->deals_direct_damage = truthy(entry.get("deals_direct_damage"_s, true));
        weapon->poison_on_hit = truthy(entry.get("poison_on_hit"_s, false));
        weapon->returns_to_thrower = truthy(entry.get("returns_to_thrower"_s, false));
        weapon->pierces_terrain_obstacles = truthy(entry.get("pierces_terrain_obstacles"_s, false));
        weapon->allows_shield = truthy(entry.get("allows_shield"_s, false));
    }
    return weapon;
}

static const ClassBinder<WeaponData> binder_WeaponData("WeaponData", "res://scripts/items/weapon_data.gd", [](ClassInfo& c) {
    c.field("index", &WeaponData::index);
    c.field("damage_base", &WeaponData::damage_base);
    c.field("minimum_dexterity", &WeaponData::minimum_dexterity);
    c.field("grip", &WeaponData::grip);
    c.field("is_ranged", &WeaponData::is_ranged);
    c.field("is_unarmed", &WeaponData::is_unarmed);
    c.field("shield_compatible", &WeaponData::shield_compatible);
    c.field("source_reference", &WeaponData::source_reference);
    c.field("confidence", &WeaponData::confidence);
    c.field("ranged_type", &WeaponData::ranged_type);
    c.field("minimum_range", &WeaponData::minimum_range);
    c.field("maximum_range", &WeaponData::maximum_range);
    c.field("ammunition_type", &WeaponData::ammunition_type);
    c.field("ammunition_per_shot", &WeaponData::ammunition_per_shot);
    c.field("reload_required", &WeaponData::reload_required);
    c.field("reload_actions", &WeaponData::reload_actions);
    c.field("projectile_graphic_id", &WeaponData::projectile_graphic_id);
    c.field("ranged_damage_min", &WeaponData::ranged_damage_min);
    c.field("ranged_damage_max", &WeaponData::ranged_damage_max);
    c.field("ranged_attack_modifier", &WeaponData::ranged_attack_modifier);
    c.field("deals_direct_damage", &WeaponData::deals_direct_damage);
    c.field("poison_on_hit", &WeaponData::poison_on_hit);
    c.field("returns_to_thrower", &WeaponData::returns_to_thrower);
    c.field("pierces_terrain_obstacles", &WeaponData::pierces_terrain_obstacles);
    c.field("allows_shield", &WeaponData::allows_shield);
});

}  // namespace ddd
