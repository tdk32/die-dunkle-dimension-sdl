// Uebersetzt aus tests/test_combat_status_effect_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_status_effect_data.h"
#include "game/combat/combat_status_effect_service.h"

namespace ddd {

// Prueft CombatStatusEffectService (Aufgabenstufe 2, siehe
// docs/combat_magic_analysis.md Abschnitt 8/9). Regressionsschutz fuer die
// bestehende BLASROHR-Vergiftung (docs/combat_ranged_analysis.md
// Abschnitt 6.1).
class TestCombatStatusEffectService : public McpTestSuite {
    DDD_CLASS(TestCombatStatusEffectService, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character();
    Ref<CombatActorState> _enemy(Int poison_factor = 0);
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    void test_apply_buff_sets_original_duration();
    void test_apply_buff_uses_correct_duration_per_effect();
    void test_unknown_effect_letter_is_ignored();
    void test_shield_and_light_shield_are_mutually_exclusive();
    void test_advance_buffs_decrements_and_expires_at_zero();
    void test_advance_buffs_does_not_expire_before_zero();
    void test_clear_all_buffs_removes_everything_immediately();
    void test_apply_enemy_poison_increments_and_caps_at_nine();
    void test_blowgun_poison_amount_of_one_still_works_identically();
    void test_gift_und_galle_poison_amount_of_two();
    void test_tick_enemy_poison_deals_damage_within_poison_factor_range();
    void test_tick_enemy_poison_does_nothing_without_poison();
    void test_tick_enemy_poison_never_reduces_vitality_below_zero();
    void test_reduce_player_poison_floors_at_zero();
    void test_player_poison_level_reads_character_field();
    void test_apply_player_stun_sets_flag_and_turns();
};

String TestCombatStatusEffectService::suite_name() {
    return "combat_status_effect_service"_s;
}

Ref<CharacterData> TestCombatStatusEffectService::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    return character;
}

Ref<CombatActorState> TestCombatStatusEffectService::_enemy(Int poison_factor) {
    Ref<CombatActorState> enemy = make<CombatActorState>();
    enemy->actor_instance_id = "enemy_0"_s;
    enemy->actor_kind = CombatActorState::ActorKind::ENEMY;
    enemy->current_vitality = 50;
    enemy->vitality_max = 50;
    enemy->poison_factor = poison_factor;
    return enemy;
}

Ref<RandomNumberGenerator> TestCombatStatusEffectService::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

// --- Zauber-Statuseffekte (S/L/G/Z) ---

void TestCombatStatusEffectService::test_apply_buff_sets_original_duration() {
    Ref<CharacterData> character = _character();
    Ref<CombatStatusEffectData> result = CombatStatusEffectService::apply_buff(character, CombatStatusEffectService::EFFECT_SHIELD);
    assert_true(result->applied);
    assert_eq(result->remaining_turns, 13);
    assert_true(CombatStatusEffectService::is_buff_active(character, "S"_s));
    assert_eq(character->active_effect_turns["S"_s], 13);
}

void TestCombatStatusEffectService::test_apply_buff_uses_correct_duration_per_effect() {
    Dictionary expectations = dict({{"S"_s, 13}, {"L"_s, 13}, {"G"_s, 23}, {"Z"_s, 13}});
    for (Variant letter : expectations.keys()) {
        Ref<CharacterData> character = _character();
        CombatStatusEffectService::apply_buff(character, letter.to<String>());
        assert_eq(character->active_effect_turns[letter], expectations[letter]);
    }
}

void TestCombatStatusEffectService::test_unknown_effect_letter_is_ignored() {
    Ref<CharacterData> character = _character();
    Ref<CombatStatusEffectData> result = CombatStatusEffectService::apply_buff(character, "X"_s);
    assert_false(result->applied);
    assert_false(character->active_effects.has("X"_s));
}

// Analyse Abschnitt 8: Schutzschild und Lichtschild schliessen sich
// gegenseitig aus (Z. 323/339).
void TestCombatStatusEffectService::test_shield_and_light_shield_are_mutually_exclusive() {
    Ref<CharacterData> character = _character();
    CombatStatusEffectService::apply_buff(character, CombatStatusEffectService::EFFECT_SHIELD);
    Ref<CombatStatusEffectData> second = CombatStatusEffectService::apply_buff(character, CombatStatusEffectService::EFFECT_LIGHT_SHIELD);
    assert_false(second->applied, "Lichtschild darf nicht aktiviert werden, solange Schutzschild aktiv ist"_s);
    assert_eq(second->immunity_reason, "mutually_exclusive_effect_active"_s);
    assert_false(CombatStatusEffectService::is_buff_active(character, "L"_s));
}

void TestCombatStatusEffectService::test_advance_buffs_decrements_and_expires_at_zero() {
    Ref<CharacterData> character = _character();
    character->active_effect_turns.set("S"_s, 1);
    character->active_effects = array({"S"_s});
    TypedArray<String> expired = CombatStatusEffectService::advance_buffs(character);
    assert_true(expired.has("S"_s));
    assert_false(character->active_effect_turns.has("S"_s));
    assert_false(character->active_effects.has("S"_s));
}

void TestCombatStatusEffectService::test_advance_buffs_does_not_expire_before_zero() {
    Ref<CharacterData> character = _character();
    character->active_effect_turns.set("G"_s, 23);
    character->active_effects = array({"G"_s});
    CombatStatusEffectService::advance_buffs(character);
    assert_eq(character->active_effect_turns["G"_s], 22);
    assert_true(character->active_effects.has("G"_s));
}

void TestCombatStatusEffectService::test_clear_all_buffs_removes_everything_immediately() {
    Ref<CharacterData> character = _character();
    character->active_effect_turns = dict({{"S"_s, 5}, {"G"_s, 10}});
    character->active_effects = array({"S"_s, "G"_s});
    CombatStatusEffectService::clear_all_buffs(character);
    assert_true(character->active_effect_turns.is_empty());
    assert_true(character->active_effects.is_empty());
}

// --- Gegnergift (Regressionsschutz BLASROHR + neue GIFT U. GALLE-Staerke) ---

void TestCombatStatusEffectService::test_apply_enemy_poison_increments_and_caps_at_nine() {
    Ref<CombatActorState> enemy = _enemy(8);
    CombatStatusEffectService::apply_enemy_poison(enemy, 1);
    assert_eq(enemy->poison_factor, 9);
    CombatStatusEffectService::apply_enemy_poison(enemy, 5);
    assert_eq(enemy->poison_factor, 9, "Giftfaktor darf 9 nicht ueberschreiten"_s);
}

void TestCombatStatusEffectService::test_blowgun_poison_amount_of_one_still_works_identically() {
    Ref<CombatActorState> enemy = _enemy(0);
    CombatStatusEffectService::apply_enemy_poison(enemy, 1);
    assert_eq(enemy->poison_factor, 1, "BLASROHR-Vergiftung (+1) darf nicht regressieren"_s);
}

void TestCombatStatusEffectService::test_gift_und_galle_poison_amount_of_two() {
    Ref<CombatActorState> enemy = _enemy(0);
    CombatStatusEffectService::apply_enemy_poison(enemy, 2);
    assert_eq(enemy->poison_factor, 2);
}

void TestCombatStatusEffectService::test_tick_enemy_poison_deals_damage_within_poison_factor_range() {
    Ref<CombatActorState> enemy = _enemy(5);
    Int damage = CombatStatusEffectService::tick_enemy_poison(enemy, _rng(1));
    assert_true(damage >= 1 && damage <= 5);
    assert_eq(enemy->current_vitality, 50 - damage);
}

void TestCombatStatusEffectService::test_tick_enemy_poison_does_nothing_without_poison() {
    Ref<CombatActorState> enemy = _enemy(0);
    Int damage = CombatStatusEffectService::tick_enemy_poison(enemy, _rng(1));
    assert_eq(damage, 0);
    assert_eq(enemy->current_vitality, 50);
}

void TestCombatStatusEffectService::test_tick_enemy_poison_never_reduces_vitality_below_zero() {
    Ref<CombatActorState> enemy = _enemy(9);
    enemy->current_vitality = 2;
    CombatStatusEffectService::tick_enemy_poison(enemy, _rng(1));
    assert_true(enemy->current_vitality >= 0);
}

// --- Spielergift (zentraler Zugriff, kein Duplikat) ---

void TestCombatStatusEffectService::test_reduce_player_poison_floors_at_zero() {
    Ref<CharacterData> character = _character();
    character->poison_level = 2;
    CombatStatusEffectService::reduce_player_poison(character, 5);
    assert_eq(character->poison_level, 0);
}

void TestCombatStatusEffectService::test_player_poison_level_reads_character_field() {
    Ref<CharacterData> character = _character();
    character->poison_level = 4;
    assert_eq(CombatStatusEffectService::player_poison_level(character), 4);
}

void TestCombatStatusEffectService::test_apply_player_stun_sets_flag_and_turns() {
    Ref<CharacterData> character = _character();
    CombatStatusEffectService::apply_player_stun(character, 3);
    assert_true(character->stunned);
    assert_eq(character->stun_turns_remaining, 3);
    CombatStatusEffectService::apply_player_stun(character, 0);
    assert_false(character->stunned);
}

static const ClassBinder<TestCombatStatusEffectService> binder_TestCombatStatusEffectService(
    "TestCombatStatusEffectService", "res://tests/test_combat_status_effect_service.gd", [](ClassInfo& c) {
        c.test("test_apply_buff_sets_original_duration", &TestCombatStatusEffectService::test_apply_buff_sets_original_duration);
        c.test(
            "test_apply_buff_uses_correct_duration_per_effect",
            &TestCombatStatusEffectService::test_apply_buff_uses_correct_duration_per_effect);
        c.test("test_unknown_effect_letter_is_ignored", &TestCombatStatusEffectService::test_unknown_effect_letter_is_ignored);
        c.test(
            "test_shield_and_light_shield_are_mutually_exclusive",
            &TestCombatStatusEffectService::test_shield_and_light_shield_are_mutually_exclusive);
        c.test(
            "test_advance_buffs_decrements_and_expires_at_zero",
            &TestCombatStatusEffectService::test_advance_buffs_decrements_and_expires_at_zero);
        c.test(
            "test_advance_buffs_does_not_expire_before_zero",
            &TestCombatStatusEffectService::test_advance_buffs_does_not_expire_before_zero);
        c.test(
            "test_clear_all_buffs_removes_everything_immediately",
            &TestCombatStatusEffectService::test_clear_all_buffs_removes_everything_immediately);
        c.test(
            "test_apply_enemy_poison_increments_and_caps_at_nine",
            &TestCombatStatusEffectService::test_apply_enemy_poison_increments_and_caps_at_nine);
        c.test(
            "test_blowgun_poison_amount_of_one_still_works_identically",
            &TestCombatStatusEffectService::test_blowgun_poison_amount_of_one_still_works_identically);
        c.test("test_gift_und_galle_poison_amount_of_two", &TestCombatStatusEffectService::test_gift_und_galle_poison_amount_of_two);
        c.test(
            "test_tick_enemy_poison_deals_damage_within_poison_factor_range",
            &TestCombatStatusEffectService::test_tick_enemy_poison_deals_damage_within_poison_factor_range);
        c.test(
            "test_tick_enemy_poison_does_nothing_without_poison",
            &TestCombatStatusEffectService::test_tick_enemy_poison_does_nothing_without_poison);
        c.test(
            "test_tick_enemy_poison_never_reduces_vitality_below_zero",
            &TestCombatStatusEffectService::test_tick_enemy_poison_never_reduces_vitality_below_zero);
        c.test("test_reduce_player_poison_floors_at_zero", &TestCombatStatusEffectService::test_reduce_player_poison_floors_at_zero);
        c.test(
            "test_player_poison_level_reads_character_field",
            &TestCombatStatusEffectService::test_player_poison_level_reads_character_field);
        c.test("test_apply_player_stun_sets_flag_and_turns", &TestCombatStatusEffectService::test_apply_player_stun_sets_flag_and_turns);
    });

}  // namespace ddd
