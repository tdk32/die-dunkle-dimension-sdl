#include "game/world/world_catapult_result.h"

namespace ddd {

bool WorldCatapultResult::is_hit() {
    return outcome == Outcome::HIT;
}

// Z. 456 bzw. Z. 451: die Meldungszeilen in Originalreihenfolge.
TypedArray<String> WorldCatapultResult::messages() {
    switch (outcome) {
        case Outcome::HIT: {
            return array_of<String>({enemy_name, "VERTRIEBEN!"_s});
        }
        case Outcome::NOT_ON_A_SHIP: {
            return array_of<String>({"WIE BITTE..?"_s});
        }
    }
    return array_of<String>({"DANEBEN!"_s});
}

static const ClassBinder<WorldCatapultResult> binder_WorldCatapultResult(
    "WorldCatapultResult", "res://scripts/world/world_catapult_result.gd", [](ClassInfo& c) {
        c.field("outcome", &WorldCatapultResult::outcome);
        c.field("path", &WorldCatapultResult::path);
        c.field("dexterity", &WorldCatapultResult::dexterity);
        c.method("messages", &WorldCatapultResult::messages);
    });

}  // namespace ddd
