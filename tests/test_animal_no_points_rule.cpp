// Uebersetzt aus tests/test_animal_no_points_rule.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_action_result.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_state.h"
#include "game/dungeon3d/dungeon_combat_state.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Die Tierregel der G64-Auflage (Nutzerentscheidung 2026-08-20, Beleg in
// docs/original_edition_comparison.md Abschnitt 3.2): ein getoetetes Tier
// bringt **keine** Punkte -- die Golden-Disk-Linie, der der Port bis dahin
// folgte, zog statt dessen welche ab ("ABZUG!").
//
// Vier Toetungspfade, drei verschiedene Ausgaben:
//
//   Nahkampf/Weltkarte  twna 536 -> 607   "KEINE PUNKTE, DA"/"ES EIN TIER WAR."
//   Dungeon             twnm/twnp 13101/2 "KEINE PUNKTE,"/"DA ES EIN TIER"/"WAR."
//   MAG. BOMBE          twna 619-621      "<NAME>"/"0 PUNKTE."
//   TOTENBANN           twna 334-335      volle Punkte -- keine Tierpruefung
//
// Jeder Fall hat seine Gegenprobe mit einem Nicht-Tier daneben, damit die
// Suite eine Regel prueft und nicht einen eingefrorenen Wert.
class TestAnimalNoPointsRule : public McpTestSuite {
    DDD_CLASS(TestAnimalNoPointsRule, McpTestSuite)
public:
    static constexpr Int TOTENBANN = 8;
    static constexpr Int MAG_BOMBE = 16;
    static constexpr Int ZOMBIE_ORIGINAL_ID = 28;
    static constexpr Int DUNGEON_GOBLIN = 1;
    static constexpr Int DUNGEON_SANDVIPER = 4;  // xp_sign_positive: false -- Tierkennung
    static constexpr Int ANIMAL_EXPERIENCE = 8;

    String suite_name() override;
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    Ref<WorldEncounterData> _bridge_encounter();
    Ref<CombatMapData> _open_map();
    Ref<CharacterData> _character(TypedArray<Int> spell_ids = TypedArray<Int>());
    Ref<CombatState> _combat(Int seed_value, TypedArray<Int> spell_ids = TypedArray<Int>());
    void _make_animal(Ref<CombatState> combat, bool is_animal);
    Ref<CombatAction> _attack_action(Ref<CombatState> combat);
    Ref<CombatAction> _cast_action(Ref<CombatState> combat, Int spell_id);
    Dictionary _kill_by_melee(bool is_animal);
    void test_melee_kill_of_an_animal_replaces_the_points_line();
    void test_melee_kill_of_an_animal_grants_no_experience();
    void test_melee_kill_of_a_non_animal_still_pays_its_points();
    Dictionary _mag_bombe_kill(bool is_animal);
    void test_mag_bombe_prints_zero_points_for_an_animal();
    void test_mag_bombe_pays_full_points_for_a_non_animal();
    void test_totenbann_pays_full_points_even_for_an_animal();
    Dictionary _dungeon_kill(Int monster_index);
    void test_dungeon_kill_of_an_animal_shows_three_original_lines();
    void test_dungeon_kill_of_a_non_animal_still_shows_the_points_line();
};

String TestAnimalNoPointsRule::suite_name() {
    return "animal_no_points_rule"_s;
}

// --- Fixtures ---------------------------------------------------------------

Ref<RandomNumberGenerator> TestAnimalNoPointsRule::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<WorldEncounterData> TestAnimalNoPointsRule::_bridge_encounter() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("animal_rule_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

Ref<CombatMapData> TestAnimalNoPointsRule::_open_map() {
    Ref<CombatMapData> map_data = make<CombatMapData>();
    TypedArray<PackedInt32Array> tiles;
    for (Int _y = 0, y_end = map_data->height; _y < y_end; ++_y) {
        PackedInt32Array row;
        for (Int _x = 0, x_end = map_data->width; _x < x_end; ++_x) {
            row.append(3);
        }
        tiles.append(row);
    }
    map_data->tiles = tiles;
    map_data->map_variant_id = "test_open_field"_s;
    map_data->source_type = "fixed_template"_s;
    map_data->player_spawn_candidates = array_of<Vector2i>({Vector2i(5, 5)});
    map_data->enemy_spawn_candidates = array_of<Vector2i>({Vector2i(5, 5)});
    return map_data;
}

Ref<CharacterData> TestAnimalNoPointsRule::_character(TypedArray<Int> spell_ids) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 1;
    character->experience = 0;
    character->attack = 20;
    character->defense = 0;
    character->intelligence = 5;
    character->charisma = 20;
    character->strength = 10;
    character->vitality = 99;
    character->vitality_max = 99;
    character->astral_energy = 100;
    character->astral_energy_max = 100;
    character->known_spell_ids = spell_ids;
    for (Int ingredient_id = 0; ingredient_id < 8; ++ingredient_id) {
        character->set_ingredient_quantity(ingredient_id, 9);
    }
    return character;
}

Ref<CombatState> TestAnimalNoPointsRule::_combat(Int seed_value, TypedArray<Int> spell_ids) {
    Ref<CombatState> combat = make<CombatState>();
    [&] {
        const Ref<WorldEncounterData> part1 = _bridge_encounter();
        const Ref<RandomNumberGenerator> part2 = _rng(seed_value);
        return combat->initialize_from_encounter(part1, part2);
    }();
    assert_true(combat->is_ready(), "Kampf muss erfolgreich initialisiert sein"_s);
    combat->map_data = _open_map();
    combat->character = _character(spell_ids);
    combat->player_actor->position = Vector2i(5, 5);
    Ref<CombatActorState> enemy = combat->enemy_actors[0];
    enemy->metadata.set("parry_stat"_s, 0);
    enemy->metadata.set("armor"_s, 0);
    enemy->metadata.set("experience_reward"_s, ANIMAL_EXPERIENCE);
    return combat;
}

void TestAnimalNoPointsRule::_make_animal(Ref<CombatState> combat, bool is_animal) {
    combat->enemy_actors[0]->metadata.set("category"_s, is_animal ? 0 : 1);
}

Ref<CombatAction> TestAnimalNoPointsRule::_attack_action(Ref<CombatState> combat) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::MELEE_ATTACK;
    action->direction = Vector2i::RIGHT;
    action->source_position = combat->player_actor->position;
    action->target_position = combat->player_actor->position + Vector2i::RIGHT;
    return action;
}

Ref<CombatAction> TestAnimalNoPointsRule::_cast_action(Ref<CombatState> combat, Int spell_id) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::CAST_SPELL;
    action->spell_id = spell_id;
    action->source_position = combat->player_actor->position;
    action->target_position = combat->player_actor->position;
    return action;
}

// Fuehrt Nahkampfangriffe aus, bis einer den Gegner toetet, und liefert die
// Meldungen dieses Zuges (leeres Dictionary, falls keiner der Seeds toetet).
Dictionary TestAnimalNoPointsRule::_kill_by_melee(bool is_animal) {
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CombatState> combat = _combat(seed_value);
        _make_animal(combat, is_animal);
        combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
        combat->enemy_actors[0]->current_vitality = 1;
        Ref<CombatActionResult> result = combat->apply_player_action(_attack_action(combat));
        if (!result->messages.has("GETÖTET!"_s)) {
            continue;
        }
        return dict({{"messages"_s, result->messages}, {"combat"_s, combat}});
    }
    return Dictionary();
}

// --- Nahkampf auf der Weltkarte (twna 536 -> 607) ----------------------------

void TestAnimalNoPointsRule::test_melee_kill_of_an_animal_replaces_the_points_line() {
    Dictionary killed = _kill_by_melee(true);
    assert_false(killed.is_empty(), "toedlicher Treffer muss innerhalb von 300 Seeds auftreten"_s);
    TypedArray<String> messages = killed["messages"_s].to<TypedArray<String>>();
    Int index = messages.find("GETÖTET!"_s);
    assert_eq(messages[index + 1], ""_s, "Leerzeile aus Z. 535"_s);
    assert_eq(messages[index + 2], "DU ERHÄLST"_s);
    assert_eq(messages[index + 3], "KEINE PUNKTE, DA"_s, "Z. 607, erste Fensterzeile"_s);
    assert_eq(messages[index + 4], "ES EIN TIER WAR."_s, "Z. 607 nach SPC(24)"_s);
    for (String message : messages) {
        assert_false(message.ends_with("PUNKTE."_s), "das CRSR UP in Z. 607 ueberschreibt die Punktezeile"_s);
        assert_false(message == "ABZUG!"_s, "die G64 zieht nichts ab -- sie gibt nichts"_s);
    }
}

void TestAnimalNoPointsRule::test_melee_kill_of_an_animal_grants_no_experience() {
    Dictionary killed = _kill_by_melee(true);
    assert_false(killed.is_empty());
    Ref<CombatState> combat = killed["combat"_s].to<CombatState>();
    assert_eq(combat->total_experience_awarded, 0);
    assert_eq(combat->character->experience, 0);
}

void TestAnimalNoPointsRule::test_melee_kill_of_a_non_animal_still_pays_its_points() {
    Dictionary killed = _kill_by_melee(false);
    assert_false(killed.is_empty());
    TypedArray<String> messages = killed["messages"_s].to<TypedArray<String>>();
    Int index = messages.find("GETÖTET!"_s);
    assert_eq(messages[index + 3], "%d PUNKTE."_s % ANIMAL_EXPERIENCE);
    Ref<CombatState> combat = killed["combat"_s].to<CombatState>();
    assert_eq(combat->total_experience_awarded, ANIMAL_EXPERIENCE);
}

// --- MAG. BOMBE (G64 twna 385 -> 619-621) -----------------------------------

Dictionary TestAnimalNoPointsRule::_mag_bombe_kill(bool is_animal) {
    Ref<CombatState> combat = _combat(1, array_of<Int>({MAG_BOMBE}));
    _make_animal(combat, is_animal);
    Ref<CombatActorState> enemy = combat->enemy_actors[0];
    enemy->position = Vector2i(8, 5);
    enemy->vitality_max = 20;
    enemy->current_vitality = 20;
    Ref<CombatActionResult> result = combat->apply_player_action(_cast_action(combat, MAG_BOMBE));
    assert_true(combat->enemy_actors.is_empty(), "20 Schaden toeten den Gegner mit 20 Vitalitaet"_s);
    return dict({{"messages"_s, result->messages}, {"combat"_s, combat}});
}

void TestAnimalNoPointsRule::test_mag_bombe_prints_zero_points_for_an_animal() {
    Dictionary killed = _mag_bombe_kill(true);
    TypedArray<String> messages = killed["messages"_s].to<TypedArray<String>>();
    // Z. 620 setzt L VOR der Ausgabe auf 0 -- die Zeile bleibt stehen, der
    // Wert darin wird null. Kein Sondertext wie im Nahkampf.
    assert_true(messages.has("0 PUNKTE."_s), "Z. 621 druckt den auf 0 gesetzten Wert"_s);
    assert_false(messages.has("ABZUG!"_s));
    assert_false(messages.has("KEINE PUNKTE, DA"_s));
    Ref<CombatState> combat = killed["combat"_s].to<CombatState>();
    assert_eq(combat->total_experience_awarded, 0);
}

void TestAnimalNoPointsRule::test_mag_bombe_pays_full_points_for_a_non_animal() {
    Dictionary killed = _mag_bombe_kill(false);
    TypedArray<String> messages = killed["messages"_s].to<TypedArray<String>>();
    assert_true(messages.has("%d PUNKTE."_s % ANIMAL_EXPERIENCE));
    Ref<CombatState> combat = killed["combat"_s].to<CombatState>();
    assert_eq(combat->total_experience_awarded, ANIMAL_EXPERIENCE);
}

// --- TOTENBANN (twna 334-335, in BEIDEN Auflagen ohne Tierpruefung) ----------

void TestAnimalNoPointsRule::test_totenbann_pays_full_points_even_for_an_animal() {
    Ref<CombatState> combat = _combat(1, array_of<Int>({TOTENBANN}));
    _make_animal(combat, true);
    Ref<CombatActorState> enemy = combat->enemy_actors[0];
    enemy->original_enemy_id = ZOMBIE_ORIGINAL_ID;
    enemy->position = Vector2i(3, 3);
    Ref<CombatActionResult> result = combat->apply_player_action(_cast_action(combat, TOTENBANN));
    assert_true(combat->enemy_actors.is_empty(), "TOTENBANN toetet den ZOMBIE sofort"_s);
    assert_true(result->messages.has("%d PUNKTE."_s % ANIMAL_EXPERIENCE), "Z. 335 kennt keine Tierpruefung"_s);
    assert_false(result->messages.has("ABZUG!"_s));
    assert_eq(combat->total_experience_awarded, ANIMAL_EXPERIENCE);
}

// --- Dungeon (twnm/twnp 13101/13102) ----------------------------------------

Dictionary TestAnimalNoPointsRule::_dungeon_kill(Int monster_index) {
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CharacterData> character = make<CharacterData>();
        character->character_name = "TESTHELD"_s;
        character->level = 3;
        character->attack = 20;
        character->defense = 0;
        character->strength = 10;
        character->vitality = 200;
        character->vitality_max = 200;
        character->food = 40;
        Ref<DungeonCombatState> state = make<DungeonCombatState>();
        assert_true(state->initialize(monster_index, character, 3, _rng(seed_value)));
        state->monster_vitality = 1;
        TypedArray<String> messages = state->attack();
        if (!messages.has("GETÖTET!"_s)) {
            continue;
        }
        return dict({{"messages"_s, messages}, {"state"_s, state}, {"character"_s, character}});
    }
    return Dictionary();
}

void TestAnimalNoPointsRule::test_dungeon_kill_of_an_animal_shows_three_original_lines() {
    Dictionary killed = _dungeon_kill(DUNGEON_SANDVIPER);
    assert_false(killed.is_empty(), "toedlicher Treffer muss innerhalb von 300 Seeds auftreten"_s);
    TypedArray<String> messages = killed["messages"_s].to<TypedArray<String>>();
    Int index = messages.find("GETÖTET!"_s);
    assert_eq(messages[index + 2], "DU ERHÄLST"_s);
    assert_eq(messages[index + 3], "KEINE PUNKTE,"_s, "Z. 13101"_s);
    assert_eq(messages[index + 4], "DA ES EIN TIER"_s, "Z. 13101"_s);
    assert_eq(messages[index + 5], "WAR."_s, "Z. 13102"_s);
    for (String message : messages) {
        assert_false(message.ends_with("PUNKTE."_s), "Z. 13102 springt mit GOTO13130 an Z. 13110 vorbei"_s);
    }
    Ref<DungeonCombatState> state = killed["state"_s].to<DungeonCombatState>();
    assert_eq(state->experience_awarded, 0);
    assert_eq(state->gold_awarded, 0, "Z. 3200: kein Gold fuer ein Tier"_s);
}

void TestAnimalNoPointsRule::test_dungeon_kill_of_a_non_animal_still_shows_the_points_line() {
    Dictionary killed = _dungeon_kill(DUNGEON_GOBLIN);
    assert_false(killed.is_empty());
    TypedArray<String> messages = killed["messages"_s].to<TypedArray<String>>();
    Int index = messages.find("GETÖTET!"_s);
    assert_true(messages[index + 3].ends_with("PUNKTE."_s));
    assert_false(messages.has("KEINE PUNKTE,"_s));
    Ref<DungeonCombatState> state = killed["state"_s].to<DungeonCombatState>();
    assert_gt(state->experience_awarded, 0);
}

static const ClassBinder<TestAnimalNoPointsRule> binder_TestAnimalNoPointsRule(
    "TestAnimalNoPointsRule", "res://tests/test_animal_no_points_rule.gd", [](ClassInfo& c) {
        c.test(
            "test_melee_kill_of_an_animal_replaces_the_points_line",
            &TestAnimalNoPointsRule::test_melee_kill_of_an_animal_replaces_the_points_line);
        c.test(
            "test_melee_kill_of_an_animal_grants_no_experience",
            &TestAnimalNoPointsRule::test_melee_kill_of_an_animal_grants_no_experience);
        c.test(
            "test_melee_kill_of_a_non_animal_still_pays_its_points",
            &TestAnimalNoPointsRule::test_melee_kill_of_a_non_animal_still_pays_its_points);
        c.test("test_mag_bombe_prints_zero_points_for_an_animal", &TestAnimalNoPointsRule::test_mag_bombe_prints_zero_points_for_an_animal);
        c.test(
            "test_mag_bombe_pays_full_points_for_a_non_animal", &TestAnimalNoPointsRule::test_mag_bombe_pays_full_points_for_a_non_animal);
        c.test(
            "test_totenbann_pays_full_points_even_for_an_animal",
            &TestAnimalNoPointsRule::test_totenbann_pays_full_points_even_for_an_animal);
        c.test(
            "test_dungeon_kill_of_an_animal_shows_three_original_lines",
            &TestAnimalNoPointsRule::test_dungeon_kill_of_an_animal_shows_three_original_lines);
        c.test(
            "test_dungeon_kill_of_a_non_animal_still_shows_the_points_line",
            &TestAnimalNoPointsRule::test_dungeon_kill_of_a_non_animal_still_shows_the_points_line);
    });

}  // namespace ddd
