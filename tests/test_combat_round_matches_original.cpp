// Uebersetzt aus tests/test_combat_round_matches_original.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_action_result.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_ammunition_service.h"
#include "game/combat/combat_field_controller.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_state.h"
#include "game/combat/combat_status_effect_service.h"
#include "game/core/game_state.h"
#include "game/items/equipment_catalog.h"
#include "game/magic/spell_catalog.h"
#include "game/map/world_tile_types.h"
#include "game/ui/ingame_screen.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Nr. 426-431: der Kampfzug gegen das Original, wie ihn
// `tools/original_core/kampf.py` vergleicht.
class TestCombatRoundMatchesOriginal : public McpTestSuite {
    DDD_CLASS(TestCombatRoundMatchesOriginal, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    void _grant_magic_ingredients(Ref<CharacterData> character);
    Ref<CombatFieldController> _load_combat_field(Int rng_seed = 1);
    Ref<WorldEncounterData> _make_encounter(Int terrain_id = WorldTileTypes::Id::TERRAIN_SWAMP, String enemy_name = "Moorleichen"_s);
    Ref<CombatFieldController> _fight(Int weapon_id = 1, String enemy_name = "Brueckentrolle"_s);
    void _key(Ref<CombatFieldController> scene, Int code, bool pressed = true);
    Array _lines(Ref<CombatFieldController> scene);
    void _done(Ref<CombatFieldController> scene);
    void test_melee_empties_and_a_directed_spell_loads_the_bow();
    void test_an_empty_bow_reloads_without_asking_for_a_direction();
    void test_releasing_the_spell_key_is_not_a_spell_choice();
    void test_a_direction_pressed_during_the_spell_sound_counts_afterwards();
    void test_a_stun_of_two_costs_one_turn();
    void test_enemy_magic_leaves_its_blank_lines();
    void test_an_odd_attack_value_reaches_one_point_higher();
    void test_a_wrong_direction_key_ends_the_turn();
    void test_a_wrong_weapon_letter_keeps_the_weapon();
    void test_an_enemy_with_exactly_zero_life_still_stands();
    void test_a_poisoned_hit_loses_its_exclamation_mark();
    void test_poison_and_gall_also_hurts();
    void test_flammenspur_always_ends_at_the_edge();
    void test_a_missed_spell_flies_to_the_obstacle();
    void test_the_short_kill_messages_of_the_area_spells();
    void test_colours_of_area_spells_and_enemy_magic();
    void test_the_last_enemy_dying_of_poison_leaves_one_more_turn();
    void test_frozen_time_delays_the_victory();
};

String TestCombatRoundMatchesOriginal::suite_name() {
    return "combat_round_matches_original"_s;
}

Ref<SceneTree> TestCombatRoundMatchesOriginal::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestCombatRoundMatchesOriginal::_game_state() {
    Ref<SceneTree> tree = _scene_tree();
    if (tree == nullptr) {
        return nullptr;
    }
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        return existing;
    }
    _created_game_state = make<GameStateData>();
    _created_game_state->name = "GameState"_s;
    tree->root->add_child(_created_game_state);
    return _created_game_state;
}

Ref<GameStateData> TestCombatRoundMatchesOriginal::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    return state;
}

void TestCombatRoundMatchesOriginal::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

void TestCombatRoundMatchesOriginal::_grant_magic_ingredients(Ref<CharacterData> character) {
    for (Int ingredient_id = 0; ingredient_id < 8; ++ingredient_id) {
        character->set_ingredient_quantity(ingredient_id, 9);
    }
}

Ref<CombatFieldController> TestCombatRoundMatchesOriginal::_load_combat_field(Int rng_seed) {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/combat/combat_field.tscn"_s));
    assert_true(packed_scene != nullptr, "combat_field.tscn konnte nicht geladen werden"_s);
    Ref<CombatFieldController> scene = cast<CombatFieldController>(packed_scene->instantiate());
    assert_true(scene != nullptr, "combat_field.tscn hat kein CombatFieldController-Skript"_s);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(rng_seed);
    scene->set_rng(rng);
    _scene_tree()->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    return scene;
}

Ref<WorldEncounterData> TestCombatRoundMatchesOriginal::_make_encounter(Int terrain_id, String enemy_name) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("test_encounter"_s);
    encounter->enemy_name = enemy_name;
    encounter->enemy_count = 2;
    encounter->terrain_id = terrain_id;
    encounter->world_position = Vector2i(58, 84);
    encounter->player_level = 1;
    encounter->is_special_encounter = true;
    encounter->special_encounter_type = enemy_name.to_upper();
    encounter->return_scene = "res://scenes/combat/combat_field.tscn"_s;
    return encounter;
}

Ref<CombatFieldController> TestCombatRoundMatchesOriginal::_fight(Int weapon_id, String enemy_name) {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->charisma = 20;
    state->character->attack = 20;
    state->character->dexterity = 20;
    state->character->strength = 10;
    state->character->vitality_max = 900;
    state->character->vitality = 900;
    state->character->equipped_weapon_id = weapon_id;
    state->debug_grant_spell(9);  // DONNERKEIL
    _grant_magic_ingredients(state->character);
    state->debug_set_astral_energy(200, 200);
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_make_encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, enemy_name));
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = state->active_combat;
    combat->player_actor->position = Vector2i(5, 9);
    combat->enemy_actors.resize(1);
    combat->enemy_actors[0]->position = Vector2i(0, 0);
    combat->enemy_actors[0]->magic_ai_type = "none"_s;
    combat->enemy_actors[0]->vitality_max = 500;
    combat->enemy_actors[0]->current_vitality = 500;
    return scene;
}

void TestCombatRoundMatchesOriginal::_key(Ref<CombatFieldController> scene, Int code, bool pressed) {
    scene->_attack_animation_running = false;
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = code;
    event->physical_keycode = code;
    event->pressed = pressed;
    scene->_unhandled_input(event);
}

Array TestCombatRoundMatchesOriginal::_lines(Ref<CombatFieldController> scene) {
    Array texts;
    for (Dictionary entry : each<Dictionary>(scene->get_ingame_screen()->snapshot_message_lines())) {
        texts.append(to_string(entry["text"_s]));
    }
    return texts;
}

void TestCombatRoundMatchesOriginal::_done(Ref<CombatFieldController> scene) {
    scene->queue_free();
    _cleanup_created_state();
}

// Z. 110 `LD=0` vor jeder Bahn, Z. 114 `IFZZTHENZ=1:LD=2` hinter einem Zauber.
void TestCombatRoundMatchesOriginal::test_melee_empties_and_a_directed_spell_loads_the_bow() {
    Ref<CombatFieldController> scene = _fight(14);
    Ref<CombatState> combat = _game_state()->active_combat;
    combat->player_actor->ranged_load_state = CombatAmmunitionService::LOADED;
    Ref<CombatAction> action = make<CombatAction>();
    action->action_type = CombatAction::Type::MELEE_ATTACK;
    action->direction = Vector2i::UP;
    combat->apply_player_action(action);
    assert_false(CombatAmmunitionService::can_fire(combat->player_actor, EquipmentCatalog::get_weapon(14)));
    for (Int code : array_of<Int>({KEY_Z, KEY_I, KEY_LEFT})) {
        _key(scene, code);
    }
    assert_true(CombatAmmunitionService::can_fire(combat->player_actor, EquipmentCatalog::get_weapon(14)));
    _done(scene);
}

// Z. 101/152: die leere Fernwaffe meldet sich ohne Richtungsfrage.
void TestCombatRoundMatchesOriginal::test_an_empty_bow_reloads_without_asking_for_a_direction() {
    Ref<CombatFieldController> scene = _fight(14);
    _game_state()->active_combat->player_actor->ranged_load_state = 0;
    _key(scene, KEY_A);
    Array lines = _lines(scene);
    assert_true(lines.has(IngameScreen::MOVEMENT_CURSOR + "LANGBOGEN"_s), str(lines));
    assert_true(lines.has("LADEN..."_s));
    assert_false(scene->_awaiting_attack_direction);
    _done(scene);
}

// Nr. 427: eine echte Tastatur laesst `Z` auch wieder los.
void TestCombatRoundMatchesOriginal::test_releasing_the_spell_key_is_not_a_spell_choice() {
    Ref<CombatFieldController> scene = _fight();
    _key(scene, KEY_Z);
    _key(scene, KEY_Z, false);
    assert_true(scene->_awaiting_spell_selection);
    _key(scene, KEY_I);
    _key(scene, KEY_I, false);
    Array lines = _lines(scene);
    assert_false(str(lines).contains("KEINER"_s), str(lines));
    assert_true(_game_state()->active_combat->is_awaiting_spell_direction(), "Z. 350: erst jetzt die Richtung"_s);
    assert_true(lines.find("ES GELINGT!"_s) < lines.find("-RICHTUNG? "_s), str(lines));
    _done(scene);
}

// Der Klang des Zaubers sperrt die Taste, verschluckt sie aber nicht.
void TestCombatRoundMatchesOriginal::test_a_direction_pressed_during_the_spell_sound_counts_afterwards() {
    Ref<CombatFieldController> scene = _fight();
    _key(scene, KEY_Z);
    _key(scene, KEY_I);
    scene->_attack_animation_running = true;
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = KEY_LEFT;
    event->physical_keycode = KEY_LEFT;
    event->pressed = true;
    scene->_unhandled_input(event);
    assert_true(scene->_awaiting_spell_direction);
    scene->_attack_animation_running = false;
    scene->_replay_typed_answer();
    assert_false(scene->_awaiting_spell_direction);
    assert_true(str(_lines(scene)).contains("-RICHTUNG? WEST"_s));
    _done(scene);
}

// Nr. 428: Z. 71 zaehlt VOR der Sperre aus Z. 72 herunter.
void TestCombatRoundMatchesOriginal::test_a_stun_of_two_costs_one_turn() {
    Ref<CombatFieldController> scene = _fight();
    Ref<CombatState> combat = _game_state()->active_combat;
    combat->_turn_head_done = false;
    CombatStatusEffectService::apply_player_stun(combat->character, 2);
    combat->begin_player_turn();
    assert_true(combat->character->stunned);
    Ref<CombatAction> action = make<CombatAction>();
    action->action_type = CombatAction::Type::PASS;
    combat->apply_player_action(action);
    combat->begin_player_turn();
    assert_false(combat->character->stunned);
    _done(scene);
}

// Nr. 429: Z. 219 `SYS5681` vor dem Widerstandswurf, Z. 198 `SYS5681` am Ende.
void TestCombatRoundMatchesOriginal::test_enemy_magic_leaves_its_blank_lines() {
    Ref<CombatFieldController> scene = _fight();
    Ref<CombatState> combat = _game_state()->active_combat;
    combat->enemy_actors[0]->magic_ai_type = "stun_caster"_s;
    combat->character->intelligence = 20;
    while (!combat->_try_enemy_spell_cast(combat->enemy_actors[0])) {
    }
    assert_eq(combat->last_enemy_turn_messages, array_of<String>({""_s}));
    combat->_clear_enemy_turn_output();
    combat->character->intelligence = 0;
    while (!combat->_try_enemy_spell_cast(combat->enemy_actors[0])) {
    }
    assert_eq(combat->last_enemy_turn_messages.slice(-2), array_of<String>({"BETÄUBT!"_s, ""_s}));
    _done(scene);
}

// Nr. 430: Z. 187 `K=PEEK(50710+M(I))/2+2` behaelt den halben Punkt:
// Grundwert 9 -> K=6.5, L=2, Schaden 3 bis 7.
void TestCombatRoundMatchesOriginal::test_an_odd_attack_value_reaches_one_point_higher() {
    Ref<CombatFieldController> scene = _fight();
    Ref<CombatState> combat = _game_state()->active_combat;
    Dictionary seen;
    for (Int _i = 0; _i < 600; ++_i) {
        seen.set(combat->_roll_weapon_damage(9.0 / 2.0 + 2.0, 0), true);
    }
    Array values = seen.keys();
    values.sort();
    assert_eq(values, array({3, 4, 5, 6, 7}));
    _done(scene);
}

// Nr. 431: Z. 109 `Z=666:GOTO103` -- die falsche Taste ist `KEINE`.
void TestCombatRoundMatchesOriginal::test_a_wrong_direction_key_ends_the_turn() {
    Ref<CombatFieldController> scene = _fight();
    _key(scene, KEY_A);
    _key(scene, KEY_Q);
    [&] {
        const bool part1 = _lines(scene).has("-RICHTUNG? KEINE"_s);
        const String part2 = str(_lines(scene));
        return assert_true(part1, part2);
    }();
    assert_false(scene->_awaiting_attack_direction);
    assert_eq(_game_state()->active_combat->round_number, 1);
    _done(scene);
}

// Nr. 431: Z. 234 -- ein falscher Buchstabe meint die gefuehrte Waffe.
void TestCombatRoundMatchesOriginal::test_a_wrong_weapon_letter_keeps_the_weapon() {
    Ref<CombatFieldController> scene = _fight(1);
    _game_state()->character->owned_weapon_ids = array_of<Int>({1});
    _key(scene, KEY_W);
    _key(scene, KEY_Z);
    assert_false(scene->_awaiting_weapon_letter);
    assert_eq(_game_state()->character->equipped_weapon_id, 1);
    [&] {
        const bool part1 = str(_lines(scene)).contains("BEREIT."_s);
        const String part2 = str(_lines(scene));
        return assert_true(part1, part2);
    }();
    _done(scene);
}

// Nr. 432: Z. 137 `IFL(I)<.` -- genau null Lebenspunkte sind noch kein Tod.
void TestCombatRoundMatchesOriginal::test_an_enemy_with_exactly_zero_life_still_stands() {
    Ref<CombatFieldController> scene = _fight();
    Ref<CombatState> combat = _game_state()->active_combat;
    Ref<CombatActorState> enemy = combat->enemy_actors[0];
    enemy->current_vitality = 5;
    assert_false(combat->_hit_enemy(enemy, 5));
    assert_eq(enemy->current_vitality, 0);
    assert_eq(combat->_injury_text(enemy), "AUF DER FLUCHT."_s);
    assert_true(combat->_hit_enemy(enemy, 1));
    _done(scene);
}

// Nr. 433: Z. 197 ueberschreibt das `!` aus Z. 194.
void TestCombatRoundMatchesOriginal::test_a_poisoned_hit_loses_its_exclamation_mark() {
    Ref<CombatFieldController> scene = _fight();
    Ref<CombatState> combat = _game_state()->active_combat;
    combat->character->dexterity = 0;
    combat->enemy_actors[0]->metadata.set("special_ability_id"_s, 1);
    combat->last_enemy_turn_messages.assign(array({"RIESENPYTHON HAT"_s, "DICH LEICHT"_s, "GETROFFEN!"_s}));
    combat->_apply_enemy_hit_side_effect(combat->enemy_actors[0], CombatState::ENEMY_HIT_POISON_MARKER_COLOR);
    assert_eq(combat->last_enemy_turn_messages.slice(-2), array_of<String>({"GETROFFEN"_s, "UND VERGIFTET!"_s}));
    _done(scene);
}

// Nr. 434: Z. 134/136 -- GIFT U. GALLE verletzt mit einem Punkt.
void TestCombatRoundMatchesOriginal::test_poison_and_gall_also_hurts() {
    Ref<CombatFieldController> scene = _fight();
    Ref<CombatState> combat = _game_state()->active_combat;
    combat->enemy_actors[0]->position = Vector2i(5, 6);
    Ref<CombatActionResult> result = make<CombatActionResult>();
    combat->_apply_spell_effect(SpellCatalog::get_spell(10), Vector2i::UP, result);
    assert_eq(combat->enemy_actors[0]->current_vitality, 499);
    assert_eq(combat->enemy_actors[0]->poison_factor, 2);
    assert_eq(result->messages.slice(1), array_of<String>({"KAUM ANGEKRATZT."_s, "TROLL IST"_s, "MIT FAKTOR 2"_s, "VERGIFTET."_s}));
    _done(scene);
}

// Nr. 435: Z. 120/143/147 `IFZZ=4GOTO116` -- nichts haelt sie auf.
void TestCombatRoundMatchesOriginal::test_flammenspur_always_ends_at_the_edge() {
    Ref<CombatFieldController> scene = _fight();
    Ref<CombatState> combat = _game_state()->active_combat;
    combat->enemy_actors[0]->position = Vector2i(5, 6);
    combat->map_data->tiles[8].set(5, 24);
    Ref<CombatActionResult> result = make<CombatActionResult>();
    combat->_apply_spell_effect(SpellCatalog::get_spell(12), Vector2i::UP, result);
    assert_true(combat->enemy_actors[0]->current_vitality < 500, "der Fels haelt sie nicht auf"_s);
    assert_eq(result->messages[-1], "DANEBEN!"_s);
    assert_eq(result->projectile_path.size(), 9);
    assert_eq(result->projectile_hit_cells, array_of<Vector2i>({Vector2i(5, 6)}));
    _done(scene);
}

// Nr. 435: auch der Fehlschuss fliegt -- bis auf das Hindernis.
void TestCombatRoundMatchesOriginal::test_a_missed_spell_flies_to_the_obstacle() {
    Ref<CombatFieldController> scene = _fight();
    Ref<CombatState> combat = _game_state()->active_combat;
    combat->map_data->tiles[6].set(5, 24);
    Ref<CombatActionResult> result = make<CombatActionResult>();
    combat->_apply_spell_effect(SpellCatalog::get_spell(9), Vector2i::UP, result);
    assert_eq(result->messages, array_of<String>({"DANEBEN!"_s}));
    assert_eq(result->projectile_path, array_of<Vector2i>({Vector2i(5, 8), Vector2i(5, 7)}));
    assert_eq(result->projectile_end_position, Vector2i(5, 6));
    _done(scene);
}

// Nr. 436: Z. 333-335 und Z. 619-621.
void TestCombatRoundMatchesOriginal::test_the_short_kill_messages_of_the_area_spells() {
    Ref<CombatFieldController> scene = _fight();
    Ref<CombatState> combat = _game_state()->active_combat;
    Ref<CombatActorState> troll = combat->enemy_actors[0];
    troll->original_enemy_id = 22;
    troll->position = Vector2i(5, 6);
    troll->metadata.set("experience_reward"_s, 1);
    troll->metadata.set("category"_s, 1);
    TypedArray<String> ids = array_of<String>({troll->actor_instance_id});
    Ref<CombatActionResult> result = make<CombatActionResult>();
    while (!combat->enemy_actors.is_empty()) {
        combat->_apply_spell_instant_kill_filtered(ids, SpellCatalog::get_spell(8), result);
    }
    assert_eq(result->messages, array_of<String>({"STEINTROLL"_s, "1 PUNKTE."_s}));
    assert_eq(combat->map_data->get_tile(Vector2i(5, 6)), 24, "der Fels bleibt liegen"_s);
    combat->enemy_actors.append(troll);
    troll->current_vitality = 20;
    troll->experience_awarded = false;
    result = make<CombatActionResult>();
    combat->_apply_spell_damage_all_enemies_and_self(ids, SpellCatalog::get_spell(16), result);
    assert_eq(result->messages, array_of<String>({"TROLL"_s, ""_s, "1 PUNKTE."_s}));
    _done(scene);
}

// Nr. 437: `{9E}` in Z. 334/619, `{9C}` in Z. 222.
void TestCombatRoundMatchesOriginal::test_colours_of_area_spells_and_enemy_magic() {
    Ref<CombatFieldController> scene = _fight();
    Ref<CombatState> combat = _game_state()->active_combat;
    combat->enemy_actors[0]->magic_ai_type = "stun_caster"_s;
    combat->character->intelligence = 0;
    while (!combat->_try_enemy_spell_cast(combat->enemy_actors[0])) {
    }
    assert_eq(combat->last_enemy_turn_message_color_spans, array({dict({{"from"_s, 0}, {"color_index"_s, 4}})}));
    combat->enemy_actors[0]->current_vitality = 1;
    Ref<CombatActionResult> result = make<CombatActionResult>();
    TypedArray<String> ids = array_of<String>({combat->enemy_actors[0]->actor_instance_id});
    combat->_apply_spell_damage_all_enemies_and_self(ids, SpellCatalog::get_spell(16), result);
    assert_eq(result->messages_color_spans, array({dict({{"from"_s, 0}, {"color_index"_s, 7}})}));
    _done(scene);
}

// Nr. 438: Z. 156 prueft den Sieg nur hinter dem Spielerzug. Stirbt der letzte
// Gegner in seinem eigenen Zug am Gift, kommt noch ein Zug vor leerem Feld.
void TestCombatRoundMatchesOriginal::test_the_last_enemy_dying_of_poison_leaves_one_more_turn() {
    Ref<CombatFieldController> scene = _fight();
    Ref<CombatState> combat = _game_state()->active_combat;
    combat->enemy_actors[0]->current_vitality = 1;
    combat->enemy_actors[0]->poison_factor = 9;
    combat->_run_enemy_half_turn();
    assert_true(combat->enemy_actors.is_empty(), "Der Gegner sollte am Gift gestorben sein"_s);
    assert_false(combat->combat_finished, "Der Sieg faellt erst nach dem naechsten Zug"_s);
    assert_eq(combat->phase, CombatState::Phase::PLAYER_TURN);
    combat->_run_enemy_half_turn();
    assert_eq(combat->phase, CombatState::Phase::VICTORY);
    _done(scene);
}

// Nr. 438: Z. 153 `IFPEEK(49283)GOTO71` springt vor der Siegpruefung ab.
void TestCombatRoundMatchesOriginal::test_frozen_time_delays_the_victory() {
    Ref<CombatFieldController> scene = _fight();
    Ref<CombatState> combat = _game_state()->active_combat;
    combat->enemy_actors.clear();
    combat->character->active_effect_turns.set(CombatStatusEffectService::EFFECT_FREEZE_TIME, 1);
    combat->_run_enemy_half_turn();
    assert_false(combat->combat_finished);
    combat->character->active_effect_turns.clear();
    combat->_run_enemy_half_turn();
    assert_eq(combat->phase, CombatState::Phase::VICTORY);
    _done(scene);
}

static const ClassBinder<TestCombatRoundMatchesOriginal> binder_TestCombatRoundMatchesOriginal(
    "TestCombatRoundMatchesOriginal", "res://tests/test_combat_round_matches_original.gd", [](ClassInfo& c) {
        c.test(
            "test_melee_empties_and_a_directed_spell_loads_the_bow",
            &TestCombatRoundMatchesOriginal::test_melee_empties_and_a_directed_spell_loads_the_bow);
        c.test(
            "test_an_empty_bow_reloads_without_asking_for_a_direction",
            &TestCombatRoundMatchesOriginal::test_an_empty_bow_reloads_without_asking_for_a_direction);
        c.test(
            "test_releasing_the_spell_key_is_not_a_spell_choice",
            &TestCombatRoundMatchesOriginal::test_releasing_the_spell_key_is_not_a_spell_choice);
        c.test(
            "test_a_direction_pressed_during_the_spell_sound_counts_afterwards",
            &TestCombatRoundMatchesOriginal::test_a_direction_pressed_during_the_spell_sound_counts_afterwards);
        c.test("test_a_stun_of_two_costs_one_turn", &TestCombatRoundMatchesOriginal::test_a_stun_of_two_costs_one_turn);
        c.test("test_enemy_magic_leaves_its_blank_lines", &TestCombatRoundMatchesOriginal::test_enemy_magic_leaves_its_blank_lines);
        c.test(
            "test_an_odd_attack_value_reaches_one_point_higher",
            &TestCombatRoundMatchesOriginal::test_an_odd_attack_value_reaches_one_point_higher);
        c.test("test_a_wrong_direction_key_ends_the_turn", &TestCombatRoundMatchesOriginal::test_a_wrong_direction_key_ends_the_turn);
        c.test("test_a_wrong_weapon_letter_keeps_the_weapon", &TestCombatRoundMatchesOriginal::test_a_wrong_weapon_letter_keeps_the_weapon);
        c.test(
            "test_an_enemy_with_exactly_zero_life_still_stands",
            &TestCombatRoundMatchesOriginal::test_an_enemy_with_exactly_zero_life_still_stands);
        c.test(
            "test_a_poisoned_hit_loses_its_exclamation_mark",
            &TestCombatRoundMatchesOriginal::test_a_poisoned_hit_loses_its_exclamation_mark);
        c.test("test_poison_and_gall_also_hurts", &TestCombatRoundMatchesOriginal::test_poison_and_gall_also_hurts);
        c.test("test_flammenspur_always_ends_at_the_edge", &TestCombatRoundMatchesOriginal::test_flammenspur_always_ends_at_the_edge);
        c.test("test_a_missed_spell_flies_to_the_obstacle", &TestCombatRoundMatchesOriginal::test_a_missed_spell_flies_to_the_obstacle);
        c.test(
            "test_the_short_kill_messages_of_the_area_spells",
            &TestCombatRoundMatchesOriginal::test_the_short_kill_messages_of_the_area_spells);
        c.test("test_colours_of_area_spells_and_enemy_magic", &TestCombatRoundMatchesOriginal::test_colours_of_area_spells_and_enemy_magic);
        c.test(
            "test_the_last_enemy_dying_of_poison_leaves_one_more_turn",
            &TestCombatRoundMatchesOriginal::test_the_last_enemy_dying_of_poison_leaves_one_more_turn);
        c.test("test_frozen_time_delays_the_victory", &TestCombatRoundMatchesOriginal::test_frozen_time_delays_the_victory);
    });

}  // namespace ddd
