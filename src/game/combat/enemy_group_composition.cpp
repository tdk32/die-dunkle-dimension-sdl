#include "game/combat/enemy_group_composition.h"

namespace ddd {

Int EnemyGroupComposition::size() {
    return member_indices.size();
}

// true, wenn mindestens zwei verschiedene Tabellenindizes vorkommen.
bool EnemyGroupComposition::is_mixed() {
    for (Int index : member_indices) {
        if (index != member_indices[0]) {
            return true;
        }
    }
    return false;
}

// Anzahl der Mitglieder mit dem angegebenen Tabellenindex.
Int EnemyGroupComposition::count_of(Int member_index) {
    Int total = 0;
    for (Int index : member_indices) {
        if (index == member_index) {
            total += 1;
        }
    }
    return total;
}

static const ClassBinder<EnemyGroupComposition> binder_EnemyGroupComposition(
    "EnemyGroupComposition", "res://scripts/combat/enemy_group_composition.gd", [](ClassInfo& c) {
        c.field("mode", &EnemyGroupComposition::mode);
        c.method("size", &EnemyGroupComposition::size);
    });

}  // namespace ddd
