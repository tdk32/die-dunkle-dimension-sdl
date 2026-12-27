// Uebersetzt aus scripts/combat/combat_status_effect_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ergebnis einer Statuseffekt-Anwendung (CombatStatusEffectService, siehe
// docs/combat_magic_analysis.md Abschnitt 8). Reine Datenklasse -- dient
// als strukturiertes Rueckgabeobjekt, NICHT als eigener Speicherort:
// die tatsaechliche Zustandsspeicherung bleibt bei den bereits
// bestehenden Feldern (`CharacterData.active_effect_turns`/
// `poison_level`/`stun_turns_remaining`, `CombatActorState.poison_factor`),
// um keine parallele Zustandsverwaltung zu erzeugen.
class CombatStatusEffectData : public RefCounted {
    DDD_CLASS(CombatStatusEffectData, RefCounted)
public:
    // "schutzschild" | "lichtschild" | "gewandtheit" | "zeitstillstand" |
    // "poison" | "stun" (Analyse Abschnitt 8/9).
    String effect_type;
    String source_actor_id;
    Int source_spell_id = -1;
    Int strength = 0;
    Int remaining_turns = 0;
    // Original kennt keine "bis Kampfende dauerhaften" Effekte -- alle vier
    // Statuszauber sind zugbasiert befristet (Analyse Abschnitt 8). Bleibt
    // `false`, Feld nur zur Vollstaendigkeit gemaess Auftrag vorbereitet.
    bool permanent_until_combat_end = false;
    // "none" (kein Stapeln belegt, Analyse Abschnitt 13 "Wahrscheinlich").
    String stack_mode = "none"_s;
    bool applied = false;
    // "" wenn nicht abgewehrt, sonst z.B. "light_shield_active" (Schutzschild/
    // Lichtschild-Exklusivitaet).
    String immunity_reason;
};

}  // namespace ddd
