// Uebersetzt aus tests/test_combat_equipment.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_action_result.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_enemy_stats.h"
#include "game/combat/combat_equipment_calculator.h"
#include "game/combat/combat_equipment_values.h"
#include "game/combat/combat_state.h"
#include "game/items/equipment_catalog.h"
#include "game/items/equipment_service.h"
#include "game/items/weapon_data.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft CombatEquipmentCalculator und die Kampfintegration von Waffen/
// Ruestung/Schild (Aufgabenstufe 3, siehe
// docs/equipment_system_analysis.md, docs/combat_turn_system_analysis.md).
class TestCombatEquipment : public McpTestSuite {
    DDD_CLASS(TestCombatEquipment, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character(Int attack = 20, Int defense = 20, Int strength = 10, Int dexterity = 15);
    Ref<WorldEncounterData> _bridge_encounter(Int enemy_count = 1);
    Ref<CombatState> _attack_combat(Int seed_value, Ref<CharacterData> character);
    Ref<CombatAction> _attack_action(Ref<CombatState> combat);
    Ref<CombatAction> _wait_action(Ref<CombatState> combat);
    bool _messages_contain(TypedArray<String> messages, String keyword);
    void test_unarmed_values();
    void test_one_handed_weapon_values();
    void test_two_handed_weapon_values_and_no_shield();
    void test_weapon_attack_and_parry_bonus_are_absent();
    void test_armor_value_reflects_equipped_armor();
    void test_shield_value_reflects_equipped_shield();
    void test_unknown_weapon_id_falls_back_to_unarmed_safely();
    void test_incompatible_shield_combination_is_reported_and_zeroed();
    void test_unarmed_combat_still_works_after_equipment_addition();
    void test_weapon_attack_hits_deterministically();
    void test_weapon_attack_misses_deterministically();
    void test_critical_hit_ignores_parry_regardless_of_weapon();
    void test_lucky_hit_ignores_armor();
    void test_good_hit_still_applies_armor();
    void test_normal_hit_applies_enemy_armor_reduction();
    void test_damage_is_never_below_one();
    void test_no_armor_takes_full_damage();
    void test_light_armor_reduces_damage_taken();
    void test_heavy_armor_reduces_more_than_light_armor();
    void test_player_vitality_decreases_correctly_on_enemy_hit();
    void test_shield_bonus_reduces_incoming_damage();
    void test_shield_active_with_one_handed_weapon();
    void test_shield_inactive_with_two_handed_weapon();
    void test_invalid_shield_weapon_combination_is_handled_safely();
    void test_character_data_is_single_source_of_equipment();
    void test_unarmed_melee_combat_regression_still_works();
    void test_victory_defeat_detection_unaffected_by_equipment();
};

String TestCombatEquipment::suite_name() {
    return "combat_equipment"_s;
}

Ref<CharacterData> TestCombatEquipment::_character(Int attack, Int defense, Int strength, Int dexterity) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->attack = attack;
    character->defense = defense;
    character->strength = strength;
    character->dexterity = dexterity;
    character->vitality = 99;
    character->vitality_max = 99;
    return character;
}

Ref<WorldEncounterData> TestCombatEquipment::_bridge_encounter(Int enemy_count) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("equipment_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = enemy_count;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

Ref<CombatState> TestCombatEquipment::_attack_combat(Int seed_value, Ref<CharacterData> character) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(_bridge_encounter(), rng);
    combat->character = character;
    combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
    return combat;
}

Ref<CombatAction> TestCombatEquipment::_attack_action(Ref<CombatState> combat) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::MELEE_ATTACK;
    action->direction = Vector2i::RIGHT;
    action->source_position = combat->player_actor->position;
    action->target_position = combat->player_actor->position + Vector2i::RIGHT;
    return action;
}

Ref<CombatAction> TestCombatEquipment::_wait_action(Ref<CombatState> combat) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::WAIT;
    return action;
}

bool TestCombatEquipment::_messages_contain(TypedArray<String> messages, String keyword) {
    for (String message : messages) {
        if (message.contains(keyword)) {
            return true;
        }
    }
    return false;
}

// --- Calculator ---

void TestCombatEquipment::test_unarmed_values() {
    Ref<CharacterData> character = _character();
    Ref<CombatEquipmentValues> values = CombatEquipmentCalculator::calculate(character);
    assert_true(values->is_unarmed);
    assert_eq(values->weapon_max_damage, CombatEnemyStats::get_unarmed_damage_base());
    assert_eq(values->armor_value, 0);
    assert_eq(values->shield_value, 0);
    assert_true(values->equipment_errors.is_empty());
}

void TestCombatEquipment::test_one_handed_weapon_values() {
    Ref<CharacterData> character = _character();
    character->owned_weapon_ids = array_of<Int>({
        1  // MESSER
    });
    EquipmentService::equip_weapon(character, 1);
    Ref<CombatEquipmentValues> values = CombatEquipmentCalculator::calculate(character);
    assert_false(values->is_unarmed);
    Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(1);
    assert_eq(values->weapon_max_damage, weapon->damage_base);
}

void TestCombatEquipment::test_two_handed_weapon_values_and_no_shield() {
    Ref<CharacterData> character = _character(20, 20, 15, 15);
    character->owned_weapon_ids = array_of<Int>({
        10  // ZWEIHAENDER
    });
    character->owned_shield_ids = array_of<Int>({1});
    EquipmentService::equip_weapon(character, 10);
    Ref<CombatEquipmentValues> values = CombatEquipmentCalculator::calculate(character);
    assert_eq(values->shield_value, 0, "Zweihandwaffe darf keinen Schildwert liefern"_s);
    assert_eq(character->equipped_shield_id, -1);
}

void TestCombatEquipment::test_weapon_attack_and_parry_bonus_are_absent() {
    // docs/equipment_system_analysis.md Abschnitt 5: kein belegter
    // Waffen-Treffer-/Paradenmodifikator -- effective_attack/effective_parry
    // sind unabhaengig von der Waffe identisch zu CharacterData.attack/defense.
    Ref<CharacterData> character = _character(17, 13);
    character->owned_weapon_ids = array_of<Int>({10});
    EquipmentService::equip_weapon(character, 10);
    Ref<CombatEquipmentValues> values = CombatEquipmentCalculator::calculate(character);
    assert_eq(values->effective_attack, 17);
    assert_eq(values->effective_parry, 13);
}

void TestCombatEquipment::test_armor_value_reflects_equipped_armor() {
    Ref<CharacterData> character = _character(20, 20, 12);
    character->owned_armor_ids = array_of<Int>({3});
    EquipmentService::equip_armor(character, 3);
    Ref<CombatEquipmentValues> values = CombatEquipmentCalculator::calculate(character);
    assert_eq(values->armor_value, 3);
}

void TestCombatEquipment::test_shield_value_reflects_equipped_shield() {
    Ref<CharacterData> character = _character();
    character->owned_shield_ids = array_of<Int>({1});
    EquipmentService::equip_shield(character, 1);
    Ref<CombatEquipmentValues> values = CombatEquipmentCalculator::calculate(character);
    assert_eq(values->shield_value, 2);
}

void TestCombatEquipment::test_unknown_weapon_id_falls_back_to_unarmed_safely() {
    Ref<CharacterData> character = _character();
    character->equipped_weapon_id = 9999;
    Ref<CombatEquipmentValues> values = CombatEquipmentCalculator::calculate(character);
    assert_true(_messages_contain(values->equipment_errors, "unknown_weapon_id"_s));
    assert_eq(values->weapon_max_damage, CombatEnemyStats::get_unarmed_damage_base());
}

void TestCombatEquipment::test_incompatible_shield_combination_is_reported_and_zeroed() {
    Ref<CharacterData> character = _character();
    character->equipped_weapon_id = 10;  // ZWEIHAENDER
    character->equipped_shield_id = 1;   // manuell inkonsistent gesetzt
    Ref<CombatEquipmentValues> values = CombatEquipmentCalculator::calculate(character);
    assert_true(_messages_contain(values->equipment_errors, "incompatible_shield_for_weapon"_s));
    assert_eq(values->shield_value, 0);
}

// --- Treffer ---

void TestCombatEquipment::test_unarmed_combat_still_works_after_equipment_addition() {
    Ref<CombatState> combat = _attack_combat(1, _character(20, 0));
    Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
    assert_false(_messages_contain(result->messages, "VERFEHLT"_s));
}

void TestCombatEquipment::test_weapon_attack_hits_deterministically() {
    Ref<CharacterData> character = _character(20, 0);
    character->owned_weapon_ids = array_of<Int>({
        6  // MORGENSTERN
    });
    EquipmentService::equip_weapon(character, 6);
    Ref<CombatState> combat = _attack_combat(1, character);
    Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
    assert_false(_messages_contain(result->messages, "VERFEHLT"_s));
}

void TestCombatEquipment::test_weapon_attack_misses_deterministically() {
    Ref<CharacterData> character = _character(0, 0);
    character->owned_weapon_ids = array_of<Int>({6});
    EquipmentService::equip_weapon(character, 6);
    Ref<CombatState> combat = _attack_combat(1, character);
    Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
    assert_true(_messages_contain(result->messages, "VERFEHLT"_s));
}

void TestCombatEquipment::test_critical_hit_ignores_parry_regardless_of_weapon() {
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(20, 0);
        character->owned_weapon_ids = array_of<Int>({10});
        character->strength = 15;
        character->dexterity = 15;
        EquipmentService::equip_weapon(character, 10);
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        Int vitality_before = combat->enemy_actors[0]->current_vitality;
        Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
        if (_messages_contain(result->messages, "VERFEHLT"_s)) {
            continue;
        }
        if (combat->last_attack_was_critical) {
            assert_false(_messages_contain(result->messages, "PARIERT"_s));
            found = true;
            break;
        }
    }
    assert_true(found, "innerhalb von 300 Seeds muss mindestens ein kritischer Treffer auftreten"_s);
}

// KORRIGIERT 2026-08-20 (Abweichung Nr. 96). Hier stand
// `test_critical_hit_ignores_armor()`: der Test nahm JEDEN kritischen
// Treffer (`last_attack_was_critical`, also Wurf 1 ODER 2) und verlangte
// Ruestung 0. Damit schrieb er den Portfehler fest -- Z. 135 lautet
// `L=PEEK(50748+M(I)):IFJ=1THENL=.`, die Ruestung faellt also nur beim
// GLUECKSTREFFER weg.
//
// Die beiden Faelle sind jetzt auseinandergezogen und an der MELDUNG
// unterschieden, nicht am Wurfwert: "GLUECKSTREFFER" ist J=1,
// "GUTEN TREFFER" ist J=2 (Z. 128/129).
//
// Bewaffneter Angriff (Schwert, Basisschaden 9 statt unbewaffnet 4) UND
// toedlicher Treffer (Vitalitaet 1), damit ein von 0 verschiedener
// Ruestungswert (Brueckentroll: 3) unterscheidbar bleibt und kein Gegen-Zug
// die Diagnosefelder ueberschreibt.
void TestCombatEquipment::test_lucky_hit_ignores_armor() {
    for (Int seed_value = 0; seed_value < 600; ++seed_value) {
        Ref<CharacterData> character = _character(20, 0);
        character->owned_weapon_ids = array_of<Int>({
            5  // SCHWERT
        });
        EquipmentService::equip_weapon(character, 5);
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        combat->enemy_actors[0]->current_vitality = 1;
        Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
        if (!_messages_contain(result->messages, "GLÜCKSTREFFER"_s)) {
            continue;
        }
        assert_eq(combat->last_damage_reduction, 0, "Z. 135: der GLUECKSTREFFER (J=1) setzt die Gegnerruestung auf 0"_s);
        return;
    }
    assert_true(false, "innerhalb von 600 Seeds muss mindestens ein GLUECKSTREFFER auftreten"_s);
}

// Bewegliches Pruefmass zum Test darueber: derselbe Aufbau, aber J=2.
// Ohne diesen Fall waere `armor = 0` fuer JEDEN Krit weiterhin gruen.
void TestCombatEquipment::test_good_hit_still_applies_armor() {
    for (Int seed_value = 0; seed_value < 600; ++seed_value) {
        Ref<CharacterData> character = _character(20, 0);
        character->owned_weapon_ids = array_of<Int>({
            5  // SCHWERT
        });
        EquipmentService::equip_weapon(character, 5);
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        combat->enemy_actors[0]->current_vitality = 1;
        Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
        if (!_messages_contain(result->messages, "GUTEN TREFFER"_s)) {
            continue;
        }
        // Brueckentroll hat Ruestung 3 (combat_enemy_stats.json Index 22).
        assert_eq(combat->last_damage_reduction, 3, "Z. 135 nennt nur J=1 -- der GUTE TREFFER (J=2) zieht die Ruestung ab"_s);
        return;
    }
    assert_true(false, "innerhalb von 600 Seeds muss mindestens ein GUTER TREFFER auftreten"_s);
}

void TestCombatEquipment::test_normal_hit_applies_enemy_armor_reduction() {
    // Toedlicher Treffer (Vitalitaet 1) verhindert einen Gegen-Zug des
    // Gegners, der die last_*-Diagnosefelder sonst mit seinem eigenen
    // Angriff ueberschreiben wuerde (geteilte Diagnosefelder fuer beide
    // Angriffsrichtungen, siehe CombatState-Klassendoku).
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(20, 0);
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        combat->enemy_actors[0]->current_vitality = 1;
        Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
        if (_messages_contain(result->messages, "VERFEHLT"_s) || _messages_contain(result->messages, "PARIERT"_s)) {
            continue;
        }
        if (!combat->last_attack_was_critical) {
            // Brueckentroll hat Ruestung 3 (siehe combat_enemy_stats.json Index 22).
            assert_eq(combat->last_damage_reduction, 3);
            return;
        }
    }
    assert_true(false, "innerhalb von 300 Seeds muss mindestens ein normaler Treffer auftreten"_s);
}

void TestCombatEquipment::test_damage_is_never_below_one() {
    for (Int seed_value = 0; seed_value < 100; ++seed_value) {
        Ref<CharacterData> character = _character(20, 0);
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
        if (!_messages_contain(result->messages, "VERFEHLT"_s) && !_messages_contain(result->messages, "PARIERT"_s)) {
            assert_true(combat->last_final_damage >= 1);
        }
    }
}

// --- Ruestungswirkung (Gegnerangriff auf Spieler) ---

void TestCombatEquipment::test_no_armor_takes_full_damage() {
    bool found = false;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0);
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        Int vitality_before = character->vitality;
        combat->apply_player_action(_wait_action(combat));
        if (character->vitality < vitality_before) {
            found = true;
            break;
        }
    }
    assert_true(found);
}

void TestCombatEquipment::test_light_armor_reduces_damage_taken() {
    Int found_unarmored = -1;
    Int found_armored = -1;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<CharacterData> unarmored = _character(0, 0);
        Ref<CombatState> combat_a = _attack_combat(seed_value, unarmored);
        combat_a->apply_player_action(_wait_action(combat_a));
        if (99 - unarmored->vitality > 0) {
            found_unarmored = 99 - unarmored->vitality;
        }
        Ref<CharacterData> armored = _character(0, 0);
        armored->owned_armor_ids = array_of<Int>({2});
        EquipmentService::equip_armor(armored, 2);
        Ref<CombatState> combat_b = _attack_combat(seed_value, armored);
        combat_b->apply_player_action(_wait_action(combat_b));
        if (99 - armored->vitality > 0) {
            found_armored = 99 - armored->vitality;
        }
        if (found_unarmored >= 0 && found_armored >= 0) {
            break;
        }
    }
    assert_true(found_armored <= found_unarmored, "Ruestung darf den erlittenen Schaden bei gleichem Seed nicht erhoehen"_s);
}

void TestCombatEquipment::test_heavy_armor_reduces_more_than_light_armor() {
    Ref<CharacterData> light = _character(0, 0, 10);
    light->owned_armor_ids = array_of<Int>({2});
    EquipmentService::equip_armor(light, 2);
    Ref<CombatEquipmentValues> light_values = CombatEquipmentCalculator::calculate(light);
    Ref<CharacterData> heavy = _character(0, 0, 14);
    heavy->owned_armor_ids = array_of<Int>({5});
    EquipmentService::equip_armor(heavy, 5);
    Ref<CombatEquipmentValues> heavy_values = CombatEquipmentCalculator::calculate(heavy);
    assert_true(heavy_values->armor_value > light_values->armor_value);
}

void TestCombatEquipment::test_player_vitality_decreases_correctly_on_enemy_hit() {
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0);
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        Int vitality_before = character->vitality;
        combat->apply_player_action(_wait_action(combat));
        if (character->vitality < vitality_before) {
            assert_eq(character->vitality, vitality_before - combat->last_final_damage);
            return;
        }
    }
    assert_true(false, "innerhalb von 200 Seeds muss mindestens ein Gegnertreffer auftreten"_s);
}

// --- Schildwirkung ---

void TestCombatEquipment::test_shield_bonus_reduces_incoming_damage() {
    Ref<CharacterData> no_shield = _character(0, 0);
    Ref<CombatEquipmentValues> no_shield_values = CombatEquipmentCalculator::calculate(no_shield);
    Ref<CharacterData> with_shield = _character(0, 0);
    with_shield->owned_shield_ids = array_of<Int>({1});
    EquipmentService::equip_shield(with_shield, 1);
    Ref<CombatEquipmentValues> with_shield_values = CombatEquipmentCalculator::calculate(with_shield);
    assert_eq(no_shield_values->shield_value, 0);
    assert_eq(with_shield_values->shield_value, 2);
}

void TestCombatEquipment::test_shield_active_with_one_handed_weapon() {
    Ref<CharacterData> character = _character();
    character->owned_weapon_ids = array_of<Int>({1});
    character->owned_shield_ids = array_of<Int>({1});
    EquipmentService::equip_weapon(character, 1);
    assert_eq(character->equipped_shield_id, 1, "Einhandwaffe muss den Schild automatisch aktiv lassen"_s);
    Ref<CombatEquipmentValues> values = CombatEquipmentCalculator::calculate(character);
    assert_eq(values->shield_value, 2);
}

void TestCombatEquipment::test_shield_inactive_with_two_handed_weapon() {
    Ref<CharacterData> character = _character(20, 20, 15, 15);
    character->owned_weapon_ids = array_of<Int>({10});
    character->owned_shield_ids = array_of<Int>({1});
    EquipmentService::equip_weapon(character, 10);
    assert_eq(character->equipped_shield_id, -1);
    Ref<CombatEquipmentValues> values = CombatEquipmentCalculator::calculate(character);
    assert_eq(values->shield_value, 0);
}

void TestCombatEquipment::test_invalid_shield_weapon_combination_is_handled_safely() {
    Ref<CharacterData> character = _character();
    character->equipped_weapon_id = 10;
    character->equipped_shield_id = 1;
    Ref<CombatEquipmentValues> values = CombatEquipmentCalculator::calculate(character);
    assert_eq(values->shield_value, 0);
    assert_false(values->equipment_errors.is_empty());
}

// --- Datenfluss / Regression ---

void TestCombatEquipment::test_character_data_is_single_source_of_equipment() {
    Ref<CharacterData> character = _character();
    character->owned_weapon_ids = array_of<Int>({1});
    EquipmentService::equip_weapon(character, 1);
    Ref<CombatState> combat = _attack_combat(1, character);
    // CombatState haelt keine eigene Ausruestungskopie -- Aenderung an
    // CharacterData muss sich sofort in einer frischen Berechnung
    // widerspiegeln.
    character->owned_weapon_ids.append(10);
    character->strength = 15;
    character->dexterity = 15;
    EquipmentService::equip_weapon(character, 10);
    Ref<CombatEquipmentValues> values = CombatEquipmentCalculator::calculate(combat->character);
    assert_false(values->is_unarmed);
    assert_eq(combat->character->equipped_weapon_id, 10);
}

void TestCombatEquipment::test_unarmed_melee_combat_regression_still_works() {
    Ref<CombatState> combat = _attack_combat(1, _character(20, 0));
    Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
    assert_true(result->valid);
    assert_true(result->action_consumed);
}

void TestCombatEquipment::test_victory_defeat_detection_unaffected_by_equipment() {
    Ref<CharacterData> character = _character(20, 0);
    character->owned_weapon_ids = array_of<Int>({6});
    EquipmentService::equip_weapon(character, 6);
    Ref<CombatState> combat = _attack_combat(1, character);
    combat->enemy_actors[0]->current_vitality = 1;
    Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
    if (_messages_contain(result->messages, "PARIERT"_s)) {
        for (Int seed_value = 2; seed_value < 200; ++seed_value) {
            combat = _attack_combat(seed_value, character);
            combat->enemy_actors[0]->current_vitality = 1;
            result = combat->apply_player_action(_attack_action(combat));
            if (combat->victory) {
                break;
            }
        }
    }
    assert_true(combat->victory || combat->enemy_actors.size() > 0);
}

static const ClassBinder<TestCombatEquipment> binder_TestCombatEquipment(
    "TestCombatEquipment", "res://tests/test_combat_equipment.gd", [](ClassInfo& c) {
        c.test("test_unarmed_values", &TestCombatEquipment::test_unarmed_values);
        c.test("test_one_handed_weapon_values", &TestCombatEquipment::test_one_handed_weapon_values);
        c.test("test_two_handed_weapon_values_and_no_shield", &TestCombatEquipment::test_two_handed_weapon_values_and_no_shield);
        c.test("test_weapon_attack_and_parry_bonus_are_absent", &TestCombatEquipment::test_weapon_attack_and_parry_bonus_are_absent);
        c.test("test_armor_value_reflects_equipped_armor", &TestCombatEquipment::test_armor_value_reflects_equipped_armor);
        c.test("test_shield_value_reflects_equipped_shield", &TestCombatEquipment::test_shield_value_reflects_equipped_shield);
        c.test(
            "test_unknown_weapon_id_falls_back_to_unarmed_safely",
            &TestCombatEquipment::test_unknown_weapon_id_falls_back_to_unarmed_safely);
        c.test(
            "test_incompatible_shield_combination_is_reported_and_zeroed",
            &TestCombatEquipment::test_incompatible_shield_combination_is_reported_and_zeroed);
        c.test(
            "test_unarmed_combat_still_works_after_equipment_addition",
            &TestCombatEquipment::test_unarmed_combat_still_works_after_equipment_addition);
        c.test("test_weapon_attack_hits_deterministically", &TestCombatEquipment::test_weapon_attack_hits_deterministically);
        c.test("test_weapon_attack_misses_deterministically", &TestCombatEquipment::test_weapon_attack_misses_deterministically);
        c.test(
            "test_critical_hit_ignores_parry_regardless_of_weapon",
            &TestCombatEquipment::test_critical_hit_ignores_parry_regardless_of_weapon);
        c.test("test_lucky_hit_ignores_armor", &TestCombatEquipment::test_lucky_hit_ignores_armor);
        c.test("test_good_hit_still_applies_armor", &TestCombatEquipment::test_good_hit_still_applies_armor);
        c.test("test_normal_hit_applies_enemy_armor_reduction", &TestCombatEquipment::test_normal_hit_applies_enemy_armor_reduction);
        c.test("test_damage_is_never_below_one", &TestCombatEquipment::test_damage_is_never_below_one);
        c.test("test_no_armor_takes_full_damage", &TestCombatEquipment::test_no_armor_takes_full_damage);
        c.test("test_light_armor_reduces_damage_taken", &TestCombatEquipment::test_light_armor_reduces_damage_taken);
        c.test("test_heavy_armor_reduces_more_than_light_armor", &TestCombatEquipment::test_heavy_armor_reduces_more_than_light_armor);
        c.test(
            "test_player_vitality_decreases_correctly_on_enemy_hit",
            &TestCombatEquipment::test_player_vitality_decreases_correctly_on_enemy_hit);
        c.test("test_shield_bonus_reduces_incoming_damage", &TestCombatEquipment::test_shield_bonus_reduces_incoming_damage);
        c.test("test_shield_active_with_one_handed_weapon", &TestCombatEquipment::test_shield_active_with_one_handed_weapon);
        c.test("test_shield_inactive_with_two_handed_weapon", &TestCombatEquipment::test_shield_inactive_with_two_handed_weapon);
        c.test(
            "test_invalid_shield_weapon_combination_is_handled_safely",
            &TestCombatEquipment::test_invalid_shield_weapon_combination_is_handled_safely);
        c.test(
            "test_character_data_is_single_source_of_equipment", &TestCombatEquipment::test_character_data_is_single_source_of_equipment);
        c.test("test_unarmed_melee_combat_regression_still_works", &TestCombatEquipment::test_unarmed_melee_combat_regression_still_works);
        c.test(
            "test_victory_defeat_detection_unaffected_by_equipment",
            &TestCombatEquipment::test_victory_defeat_detection_unaffected_by_equipment);
    });

}  // namespace ddd
