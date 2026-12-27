#include "game/dragon_lair/dragon_lair_movement_service.h"

#include "game/dragon_lair/dragon_lair_encounter_state.h"

namespace ddd {

// Original Zeile 210: Norden fuehrt immer zur Kampfreihe (Y=9); bereits
// dort blockiert (`IFY=9GOTO220`).
// Original Zeile 212/222: Sueden bei bereits erreichter Rueckzugsreihe
// (Y=10) loest die Flucht aus (`IFY>9GOTO1800`), unabhaengig von X.
// Sueden aus der Kampfreihe ist an den beiden Pfostenspalten X=2/X=7
// blockiert (Sheilas Kettenpfosten, Original Zeile 212:
// `IFY>9ORX=2ORX=7GOTO222`), sonst fuehrt er zur Rueckzugsreihe.
// Original Zeile 214/216: West-/Ostgrenze haengt von der aktuellen Reihe
// ab (`IFX<Y-6GOTO220` / `IFX>15-YGOTO220`) -- direkte Uebernahme der
// Original-Ungleichungen, nicht auf feste Min/Max-Konstanten je Reihe
// reduziert.
String DragonLairMovementService::try_move(Ref<DragonLairEncounterState> state, Int direction) {
    switch (direction) {
        case Direction::NORTH: {
            if (state->row == DragonLairEncounterState::BATTLE_ROW) {
                return RESULT_BLOCKED;
            }
            state->row = DragonLairEncounterState::BATTLE_ROW;
            return RESULT_MOVED;
        }
        case Direction::SOUTH: {
            if (state->row == DragonLairEncounterState::RETREAT_ROW) {
                return RESULT_LEFT;
            }
            if (state->column == DragonLairEncounterState::WEST_PILLAR_COLUMN
                || state->column == DragonLairEncounterState::EAST_PILLAR_COLUMN) {
                return RESULT_BLOCKED;
            }
            state->row = DragonLairEncounterState::RETREAT_ROW;
            return RESULT_MOVED;
        }
        case Direction::WEST: {
            if (state->column < state->row - 6) {
                return RESULT_BLOCKED;
            }
            state->column -= 1;
            return RESULT_MOVED;
        }
        case Direction::EAST: {
            if (state->column > 15 - state->row) {
                return RESULT_BLOCKED;
            }
            state->column += 1;
            return RESULT_MOVED;
        }
    }
    return RESULT_BLOCKED;
}

static const ClassBinder<DragonLairMovementService> binder_DragonLairMovementService(
    "DragonLairMovementService", "res://scripts/dragon_lair/dragon_lair_movement_service.gd",
    [](ClassInfo& c) { c.constant("MSG_BLOCKED", [] { return Variant(DragonLairMovementService::MSG_BLOCKED); }); });

}  // namespace ddd
