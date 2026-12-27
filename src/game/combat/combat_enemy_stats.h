// Uebersetzt aus scripts/combat/combat_enemy_stats.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Laedt die vollstaendige 38-Eintraege-Gegner-Kampfwerttabelle aus
// data/enemies/combat_enemy_stats.json (siehe tools/extract_combat_enemy_stats.py,
// docs/combat_turn_system_analysis.md Abschnitt 7). Keine Werte werden hart
// im Code kodiert. Bewusst kein static-var-Caching (siehe
// combat_tileset_builder.gd fuer denselben dokumentierten Grund).
class CombatEnemyStats : public RefCounted {
    DDD_CLASS(CombatEnemyStats, RefCounted)
public:
    inline static const String DATA_FILE_PATH = "res://data/enemies/combat_enemy_stats.json"_s;
    // docs/combat_turn_system_analysis.md Abschnitt 4.2/8: special_ability_id
    // in dieser Menge -> das Original laesst diese Gegner ZAUBERN statt
    // zuzuschlagen.
    //
    // KORRIGIERT 2026-08-21 (Abweichung Nr. 119): hier stand "in dieser
    // Aufgabenstufe nicht implementiert". Alle vier Werte sind laengst gebaut --
    // CombatState._try_enemy_spell_cast() behandelt sie als
    // `magic_ai_type = "stun_caster"`, und CombatState._blueprint_from_stats()
    // setzt `is_supported` genau deshalb auch fuer sie auf true. Der
    // Konstantenname meint "nicht im NAHKAMPF unterstuetzt", nicht "gar nicht".
    static const TypedArray<Int>& UNSUPPORTED_SPECIAL_ABILITY_IDS();

    static Dictionary load_data(String data_file_path = DATA_FILE_PATH);
    static Dictionary get_stats_by_index(Int index, String data_file_path = DATA_FILE_PATH);
    static Dictionary get_stats_by_graphic_id(Int graphic_id, String data_file_path = DATA_FILE_PATH);
    static bool is_supported_for_melee(Int index, String data_file_path = DATA_FILE_PATH);
    static Int get_unarmed_damage_base(String data_file_path = DATA_FILE_PATH);
};

}  // namespace ddd
