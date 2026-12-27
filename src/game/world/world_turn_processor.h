// Uebersetzt aus scripts/world/world_turn_processor.gd
#pragma once

#include "engine/engine.h"
#include "game/world/swamp_gas_service.h"

namespace ddd {

class CharacterData;
class TurnCounterState;
class WorldTurnResult;

// Verarbeitet einen abgeschlossenen Aussenwelt-Zug gemaess der in
// docs/turn_and_encounter_system_analysis.md Abschnitt 1 belegten
// Original-Reihenfolge (Zaubereffekte -> Gift -> Astralregeneration ->
// Hunger -> Nahrungsverbrauch -> Terrainereignis). Reine Logikklasse: kein
// Node, kein UI, kein Signal -- der Aufrufer (GameState) entscheidet, wie
// das WorldTurnResult angezeigt wird.
//
// Injectable RNG fuer deterministische Tests (siehe WorldEncounterRoller
// fuer dasselbe Muster).
class WorldTurnProcessor : public RefCounted {
    DDD_CLASS(WorldTurnProcessor, RefCounted)
public:
    static constexpr Int FOOD_CONSUMPTION_INTERVAL = 32;
    static constexpr Int HUNGER_CHANCE_DENOMINATOR = 3;
    static constexpr Int POISON_DAMAGE_CHANCE_DENOMINATOR = 3;
    // Aliase auf SwampGasService, seit die Sumpfgasregel dort steht (siehe
    // _apply_swamp_gas_poison_acquisition()) -- gleiche Bauform wie die
    // EFFECT_*-Aliase unten: bestehende Aufrufer/Tests behalten den Namen, aber
    // es gibt nur noch einen Wert.
    static constexpr Int POISON_FACTOR_MAX = SwampGasService::POISON_FACTOR_MAX;
    static constexpr Int SWAMP_GAS_CHANCE_DENOMINATOR = SwampGasService::GAS_CHANCE_DENOMINATOR;
    // Effektbuchstaben und Ausgangsdauer gemaess FLAGS.md (Adressen 49282-49285)
    // und docs/ingame_screen_layout_analysis.md Abschnitt 10.2 (Buchstaben-
    // Zuordnung). "B" (Betaeubung, Adresse 49279) wird separat ueber
    // CharacterData.stun_turns_remaining gefuehrt, da es kein Anzeigebuchstabe
    // im Sinne von active_effects ist, sondern der Statuszeilen-Zustand selbst.
    //
    // Aufgabenstufe 2 (siehe docs/combat_magic_analysis.md Abschnitt 8): die
    // Zauber, die diese Effekte tatsaechlich AUSLOESEN (SCHUTZSCHILD/
    // LICHTSCHILD/GEWANDTHEIT/ZEIT GEFRIER.), leben jetzt in
    // CombatStatusEffectService -- diese Konstanten bleiben hier als
    // öffentliche, bereits von bestehenden Tests genutzte API erhalten, sind
    // aber nur noch Aliase auf die dortige, einzige kanonische Quelle (kein
    // Wertedrift moeglich).
    static const String& EFFECT_AGILITY();
    static const String& EFFECT_FREEZE_TIME();
    static const String& EFFECT_SHIELD();
    static const String& EFFECT_LIGHT_SHIELD();

    Ref<RandomNumberGenerator> rng;
    // 24-Bit-Zugzaehler-Analogon (Original: Adressen 49208-49210, Analyse 1.7).
    // Wird bei jedem process_turn()-Aufruf um 1 erhoeht, unabhaengig davon, ob
    // der Zug ein Terrainereignis ausgeloest hat.
    //
    // **Bedeutung: ABGESCHLOSSENE Zuege.** Das Originalregister 49208 zaehlt
    // anders -- `SYS5440` steht im Rundenkopf (Z. 4) VOR jeder Pruefung, es
    // enthaelt waehrend eines Zuges also bereits DIESEN Zug mit. Wer den
    // Registerwert braucht, ruft current_turn_number(); wer den Wert VOR dem
    // Rundenkopf braucht (nur der Feuerechsenflug), liest turn_count direkt.
    //
    // Der Wert liegt seit Nr. 69 in einem eigenen, TEILBAREN Objekt
    // (TurnCounterState). Ohne use_shared_counter() gehoert es dieser Instanz
    // allein -- so verhalten sich Testaufbauten und jede Nutzung ohne GameState
    // unveraendert. Der laufende Spielstand teilt dagegen EIN Objekt zwischen
    // Weltkarte und Dungeon, weil das Original nur eine Adresse hat.
    Int turn_count = 0;
    Ref<TurnCounterState> _counter;
    // Drei Stellen, an denen die beiden 3D-Dungeontreiber (`ddd.twnm.prg`/
    // `ddd.twnp.prg` Z. 100-104) von der Weltkarte (`ddd.twna.prg` Z. 4-8)
    // abweichen -- Voreinstellung ist immer die Weltkarte, gesetzt werden sie
    // ausschliesslich von DungeonTurnProcessor (siehe dortige Klassendoku mit den
    // Belegzeilen). Felder statt Konstanten, weil derselbe Prozessor mit
    // derselben Formel beide Faelle bedient: die Regeln sind nicht andere, nur
    // einzelne Zahlen und eine zusaetzliche Bedingung.
    //
    // 1) `poison_tick_enabled` -- Z. 100 wuerfelt das Gift nur, wenn die letzte
    //    Taste `U$="@"` (vorwaerts) war; die Weltkarte (Z. 4) kennt diese
    //    Bedingung nicht.
    // 2) `hunger_damage_points` -- Z. 3282 zieht in `twnp` einen Trefferpunkt ab,
    //    in `twnm` NICHT (dort steht nur die Meldung). Die Weltkarte zieht ab.
    // 3) `astral_regeneration_denominator` -- Z. 3300 wuerfelt `FNR(2)`, die
    //    Weltkarte (Z. 268) `FNR(3)`.
    // 4) `hunger_chance_denominator` -- **nachgetragen 2026-08-20 (Nr. 105)**.
    //    Der Kopf dieser Liste sagte "drei Stellen"; es sind vier. Die Weltkarte
    //    ruft mit Z. 5 `GOSUB262`, und Z. 262 wuerfelt zuerst
    //    (`IFFNR(3)>1THENRETURN`), bevor Z. 263 die Meldung druckt. Die beiden
    //    Dungeontreiber springen mit Z. 102 direkt auf Z. 3280/3282 -- **ohne
    //    Wurf**. Im Dungeon hungert der Charakter also in JEDEM Zug, auf der
    //    Weltkarte in jedem dritten.
    bool poison_tick_enabled = true;
    Int hunger_damage_points = 1;
    Int astral_regeneration_denominator = 0;
    Int hunger_chance_denominator = HUNGER_CHANCE_DENOMINATOR;

    WorldTurnProcessor();
    Int get_turn_count();
    void set_turn_count(Int value);
    void _init(Ref<RandomNumberGenerator> p_rng = nullptr);
    virtual Ref<WorldTurnResult> process_turn(Ref<CharacterData> character, Int terrain_id, bool burns_on_lava = false);
    Int current_turn_number();
    void use_shared_counter(Ref<TurnCounterState> counter);
    void advance_turn_counter();
    bool _is_dead(Ref<CharacterData> character);
    void _tick_effects(Ref<CharacterData> character, Ref<WorldTurnResult> result);
    void activate_effect(Ref<CharacterData> character, String effect_name);
    void apply_stun(Ref<CharacterData> character, Int turns);
    void _apply_poison_damage(Ref<CharacterData> character, Ref<WorldTurnResult> result);
    void _apply_astral_regeneration(Ref<CharacterData> character, Ref<WorldTurnResult> result);
    void _apply_hunger_damage(Ref<CharacterData> character, Ref<WorldTurnResult> result);
    void _consume_food(Ref<CharacterData> character, Ref<WorldTurnResult> result);
    void _apply_swamp_gas_poison_acquisition(Ref<CharacterData> character, Int terrain_id, Ref<WorldTurnResult> result);
    bool _apply_death_check(Ref<CharacterData> character, Ref<WorldTurnResult> result, Int cause);
};

}  // namespace ddd
