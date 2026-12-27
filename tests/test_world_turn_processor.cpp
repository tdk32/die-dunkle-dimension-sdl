// Uebersetzt aus tests/test_world_turn_processor.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_turn_processor.h"
#include "game/world/world_turn_result.h"

namespace ddd {

// Prueft WorldTurnProcessor gegen die in
// docs/turn_and_encounter_system_analysis.md Abschnitt 1 belegten Regeln
// (Nahrung/Hunger, Gift, Astralregeneration, Betaeubung, Zaubereffekte, Tod).
class TestWorldTurnProcessor : public McpTestSuite {
    DDD_CLASS(TestWorldTurnProcessor, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character();
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    void test_no_poison_damage_when_poison_level_is_zero();
    void test_poison_damage_applies_with_active_poison_level();
    void test_hunger_damage_only_when_food_is_zero();
    void test_food_is_consumed_every_32_turns_only_while_positive();
    void test_food_never_goes_negative();
    void test_astral_regeneration_respects_maximum();
    void test_astral_regeneration_increments_towards_maximum();
    void test_stun_counts_down_and_clears();
    void test_spell_effect_activation_and_expiry();
    void test_unknown_effect_letter_is_ignored();
    void test_swamp_gas_can_poison_player_on_swamp_terrain();
    void test_swamp_gas_poison_never_exceeds_cap();
    void test_no_swamp_poison_acquisition_outside_swamp();
    void test_death_by_poison_sets_cause();
    void test_death_by_starvation_sets_cause();
    void test_no_processing_after_death();
    void test_deterministic_with_same_seed();
    void test_turn_order_effects_before_poison_before_hunger();
    void test_current_turn_number_is_one_ahead_of_completed_turns();
    void test_food_is_not_consumed_on_the_first_turn();
    void test_food_is_first_consumed_on_the_thirty_second_turn();
};

String TestWorldTurnProcessor::suite_name() {
    return "world_turn_processor"_s;
}

Ref<CharacterData> TestWorldTurnProcessor::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->vitality = 50;
    character->vitality_max = 99;
    character->astral_energy = 0;
    character->astral_energy_max = 20;
    character->food = 10;
    character->poison_level = 0;
    return character;
}

Ref<RandomNumberGenerator> TestWorldTurnProcessor::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

void TestWorldTurnProcessor::test_no_poison_damage_when_poison_level_is_zero() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(_rng(0));
    Ref<CharacterData> character = _character();
    Int starting_hp = character->vitality;
    for (Int i = 0; i < 20; ++i) {
        processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
    }
    // Ohne Giftfaktor darf niemals Giftschaden entstehen, egal wie oft
    // gewuerfelt wird (Analyse 1.3).
    assert_true(character->vitality >= starting_hp - 0, "kein Giftschaden ohne Giftfaktor erwartet"_s);
    for (Int i = 0; i < 20; ++i) {
        Ref<WorldTurnResult> result = processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
        assert_false(result->poison_damage_applied);
    }
}

void TestWorldTurnProcessor::test_poison_damage_applies_with_active_poison_level() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(_rng(2));
    Ref<CharacterData> character = _character();
    character->poison_level = 5;
    bool found_damage = false;
    for (Int i = 0; i < 100; ++i) {
        Ref<WorldTurnResult> result = processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
        if (result->poison_damage_applied) {
            found_damage = true;
            break;
        }
    }
    assert_true(found_damage, "bei aktivem Giftfaktor muss innerhalb von 100 Zuegen Giftschaden auftreten"_s);
}

void TestWorldTurnProcessor::test_hunger_damage_only_when_food_is_zero() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(_rng(1));
    Ref<CharacterData> character = _character();
    character->food = 5;
    for (Int i = 0; i < 50; ++i) {
        Ref<WorldTurnResult> result = processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
        assert_false(result->hunger_damage_applied, "kein Hungerschaden solange Nahrungsvorrat > 0"_s);
    }
    character->food = 0;
    bool found_hunger = false;
    for (Int i = 0; i < 100; ++i) {
        Ref<WorldTurnResult> result = processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
        if (result->hunger_damage_applied) {
            found_hunger = true;
            break;
        }
    }
    assert_true(found_hunger, "bei Nahrungsvorrat 0 muss innerhalb von 100 Zuegen Hungerschaden auftreten"_s);
}

void TestWorldTurnProcessor::test_food_is_consumed_every_32_turns_only_while_positive() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(_rng(0));
    Ref<CharacterData> character = _character();
    character->food = 3;
    Int consumptions = 0;
    for (Int i = 0; i < 32; ++i) {
        Ref<WorldTurnResult> result = processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
        if (result->food_consumed) {
            consumptions += 1;
        }
    }
    assert_eq(consumptions, 1, "Nahrung darf nur alle 32 Zuege verbraucht werden"_s);
    assert_eq(character->food, 2);
}

void TestWorldTurnProcessor::test_food_never_goes_negative() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(_rng(0));
    Ref<CharacterData> character = _character();
    character->food = 1;
    for (Int i = 0; i < 200; ++i) {
        processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
    }
    assert_eq(character->food, 0);
}

void TestWorldTurnProcessor::test_astral_regeneration_respects_maximum() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(_rng(3));
    Ref<CharacterData> character = _character();
    character->astral_energy = character->astral_energy_max;
    for (Int i = 0; i < 100; ++i) {
        Ref<WorldTurnResult> result = processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
        assert_false(result->astral_regenerated, "keine Regeneration ueber das Maximum hinaus"_s);
        assert_true(character->astral_energy <= character->astral_energy_max);
    }
}

void TestWorldTurnProcessor::test_astral_regeneration_increments_towards_maximum() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(_rng(4));
    Ref<CharacterData> character = _character();
    character->astral_energy = 0;
    character->astral_energy_max = 5;
    for (Int i = 0; i < 200; ++i) {
        processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
        if (character->astral_energy >= character->astral_energy_max) {
            break;
        }
    }
    assert_eq(character->astral_energy, character->astral_energy_max);
}

void TestWorldTurnProcessor::test_stun_counts_down_and_clears() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(_rng(0));
    Ref<CharacterData> character = _character();
    processor->apply_stun(character, 3);
    assert_true(character->stunned);
    assert_eq(character->stun_turns_remaining, 3);
    processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
    assert_eq(character->stun_turns_remaining, 2);
    assert_true(character->stunned);
    processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
    processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
    assert_eq(character->stun_turns_remaining, 0);
    assert_false(character->stunned);
}

void TestWorldTurnProcessor::test_spell_effect_activation_and_expiry() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(_rng(0));
    Ref<CharacterData> character = _character();
    processor->activate_effect(character, WorldTurnProcessor::EFFECT_SHIELD());
    assert_true(character->active_effects.has("S"_s));
    assert_eq(character->active_effect_turns["S"_s], 13);
    Ref<WorldTurnResult> last_result;
    for (Int i = 0; i < 13; ++i) {
        last_result = processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
    }
    assert_false(character->active_effects.has("S"_s), "Schutzschild muss nach 13 Zuegen abgelaufen sein"_s);
    assert_true(last_result->expired_effect_names.has("S"_s));
}

void TestWorldTurnProcessor::test_unknown_effect_letter_is_ignored() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(_rng(0));
    Ref<CharacterData> character = _character();
    processor->activate_effect(character, "X"_s);
    assert_false(character->active_effects.has("X"_s), "unbekannter Effektbuchstabe darf nicht aktiviert werden"_s);
}

void TestWorldTurnProcessor::test_swamp_gas_can_poison_player_on_swamp_terrain() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(_rng(5));
    Ref<CharacterData> character = _character();
    bool poisoned = false;
    for (Int i = 0; i < 100; ++i) {
        processor->process_turn(character, WorldTileTypes::Id::TERRAIN_SWAMP);
        if (character->poison_level > 0) {
            poisoned = true;
            break;
        }
    }
    assert_true(poisoned, "Sumpfterrain muss innerhalb von 100 Zuegen zu Vergiftung fuehren koennen"_s);
}

void TestWorldTurnProcessor::test_swamp_gas_poison_never_exceeds_cap() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(_rng(6));
    Ref<CharacterData> character = _character();
    for (Int i = 0; i < 500; ++i) {
        processor->process_turn(character, WorldTileTypes::Id::TERRAIN_SWAMP);
    }
    assert_true(character->poison_level <= 9, "Giftfaktor darf 9 nicht ueberschreiten (Analyse 1.3)"_s);
}

void TestWorldTurnProcessor::test_no_swamp_poison_acquisition_outside_swamp() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(_rng(5));
    Ref<CharacterData> character = _character();
    for (Int i = 0; i < 100; ++i) {
        processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
    }
    assert_eq(character->poison_level, 0, "Giftvergiftung darf nur auf Sumpfterrain erworben werden"_s);
}

void TestWorldTurnProcessor::test_death_by_poison_sets_cause() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(_rng(2));
    Ref<CharacterData> character = _character();
    character->vitality = 1;
    character->poison_level = 9;
    Ref<WorldTurnResult> last_result;
    for (Int i = 0; i < 200; ++i) {
        last_result = processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
        if (last_result->is_dead) {
            break;
        }
    }
    assert_true(last_result->is_dead);
    assert_eq(last_result->death_cause, WorldTurnResult::DeathCause::POISON);
    assert_eq(character->vitality, 0);
}

void TestWorldTurnProcessor::test_death_by_starvation_sets_cause() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(_rng(1));
    Ref<CharacterData> character = _character();
    character->vitality = 1;
    character->food = 0;
    Ref<WorldTurnResult> last_result;
    for (Int i = 0; i < 200; ++i) {
        last_result = processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
        if (last_result->is_dead) {
            break;
        }
    }
    assert_true(last_result->is_dead);
    assert_eq(last_result->death_cause, WorldTurnResult::DeathCause::STARVATION);
}

void TestWorldTurnProcessor::test_no_processing_after_death() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(_rng(2));
    Ref<CharacterData> character = _character();
    character->vitality = 0;
    Ref<WorldTurnResult> result = processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
    assert_false(result->poison_damage_applied);
    assert_false(result->hunger_damage_applied);
    assert_false(result->astral_regenerated);
}

void TestWorldTurnProcessor::test_deterministic_with_same_seed() {
    Ref<WorldTurnProcessor> processor_a = make<WorldTurnProcessor>(_rng(42));
    Ref<WorldTurnProcessor> processor_b = make<WorldTurnProcessor>(_rng(42));
    Ref<CharacterData> character_a = _character();
    character_a->poison_level = 4;
    Ref<CharacterData> character_b = _character();
    character_b->poison_level = 4;
    for (Int i = 0; i < 30; ++i) {
        processor_a->process_turn(character_a, WorldTileTypes::Id::TERRAIN_SWAMP);
        processor_b->process_turn(character_b, WorldTileTypes::Id::TERRAIN_SWAMP);
    }
    assert_eq(character_a->vitality, character_b->vitality);
    assert_eq(character_a->poison_level, character_b->poison_level);
    assert_eq(character_a->food, character_b->food);
}

void TestWorldTurnProcessor::test_turn_order_effects_before_poison_before_hunger() {
    // Reihenfolge (Analyse 1.1): Zaubereffekte -> Gift -> Astralregeneration
    // -> Hunger -> Nahrungsverbrauch -> Terrainereignis. Dieser Test prueft
    // nur, dass ein ablaufender Effekt im selben Zug erkannt wird, in dem
    // auch Gift-/Hungerschaden auftreten kann (keine Reihenfolge-Blockade).
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(_rng(7));
    Ref<CharacterData> character = _character();
    character->poison_level = 3;
    character->food = 0;
    processor->activate_effect(character, WorldTurnProcessor::EFFECT_AGILITY());
    character->active_effect_turns.set(WorldTurnProcessor::EFFECT_AGILITY(), 1);
    Ref<WorldTurnResult> result = processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
    assert_true(result->expired_effect_names.has("G"_s));
    assert_false(character->active_effects.has("G"_s));
}

// --- Zugzaehlerphase (Nr. 68) ---
//
// `SYS5440` steht im Rundenkopf (twna Z. 4) VOR jeder Pruefung; `PEEK(49208)`
// enthaelt waehrend eines Zuges also bereits diesen Zug. Der Port loest den
// Zug erst nach der Bewegung auf, deshalb ist `turn_count` an dieser Stelle
// um eins kleiner -- current_turn_number() gleicht das aus.

void TestWorldTurnProcessor::test_current_turn_number_is_one_ahead_of_completed_turns() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(_rng(0));
    Ref<CharacterData> character = _character();
    assert_eq(processor->current_turn_number(), 1, "vor dem ersten Zug steht 49208 im Original nach SYS5440 auf 1"_s);
    processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
    assert_eq(processor->get_turn_count(), 1, "ein Zug ist abgeschlossen"_s);
    assert_eq(processor->current_turn_number(), 2, "der naechste Zug traegt die 2"_s);
}

// twna Z. 7 `IF(PEEK(49208)AND31)=.`: der Zaehler steht beim ersten Zug auf 1,
// der Verbrauch faellt also auf Zug 32, nicht auf Zug 1. Vor Nr. 68 verlor ein
// neuer Charakter seine erste Ration schon beim ersten Schritt.
void TestWorldTurnProcessor::test_food_is_not_consumed_on_the_first_turn() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(_rng(0));
    Ref<CharacterData> character = _character();
    character->food = 10;
    Ref<WorldTurnResult> result = processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
    assert_false(result->food_consumed, "der erste Zug darf keine Ration kosten"_s);
    assert_eq(character->food, 10);
}

void TestWorldTurnProcessor::test_food_is_first_consumed_on_the_thirty_second_turn() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>(_rng(0));
    Ref<CharacterData> character = _character();
    character->food = 10;
    TypedArray<Int> consuming_turns;
    for (Int i = 0; i < 64; ++i) {
        Ref<WorldTurnResult> result = processor->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
        if (result->food_consumed) {
            consuming_turns.append(i + 1);
        }
    }
    assert_eq(consuming_turns, array_of<Int>({32, 64}), "Verbrauch auf den Zuegen 32 und 64 (49208 AND 31 == 0), nicht auf 1 und 33"_s);
    assert_eq(character->food, 8);
}

static const ClassBinder<TestWorldTurnProcessor> binder_TestWorldTurnProcessor(
    "TestWorldTurnProcessor", "res://tests/test_world_turn_processor.gd", [](ClassInfo& c) {
        c.test("test_no_poison_damage_when_poison_level_is_zero", &TestWorldTurnProcessor::test_no_poison_damage_when_poison_level_is_zero);
        c.test(
            "test_poison_damage_applies_with_active_poison_level",
            &TestWorldTurnProcessor::test_poison_damage_applies_with_active_poison_level);
        c.test("test_hunger_damage_only_when_food_is_zero", &TestWorldTurnProcessor::test_hunger_damage_only_when_food_is_zero);
        c.test(
            "test_food_is_consumed_every_32_turns_only_while_positive",
            &TestWorldTurnProcessor::test_food_is_consumed_every_32_turns_only_while_positive);
        c.test("test_food_never_goes_negative", &TestWorldTurnProcessor::test_food_never_goes_negative);
        c.test("test_astral_regeneration_respects_maximum", &TestWorldTurnProcessor::test_astral_regeneration_respects_maximum);
        c.test(
            "test_astral_regeneration_increments_towards_maximum",
            &TestWorldTurnProcessor::test_astral_regeneration_increments_towards_maximum);
        c.test("test_stun_counts_down_and_clears", &TestWorldTurnProcessor::test_stun_counts_down_and_clears);
        c.test("test_spell_effect_activation_and_expiry", &TestWorldTurnProcessor::test_spell_effect_activation_and_expiry);
        c.test("test_unknown_effect_letter_is_ignored", &TestWorldTurnProcessor::test_unknown_effect_letter_is_ignored);
        c.test(
            "test_swamp_gas_can_poison_player_on_swamp_terrain",
            &TestWorldTurnProcessor::test_swamp_gas_can_poison_player_on_swamp_terrain);
        c.test("test_swamp_gas_poison_never_exceeds_cap", &TestWorldTurnProcessor::test_swamp_gas_poison_never_exceeds_cap);
        c.test("test_no_swamp_poison_acquisition_outside_swamp", &TestWorldTurnProcessor::test_no_swamp_poison_acquisition_outside_swamp);
        c.test("test_death_by_poison_sets_cause", &TestWorldTurnProcessor::test_death_by_poison_sets_cause);
        c.test("test_death_by_starvation_sets_cause", &TestWorldTurnProcessor::test_death_by_starvation_sets_cause);
        c.test("test_no_processing_after_death", &TestWorldTurnProcessor::test_no_processing_after_death);
        c.test("test_deterministic_with_same_seed", &TestWorldTurnProcessor::test_deterministic_with_same_seed);
        c.test(
            "test_turn_order_effects_before_poison_before_hunger",
            &TestWorldTurnProcessor::test_turn_order_effects_before_poison_before_hunger);
        c.test(
            "test_current_turn_number_is_one_ahead_of_completed_turns",
            &TestWorldTurnProcessor::test_current_turn_number_is_one_ahead_of_completed_turns);
        c.test("test_food_is_not_consumed_on_the_first_turn", &TestWorldTurnProcessor::test_food_is_not_consumed_on_the_first_turn);
        c.test(
            "test_food_is_first_consumed_on_the_thirty_second_turn",
            &TestWorldTurnProcessor::test_food_is_first_consumed_on_the_thirty_second_turn);
    });

}  // namespace ddd
