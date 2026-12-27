// Uebersetzt aus scripts/combat/combat_status_effect_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class CombatActorState;
class CombatStatusEffectData;

// Zentrale Logikklasse fuer Statuseffekte (Aufgabenstufe 2, siehe
// docs/combat_magic_analysis.md Abschnitt 8/9). Buendelt die vier
// Zauber-Statuseffekte (Schutzschild/Lichtschild/Gewandtheit/
// Zeitstillstand), Spieler- und Gegnergift sowie Spielerbetaeubung an
// EINER Stelle -- keine parallele Zustandsverwaltung. Die eigentliche
// Speicherung bleibt bei den bereits bestehenden Feldern
// (`CharacterData.active_effect_turns`/`poison_level`/`stun_turns_remaining`,
// `CombatActorState.poison_factor`) -- diese Klasse liest/schreibt sie nur.
// Keine UI, keine Zauberauswahl.
//
// `WorldTurnProcessor.activate_effect()`/`_tick_effects()` delegieren fuer
// den Zaubereffekt-Anteil an diese Klasse (siehe dortige Aenderung), damit
// Aussenwelt- UND Kampfzug-Verarbeitung dieselbe, einzige Implementierung
// verwenden (Original-Beleg: Z. 275-279 fuer den Kampfzug-Abbau, Z. 39-44
// `WorldTurnProcessor.EFFECT_DURATIONS` fuer dieselben Werte im
// Aussenwelt-Kontext -- identische Zahlen, ein Codepfad).
class CombatStatusEffectService : public RefCounted {
    DDD_CLASS(CombatStatusEffectService, RefCounted)
public:
    inline static const String EFFECT_SHIELD = "S"_s;
    inline static const String EFFECT_LIGHT_SHIELD = "L"_s;
    inline static const String EFFECT_AGILITY = "G"_s;
    inline static const String EFFECT_FREEZE_TIME = "Z"_s;
    // Original-Ausgangsdauer je Buchstabe (Analyse Abschnitt 8, Z. 325/341/345/373).
    static const Dictionary& EFFECT_DURATIONS();
    // Mutuell exklusive Paare (Analyse Abschnitt 8: SCHUTZSCHILD/LICHTSCHILD
    // schliessen sich gegenseitig aus, Z. 323/339).
    static const Dictionary& MUTUALLY_EXCLUSIVE_PARTNER();
    static constexpr Int ENEMY_POISON_FACTOR_MAX = 9;

    static Ref<CombatStatusEffectData> apply_buff(Ref<CharacterData> character, String effect_letter, Int source_spell_id = -1);
    static bool is_buff_active(Ref<CharacterData> character, String effect_letter);
    static TypedArray<String> advance_buffs(Ref<CharacterData> character);
    static void clear_all_buffs(Ref<CharacterData> character);
    static void clear_all_counters(Ref<CharacterData> character);
    static void apply_enemy_poison(Ref<CombatActorState> enemy, Int amount);
    static Int tick_enemy_poison(Ref<CombatActorState> enemy, Ref<RandomNumberGenerator> rng);
    static Int player_poison_level(Ref<CharacterData> character);
    static void reduce_player_poison(Ref<CharacterData> character, Int amount);
    static void apply_player_stun(Ref<CharacterData> character, Int turns);
    static void advance_stun(Ref<CharacterData> character);
};

}  // namespace ddd
