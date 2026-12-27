#include "game/world/world_turn_processor.h"

#include "game/character/character_data.h"
#include "game/combat/combat_status_effect_service.h"
#include "game/magic/astral_service.h"
#include "game/map/world_tile_types.h"
#include "game/world/swamp_gas_result.h"
#include "game/world/turn_counter_state.h"
#include "game/world/world_turn_result.h"

namespace ddd {

WorldTurnProcessor::WorldTurnProcessor() {
    _counter = make<TurnCounterState>();
    astral_regeneration_denominator = AstralService::OUTSIDE_COMBAT_DENOMINATOR;
}

Int WorldTurnProcessor::get_turn_count() {
    return _counter->turns;
}

void WorldTurnProcessor::set_turn_count(Int value) {
    _counter->set_turns(value);
}

const String& WorldTurnProcessor::EFFECT_AGILITY() {
    static const String value = CombatStatusEffectService::EFFECT_AGILITY;
    return value;
}

const String& WorldTurnProcessor::EFFECT_FREEZE_TIME() {
    static const String value = CombatStatusEffectService::EFFECT_FREEZE_TIME;
    return value;
}

const String& WorldTurnProcessor::EFFECT_SHIELD() {
    static const String value = CombatStatusEffectService::EFFECT_SHIELD;
    return value;
}

const String& WorldTurnProcessor::EFFECT_LIGHT_SHIELD() {
    static const String value = CombatStatusEffectService::EFFECT_LIGHT_SHIELD;
    return value;
}

void WorldTurnProcessor::_init(Ref<RandomNumberGenerator> p_rng) {
    rng = p_rng != nullptr ? p_rng : make<RandomNumberGenerator>();
}

// Verarbeitet genau einen Zug fuer den angegebenen Charakter. terrain_id ist
// das Terrain, auf dem der Zug endete (fuer die Sumpfgas-Vergiftungspruefung,
// Analyse 2.1/Z. 6-8). Gibt niemals null zurueck.
//
// `burns_on_lava`: Z. 6 springt vor dem Essen aus Z. 7 nach Z. 284, und nur
// der Feuerring fuehrt dorthin zurueck (Nr. 486).
Ref<WorldTurnResult> WorldTurnProcessor::process_turn(Ref<CharacterData> character, Int terrain_id, bool burns_on_lava) {
    Ref<WorldTurnResult> result = make<WorldTurnResult>();
    if (character == nullptr) {
        return result;
    }
    _tick_effects(character, result);
    if (_is_dead(character)) {
        return result;
    }
    _apply_poison_damage(character, result);
    if (_apply_death_check(character, result, WorldTurnResult::DeathCause::POISON)) {
        return result;
    }
    _apply_astral_regeneration(character, result);
    _apply_hunger_damage(character, result);
    if (_apply_death_check(character, result, WorldTurnResult::DeathCause::STARVATION)) {
        return result;
    }
    if (!burns_on_lava) {
        _consume_food(character, result);
    }
    _apply_swamp_gas_poison_acquisition(character, terrain_id, result);
    set_turn_count(get_turn_count() + 1);
    return result;
}

// Der Wert, den `PEEK(49208)` im Original waehrend des gerade laufenden
// Zuges liefert -- also einschliesslich dieses Zuges, weil `SYS5440` im
// Rundenkopf (Z. 4) vor allen Pruefungen steht.
//
// Belegt wird die Unterscheidung vom Original selbst: `twna` prueft das
// Register an zwei Stellen mit **entgegengesetzter** Phase, und die
// Reihenfolge zu `SYS5440` ist jedes Mal der Grund.
//
//   Z. 4    SYS5440                    <- Rundenkopf erhoeht zuerst
//   Z. 7    IF(PEEK(49208)AND31)=.     <- Nahrung: sieht DIESEN Zug
//   Z. 586  IF(PEEK(49208)AND7)=.      <- Schiffsschritt, nach Z. 582, also
//                                         ebenfalls nach dem Rundenkopf
//   Z. 50   ONJ+1GOSUB51..54:SYS5440   <- Flug: Klang (Z. 588) laeuft LINKS
//                                         von SYS5440, sieht den Zug NICHT
//
// Der Port loest den Zug nach der Bewegung auf, das Original davor; deshalb
// ist `turn_count` waehrend der Auswertung um eins kleiner als das Register.
// Diese Methode gleicht genau das aus.
Int WorldTurnProcessor::current_turn_number() {
    return _counter->current_turn_number();
}

// Haengt diesen Prozessor an den geteilten Zaehler des GameState (Nr. 69).
// Danach zaehlen Weltkarte und Dungeon auf dasselbe Objekt -- so wie im
// Original alle Treiber dieselbe Adresse 49208 lesen. Ohne diesen Aufruf
// behaelt der Prozessor seinen eigenen Zaehler.
void WorldTurnProcessor::use_shared_counter(Ref<TurnCounterState> counter) {
    if (counter != nullptr) {
        _counter = counter;
    }
}

// Erhoeht NUR den Zugzaehler, ohne einen Zug zu verarbeiten (Original
// `SYS5440` = `$1540`, "inc $C038"). Das ist genau das, was der
// Feuerechsenflug tut: Z. 50 ruft `SYS5440` auf, laesst aber den ganzen
// Rundenkopf aus Z. 4-8 (Gift, Hunger, Astral, Nahrung) aus. Der Zaehler
// steuert dort allein den Fluegelschlagklang (Z. 588).
void WorldTurnProcessor::advance_turn_counter() {
    set_turn_count(get_turn_count() + 1);
}

bool WorldTurnProcessor::_is_dead(Ref<CharacterData> character) {
    return character->vitality <= 0;
}

// Dekrementiert alle sieben Countdown-Register-Analoga (Analyse 1.5): die
// vier Zaubereffektbuchstaben plus die Betaeubung. Bei Erreichen von 0 wird
// der jeweilige Eintrag entfernt (aequivalent zum originalen
// "IFJ=1THENPOKE<pos>,32"-Loeschen der Bildschirmanzeige).
void WorldTurnProcessor::_tick_effects(Ref<CharacterData> character, Ref<WorldTurnResult> result) {
    if (character->stun_turns_remaining > 0) {
        character->stun_turns_remaining -= 1;
        if (character->stun_turns_remaining <= 0) {
            character->stun_turns_remaining = 0;
            character->stunned = false;
        }
    }
    // Delegiert an CombatStatusEffectService (Aufgabenstufe 2, siehe
    // docs/combat_magic_analysis.md Abschnitt 8) -- dieselbe Implementierung
    // wird auch einmal pro Spieler-KAMPFZUG von CombatState aufgerufen
    // (zwei unabhaengige Original-Aufrufstellen, Z. 71 vs. Z. 5, eine
    // gemeinsame Implementierung, kein Wertedrift moeglich).
    result->expired_effect_names.append_array(CombatStatusEffectService::advance_buffs(character));
}

// Startet einen Zaubereffekt mit seiner originalen Ausgangsdauer (Analyse
// 1.5). Unbekannte Buchstaben werden ignoriert (kein erfundener Effekt).
// Delegiert an CombatStatusEffectService (Aufgabenstufe 2, siehe
// docs/combat_magic_analysis.md Abschnitt 8) -- einzige Implementierung
// fuer Aussenwelt- UND Kampfzug-Aktivierung.
void WorldTurnProcessor::activate_effect(Ref<CharacterData> character, String effect_name) {
    if (!CombatStatusEffectService::EFFECT_DURATIONS().has(effect_name)) {
        push_warning("WorldTurnProcessor: unbekannter Zaubereffekt '%s' ignoriert."_s % effect_name);
        return;
    }
    CombatStatusEffectService::apply_buff(character, effect_name);
}

void WorldTurnProcessor::apply_stun(Ref<CharacterData> character, Int turns) {
    character->stun_turns_remaining = turns;
    character->stunned = turns > 0;
}

// Giftschaden pro Zug (Analyse 1.3, Z. 259): nur falls Giftfaktor > 0, mit
// 1-zu-3-Chance, Schaden = Zufallswert 1..Giftfaktor.
void WorldTurnProcessor::_apply_poison_damage(Ref<CharacterData> character, Ref<WorldTurnResult> result) {
    if (!poison_tick_enabled) {
        return;
    }
    if (character->poison_level <= 0) {
        return;
    }
    if (rng->randi_range(1, POISON_DAMAGE_CHANCE_DENOMINATOR) != 1) {
        return;
    }
    Int damage = rng->randi_range(1, character->poison_level);
    character->vitality = maxi(character->vitality - damage, 0);
    result->poison_damage_applied = true;
    // Z. 259: `GOSUB592` steht VOR `HP=HP-FNR(PEEK(49245))` auf derselben
    // Zeile -- der Klang faellt also auch dann, wenn der Schaden toedlich ist.
    result->sound_event_ids.append("world_poison_damage"_s);
}

// Astralregeneration pro Zug (Analyse 1.6, Z. 268-270): 1-zu-3-Chance, nur
// falls aktueller Astralwert < Maximum. Delegiert an AstralService
// (Aufgabenstufe 2, siehe docs/combat_magic_analysis.md Abschnitt 3) --
// einzige Implementierung dieser Regel.
void WorldTurnProcessor::_apply_astral_regeneration(Ref<CharacterData> character, Ref<WorldTurnResult> result) {
    result->astral_regenerated = AstralService::regenerate_outside_combat(character, rng, astral_regeneration_denominator);
}

// Hungerschaden pro Zug (Analyse 1.2, Z. 262-263): nur falls Nahrungsvorrat
// == 0, mit 1-zu-3-Chance, -1 Trefferpunkt.
//
// `hunger_damage_points` ist nur in der **Schatzhoehle** 0 (`twnm` Z. 3282
// druckt die Meldung ohne `HP=HP-1`, siehe Felddokumentation oben; hier
// stand bis 2026-08-20 faelschlich "Drachenhoehle") -- die MELDUNG erscheint
// auch dort, deshalb wird `hunger_damage_applied` unabhaengig von der
// Punktzahl gesetzt.
//
// `hunger_chance_denominator` ist auf der Weltkarte 3 (Z. 262) und in beiden
// 3D-Dungeons 1 (Z. 102 springt ohne Wurf auf Z. 3280) -- siehe Nr. 105.
void WorldTurnProcessor::_apply_hunger_damage(Ref<CharacterData> character, Ref<WorldTurnResult> result) {
    if (character->food > 0) {
        return;
    }
    if (hunger_chance_denominator > 1 && rng->randi_range(1, hunger_chance_denominator) != 1) {
        return;
    }
    character->vitality = maxi(character->vitality - hunger_damage_points, 0);
    result->hunger_damage_applied = true;
    // Z. 263, gleiche Bauform wie Z. 259: `GOSUB592` vor `HP=HP-1`.
    result->sound_event_ids.append("world_starvation_damage"_s);
}

// Nahrungsverbrauch (Analyse 1.2, Z. 7/581): -1 alle 32 Zuege, nur solange
// Vorrat > 0.
//
// GEAENDERT 2026-08-15 (Nr. 68): geprueft wird current_turn_number(), nicht
// `turn_count`. Vorher fiel der Verbrauch auf die Zuege 1, 33, 65 -- im
// Original auf 32, 64, 96, weil `SYS5440` in Z. 4 vor der Pruefung in Z. 7
// steht. Der Abstand war immer richtig, die Phase nicht: ein neuer Charakter
// verlor seine erste Ration schon beim ersten Schritt.
void WorldTurnProcessor::_consume_food(Ref<CharacterData> character, Ref<WorldTurnResult> result) {
    if (character->food <= 0) {
        return;
    }
    if (imod(current_turn_number(), FOOD_CONSUMPTION_INTERVAL) != 0) {
        return;
    }
    character->food -= 1;
    result->food_consumed = true;
}

// Sumpfgas-Vergiftungserwerb auf der Weltkarte (Z. 8 -> 264-267). Die Regel
// selbst steht in SwampGasService -- dieselbe Umsetzung benutzt der Kampf
// (Z. 71 -> 271-274), der sich im Original nur im Markerfeld unterscheidet
// (siehe docs/combat_swamp_gas_analysis.md Abschnitt 3).
//
// GEAENDERT 2026-08-10: die Geschicklichkeitsprobe aus Z. 265
// ("IFGE=>FNR(20)THENRETURN") fehlte hier. Der frueher hier stehende
// Kommentar hielt `GE` fuer eine Gasmaske ohne Entsprechung im Port; `GE`
// ist aber `PEEK(49225)`, also `CharacterData.dexterity`.
void WorldTurnProcessor::_apply_swamp_gas_poison_acquisition(Ref<CharacterData> character, Int terrain_id, Ref<WorldTurnResult> result) {
    if (terrain_id != WorldTileTypes::Id::TERRAIN_SWAMP) {
        return;
    }
    Ref<SwampGasResult> gas = SwampGasService::roll(character, rng);
    // "SUMPFGAS!" wird im Original bereits an dieser Stelle gedruckt, VOR
    // der Geschicklichkeitsprobe -- siehe
    // WorldTurnResult.swamp_gas_triggered-Klassendoku.
    result->swamp_gas_triggered = gas->gas_triggered;
    result->swamp_gas_poisoned = gas->poisoned;
    if (!gas->poisoned) {
        return;
    }
    // Der Klang haengt NICHT an "SUMPFGAS!" (Z. 265, stumm), sondern an
    // "VERGIFTET!" in Z. 266 -- und der ist ein anderer als bei Gift- und
    // Hungerschaden: `GOSUB591` (Dreieck mit Ringmodulation) statt `GOSUB592`
    // (tiefes Rauschen). Zwei Meldungen, die im Original immer zusammen
    // erscheinen, sind eben nicht dieselbe Klangstelle.
    result->sound_event_ids.append("world_poisoned"_s);
}

// Prueft nach Schadensanwendung auf Tod und setzt das Ergebnis entsprechend
// (Analyse 1.7). Gibt true zurueck, wenn der Charakter gestorben ist.
bool WorldTurnProcessor::_apply_death_check(Ref<CharacterData> character, Ref<WorldTurnResult> result, Int cause) {
    if (character->vitality > 0) {
        return false;
    }
    result->is_dead = true;
    result->death_cause = cause;
    return true;
}

static const ClassBinder<WorldTurnProcessor> binder_WorldTurnProcessor(
    "WorldTurnProcessor", "res://scripts/world/world_turn_processor.gd", [](ClassInfo& c) {
        c.field("rng", &WorldTurnProcessor::rng);
        c.property(
            "turn_count", [](Object* o) { return Variant(static_cast<WorldTurnProcessor*>(o)->get_turn_count()); },
            [](Object* o, const Variant& v) { static_cast<WorldTurnProcessor*>(o)->set_turn_count(v.to<Int>()); });
    });

}  // namespace ddd
