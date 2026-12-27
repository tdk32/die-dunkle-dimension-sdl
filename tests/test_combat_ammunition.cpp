// Uebersetzt aus tests/test_combat_ammunition.gd
#include "tests/suite.h"

#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_ammunition_service.h"
#include "game/items/equipment_catalog.h"

namespace ddd {

// Prueft CombatAmmunitionService -- den Fernkampf-Ladezustand (Aufgabenstufe
// 2, siehe docs/combat_ranged_analysis.md Abschnitt 4). Es gibt im Original
// keine begrenzte Munition, nur einen Nachlade-Cooldown -- diese Tests
// pruefen ausschliesslich den `ranged_load_state`-Automaten.
class TestCombatAmmunition : public McpTestSuite {
    DDD_CLASS(TestCombatAmmunition, McpTestSuite)
public:
    String suite_name() override;
    Ref<CombatActorState> _actor(Int load_state = CombatAmmunitionService::LOADED);
    Ref<WeaponData> _reload_weapon();
    Ref<WeaponData> _no_reload_weapon();
    void test_combat_start_load_state_is_loaded();
    void test_can_fire_when_loaded();
    void test_cannot_fire_when_not_loaded();
    void test_weapon_without_reload_requirement_can_always_fire();
    void test_consume_shot_sets_empty();
    void test_force_reload_sets_reloading();
    void test_advance_turn_increments_by_one();
    void test_advance_turn_never_exceeds_loaded_cap();
    void test_full_fire_reload_cycle_matches_original_two_turn_pattern();
    void test_load_state_never_becomes_negative();
    void test_can_fire_handles_null_arguments_without_crash();
};

String TestCombatAmmunition::suite_name() {
    return "combat_ammunition"_s;
}

Ref<CombatActorState> TestCombatAmmunition::_actor(Int load_state) {
    Ref<CombatActorState> actor = make<CombatActorState>();
    actor->ranged_load_state = load_state;
    return actor;
}

Ref<WeaponData> TestCombatAmmunition::_reload_weapon() {
    return EquipmentCatalog::get_weapon(12);  // KURZBOGEN, reload_required=true
}

Ref<WeaponData> TestCombatAmmunition::_no_reload_weapon() {
    return EquipmentCatalog::get_weapon(16);  // MAGISCHE AXT, reload_required=false
}

void TestCombatAmmunition::test_combat_start_load_state_is_loaded() {
    assert_eq(CombatAmmunitionService::INITIAL_LOAD_STATE, CombatAmmunitionService::LOADED);
}

void TestCombatAmmunition::test_can_fire_when_loaded() {
    Ref<CombatActorState> actor = _actor(CombatAmmunitionService::LOADED);
    assert_true(CombatAmmunitionService::can_fire(actor, _reload_weapon()));
}

void TestCombatAmmunition::test_cannot_fire_when_not_loaded() {
    Ref<CombatActorState> actor = _actor(CombatAmmunitionService::EMPTY);
    assert_false(CombatAmmunitionService::can_fire(actor, _reload_weapon()));
    actor->ranged_load_state = CombatAmmunitionService::RELOADING;
    assert_false(CombatAmmunitionService::can_fire(actor, _reload_weapon()));
}

// Analyse Abschnitt 2/4.1: Magische Axt ist von der Nachladepflicht
// ausgenommen -- feuert unabhaengig vom Ladezustand.
void TestCombatAmmunition::test_weapon_without_reload_requirement_can_always_fire() {
    Ref<CombatActorState> actor = _actor(CombatAmmunitionService::EMPTY);
    assert_true(CombatAmmunitionService::can_fire(actor, _no_reload_weapon()));
}

void TestCombatAmmunition::test_consume_shot_sets_empty() {
    Ref<CombatActorState> actor = _actor(CombatAmmunitionService::LOADED);
    CombatAmmunitionService::consume_shot(actor);
    assert_eq(actor->ranged_load_state, CombatAmmunitionService::EMPTY);
}

void TestCombatAmmunition::test_force_reload_sets_reloading() {
    Ref<CombatActorState> actor = _actor(CombatAmmunitionService::EMPTY);
    CombatAmmunitionService::force_reload(actor);
    assert_eq(actor->ranged_load_state, CombatAmmunitionService::RELOADING);
}

void TestCombatAmmunition::test_advance_turn_increments_by_one() {
    Ref<CombatActorState> actor = _actor(CombatAmmunitionService::EMPTY);
    CombatAmmunitionService::advance_turn(actor);
    assert_eq(actor->ranged_load_state, CombatAmmunitionService::RELOADING);
    CombatAmmunitionService::advance_turn(actor);
    assert_eq(actor->ranged_load_state, CombatAmmunitionService::LOADED);
}

void TestCombatAmmunition::test_advance_turn_never_exceeds_loaded_cap() {
    Ref<CombatActorState> actor = _actor(CombatAmmunitionService::LOADED);
    for (Int _i = 0; _i < 5; ++_i) {
        CombatAmmunitionService::advance_turn(actor);
    }
    assert_eq(actor->ranged_load_state, CombatAmmunitionService::LOADED, "Ladezustand darf den Original-Maximalwert nie ueberschreiten"_s);
}

// Vollstaendiger Original-Zyklus (Analyse Abschnitt 4.1): Schuss ->
// Zwangsnachladen -> wieder einsatzbereit, exakt "jeder zweite Zug".
void TestCombatAmmunition::test_full_fire_reload_cycle_matches_original_two_turn_pattern() {
    Ref<CombatActorState> actor = _actor(CombatAmmunitionService::LOADED);
    Ref<WeaponData> weapon = _reload_weapon();
    assert_true(CombatAmmunitionService::can_fire(actor, weapon), "Zug 1: einsatzbereit"_s);
    CombatAmmunitionService::consume_shot(actor);
    CombatAmmunitionService::advance_turn(actor);
    assert_false(CombatAmmunitionService::can_fire(actor, weapon), "Zug 2: noch nicht wieder einsatzbereit"_s);
    CombatAmmunitionService::force_reload(actor);
    CombatAmmunitionService::advance_turn(actor);
    assert_true(CombatAmmunitionService::can_fire(actor, weapon), "Zug 3: wieder einsatzbereit"_s);
}

void TestCombatAmmunition::test_load_state_never_becomes_negative() {
    Ref<CombatActorState> actor = _actor(CombatAmmunitionService::EMPTY);
    CombatAmmunitionService::force_set_load_state(actor, -5);
    assert_eq(actor->ranged_load_state, CombatAmmunitionService::EMPTY, "Debughook clamped auf gueltigen Bereich"_s);
}

void TestCombatAmmunition::test_can_fire_handles_null_arguments_without_crash() {
    assert_false(CombatAmmunitionService::can_fire(nullptr, _reload_weapon()));
    assert_false(CombatAmmunitionService::can_fire(_actor(), nullptr));
}

static const ClassBinder<TestCombatAmmunition> binder_TestCombatAmmunition(
    "TestCombatAmmunition", "res://tests/test_combat_ammunition.gd", [](ClassInfo& c) {
        c.test("test_combat_start_load_state_is_loaded", &TestCombatAmmunition::test_combat_start_load_state_is_loaded);
        c.test("test_can_fire_when_loaded", &TestCombatAmmunition::test_can_fire_when_loaded);
        c.test("test_cannot_fire_when_not_loaded", &TestCombatAmmunition::test_cannot_fire_when_not_loaded);
        c.test(
            "test_weapon_without_reload_requirement_can_always_fire",
            &TestCombatAmmunition::test_weapon_without_reload_requirement_can_always_fire);
        c.test("test_consume_shot_sets_empty", &TestCombatAmmunition::test_consume_shot_sets_empty);
        c.test("test_force_reload_sets_reloading", &TestCombatAmmunition::test_force_reload_sets_reloading);
        c.test("test_advance_turn_increments_by_one", &TestCombatAmmunition::test_advance_turn_increments_by_one);
        c.test("test_advance_turn_never_exceeds_loaded_cap", &TestCombatAmmunition::test_advance_turn_never_exceeds_loaded_cap);
        c.test(
            "test_full_fire_reload_cycle_matches_original_two_turn_pattern",
            &TestCombatAmmunition::test_full_fire_reload_cycle_matches_original_two_turn_pattern);
        c.test("test_load_state_never_becomes_negative", &TestCombatAmmunition::test_load_state_never_becomes_negative);
        c.test(
            "test_can_fire_handles_null_arguments_without_crash",
            &TestCombatAmmunition::test_can_fire_handles_null_arguments_without_crash);
    });

}  // namespace ddd
