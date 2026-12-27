// Uebersetzt aus scripts/items/weapon_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reine Datenklasse fuer eine Original-Waffe (siehe
// docs/equipment_system_analysis.md Abschnitt 1/4). Enthaelt keine
// Kampfberechnung, keine UI.
class WeaponData : public RefCounted {
    DDD_CLASS(WeaponData, RefCounted)
public:
    struct Grip {
        static constexpr Int UNARMED = 0;
        static constexpr Int ONE_HANDED = 1;
        static constexpr Int TWO_HANDED = 2;
        static constexpr Int RANGED = 3;
    };

    Int index = -1;
    String item_name;
    Int damage_base = 0;
    Int minimum_dexterity = 0;
    Int grip = Grip::UNARMED;
    bool is_ranged = false;
    bool is_unarmed = false;
    bool shield_compatible = false;
    String source_reference;
    String confidence = "unresolved"_s;
    // Fernkampf-Zusatzfelder (docs/combat_ranged_analysis.md Abschnitt 2/4/5/6/9),
    // nur fuer is_ranged==true belegt -- bleiben bei Nahkampfwaffen auf ihren
    // bedeutungslosen Standardwerten.
    String ranged_type;
    Int minimum_range = 0;
    // -1 bedeutet "bis Kartenrand" (kein fester Original-Zahlenwert, siehe
    // Analyse Abschnitt 5).
    Int maximum_range = -1;
    String ammunition_type = "none"_s;
    Int ammunition_per_shot = 0;
    // Original-Nachladeregel (Analyse Abschnitt 4.1): nur die Magische Axt
    // (Index 16) ist ausgenommen.
    bool reload_required = false;
    Int reload_actions = 0;
    // -1 = nicht sicher identifizierbar (Analyse Abschnitt 9), kein
    // Platzhalter-Rateweg.
    Int projectile_graphic_id = -1;
    Int ranged_damage_min = 0;
    Int ranged_damage_max = 0;
    Int ranged_attack_modifier = 0;
    // false nur fuer BLASROHR (Analyse Abschnitt 6.1: Vergiftung statt Schaden).
    bool deals_direct_damage = true;
    bool poison_on_hit = false;
    // Fliegt nach dem Wurf Feld fuer Feld zurueck (`twna` Z. 281, nur WA=16).
    bool returns_to_thrower = false;
    // true nur fuer ELBENBOGEN (Analyse Abschnitt 5, Z. 117): durchdringt
    // bestimmte Gelaende-/Objekthindernisse, bleibt aber durch einen lebenden
    // Gegner in der Bahn blockierbar.
    bool pierces_terrain_obstacles = false;
    bool allows_shield = false;

    static Int grip_from_string(String value);
    static Ref<WeaponData> from_dict(Dictionary entry);
};

}  // namespace ddd
