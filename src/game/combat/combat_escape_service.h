// Uebersetzt aus scripts/combat/combat_escape_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CombatActorState;
class CombatEscapeResult;
class CombatState;

// Reine Regel-/Berechnungslogik fuer die reguläre Spielerflucht (Aufgabenstufe
// 2, siehe docs/combat_escape_analysis.md). Kennt CombatState/CombatActorState,
// veraendert selbst keinen Zustand, kennt keine UI, keinen Szenenwechsel.
// Analog zu CombatEquipmentCalculator: reine Berechnung, die Anwendung
// (Erfahrungsabzug, Entfernen der Gegner, Phasenwechsel) bleibt Aufgabe von
// CombatState._apply_escape().
//
// Originalbeleg (Z. 87-100/150-151, Analyse Abschnitt 2/3): kein eigener
// Fluchtbefehl -- eine normale Bewegung des Spielers ueber den Feldrand
// hinaus (bereits als Blockadegrund "out_of_bounds" von CombatMovementRules
// erkannt) IST die Flucht. Nur der Spieler kann auf diesem Weg fliehen --
// die Gegnerflucht ist ein separater Mechanismus und wohnt in
// CombatMovementRules.resolve_enemy_step() (Z. 162/202-216/228, siehe
// Analyse Abschnitt 11 Punkt 6).
//
// KORRIGIERT 2026-08-21 (Abweichung Nr. 125): hier stand "ein separater,
// hier NICHT IMPLEMENTIERTER Mechanismus". "Separat" stimmt, "nicht
// implementiert" nicht -- die Gegnerflucht war nur ungeprueft, bis
// tests/test_combat_enemy_flight.gd dazukam.
class CombatEscapeService : public RefCounted {
    DDD_CLASS(CombatEscapeService, RefCounted)
public:
    static bool is_escape_move(Ref<CombatState> combat_state, Ref<CombatActorState> actor, Vector2i direction);
    static Ref<CombatEscapeResult> resolve_escape(Ref<CombatState> combat_state);
};

}  // namespace ddd
