#include "game/dungeon3d/dungeon_compass.h"

#include "game/quests/game_flag_state.h"

namespace ddd {

const TypedArray<String>& DungeonCompass::DIRECTION_TEXTS() {
    static const TypedArray<String> value = array_of<String>({"NORDEN"_s, "OSTEN"_s, "SÜDEN"_s, "WESTEN"_s});
    return value;
}

bool DungeonCompass::has_compass(Ref<GameFlagState> flag_state) {
    if (flag_state == nullptr) {
        return false;
    }
    return truthy(flag_state->get_value(COMPASS_FLAG));
}

// `facing` ist DungeonRuntimeState.Facing (NORTH/EAST/SOUTH/WEST) -- die
// Reihenfolge entspricht `A` = 0..3 im Original (Z. 124/126 zaehlen `A`
// bei Rechts-/Linksdrehung hoch bzw. runter).
String DungeonCompass::direction_text(Int facing) {
    if (facing < 0 || facing >= DIRECTION_TEXTS().size()) {
        return ""_s;
    }
    return DIRECTION_TEXTS()[facing];
}

static const ClassBinder<DungeonCompass> binder_DungeonCompass(
    "DungeonCompass", "res://scripts/dungeon3d/dungeon_compass.gd", [](ClassInfo&) {

    });

}  // namespace ddd
