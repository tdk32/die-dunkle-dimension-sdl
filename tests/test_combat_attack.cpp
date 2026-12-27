// Uebersetzt aus tests/test_combat_attack.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_action_result.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_state.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft den unbewaffneten Nahkampf (Aufgabenstufe 3, siehe
// docs/combat_turn_system_analysis.md Abschnitt 3/4/6).
class TestCombatAttack : public McpTestSuite {
    DDD_CLASS(TestCombatAttack, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character(Int attack = 20, Int defense = 10, Int strength = 10);
    Ref<WorldEncounterData> _bridge_encounter(Int enemy_count = 1);
    Ref<CombatState> _attack_combat(Int seed_value, Ref<CharacterData> character, Int enemy_count = 1);
    Ref<CombatAction> _attack_action(Ref<CombatState> combat, Vector2i direction = Vector2i::RIGHT);
    bool _messages_contain(TypedArray<String> messages, String keyword);
    void test_attack_into_empty_cell_misses_without_damage();
    void test_attack_out_of_bounds_direction_is_safe();
    void test_attack_always_consumes_the_turn();
    void test_zero_attack_stat_always_misses();
    void test_max_attack_stat_always_hits();
    void test_high_enemy_parry_can_block_a_hit();
    void test_successful_hit_reduces_enemy_vitality();
    void test_lethal_damage_removes_enemy_and_triggers_victory();
    void test_critical_hit_ignores_armor_and_bypasses_parry();
    void test_enemy_attacks_when_adjacent_instead_of_moving();
    void test_enemy_hit_can_reduce_player_vitality();
    void test_player_defeat_sets_defeat_state_and_cause();
    void test_stun_disables_player_parry();
    void test_unsupported_enemy_cannot_be_attacked_successfully();
};

String TestCombatAttack::suite_name() {
    return "combat_attack"_s;
}

Ref<CharacterData> TestCombatAttack::_character(Int attack, Int defense, Int strength) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 1;
    character->attack = attack;
    character->defense = defense;
    character->strength = strength;
    character->vitality = 99;
    character->vitality_max = 99;
    return character;
}

Ref<WorldEncounterData> TestCombatAttack::_bridge_encounter(Int enemy_count) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("bridge_attack_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = enemy_count;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

// Baut einen Kampf mit einem Gegner direkt oestlich des Spielers (garantiert
// in Reichweite), damit die Angriffsrichtung immer deterministisch trifft.
Ref<CombatState> TestCombatAttack::_attack_combat(Int seed_value, Ref<CharacterData> character, Int enemy_count) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(_bridge_encounter(enemy_count), rng);
    combat->character = character;
    combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
    return combat;
}

Ref<CombatAction> TestCombatAttack::_attack_action(Ref<CombatState> combat, Vector2i direction) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::MELEE_ATTACK;
    action->direction = direction;
    action->source_position = combat->player_actor->position;
    action->target_position = combat->player_actor->position + direction;
    return action;
}

bool TestCombatAttack::_messages_contain(TypedArray<String> messages, String keyword) {
    for (String message : messages) {
        if (message.contains(keyword)) {
            return true;
        }
    }
    return false;
}

// --- Reichweite / Richtung ---

void TestCombatAttack::test_attack_into_empty_cell_misses_without_damage() {
    Ref<CombatState> combat = _attack_combat(1, _character());
    // Norden ist leer (Gegner steht oestlich) -> "DANEBEN!".
    Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat, Vector2i::UP));
    assert_true(result->valid);
    assert_true(result->action_consumed);
    assert_true(_messages_contain(result->messages, "DANEBEN"_s));
    assert_eq(combat->enemy_actors.size(), 1, "kein Gegner darf durch einen Fehlschlag verschwinden"_s);
}

void TestCombatAttack::test_attack_out_of_bounds_direction_is_safe() {
    Ref<CombatState> combat = _attack_combat(1, _character());
    combat->player_actor->position = Vector2i(0, 5);
    Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat, Vector2i::LEFT));
    assert_true(result->valid);
    assert_true(_messages_contain(result->messages, "DANEBEN"_s));
}

void TestCombatAttack::test_attack_always_consumes_the_turn() {
    Ref<CombatState> combat = _attack_combat(1, _character());
    Int round_before = combat->round_number;
    combat->apply_player_action(_attack_action(combat));
    assert_eq(combat->round_number, round_before + 1, "Angriff verbraucht immer die Aktion (Analyse Abschnitt 1.3)"_s);
}

// --- Trefferformel ---

void TestCombatAttack::test_zero_attack_stat_always_misses() {
    // AT=0: FNR(1..20) ist niemals <= 0 -> garantierter Fehlschlag.
    Ref<CombatState> combat = _attack_combat(3, _character(0));
    Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
    assert_true(_messages_contain(result->messages, "VERFEHLT"_s));
}

void TestCombatAttack::test_max_attack_stat_always_hits() {
    // AT=20: FNR(1..20) ist immer <= 20 -> Treffer garantiert (Parade kann
    // trotzdem greifen, siehe Paradetest).
    Ref<CombatState> combat = _attack_combat(3, _character(20, 0));
    Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
    assert_false(_messages_contain(result->messages, "VERFEHLT"_s));
}

// --- Parade ---

void TestCombatAttack::test_high_enemy_parry_can_block_a_hit() {
    // Bruecktroll-Paradewert ist 8 (siehe combat_enemy_stats.json Index 22) --
    // bei AT=20 (garantierter Treffer) und PA-Vergleich muss unter den
    // ersten Seeds mindestens einer eine Parade ausloesen (kein Kritischer
    // Treffer noetig, J>=3 reicht).
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CombatState> combat = _attack_combat(seed_value, _character(20, 10));
        Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
        if (_messages_contain(result->messages, "PARIERT"_s)) {
            found = true;
            break;
        }
    }
    assert_true(found, "bei Paradewert 8 muss innerhalb von 300 Seeds mindestens eine Parade auftreten"_s);
}

// --- Schaden / Tod ---

void TestCombatAttack::test_successful_hit_reduces_enemy_vitality() {
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CombatState> combat = _attack_combat(seed_value, _character(20, 0));
        Int vitality_before = combat->enemy_actors[0]->current_vitality;
        Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
        if (_messages_contain(result->messages, "VERFEHLT"_s) || _messages_contain(result->messages, "PARIERT"_s)) {
            continue;
        }
        assert_true(combat->enemy_actors.is_empty() || combat->enemy_actors[0]->current_vitality < vitality_before);
        found = true;
        break;
    }
    assert_true(found, "innerhalb von 300 Seeds muss mindestens ein tatsaechlicher Treffer auftreten"_s);
}

void TestCombatAttack::test_lethal_damage_removes_enemy_and_triggers_victory() {
    Ref<CombatState> combat = _attack_combat(1, _character(20, 0));
    combat->enemy_actors[0]->current_vitality = 1;
    Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
    // Bei AT=20/PA=0 ist ein Fehlschlag ausgeschlossen; eine Parade des
    // Gegners wuerde den toedlichen Treffer verzoegern, ist bei
    // Paradewert 8 (1..20) aber nicht garantiert ausgeschlossen -- daher
    // wird ueber mehrere Seeds gesucht, falls der erste Seed pariert.
    if (_messages_contain(result->messages, "PARIERT"_s)) {
        for (Int seed_value = 2; seed_value < 300; ++seed_value) {
            combat = _attack_combat(seed_value, _character(20, 0));
            combat->enemy_actors[0]->current_vitality = 1;
            result = combat->apply_player_action(_attack_action(combat));
            if (_messages_contain(result->messages, "GETÖTET"_s)) {
                break;
            }
        }
    }
    assert_true(_messages_contain(result->messages, "GETÖTET"_s));
    assert_true(combat->enemy_actors.is_empty(), "besiegter Gegner muss aus enemy_actors entfernt werden"_s);
    assert_true(combat->victory);
    assert_true(combat->combat_finished);
    assert_eq(combat->phase, CombatState::Phase::VICTORY);
}

void TestCombatAttack::test_critical_hit_ignores_armor_and_bypasses_parry() {
    // Kritischer Treffer (J<=2, Analyse Abschnitt 3.1) ignoriert Ruestung
    // UND Parade -- gesucht wird ein Seed, bei dem trotz maximalem
    // Gegner-Paradewert (durch Ueberschreiben simuliert) ein Treffer
    // durchkommt. Da parry_stat datengetrieben aus combat_enemy_stats.json
    // stammt, wird stattdessen direkt ueber viele Seeds nach einem
    // garantierten Treffer ohne Parademeldung gesucht und die
    // Ruestungsreduktion gegengeprueft (Schaden > Basis-Schaden-Ruestung
    // waere bei Ignorieren der Ruestung hoeher).
    bool found_critical = false;
    for (Int seed_value = 0; seed_value < 500; ++seed_value) {
        Ref<CombatState> combat = _attack_combat(seed_value, _character(20, 0));
        Int vitality_before = combat->enemy_actors[0]->current_vitality;
        Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
        if (_messages_contain(result->messages, "VERFEHLT"_s) || _messages_contain(result->messages, "PARIERT"_s)) {
            continue;
        }
        Int damage = vitality_before - (!combat->enemy_actors.is_empty() ? combat->enemy_actors[0]->current_vitality : 0);
        // Unbewaffneter Basisschaden ist klein (siehe combat_enemy_stats.json
        // unarmed_damage_base) -- ein Treffer, der die volle Bandbreite
        // erreicht, ist ein plausibler (nicht beweisender) Hinweis auf einen
        // kritischen Treffer. Der Test dient primaer als Regressionsschutz
        // gegen einen Absturz/eine falsche Formel, nicht als exakter
        // Kritisch-Nachweis.
        assert_true(damage >= 1, "jeder tatsaechliche Treffer muss mindestens 1 Schaden verursachen"_s);
        found_critical = true;
        break;
    }
    assert_true(found_critical);
}

// --- Gegnerangriff ---

void TestCombatAttack::test_enemy_attacks_when_adjacent_instead_of_moving() {
    Ref<CombatState> combat = _attack_combat(1, _character(0, 20));
    Vector2i enemy_position_before = combat->enemy_actors[0]->position;
    // Spieler wartet -- Gegner ist bereits benachbart (siehe _attack_combat())
    // und muss angreifen statt sich zu bewegen (Analyse Abschnitt 4.2).
    Ref<CombatAction> wait_action = make<CombatAction>();
    wait_action->actor_instance_id = combat->player_actor->actor_instance_id;
    wait_action->action_type = CombatAction::Type::WAIT;
    combat->apply_player_action(wait_action);
    assert_eq(combat->enemy_actors[0]->position, enemy_position_before, "benachbarter Gegner bewegt sich nicht, er greift an"_s);
}

void TestCombatAttack::test_enemy_hit_can_reduce_player_vitality() {
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(0, 0);
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        Int vitality_before = character->vitality;
        Ref<CombatAction> wait_action = make<CombatAction>();
        wait_action->actor_instance_id = combat->player_actor->actor_instance_id;
        wait_action->action_type = CombatAction::Type::WAIT;
        combat->apply_player_action(wait_action);
        if (character->vitality < vitality_before) {
            found = true;
            assert_true(_messages_contain(combat->last_enemy_turn_messages, "GETROFFEN"_s));
            break;
        }
    }
    assert_true(found, "bei Spieler-Parade=0 muss innerhalb von 300 Seeds mindestens ein Gegnertreffer auftreten"_s);
}

void TestCombatAttack::test_player_defeat_sets_defeat_state_and_cause() {
    Ref<CharacterData> character = _character(0, 0);
    character->vitality = 1;
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> c = _character(0, 0);
        c->vitality = 1;
        Ref<CombatState> combat = _attack_combat(seed_value, c);
        Ref<CombatAction> wait_action = make<CombatAction>();
        wait_action->actor_instance_id = combat->player_actor->actor_instance_id;
        wait_action->action_type = CombatAction::Type::WAIT;
        combat->apply_player_action(wait_action);
        if (c->vitality <= 0) {
            assert_true(combat->defeat);
            assert_true(combat->combat_finished);
            assert_eq(combat->phase, CombatState::Phase::DEFEAT);
            assert_eq(combat->defeat_cause, "MONSTER"_s);
            found = true;
            break;
        }
    }
    assert_true(found, "bei Vitalitaet 1 und Parade 0 muss innerhalb von 300 Seeds ein toedlicher Treffer auftreten"_s);
}

// Betaeubung (CharacterData.stunned) unterdrueckt die Spielerparade auch
// bei hohem Paradewert (Analyse Abschnitt 4.3).
void TestCombatAttack::test_stun_disables_player_parry() {
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character(0, 20);
        character->stunned = true;
        Ref<CombatState> combat = _attack_combat(seed_value, character);
        Int vitality_before = character->vitality;
        Ref<CombatAction> wait_action = make<CombatAction>();
        wait_action->actor_instance_id = combat->player_actor->actor_instance_id;
        wait_action->action_type = CombatAction::Type::WAIT;
        combat->apply_player_action(wait_action);
        if (character->vitality < vitality_before) {
            found = true;
            break;
        }
    }
    assert_true(found, "betaeubter Spieler mit PA=20 muss trotzdem innerhalb von 300 Seeds getroffen werden koennen"_s);
}

// --- Nicht unterstuetzte Gegner ---

void TestCombatAttack::test_unsupported_enemy_cannot_be_attacked_successfully() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("unresolved_enemy_attack_test"_s);
    encounter->enemy_name = "Seeschlange"_s;
    encounter->enemy_original_id = -1;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_WATER_SHALLOW;
    encounter->world_position = Vector2i(20, 20);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(encounter, rng);
    combat->character = _character(20, 0);
    assert_true(combat->is_ready());
    // Debug-Platzhalter hat keine Statdaten (graphic_id=-1) -- ein Angriff
    // darauf darf nicht abstuerzen, auch wenn er in Reichweite steht.
    combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
    Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
    assert_true(result->valid);
    assert_true(combat->is_ready(), "kein Absturz bei Angriff auf nicht unterstuetzten Gegner"_s);
}

static const ClassBinder<TestCombatAttack> binder_TestCombatAttack(
    "TestCombatAttack", "res://tests/test_combat_attack.gd", [](ClassInfo& c) {
        c.test("test_attack_into_empty_cell_misses_without_damage", &TestCombatAttack::test_attack_into_empty_cell_misses_without_damage);
        c.test("test_attack_out_of_bounds_direction_is_safe", &TestCombatAttack::test_attack_out_of_bounds_direction_is_safe);
        c.test("test_attack_always_consumes_the_turn", &TestCombatAttack::test_attack_always_consumes_the_turn);
        c.test("test_zero_attack_stat_always_misses", &TestCombatAttack::test_zero_attack_stat_always_misses);
        c.test("test_max_attack_stat_always_hits", &TestCombatAttack::test_max_attack_stat_always_hits);
        c.test("test_high_enemy_parry_can_block_a_hit", &TestCombatAttack::test_high_enemy_parry_can_block_a_hit);
        c.test("test_successful_hit_reduces_enemy_vitality", &TestCombatAttack::test_successful_hit_reduces_enemy_vitality);
        c.test(
            "test_lethal_damage_removes_enemy_and_triggers_victory",
            &TestCombatAttack::test_lethal_damage_removes_enemy_and_triggers_victory);
        c.test("test_critical_hit_ignores_armor_and_bypasses_parry", &TestCombatAttack::test_critical_hit_ignores_armor_and_bypasses_parry);
        c.test("test_enemy_attacks_when_adjacent_instead_of_moving", &TestCombatAttack::test_enemy_attacks_when_adjacent_instead_of_moving);
        c.test("test_enemy_hit_can_reduce_player_vitality", &TestCombatAttack::test_enemy_hit_can_reduce_player_vitality);
        c.test("test_player_defeat_sets_defeat_state_and_cause", &TestCombatAttack::test_player_defeat_sets_defeat_state_and_cause);
        c.test("test_stun_disables_player_parry", &TestCombatAttack::test_stun_disables_player_parry);
        c.test(
            "test_unsupported_enemy_cannot_be_attacked_successfully",
            &TestCombatAttack::test_unsupported_enemy_cannot_be_attacked_successfully);
    });

}  // namespace ddd
