// Uebersetzt aus tests/test_combat_experience.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_state.h"
#include "game/map/world_tile_types.h"
#include "game/progression/progression_catalog.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft die Erfahrungsgutschrift innerhalb des Kampfablaufs (Aufgabenstufe 2,
// siehe docs/progression_system_analysis.md). CombatState-Kampfmechanik
// selbst ist bereits in test_combat_attack.gd geprueft.
class TestCombatExperience : public McpTestSuite {
    DDD_CLASS(TestCombatExperience, McpTestSuite)
public:
    static constexpr Int TROLL_EXPERIENCE = 12;  // data/enemies/combat_enemy_stats.json Index TROLL

    String suite_name() override;
    Ref<CharacterData> _character(Int attack = 20, Int defense = 0);
    Ref<WorldEncounterData> _bridge_encounter(Int enemy_count = 1);
    Ref<CombatState> _combat(Int seed_value, Ref<CharacterData> character, Int enemy_count = 1);
    Ref<CombatAction> _attack_action(Ref<CombatState> combat);
    Ref<CombatState> _kill_single_enemy(Int seed_value, Ref<CharacterData> character);
    bool _messages_contain(TypedArray<String> messages, String keyword);
    void test_kill_grants_experience_reward_immediately();
    void test_defeated_enemy_is_tracked_exactly_once();
    void test_victory_message_reflects_already_credited_experience();
    void test_multiple_enemies_each_grant_experience_once();
    void test_crossing_threshold_makes_level_up_available_without_changing_level();
    void test_a_single_experience_point_is_singular();
    void test_every_other_amount_stays_plural();
};

String TestCombatExperience::suite_name() {
    return "combat_experience"_s;
}

Ref<CharacterData> TestCombatExperience::_character(Int attack, Int defense) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 1;
    character->experience = 0;
    character->attack = attack;
    character->defense = defense;
    character->strength = 10;
    character->vitality = 99;
    character->vitality_max = 99;
    return character;
}

Ref<WorldEncounterData> TestCombatExperience::_bridge_encounter(Int enemy_count) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("bridge_experience_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = enemy_count;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

Ref<CombatState> TestCombatExperience::_combat(Int seed_value, Ref<CharacterData> character, Int enemy_count) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(_bridge_encounter(enemy_count), rng);
    combat->character = character;
    for (Int i = 0, i_end = combat->enemy_actors.size(); i < i_end; ++i) {
        combat->enemy_actors[i]->position = combat->player_actor->position + Vector2i::RIGHT;
    }
    return combat;
}

Ref<CombatAction> TestCombatExperience::_attack_action(Ref<CombatState> combat) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::MELEE_ATTACK;
    action->direction = Vector2i::RIGHT;
    action->source_position = combat->player_actor->position;
    action->target_position = combat->player_actor->position + Vector2i::RIGHT;
    return action;
}

Ref<CombatState> TestCombatExperience::_kill_single_enemy(Int seed_value, Ref<CharacterData> character) {
    Ref<CombatState> combat = _combat(seed_value, character, 1);
    combat->enemy_actors[0]->current_vitality = 1;
    combat->apply_player_action(_attack_action(combat));
    return combat;
}

bool TestCombatExperience::_messages_contain(TypedArray<String> messages, String keyword) {
    for (String message : messages) {
        if (message.contains(keyword)) {
            return true;
        }
    }
    return false;
}

void TestCombatExperience::test_kill_grants_experience_reward_immediately() {
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character();
        Ref<CombatState> combat = _kill_single_enemy(seed_value, character);
        if (combat->enemy_actors.is_empty()) {
            assert_eq(
                character->experience, TROLL_EXPERIENCE, "Erfahrung wird sofort bei Toetung gutgeschrieben (Analyse Abschnitt 1.1)"_s);
            assert_eq(combat->total_experience_awarded, TROLL_EXPERIENCE);
            found = true;
            break;
        }
    }
    assert_true(found, "innerhalb von 300 Seeds muss ein toedlicher Treffer auftreten"_s);
}

void TestCombatExperience::test_defeated_enemy_is_tracked_exactly_once() {
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character();
        Ref<CombatState> combat = _kill_single_enemy(seed_value, character);
        if (combat->enemy_actors.is_empty()) {
            assert_eq(combat->defeated_enemy_ids.size(), 1);
            assert_eq(combat->defeated_enemy_ids[0], "enemy_0"_s);
            found = true;
            break;
        }
    }
    assert_true(found);
}

void TestCombatExperience::test_victory_message_reflects_already_credited_experience() {
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character();
        Ref<CombatState> combat = _kill_single_enemy(seed_value, character);
        if (combat->victory) {
            // Bei Sieg ist die Erfahrung bereits gutgeschrieben (kein separater
            // Vergabeschritt beim Sieg, siehe Analyse Abschnitt 1.1).
            assert_eq(character->experience, TROLL_EXPERIENCE);
            found = true;
            break;
        }
    }
    assert_true(found);
}

// Gegner mit 1 Vitalitaet sind originalgetreu bereits im Fluchtzustand
// (<= 20 % Restvitalitaet, siehe docs/combat_message_flow_analysis.md
// Abschnitt 6) und koennen das Kampffeld verlassen, bevor der Spieler sie
// toetet -- ein geflohener Gegner verschwindet OHNE Erfahrung. Deshalb wird
// hier ueber Seeds ein Durchlauf gesucht, in dem tatsaechlich beide Gegner
// getoetet wurden; die eigentliche Aussage (jeder Gegner zahlt genau einmal)
// bleibt unveraendert.
void TestCombatExperience::test_multiple_enemies_each_grant_experience_once() {
    bool found = false;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<CharacterData> character = _character(20, 0);
        Ref<CombatState> combat = _combat(seed_value, character, 2);
        for (Ref<CombatActorState> enemy : combat->enemy_actors) {
            enemy->current_vitality = 1;
        }
        Int guard = 0;
        while (!combat->enemy_actors.is_empty() && guard < 20) {
            combat->apply_player_action(_attack_action(combat));
            guard += 1;
        }
        if (!combat->enemy_actors.is_empty() || combat->defeated_enemy_ids.size() != 2) {
            continue;
        }
        assert_eq(character->experience, TROLL_EXPERIENCE * 2);
        assert_eq(combat->total_experience_awarded, TROLL_EXPERIENCE * 2);
        found = true;
        break;
    }
    assert_true(found, "innerhalb von 200 Seeds muessen beide Gegner getoetet (nicht geflohen) werden"_s);
}

// Ueberschreiten einer Schwelle im Kampf macht einen Aufstieg nur ERKENNBAR
// (ProgressionCatalog.can_level_up()) -- die Stufe selbst aendert sich nicht
// automatisch, das bleibt dem kuenftigen Koenig-NPC vorbehalten (siehe
// docs/progression_system_analysis.md Abschnitt 3).
void TestCombatExperience::test_crossing_threshold_makes_level_up_available_without_changing_level() {
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = _character();
        character->experience = 90;  // 10 Punkte vor der Schwelle bei 100
        Ref<CombatState> combat = _kill_single_enemy(seed_value, character);
        if (combat->enemy_actors.is_empty()) {
            assert_eq(character->experience, 102);
            assert_eq(character->level, 1, "kein automatischer Aufstieg im Kampf"_s);
            assert_true(ProgressionCatalog::can_level_up(character), "Aufstieg ist erkennbar verfuegbar"_s);
            found = true;
            break;
        }
    }
    assert_true(found);
}

// Abweichung Nr. 144. Das Original schreibt die Singularform nicht als
// eigenen Text, sondern korrigiert die Anzeige:
//
//     twna  535 …PRINTMID$(STR$(L),2)" PUNKTE.";:IFL=1THENPRINT"{9D}{9D}. ";
//     twnm 13115 IFL=1THENPRINT"{9D}{9D}. ";
//
// Zwei `{9D}` (CRSR LEFT) fahren auf das `E` zurueck, `". "` ueberschreibt
// `E.` mit `. ` -- auf dem Bildschirm steht `1 PUNKT.`. Der Port kannte
// ausnahmslos den Plural.
void TestCombatExperience::test_a_single_experience_point_is_singular() {
    assert_eq(CombatState::experience_points_line(1), "1 PUNKT."_s);
}

// Das bewegliche Pruefmass: die Korrektur greift NUR bei genau eins.
// `IFL=1` ist eine Gleichheit, keine Schwelle -- 0 und 2 bleiben Plural.
// Ohne diesen Gegenfall waere der Test darueber auch dann gruen, wenn der
// Port jede Zahl in den Singular setzte.
void TestCombatExperience::test_every_other_amount_stays_plural() {
    for (Int amount : array_of<Int>({0, 2, 3, 11, 100})) {
        assert_eq(CombatState::experience_points_line(amount), "%d PUNKTE."_s % amount, "IFL=1 ist eine Gleichheit, keine Schwelle"_s);
    }
}

static const ClassBinder<TestCombatExperience> binder_TestCombatExperience(
    "TestCombatExperience", "res://tests/test_combat_experience.gd", [](ClassInfo& c) {
        c.test("test_kill_grants_experience_reward_immediately", &TestCombatExperience::test_kill_grants_experience_reward_immediately);
        c.test("test_defeated_enemy_is_tracked_exactly_once", &TestCombatExperience::test_defeated_enemy_is_tracked_exactly_once);
        c.test(
            "test_victory_message_reflects_already_credited_experience",
            &TestCombatExperience::test_victory_message_reflects_already_credited_experience);
        c.test("test_multiple_enemies_each_grant_experience_once", &TestCombatExperience::test_multiple_enemies_each_grant_experience_once);
        c.test(
            "test_crossing_threshold_makes_level_up_available_without_changing_level",
            &TestCombatExperience::test_crossing_threshold_makes_level_up_available_without_changing_level);
        c.test("test_a_single_experience_point_is_singular", &TestCombatExperience::test_a_single_experience_point_is_singular);
        c.test("test_every_other_amount_stays_plural", &TestCombatExperience::test_every_other_amount_stays_plural);
    });

}  // namespace ddd
