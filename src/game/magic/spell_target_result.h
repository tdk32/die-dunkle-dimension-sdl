// Uebersetzt aus scripts/magic/spell_target_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis einer Zauberzielpruefung (CombatSpellTargetingService.resolve(),
// siehe docs/combat_magic_analysis.md Abschnitt 5). Reine Datenklasse,
// keine Zustandsaenderung, keine UI, keine Wirkung/Astralkosten.
class SpellTargetResult : public RefCounted {
    DDD_CLASS(SpellTargetResult, RefCounted)
public:
    bool valid = false;
    Int spell_id = -1;
    Int target_type = 0;
    // Alle tatsaechlich getroffenen Akteure, in Reihenfolge (fuer
    // DIRECTION_ALL_IN_LINE/ALL_MATCHING_ENEMIES/ALL_ENEMIES_AND_SELF koennen
    // das mehrere sein, sonst hoechstens einer).
    TypedArray<String> selected_actor_ids;
    Vector2i selected_position = Vector2i(-1, -1);
    // Die Felder, ueber die die Geschossbahn laeuft -- ohne das Startfeld und
    // ohne das Zielfeld (das steht in `selected_position`). Fuer Zauber ohne
    // Flug bleibt sie leer (Abweichung Nr. 260).
    TypedArray<Vector2i> path;
    bool in_range = true;
    bool line_of_sight_clear = true;
    Vector2i blocked_position = Vector2i(-1, -1);
    // "" wenn gueltig, sonst z.B. "out_of_range"/"no_line_of_sight"/
    // "no_target_found"/"no_direction".
    String blocked_reason;
    bool action_consumed = false;
    TypedArray<String> errors;

    SpellTargetResult();
};

}  // namespace ddd
