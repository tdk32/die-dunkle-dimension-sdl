// Uebersetzt aus tests/test_spell_casting_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_state.h"
#include "game/combat/combat_status_effect_service.h"
#include "game/magic/spell_cast_quote.h"
#include "game/magic/spell_cast_request.h"
#include "game/magic/spell_cast_result.h"
#include "game/magic/spell_casting_service.h"
#include "game/magic/spell_data.h"
#include "game/magic/spell_effect_registry.h"

namespace ddd {

class TestSpellCastingService : public McpTestSuite {
    DDD_CLASS(TestSpellCastingService, McpTestSuite)
public:
    static constexpr Int DONNERKEIL = 9;
    static constexpr Int MAG_LICHT = 1;
    static constexpr Int SCHUTZSCHILD = 3;
    static constexpr Int LICHTSCHILD = 6;
    static constexpr Int MAG_BOMBE = 16;

    String suite_name() override;
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    Ref<CharacterData> _character(TypedArray<Int> spell_ids, Int astral = 100, Int charisma = 20);
    void _grant_all_ingredients(Ref<CharacterData> character);
    Ref<CombatState> _combat(Ref<CharacterData> character);
    Ref<SpellCastRequest> _request(Ref<CombatState> combat, Int spell_id, Vector2i direction = Vector2i::ZERO);
    void test_quote_blocks_unknown_selection_without_astral_change();
    void test_quote_rejects_not_learned_combat_spell();
    void test_quote_rejects_wrong_context_before_known_check_for_mag_licht();
    void test_quote_reports_insufficient_astral_without_consuming();
    void test_begin_cast_consumes_exact_astral_and_records_rng();
    void test_failed_success_roll_still_consumes_astral();
    void test_mutual_exclusion_blocks_before_astral_consumption();
    void test_mag_bombe_minimum_vitality_blocks_before_astral_consumption();
    void test_invalid_direction_is_reported_but_does_not_block_original_astral_order();
    void test_effect_registry_rejects_unknown_effect_id();
};

String TestSpellCastingService::suite_name() {
    return "spell_casting_service"_s;
}

Ref<RandomNumberGenerator> TestSpellCastingService::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<CharacterData> TestSpellCastingService::_character(TypedArray<Int> spell_ids, Int astral, Int charisma) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->known_spell_ids = spell_ids;
    character->astral_energy = astral;
    character->astral_energy_max = 100;
    character->charisma = charisma;
    character->vitality = 99;
    character->vitality_max = 99;
    _grant_all_ingredients(character);
    return character;
}

void TestSpellCastingService::_grant_all_ingredients(Ref<CharacterData> character) {
    for (Int ingredient_id = 0; ingredient_id < 8; ++ingredient_id) {
        character->set_ingredient_quantity(ingredient_id, 9);
    }
}

Ref<CombatState> TestSpellCastingService::_combat(Ref<CharacterData> character) {
    Ref<CombatState> combat = make<CombatState>();
    combat->character = character;
    combat->round_number = 7;
    combat->player_actor = make<CombatActorState>();
    combat->player_actor->actor_instance_id = "player"_s;
    combat->player_actor->position = Vector2i(5, 5);
    combat->enemy_actors = TypedArray<Ref<CombatActorState>>();
    Ref<CombatMapData> map_data = make<CombatMapData>();
    TypedArray<PackedInt32Array> tiles;
    for (Int _y = 0, y_end = map_data->height; _y < y_end; ++_y) {
        PackedInt32Array row;
        for (Int _x = 0, x_end = map_data->width; _x < x_end; ++_x) {
            // Tile 3 (Grasland-Grundflaeche) statt 5: Tile 5 ist zwar begehbar,
            // stoppt im Original aber jede Spieler-Geschossbahn (Z. 117, siehe
            // docs/combat_message_flow_analysis.md Abschnitt 11) und taugt daher
            // nicht als "freies Testfeld". Die echten Kampfkartenvorlagen nutzen
            // ohnehin 3/4/7 als Grundflaeche, nie 5 (CombatMapLoader._*_FILL).
            row.append(3);
        }
        tiles.append(row);
    }
    map_data->tiles = tiles;
    combat->map_data = map_data;
    return combat;
}

Ref<SpellCastRequest> TestSpellCastingService::_request(Ref<CombatState> combat, Int spell_id, Vector2i direction) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = "player"_s;
    action->action_type = CombatAction::Type::CAST_SPELL;
    action->spell_id = spell_id;
    action->direction = direction;
    return SpellCastRequest::from_combat_action(combat, action);
}

void TestSpellCastingService::test_quote_blocks_unknown_selection_without_astral_change() {
    Ref<CharacterData> character = _character(TypedArray<Int>(), 20);
    Ref<CombatState> combat = _combat(character);
    Ref<SpellCastQuote> quote = SpellCastingService::quote(_request(combat, -1), character);
    assert_false(quote->applicable);
    assert_eq(quote->blocked_reason, "cancelled"_s);
    assert_eq(character->astral_energy, 20);
}

void TestSpellCastingService::test_quote_rejects_not_learned_combat_spell() {
    Ref<CharacterData> character = _character(TypedArray<Int>());
    Ref<SpellCastQuote> quote = SpellCastingService::quote(_request(_combat(character), DONNERKEIL), character);
    assert_false(quote->applicable);
    assert_eq(quote->blocked_reason, "spell_not_known"_s);
}

void TestSpellCastingService::test_quote_rejects_wrong_context_before_known_check_for_mag_licht() {
    Ref<CharacterData> character = _character(TypedArray<Int>());
    Ref<SpellCastQuote> quote = SpellCastingService::quote(_request(_combat(character), MAG_LICHT), character);
    assert_false(quote->applicable);
    assert_eq(quote->blocked_reason, "invalid_context"_s);
    assert_true(quote->messages.has("WOZU JETZT?"_s));
}

void TestSpellCastingService::test_quote_reports_insufficient_astral_without_consuming() {
    Ref<CharacterData> character = _character(array_of<Int>({DONNERKEIL}), 4);
    Ref<SpellCastQuote> quote = SpellCastingService::quote(_request(_combat(character), DONNERKEIL, Vector2i::RIGHT), character);
    assert_false(quote->applicable);
    assert_eq(quote->blocked_reason, "insufficient_astral"_s);
    assert_eq(character->astral_energy, 4);
}

void TestSpellCastingService::test_begin_cast_consumes_exact_astral_and_records_rng() {
    Ref<CharacterData> character = _character(array_of<Int>({DONNERKEIL}), 5, 20);
    Ref<SpellCastResult> result = [&] {
        const Ref<SpellCastRequest> part1 = _request(_combat(character), DONNERKEIL, Vector2i::RIGHT);
        const Ref<CharacterData> part2 = character;
        const Ref<RandomNumberGenerator> part3 = _rng(1);
        return SpellCastingService::begin_cast(part1, part2, part3);
    }();
    assert_true(result->success);
    assert_eq(result->astral_before, 5);
    assert_eq(result->astral_after, 0);
    assert_eq(result->astral_spent, 5);
    assert_eq(character->astral_energy, 0);
    assert_eq(result->effect_id, "damage"_s);
    assert_eq(result->rng_values.size(), 1);
}

void TestSpellCastingService::test_failed_success_roll_still_consumes_astral() {
    Ref<CharacterData> character = _character(array_of<Int>({DONNERKEIL}), 20, 0);
    Ref<SpellCastResult> result = [&] {
        const Ref<SpellCastRequest> part1 = _request(_combat(character), DONNERKEIL, Vector2i::RIGHT);
        const Ref<CharacterData> part2 = character;
        const Ref<RandomNumberGenerator> part3 = _rng(1);
        return SpellCastingService::begin_cast(part1, part2, part3);
    }();
    assert_false(result->success);
    assert_true(result->failed);
    assert_eq(character->astral_energy, 15);
    assert_true(result->messages.has("GELINGT NICHT!"_s));
}

void TestSpellCastingService::test_mutual_exclusion_blocks_before_astral_consumption() {
    Ref<CharacterData> character = _character(array_of<Int>({SCHUTZSCHILD, LICHTSCHILD}), 100);
    CombatStatusEffectService::apply_buff(character, CombatStatusEffectService::EFFECT_SHIELD, SCHUTZSCHILD);
    Ref<SpellCastResult> result = [&] {
        const Ref<SpellCastRequest> part1 = _request(_combat(character), LICHTSCHILD);
        const Ref<CharacterData> part2 = character;
        const Ref<RandomNumberGenerator> part3 = _rng(1);
        return SpellCastingService::begin_cast(part1, part2, part3);
    }();
    assert_false(result->success);
    assert_eq(result->blocked_reason, "mutually_exclusive_effect_active"_s);
    assert_eq(character->astral_energy, 100);
}

void TestSpellCastingService::test_mag_bombe_minimum_vitality_blocks_before_astral_consumption() {
    Ref<CharacterData> character = _character(array_of<Int>({MAG_BOMBE}), 100);
    character->vitality = 20;
    Ref<SpellCastResult> result = [&] {
        const Ref<SpellCastRequest> part1 = _request(_combat(character), MAG_BOMBE);
        const Ref<CharacterData> part2 = character;
        const Ref<RandomNumberGenerator> part3 = _rng(1);
        return SpellCastingService::begin_cast(part1, part2, part3);
    }();
    assert_false(result->success);
    assert_eq(result->blocked_reason, "minimum_vitality"_s);
    assert_eq(character->astral_energy, 100);
}

void TestSpellCastingService::test_invalid_direction_is_reported_but_does_not_block_original_astral_order() {
    Ref<CharacterData> character = _character(array_of<Int>({DONNERKEIL}), 20, 20);
    Ref<SpellCastRequest> request = _request(_combat(character), DONNERKEIL, Vector2i::ZERO);
    Ref<SpellCastQuote> quote = SpellCastingService::quote(request, character);
    assert_true(quote->applicable);
    assert_false(quote->target_valid);
    assert_eq(quote->blocked_reason, "no_direction"_s);
    Ref<SpellCastResult> result = SpellCastingService::begin_cast(request, character, _rng(1));
    assert_true(result->success);
    assert_eq(character->astral_energy, 15);
}

void TestSpellCastingService::test_effect_registry_rejects_unknown_effect_id() {
    Ref<SpellData> spell = make<SpellData>();
    spell->id = 777;
    spell->effect_type = "modern_unbelegt"_s;
    TypedArray<String> errors = SpellEffectRegistry::validate_spell(spell);
    assert_eq(errors, array({"unknown_effect_id:modern_unbelegt"_s}));
}

static const ClassBinder<TestSpellCastingService> binder_TestSpellCastingService(
    "TestSpellCastingService", "res://tests/test_spell_casting_service.gd", [](ClassInfo& c) {
        c.test(
            "test_quote_blocks_unknown_selection_without_astral_change",
            &TestSpellCastingService::test_quote_blocks_unknown_selection_without_astral_change);
        c.test("test_quote_rejects_not_learned_combat_spell", &TestSpellCastingService::test_quote_rejects_not_learned_combat_spell);
        c.test(
            "test_quote_rejects_wrong_context_before_known_check_for_mag_licht",
            &TestSpellCastingService::test_quote_rejects_wrong_context_before_known_check_for_mag_licht);
        c.test(
            "test_quote_reports_insufficient_astral_without_consuming",
            &TestSpellCastingService::test_quote_reports_insufficient_astral_without_consuming);
        c.test(
            "test_begin_cast_consumes_exact_astral_and_records_rng",
            &TestSpellCastingService::test_begin_cast_consumes_exact_astral_and_records_rng);
        c.test("test_failed_success_roll_still_consumes_astral", &TestSpellCastingService::test_failed_success_roll_still_consumes_astral);
        c.test(
            "test_mutual_exclusion_blocks_before_astral_consumption",
            &TestSpellCastingService::test_mutual_exclusion_blocks_before_astral_consumption);
        c.test(
            "test_mag_bombe_minimum_vitality_blocks_before_astral_consumption",
            &TestSpellCastingService::test_mag_bombe_minimum_vitality_blocks_before_astral_consumption);
        c.test(
            "test_invalid_direction_is_reported_but_does_not_block_original_astral_order",
            &TestSpellCastingService::test_invalid_direction_is_reported_but_does_not_block_original_astral_order);
        c.test("test_effect_registry_rejects_unknown_effect_id", &TestSpellCastingService::test_effect_registry_rejects_unknown_effect_id);
    });

}  // namespace ddd
