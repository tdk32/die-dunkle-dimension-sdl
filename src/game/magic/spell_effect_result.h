// Uebersetzt aus scripts/magic/spell_effect_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class AstralResult;

// Gesamtergebnis eines Zauberwirkungsversuchs (Aufgabenstufe 2/3, siehe
// docs/combat_magic_analysis.md). Fasst Astralkosten, Zielwahl, Schaden/
// Heilung/Status und Kampffolgen zusammen -- reines Ergebnisobjekt, keine
// Zustandsaenderung durch das Objekt selbst (die Aenderung erfolgt bereits
// waehrend der Berechnung durch die aufrufenden Services).
class SpellEffectResult : public RefCounted {
    DDD_CLASS(SpellEffectResult, RefCounted)
public:
    Int spell_id = -1;
    String caster_id;
    TypedArray<String> target_ids;
    bool success = false;
    // true, wenn der Gelingenswurf fehlgeschlagen ist (Analyse Abschnitt 4:
    // kein Ziel-Widerstand, nur der Caster-Erfolgswurf).
    bool resisted = false;
    // Fuer den Gegner-Betaeubungszauber: true, wenn durch aktiven Lichtschild
    // vollstaendig blockiert (Analyse Abschnitt 9).
    bool immune = false;
    Ref<AstralResult> astral_result;
    // Je getroffenem Ziel: `{"target_id": String, "damage": int, "killed": bool}`.
    TypedArray<Dictionary> damage_results;
    // `{"target_id": String, "healed": int}`.
    TypedArray<Dictionary> healing_results;
    // `{"target_id": String, "effect_type": String, "applied": bool}`.
    TypedArray<Dictionary> status_results;
    bool caster_died = false;
    TypedArray<String> targets_died;
    bool combat_ended = false;
    TypedArray<String> messages;
    TypedArray<String> errors;
};

}  // namespace ddd
