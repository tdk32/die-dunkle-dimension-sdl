// Uebersetzt aus tests/test_combat_swamp_gas.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_field_controller.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_state.h"
#include "game/combat/combat_status_effect_service.h"
#include "game/combat/combat_tileset_builder.h"
#include "game/map/world_tile_types.h"
#include "game/world/swamp_gas_result.h"
#include "game/world/swamp_gas_service.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Sumpfgas im Kampf (ddd.twna.prg Z. 71 -> 271-274, siehe
// docs/combat_swamp_gas_analysis.md). Prueft die gemeinsame Regel
// (SwampGasService) und den Kampf-Aufrufer (CombatState.begin_player_turn()).
//
// Die Weltkarten-Aufrufstelle derselben Regel steht in
// test_world_turn_processor.gd -- hier absichtlich nicht doppelt geprueft.
class TestCombatSwampGas : public McpTestSuite {
    DDD_CLASS(TestCombatSwampGas, McpTestSuite)
public:
    String suite_name() override;
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    Ref<CharacterData> _character(Int dexterity_value = 0);
    Ref<WorldEncounterData> _swamp_encounter();
    Ref<CombatState> _swamp_combat(Ref<CharacterData> character, Int seed_value = 1);
    void _set_player_tile(Ref<CombatState> combat, Int tile_id);
    void test_gas_roll_is_one_in_three();
    void test_message_appears_even_when_the_dexterity_check_holds();
    void test_poison_factor_rises_by_one_and_stops_at_nine();
    void test_roll_without_character_or_rng_is_harmless();
    void test_no_roll_when_the_tile_under_the_player_is_not_swamp();
    void test_roll_happens_on_a_swamp_tile();
    void test_roll_also_happens_while_stunned();
    void test_no_roll_outside_player_turn_or_after_the_combat_ended();
    void test_light_green_hit_marker_variant_exists();
};

String TestCombatSwampGas::suite_name() {
    return "combat_swamp_gas"_s;
}

Ref<RandomNumberGenerator> TestCombatSwampGas::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<CharacterData> TestCombatSwampGas::_character(Int dexterity_value) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "PROBE"_s;
    character->level = 1;
    character->vitality = 99;
    character->vitality_max = 99;
    character->dexterity = dexterity_value;
    return character;
}

Ref<WorldEncounterData> TestCombatSwampGas::_swamp_encounter() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("swamp_test"_s);
    encounter->enemy_name = "Moorleichen"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_SWAMP;
    encounter->world_position = Vector2i(62, 93);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

// Kampf mit garantierter Sumpfkachel unter dem Spieler: das Kampffeld
// besteht nur zu rund 88 Prozent aus Sumpf (CombatMapLoader._SWAMP_STEPS),
// deshalb wird die Kachel hier gesetzt statt gehofft.
Ref<CombatState> TestCombatSwampGas::_swamp_combat(Ref<CharacterData> character, Int seed_value) {
    Ref<CombatState> combat = make<CombatState>();
    combat->character = character;
    [&] {
        const Ref<WorldEncounterData> part1 = _swamp_encounter();
        const Ref<RandomNumberGenerator> part2 = _rng(seed_value);
        return combat->initialize_from_encounter(part1, part2);
    }();
    assert_true(combat->is_ready(), "Kampf muss erfolgreich initialisiert sein"_s);
    _set_player_tile(combat, WorldTileTypes::Id::TERRAIN_SWAMP);
    return combat;
}

void TestCombatSwampGas::_set_player_tile(Ref<CombatState> combat, Int tile_id) {
    Vector2i position = combat->player_actor->position;
    combat->map_data->tiles[position.y].set(position.x, tile_id);
}

// --- Die Regel selbst (SwampGasService) ---

void TestCombatSwampGas::test_gas_roll_is_one_in_three() {
    Ref<CharacterData> character = _character();
    Ref<RandomNumberGenerator> rng = _rng(7);
    Int triggered = 0;
    for (Int i = 0; i < 3000; ++i) {
        character->poison_level = 0;
        if (SwampGasService::roll(character, rng)->gas_triggered) {
            triggered += 1;
        }
    }
    // Z. 271 "IFFNR(3)>1THENRETURN" -- Erwartungswert 1000 von 3000.
    assert_true(triggered > 850 && triggered < 1150, "1-zu-3-Wurf erwartet, gezaehlt: %d"_s % triggered);
}

void TestCombatSwampGas::test_message_appears_even_when_the_dexterity_check_holds() {
    Ref<CharacterData> character = _character(20);
    Ref<RandomNumberGenerator> rng = _rng(11);
    bool seen = false;
    for (Int i = 0; i < 200; ++i) {
        Ref<SwampGasResult> result = SwampGasService::roll(character, rng);
        if (result->gas_triggered) {
            seen = true;
            // Z. 272 druckt LINKS vom IF -- die Meldung kommt vor der Probe.
            assert_true(result->resisted, "GE=20 besteht jeden FNR(20)-Wurf"_s);
            assert_false(result->poisoned);
        }
    }
    assert_true(seen, "der Lauf muss Sumpfgas getroffen haben"_s);
    assert_eq(character->poison_level, 0);
}

void TestCombatSwampGas::test_poison_factor_rises_by_one_and_stops_at_nine() {
    Ref<CharacterData> character = _character();
    Ref<RandomNumberGenerator> rng = _rng(3);
    for (Int i = 0; i < 500; ++i) {
        SwampGasService::roll(character, rng);
    }
    assert_eq(character->poison_level, 9, "Z. 273: +1 je Treffer, gedeckelt bei 9"_s);
}

void TestCombatSwampGas::test_roll_without_character_or_rng_is_harmless() {
    assert_false(SwampGasService::roll(nullptr, _rng(1))->gas_triggered);
    assert_false(SwampGasService::roll(_character(), nullptr)->gas_triggered);
}

// --- Der Kampf-Aufrufer (CombatState.begin_player_turn()) ---

void TestCombatSwampGas::test_no_roll_when_the_tile_under_the_player_is_not_swamp() {
    Ref<CharacterData> character = _character();
    Ref<CombatState> combat = _swamp_combat(character);
    _set_player_tile(combat, WorldTileTypes::Id::TERRAIN_GRASSLAND);
    for (Int i = 0; i < 200; ++i) {
        assert_false(combat->begin_player_turn()->gas_triggered, "Z. 71 prueft Q, nicht das Begegnungsterrain"_s);
    }
    assert_eq(character->poison_level, 0);
}

void TestCombatSwampGas::test_roll_happens_on_a_swamp_tile() {
    Ref<CharacterData> character = _character();
    Ref<CombatState> combat = _swamp_combat(character);
    bool triggered = false;
    for (Int i = 0; i < 200; ++i) {
        if (combat->begin_player_turn()->gas_triggered) {
            triggered = true;
            break;
        }
    }
    assert_true(triggered, "auf Sumpf muss der Wurf innerhalb von 200 Zuegen anschlagen"_s);
}

// Z. 71 liegt VOR der Betaeubungspruefung in Z. 72 -- ein betaeubter Spieler
// wird trotzdem vergiftet.
void TestCombatSwampGas::test_roll_also_happens_while_stunned() {
    Ref<CharacterData> character = _character();
    Ref<CombatState> combat = _swamp_combat(character);
    CombatStatusEffectService::apply_player_stun(character, 5);
    bool triggered = false;
    for (Int i = 0; i < 200; ++i) {
        if (combat->begin_player_turn()->gas_triggered) {
            triggered = true;
            break;
        }
    }
    assert_true(triggered, "Betaeubung darf den Wurf nicht unterdruecken"_s);
}

void TestCombatSwampGas::test_no_roll_outside_player_turn_or_after_the_combat_ended() {
    Ref<CharacterData> character = _character();
    Ref<CombatState> combat = _swamp_combat(character);
    combat->phase = CombatState::Phase::ENEMY_TURN;
    for (Int i = 0; i < 100; ++i) {
        assert_false(combat->begin_player_turn()->gas_triggered, "kein Wurf ausserhalb des Spielerzugs"_s);
    }
    combat->phase = CombatState::Phase::PLAYER_TURN;
    combat->combat_finished = true;
    for (Int i = 0; i < 100; ++i) {
        assert_false(combat->begin_player_turn()->gas_triggered, "kein Wurf nach Kampfende"_s);
    }
    assert_eq(character->poison_level, 0);
}

// Die Marke aus Z. 273 ("POKEP,23:POKE51223,13") braucht Kachel 23 in Farbe
// 13 als eigene Atlasposition -- ohne sie faellt der Marker stumm auf
// Hellrot zurueck (siehe CombatTilesetBuilder.get_atlas_x_for_marker_color()).
void TestCombatSwampGas::test_light_green_hit_marker_variant_exists() {
    Int default_x = CombatTilesetBuilder::get_atlas_x_for_original_tile_id(CombatFieldController::HIT_MARKER_TILE_ID);
    Int poison_x = CombatTilesetBuilder::get_atlas_x_for_marker_color(
        CombatFieldController::HIT_MARKER_TILE_ID, CombatFieldController::POISON_MARKER_COLOR_INDEX);
    assert_true(default_x >= 0, "Standardkachel 23 muss im Atlas liegen"_s);
    assert_true(poison_x >= 0, "Hellgruene Variante muss im Atlas liegen"_s);
    assert_true(poison_x != default_x, "die Variante darf nicht auf die Standardfarbe zurueckfallen"_s);
}

static const ClassBinder<TestCombatSwampGas> binder_TestCombatSwampGas(
    "TestCombatSwampGas", "res://tests/test_combat_swamp_gas.gd", [](ClassInfo& c) {
        c.test("test_gas_roll_is_one_in_three", &TestCombatSwampGas::test_gas_roll_is_one_in_three);
        c.test(
            "test_message_appears_even_when_the_dexterity_check_holds",
            &TestCombatSwampGas::test_message_appears_even_when_the_dexterity_check_holds);
        c.test("test_poison_factor_rises_by_one_and_stops_at_nine", &TestCombatSwampGas::test_poison_factor_rises_by_one_and_stops_at_nine);
        c.test("test_roll_without_character_or_rng_is_harmless", &TestCombatSwampGas::test_roll_without_character_or_rng_is_harmless);
        c.test(
            "test_no_roll_when_the_tile_under_the_player_is_not_swamp",
            &TestCombatSwampGas::test_no_roll_when_the_tile_under_the_player_is_not_swamp);
        c.test("test_roll_happens_on_a_swamp_tile", &TestCombatSwampGas::test_roll_happens_on_a_swamp_tile);
        c.test("test_roll_also_happens_while_stunned", &TestCombatSwampGas::test_roll_also_happens_while_stunned);
        c.test(
            "test_no_roll_outside_player_turn_or_after_the_combat_ended",
            &TestCombatSwampGas::test_no_roll_outside_player_turn_or_after_the_combat_ended);
        c.test("test_light_green_hit_marker_variant_exists", &TestCombatSwampGas::test_light_green_hit_marker_variant_exists);
    });

}  // namespace ddd
