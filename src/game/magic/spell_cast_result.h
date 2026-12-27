// Uebersetzt aus scripts/magic/spell_cast_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis eines Spell-Casting-Schritts. Das Objekt ist Diagnose- und
// Transportstruktur; Zustand wird durch Services/CombatState kontrolliert
// geaendert.
class SpellCastResult : public RefCounted {
    DDD_CLASS(SpellCastResult, RefCounted)
public:
    bool success = false;
    Int spell_id = -1;
    String caster_id;
    TypedArray<String> target_ids;
    Int astral_before = 0;
    Int astral_after = 0;
    Int astral_spent = 0;
    String effect_id;
    TypedArray<Dictionary> damage_results;
    TypedArray<Dictionary> healing_results;
    TypedArray<Dictionary> status_results;
    Dictionary movement_result;
    Int duration = 0;
    bool resisted = false;
    bool failed = false;
    bool cancelled = false;
    String blocked_reason;
    TypedArray<String> messages;
    TypedArray<String> errors;
    TypedArray<Int> rng_values;
    TypedArray<Dictionary> ingredient_results;
    Int variable_amount = -1;
    // Klang dieses Zaubers (Stufe A4, siehe
    // docs/sound_effect_event_mapping_implementation.md), leer wenn stumm.
    //
    // Steht neben `messages`, weil im Original beides auf derselben Zeile steht:
    // `GOSUB306:GOSUB270:SYS6041:POKES+5,10:...` -- „ES GELINGT!" und der Klang
    // sind eine Anweisungsfolge, keine zwei Kanaele.
    //
    // Nur der Weltkartenzweig (`twna` Z. 300/301) ist belegt; im Dungeon fuehrt
    // eine EIGENE, nicht deckungsgleiche Sprungtabelle (`twnm` Z. 4050-4052) zu
    // anderen Zeilen, und die Stadt kennt die Taste `Z` im Original gar nicht.
    String sound_event_id;
    // Mehrere Klaenge desselben Zaubers, in der Reihenfolge des Originals.
    //
    // Gebraucht vom Dungeon: MAG. LICHT schlaegt dort NEUNMAL an (twnm Z. 4126
    // `FORI=1TO9:GOSUB30050:NEXT`). Alle anderen Dungeonzauber liefern genau
    // einen Eintrag, die Weltkarte benutzt weiterhin `sound_event_id`.
    TypedArray<String> sound_event_ids;
};

}  // namespace ddd
