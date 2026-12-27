#include "game/dragon_lair/dragon_lair_encounter_state.h"

#include "game/dragon_lair/dragon_lair_combat_service.h"

namespace ddd {

const TypedArray<Int>& DragonLairEncounterState::HEAD_COLUMNS() {
    static const TypedArray<Int> value = array_of<Int>({2, 4, 6});
    return value;
}

void DragonLairEncounterState::_init() {
    heads = DragonLairCombatService::create_heads();
}

bool DragonLairEncounterState::is_in_battle_position() {
    return row == BATTLE_ROW;
}

// Original Zeile 322: `K=X/2-1`, nur gueltig wenn Zeile 320 bestanden
// (Kampfreihe UND X in {2,4,6}). Liefert -1 fuer Luecken-/Pfostenspalten
// (3,5,7) oder wenn nicht in der Kampfreihe -- dort trifft ein Angriff
// keinen Kopf ("DANEBEN!").
Int DragonLairEncounterState::head_index_at_position() {
    if (row != BATTLE_ROW) {
        return -1;
    }
    return HEAD_COLUMNS().find(column);
}

static const ClassBinder<DragonLairEncounterState> binder_DragonLairEncounterState(
    "DragonLairEncounterState", "res://scripts/dragon_lair/dragon_lair_encounter_state.gd", [](ClassInfo& c) {
        c.field("column", &DragonLairEncounterState::column);
        c.field("row", &DragonLairEncounterState::row);
        c.field("heads", &DragonLairEncounterState::heads);
    });

}  // namespace ddd
