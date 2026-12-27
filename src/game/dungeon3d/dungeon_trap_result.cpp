#include "game/dungeon3d/dungeon_trap_result.h"

namespace ddd {

// Haengt Meldungszeilen in ihrer Originalfarbe an.
void DungeonTrapResult::say(Int color_index, TypedArray<String> lines) {
    for (String line : lines) {
        messages.append(line);
        message_colors.append(color_index);
    }
}

static const ClassBinder<DungeonTrapResult> binder_DungeonTrapResult(
    "DungeonTrapResult", "res://scripts/dungeon3d/dungeon_trap_result.gd", [](ClassInfo& c) {
        c.field("messages", &DungeonTrapResult::messages);
        c.field("damage", &DungeonTrapResult::damage);
        c.field("astral_lost", &DungeonTrapResult::astral_lost);
        c.field("sound_steps", &DungeonTrapResult::sound_steps);
    });

}  // namespace ddd
