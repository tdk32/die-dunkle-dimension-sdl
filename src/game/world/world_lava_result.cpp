#include "game/world/world_lava_result.h"

namespace ddd {

bool WorldLavaResult::is_lava() {
    return outcome != Outcome::NONE;
}

bool WorldLavaResult::is_dead() {
    return outcome == Outcome::DIED;
}

// Z. 285: `PRINT"LAVA VERBRENNT":SYS5681:PRINT"DICH!"` -- zwei Zeilen,
// genau so umgebrochen wie im Original.
TypedArray<String> WorldLavaResult::messages() {
    if (outcome == Outcome::BURNED || outcome == Outcome::DIED) {
        return array_of<String>({"LAVA VERBRENNT"_s, "DICH!"_s});
    }
    return TypedArray<String>();
}

static const ClassBinder<WorldLavaResult> binder_WorldLavaResult(
    "WorldLavaResult", "res://scripts/world/world_lava_result.gd", [](ClassInfo& c) {
        c.field("outcome", &WorldLavaResult::outcome);
        c.field("vitality_before", &WorldLavaResult::vitality_before);
        c.field("vitality_after", &WorldLavaResult::vitality_after);
        c.field("sound_event_id", &WorldLavaResult::sound_event_id);
        c.method("is_dead", &WorldLavaResult::is_dead);
        c.method("messages", &WorldLavaResult::messages);
    });

}  // namespace ddd
