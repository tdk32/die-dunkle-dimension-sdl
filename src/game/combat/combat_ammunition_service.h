// Uebersetzt aus scripts/combat/combat_ammunition_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CombatActorState;
class WeaponData;

// Reine Logikklasse fuer den Fernkampf-Ladezustand (Aufgabenstufe 2, siehe
// docs/combat_ranged_analysis.md Abschnitt 4). Trotz des Namens verwaltet
// diese Klasse KEINE Munitionsmenge -- Munition ist im Original
// ausdruecklich unbegrenzt (Analyse Abschnitt 4, Handbuch Z. 2504-2509:
// "Zwar hast Du immer genug Munition ... es gibt keine Feuerwaffen!").
// Die einzige Original-Einschraenkung ist ein Nachlade-Cooldown
// (`CombatActorState.ranged_load_state`, siehe Abschnitt 4.1): Schuss ->
// Zwangsnachladen (verbraucht den gesamten naechsten Zug) -> wieder
// einsatzbereit. Reine Zustandsuebergaenge auf CombatActorState, keine
// UI, kein Szenenwechsel, injizierbar (keine eigene Zufallslogik noetig).
class CombatAmmunitionService : public RefCounted {
    DDD_CLASS(CombatAmmunitionService, RefCounted)
public:
    // Ladezustandswerte (`CombatActorState.ranged_load_state`).
    static constexpr Int EMPTY = 0;
    static constexpr Int RELOADING = 1;
    static constexpr Int LOADED = 2;
    // Original-Startwert bei Kampfbeginn (Z. 69 "LD=2").
    static constexpr Int INITIAL_LOAD_STATE = LOADED;

    static bool can_fire(Ref<CombatActorState> actor, Ref<WeaponData> weapon);
    static void consume_shot(Ref<CombatActorState> actor);
    static void force_reload(Ref<CombatActorState> actor);
    static void force_loaded(Ref<CombatActorState> actor);
    static void advance_turn(Ref<CombatActorState> actor);
    static bool can_fire_state(Int load_state, Ref<WeaponData> weapon);
    static Int advanced_state(Int load_state);
    static void force_set_load_state(Ref<CombatActorState> actor, Int value);
};

}  // namespace ddd
