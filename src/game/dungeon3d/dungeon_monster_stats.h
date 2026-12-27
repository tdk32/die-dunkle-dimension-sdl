// Uebersetzt aus scripts/dungeon3d/dungeon_monster_stats.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Laedt die eigenstaendige 32-Eintraege-Ego-3D-Dungeon-Monsterkampfwerttabelle
// aus data/enemies/dungeon_monster_stats.json (siehe
// tools/extract_dungeon_monster_stats.py,
// docs/dungeon_monster_to_combat_entry_mapping.md). STRUKTURELL GETRENNT
// von CombatEnemyStats (38-Eintraege-Weltkarten-/Kampfwerttabelle) -- beide
// Tabellen haben eigene, nicht austauschbare Indexraeume (0-31 hier, 0-37
// dort), auch wenn Monsternamen sich ueberschneiden. Keine Werte werden
// hart im Code kodiert. Bewusst kein static-var-Caching (siehe
// combat_tileset_builder.gd fuer denselben dokumentierten Grund).
class DungeonMonsterStats : public RefCounted {
    DDD_CLASS(DungeonMonsterStats, RefCounted)
public:
    inline static const String DATA_FILE_PATH = "res://data/enemies/dungeon_monster_stats.json"_s;
    static constexpr Int MONSTER_COUNT = 32;
    // special_ability_id-Werte dieser Tabelle -- EIGENER Wertebereich (0=keine,
    // 1=Vergiftung, 2=Betaeubung), NICHT identisch mit CombatEnemyStats'
    // special_ability_id (0-16, Zauberwirkungs-Codepfad). Siehe Klassendoku dort.
    struct SpecialAbility {
        static constexpr Int NONE = 0;
        static constexpr Int POISON = 1;
        static constexpr Int STUN = 2;
    };

    static Dictionary load_data(String data_file_path = DATA_FILE_PATH);
    static Dictionary get_stats(Int index, String data_file_path = DATA_FILE_PATH);
    static Int combat_vitality(Dictionary stats);
};

}  // namespace ddd
