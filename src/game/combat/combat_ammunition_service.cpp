#include "game/combat/combat_ammunition_service.h"

#include "game/combat/combat_actor_state.h"
#include "game/items/weapon_data.h"

namespace ddd {

// true, wenn mit `weapon` sofort geschossen werden kann. Waffen ohne
// Nachladepflicht (Analyse Abschnitt 2/4.1: nur MAGISCHE AXT, Index 16)
// koennen immer feuern, unabhaengig vom Ladezustand.
bool CombatAmmunitionService::can_fire(Ref<CombatActorState> actor, Ref<WeaponData> weapon) {
    if (actor == nullptr) {
        return false;
    }
    return can_fire_state(actor->ranged_load_state, weapon);
}

// Wird nach einem tatsaechlich ausgeloesten Schuss aufgerufen (Z. 110
// "LD=0") -- unabhaengig vom Trefferergebnis (Analyse Abschnitt 7: Treffer/
// Fehlschuss/Parade aendern den Ladezustand nicht zusaetzlich).
void CombatAmmunitionService::consume_shot(Ref<CombatActorState> actor) {
    if (actor != nullptr) {
        actor->ranged_load_state = EMPTY;
    }
}

// Erzwungenes Nachladen (Z. 152 "LD=1") -- verbraucht den gesamten Zug,
// kein Schuss in diesem Zug moeglich (Analyse Abschnitt 3/4.1).
void CombatAmmunitionService::force_reload(Ref<CombatActorState> actor) {
    if (actor != nullptr) {
        actor->ranged_load_state = RELOADING;
    }
}

// Muss am Ende JEDES Zuges dieses Akteurs aufgerufen werden (Z. 153
// "LD=LD+1", bedingungslos, unabhaengig vom Aktionstyp) -- Cap bei LOADED,
// damit der Zustand nie ueber den Original-Maximalwert hinaus waechst und
// niemals negativ werden kann.
void CombatAmmunitionService::force_loaded(Ref<CombatActorState> actor) {
    if (actor != nullptr) {
        actor->ranged_load_state = LOADED;
    }
}

void CombatAmmunitionService::advance_turn(Ref<CombatActorState> actor) {
    if (actor != nullptr) {
        actor->ranged_load_state = advanced_state(actor->ranged_load_state);
    }
}

// Dieselben zwei Regeln auf einem nackten Zaehler -- fuer den Dungeonkampf,
// der `LD` wortgleich fuehrt (Z. 1070/1300/1900/2000, siehe
// docs/combat_turn_head_analysis.md Abschnitt 5), aber keinen
// CombatActorState kennt: dort gibt es genau einen Gegner und kein Kampffeld.
// Die akteursbasierten Methoden oben delegieren hierher, damit die
// Original-Regel EINE Implementierung behaelt.
bool CombatAmmunitionService::can_fire_state(Int load_state, Ref<WeaponData> weapon) {
    if (weapon == nullptr) {
        return false;
    }
    if (!weapon->reload_required) {
        return true;
    }
    return load_state >= LOADED;
}

Int CombatAmmunitionService::advanced_state(Int load_state) {
    return mini(load_state + 1, LOADED);
}

// Debughook fuer Live-/Testszenarien (z.B. F3-Debugoverlay, Tests) --
// KEIN Teil des reguraeren Spielablaufs, wird von CombatState nie
// automatisch aufgerufen.
void CombatAmmunitionService::force_set_load_state(Ref<CombatActorState> actor, Int value) {
    if (actor != nullptr) {
        actor->ranged_load_state = clampi(value, EMPTY, LOADED);
    }
}

static const ClassBinder<CombatAmmunitionService> binder_CombatAmmunitionService(
    "CombatAmmunitionService", "res://scripts/combat/combat_ammunition_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
