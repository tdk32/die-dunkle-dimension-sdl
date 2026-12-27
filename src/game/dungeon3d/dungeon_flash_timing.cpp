#include "game/dungeon3d/dungeon_flash_timing.h"

namespace ddd {

const Dictionary& DungeonFlashTiming::SECONDS() {
    static const Dictionary value = dict({
        {"dungeon_combat_player_hits"_s, 0.164},  // Z. 1600-1610

        {"dungeon_combat_player_critical_hit"_s, 0.176},  // Z. 1520-1610

        {"dungeon_combat_enemy_hits"_s, 0.296},  // Z. 2340-2350

        {"dungeon_combat_enemy_casts_spell"_s, 0.113},  // Z. 2920, abgewehrt

        {"dungeon_combat_spell_warded"_s, 0.077},  // Z. 2922

        {"dungeon_goblin_steals_food"_s, 0.132},  // Z. 2940-2944

        {"dungeon_trap_rockfall"_s, 0.089},  // Z. 5221

        {"dungeon_trap_gas"_s, 0.106},  // Z. 5251

        {"dungeon_trap_arrow"_s, 0.122},  // Z. 5271

        {"dungeon_trap_needle"_s, 0.191}  // Z. 5281-5282
    });
    return value;
}

double DungeonFlashTiming::seconds_for(Dictionary step) {
    if (step.has("flash_seconds"_s)) {
        return to_float(step["flash_seconds"_s]);
    }
    return to_float(SECONDS().get(to_string(step.get("sound_event_id"_s, ""_s)), DEFAULT_SECONDS));
}

static const ClassBinder<DungeonFlashTiming> binder_DungeonFlashTiming(
    "DungeonFlashTiming", "res://scripts/dungeon3d/dungeon_flash_timing.gd", [](ClassInfo&) {

    });

}  // namespace ddd
