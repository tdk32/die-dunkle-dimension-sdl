// Uebersetzt aus scripts/items/equipment_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class ArmorData;
class ShieldData;
class WeaponData;

// Einzige Quelle der Gegenstandstabellen (Waffen/Ruestung/Schilde), siehe
// docs/equipment_system_analysis.md. Laedt data/items/weapons.json,
// armor.json, shields.json bei jedem Aufruf frisch (kein static-Caching,
// siehe world_tile_types.gd fuer den dokumentierten Grund). Keine Werte
// hart im Code kodiert.
class EquipmentCatalog : public RefCounted {
    DDD_CLASS(EquipmentCatalog, RefCounted)
public:
    inline static const String WEAPONS_PATH = "res://data/items/weapons.json"_s;
    inline static const String ARMOR_PATH = "res://data/items/armor.json"_s;
    inline static const String SHIELDS_PATH = "res://data/items/shields.json"_s;
    static constexpr Int UNARMED_WEAPON_INDEX = 0;
    static constexpr Int DEFAULT_ARMOR_INDEX = 0;
    static constexpr Int NO_SHIELD_INDEX = -1;

    static Dictionary _load_json(String path);
    static TypedArray<Ref<WeaponData>> get_all_weapons(String path = WEAPONS_PATH);
    static Ref<WeaponData> get_weapon(Int index, String path = WEAPONS_PATH);
    static TypedArray<Ref<ArmorData>> get_all_armor(String path = ARMOR_PATH);
    static Ref<ArmorData> get_armor(Int index, String path = ARMOR_PATH);
    static TypedArray<Ref<ShieldData>> get_all_shields(String path = SHIELDS_PATH);
    static Ref<ShieldData> get_shield(Int index, String path = SHIELDS_PATH);
};

}  // namespace ddd
