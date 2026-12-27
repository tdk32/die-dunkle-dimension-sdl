#include "game/dungeon3d/dungeon_move_result.h"

namespace ddd {

String DungeonMoveResult::get_message() {
    return !message_lines.is_empty() ? message_lines[0] : ""_s;
}

Ref<DungeonMoveResult> DungeonMoveResult::make(String p_outcome, Variant p_message) {
    Ref<DungeonMoveResult> result = ddd::make<DungeonMoveResult>();
    result->outcome = p_outcome;
    if (is<Array>(p_message)) {
        for (Variant line : each<Variant>(p_message)) {
            result->message_lines.append(to_string(line));
        }
    } else if (to_string(p_message) != ""_s) {
        result->message_lines.append(to_string(p_message));
    }
    return result;
}

bool DungeonMoveResult::is_blocked() {
    return outcome == BLOCKED_WALL || outcome == BLOCKED_LOCKED;
}

static const ClassBinder<DungeonMoveResult> binder_DungeonMoveResult(
    "DungeonMoveResult", "res://scripts/dungeon3d/dungeon_move_result.gd",
    [](ClassInfo& c) { c.field("outcome", &DungeonMoveResult::outcome); });

}  // namespace ddd
