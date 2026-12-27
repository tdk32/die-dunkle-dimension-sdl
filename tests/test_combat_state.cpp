// Uebersetzt aus tests/test_combat_state.gd
#include "tests/suite.h"

#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_map_loader.h"
#include "game/combat/combat_state.h"
#include "game/core/game_state.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_enemy_catalog.h"

namespace ddd {

// Prueft CombatMapData/CombatMapLoader/CombatActorState/CombatState und die
// GameStateData-Kampfzustandsverwaltung (Aufgabenstufe 3, siehe
// docs/combat_screen_analysis.md, docs/combat_field_implementation.md).
// Keine Kampfmechanik wird hier getestet -- nur die statische
// Kampffeld-Initialisierung.
class TestCombatState : public McpTestSuite {
    DDD_CLASS(TestCombatState, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    Ref<WorldEncounterData> _encounter(Int terrain_id, String enemy_name, Int enemy_count = 3, Int original_id = -1);
    void test_combat_map_data_reports_inside_and_outside_positions();
    void test_combat_map_data_blocked_cells_are_not_walkable();
    void test_bridge_template_has_11x11_field_size();
    void test_water_template_has_11x11_field_size();
    void test_generic_template_has_11x11_field_size();
    void test_bridge_player_spawn_is_west_bank();
    void test_water_player_spawn_is_standard_position();
    void test_water_without_pirate_ship_stays_the_plain_variant();
    void test_forest_terrain_player_spawn_is_standard_position();
    void test_truly_generic_terrain_player_spawn_is_standard_position();
    void test_water_template_is_deterministic_for_same_seed();
    void test_combat_state_enemy_placement_is_deterministic_for_same_seed();
    void test_enemy_count_matches_encounter_data();
    void test_enemy_count_is_clamped_to_available_candidates();
    void test_enemy_graphic_matches_confirmed_project_mapping();
    void test_unresolved_enemy_uses_placeholder_graphic();
    void test_no_overlap_between_player_enemies_and_obstacles();
    void test_can_place_actor_rejects_occupied_and_out_of_bounds();
    void test_initialize_from_encounter_handles_null_encounter_safely();
    void test_clear_resets_combat_state();
    void test_begin_combat_sets_active_combat();
    void test_begin_combat_ignores_second_call_while_active();
    void test_clear_active_combat_leaves_no_active_combat();
    void test_pending_encounter_and_active_combat_reference_same_encounter_data();
    void test_complete_encounter_debug_return_clears_both_states_together();
};

String TestCombatState::suite_name() {
    return "combat_state"_s;
}

Ref<GameStateData> TestCombatState::_game_state() {
    Ref<SceneTree> tree = cast<SceneTree>(Engine::get_main_loop());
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

Ref<GameStateData> TestCombatState::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    return state;
}

void TestCombatState::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<RandomNumberGenerator> TestCombatState::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<WorldEncounterData> TestCombatState::_encounter(Int terrain_id, String enemy_name, Int enemy_count, Int original_id) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("test_encounter"_s);
    encounter->enemy_name = enemy_name;
    encounter->enemy_original_id = original_id;
    encounter->enemy_count = enemy_count;
    encounter->terrain_id = terrain_id;
    encounter->world_position = Vector2i(58, 84);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

// --- CombatMapData ---

void TestCombatState::test_combat_map_data_reports_inside_and_outside_positions() {
    Ref<CombatMapData> map_data = make<CombatMapData>();
    assert_true(map_data->is_inside(Vector2i(0, 0)));
    assert_true(map_data->is_inside(Vector2i(10, 10)));
    assert_false(map_data->is_inside(Vector2i(-1, 0)));
    assert_false(map_data->is_inside(Vector2i(11, 0)));
    assert_false(map_data->is_inside(Vector2i(0, 11)));
}

void TestCombatState::test_combat_map_data_blocked_cells_are_not_walkable() {
    Ref<CombatMapData> map_data = make<CombatMapData>();
    map_data->tiles = array_of<PackedInt32Array>({PackedInt32Array::of({
        0, 0  // 1 row is enough for this check
    })});
    map_data->blocked_cells = array_of<Vector2i>({Vector2i(0, 0)});
    assert_false(map_data->is_walkable(Vector2i(0, 0)));
    assert_false(map_data->is_walkable(Vector2i(-1, 0)), "ausserhalb des Feldes ist ebenfalls nicht begehbar"_s);
}

// --- CombatMapLoader: Feldgroesse ---

void TestCombatState::test_bridge_template_has_11x11_field_size() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s);
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = _rng(1);
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_true(map_data != nullptr);
    assert_eq(map_data->width, 11);
    assert_eq(map_data->height, 11);
    assert_eq(map_data->tiles.size(), 11);
    for (PackedInt32Array row : map_data->tiles) {
        assert_eq(row.size(), 11);
    }
}

void TestCombatState::test_water_template_has_11x11_field_size() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter =
        _encounter(WorldTileTypes::Id::TERRAIN_WATER_SHALLOW, "Piratenschiff"_s, 3, WorldEnemyCatalog::ORIGINAL_ID_PIRATE_SHIP);
    Ref<CombatMapData> map_data = loader->build_for_encounter(encounter, WorldTileTypes::TravelMode::SHIP, _rng(1));
    assert_true(map_data != nullptr);
    assert_eq(map_data->width, 11);
    assert_eq(map_data->height, 11);
}

void TestCombatState::test_generic_template_has_11x11_field_size() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter(WorldTileTypes::Id::TERRAIN_SWAMP, "Moorleichen"_s);
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = _rng(1);
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_true(map_data != nullptr);
    assert_eq(map_data->width, 11);
    assert_eq(map_data->height, 11);
}

// --- Spielerstartposition je Terrain ---

void TestCombatState::test_bridge_player_spawn_is_west_bank() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s);
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = _rng(1);
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_eq(map_data->get_player_spawn_candidates(), array({Vector2i(1, 5)}));
    assert_eq(map_data->map_variant_id, "bridge"_s);
}

// Ein Piratenschiff, das den Spieler an Land stellt, bekommt seit
// 2026-08-20 sein eigenes Deck (Z. 67 `IFK=2THENY=2:GOSUB503`) -- daher
// "water_pirate". Der Spieler bleibt trotzdem bei (5,9) an Land.
void TestCombatState::test_water_player_spawn_is_standard_position() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter =
        _encounter(WorldTileTypes::Id::TERRAIN_WATER_SHALLOW, "Piratenschiff"_s, 1, WorldEnemyCatalog::ORIGINAL_ID_PIRATE_SHIP);
    Ref<CombatMapData> map_data = loader->build_for_encounter(encounter, WorldTileTypes::TravelMode::FOOT, _rng(1));
    assert_eq(map_data->get_player_spawn_candidates(), array({Vector2i(5, 9)}));
    assert_eq(map_data->map_variant_id, "water_pirate"_s);
}

// Dieselbe Vorlage OHNE Piratenschiff bleibt "water" -- der Zweig haengt am
// Gegnerindex, nicht am Terrain.
void TestCombatState::test_water_without_pirate_ship_stays_the_plain_variant() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter = _encounter(WorldTileTypes::Id::TERRAIN_WATER_SHALLOW, "Wassermann"_s, 1);
    Ref<CombatMapData> map_data = loader->build_for_encounter(encounter, WorldTileTypes::TravelMode::FOOT, _rng(1));
    assert_eq(map_data->map_variant_id, "water"_s);
}

// Wald hat eine eigene, rekonstruierte L-Zweig-Vorlage (DDD-Quellcode.bas
// Z. 478, siehe docs/combat_generic_terrain_pattern_analysis.md) --
// Standard-Spawnposition bleibt trotzdem (5,9) wie beim generischen Pfad,
// da Z. 64 "X=5:Y=9" fuer alle L-Zweige ausser Bruecke gemeinsam gilt.
void TestCombatState::test_forest_terrain_player_spawn_is_standard_position() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter(WorldTileTypes::Id::TERRAIN_FOREST, "Waldschrate"_s);
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = _rng(1);
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_eq(map_data->get_player_spawn_candidates(), array({Vector2i(5, 9)}));
    assert_eq(map_data->map_variant_id, "forest"_s);
}

// Terrain ganz ohne eigenen L-Zweig (Grasland) bleibt bei der generischen
// Standardgrundflaeche (DDD-Quellcode.bas Z. 63).
void TestCombatState::test_truly_generic_terrain_player_spawn_is_standard_position() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter(WorldTileTypes::Id::TERRAIN_GRASSLAND, "Waldschrate"_s);
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = _rng(1);
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_eq(map_data->get_player_spawn_candidates(), array({Vector2i(5, 9)}));
    assert_eq(map_data->map_variant_id, "default"_s);
}

// --- Determinismus ---

void TestCombatState::test_water_template_is_deterministic_for_same_seed() {
    Ref<CombatMapLoader> loader_a = make<CombatMapLoader>();
    Ref<CombatMapLoader> loader_b = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter =
        _encounter(WorldTileTypes::Id::TERRAIN_WATER_SHALLOW, "Piratenschiff"_s, 3, WorldEnemyCatalog::ORIGINAL_ID_PIRATE_SHIP);
    Ref<CombatMapData> map_a = loader_a->build_for_encounter(encounter, WorldTileTypes::TravelMode::FOOT, _rng(42));
    Ref<CombatMapData> map_b = loader_b->build_for_encounter(encounter, WorldTileTypes::TravelMode::FOOT, _rng(42));
    for (Int y = 0, y_end = map_a->height; y < y_end; ++y) {
        assert_eq(map_a->tiles[y], map_b->tiles[y], "gleicher Seed muss dieselbe Kartenzeile %d liefern"_s % y);
    }
    assert_eq(map_a->blocked_cells, map_b->blocked_cells);
}

void TestCombatState::test_combat_state_enemy_placement_is_deterministic_for_same_seed() {
    Ref<WorldEncounterData> encounter = _encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s, 4);
    Ref<CombatState> combat_a = make<CombatState>();
    combat_a->initialize_from_encounter(encounter, _rng(7));
    Ref<CombatState> combat_b = make<CombatState>();
    combat_b->initialize_from_encounter(encounter, _rng(7));
    assert_true(combat_a->is_ready());
    assert_true(combat_b->is_ready());
    assert_eq(combat_a->enemy_actors.size(), combat_b->enemy_actors.size());
    for (Int i = 0, i_end = combat_a->enemy_actors.size(); i < i_end; ++i) {
        assert_eq(combat_a->enemy_actors[i]->position, combat_b->enemy_actors[i]->position);
    }
}

// --- Gegneranzahl/-typ aus WorldEncounterData ---

void TestCombatState::test_enemy_count_matches_encounter_data() {
    Ref<WorldEncounterData> encounter = _encounter(WorldTileTypes::Id::TERRAIN_SWAMP, "Moorleichen"_s, 5);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(encounter, _rng(3));
    assert_true(combat->is_ready());
    assert_eq(combat->enemy_actors.size(), 5);
}

void TestCombatState::test_enemy_count_is_clamped_to_available_candidates() {
    // Bruecke hat 34 begehbare Deckzellen (5x7 minus Spielerstart) -- eine
    // absurd hohe Begegnungsgroesse darf nicht abstuerzen, sondern wird
    // gekappt (siehe CombatState._build_enemy_actors()).
    Ref<WorldEncounterData> encounter = _encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s, 9999);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(encounter, _rng(3));
    assert_true(combat->is_ready());
    assert_true(combat->enemy_actors.size() <= combat->map_data->get_enemy_spawn_candidates().size());
}

void TestCombatState::test_enemy_graphic_matches_confirmed_project_mapping() {
    Ref<WorldEncounterData> encounter = _encounter(WorldTileTypes::Id::TERRAIN_SWAMP, "Moorleichen"_s, 1);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(encounter, _rng(1));
    assert_true(combat->is_ready());
    assert_eq(combat->enemy_actors[0]->graphic_id, 60, "Moorleichen muss die ZOMBIE-Grafik (Tile 60) verwenden"_s);
}

// Eine Begegnung ohne aufgeloeste Kampfgrafik (project_encounter_mapping-
// Eintrag "Seeschlange", graphic_id null) muss graphic_id=-1 liefern
// (Debug-Platzhalter), niemals eine andere echte Monstergrafik als Ersatz
// (siehe CombatActorCatalog-Klassendoku).
void TestCombatState::test_unresolved_enemy_uses_placeholder_graphic() {
    Ref<WorldEncounterData> encounter = _encounter(WorldTileTypes::Id::TERRAIN_WATER_SHALLOW, "Seeschlange"_s, 1, -1);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(encounter, _rng(1));
    assert_true(combat->is_ready());
    assert_eq(combat->enemy_actors[0]->graphic_id, -1);
    assert_true(truthy(combat->enemy_actors[0]->metadata.get("is_debug_placeholder"_s, false)));
}

// --- Keine Ueberlappung ---

void TestCombatState::test_no_overlap_between_player_enemies_and_obstacles() {
    for (Array terrain_case : array_of<Array>(
             {array({WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s, -1}),
              array({WorldTileTypes::Id::TERRAIN_WATER_SHALLOW, "Piratenschiff"_s, WorldEnemyCatalog::ORIGINAL_ID_PIRATE_SHIP}),
              array({WorldTileTypes::Id::TERRAIN_SWAMP, "Moorleichen"_s, -1})})) {
        Ref<WorldEncounterData> encounter =
            _encounter(terrain_case[0].to<Int>(), terrain_case[1].to<String>(), 6, terrain_case[2].to<Int>());
        Ref<CombatState> combat = make<CombatState>();
        combat->initialize_from_encounter(encounter, _rng(11));
        assert_true(combat->is_ready());
        TypedArray<Vector2i> occupied = combat->get_all_occupied_positions();
        Dictionary unique_positions;
        for (Vector2i position : occupied) {
            assert_false(unique_positions.has(position), "Ueberlappende Position %s bei Terrain %d"_s % array({position, terrain_case[0]}));
            unique_positions.set(position, true);
            assert_false(
                combat->map_data->blocked_cells.has(position), "Akteur %s darf nicht auf einer Hinderniszelle stehen"_s % position);
        }
    }
}

void TestCombatState::test_can_place_actor_rejects_occupied_and_out_of_bounds() {
    Ref<WorldEncounterData> encounter = _encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s, 1);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(encounter, _rng(1));
    assert_true(combat->is_ready());
    assert_false(combat->can_place_actor(combat->player_actor->position), "besetzte Position darf nicht erneut belegbar sein"_s);
    assert_false(combat->can_place_actor(Vector2i(-1, 0)));
    assert_false(combat->can_place_actor(Vector2i(11, 11)));
}

// --- Fehlerfaelle ---

void TestCombatState::test_initialize_from_encounter_handles_null_encounter_safely() {
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(nullptr, _rng(1));
    assert_false(combat->is_ready());
    assert_true(combat->initialization_error != ""_s);
}

void TestCombatState::test_clear_resets_combat_state() {
    Ref<WorldEncounterData> encounter = _encounter(WorldTileTypes::Id::TERRAIN_SWAMP, "Moorleichen"_s, 2);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(encounter, _rng(1));
    assert_true(combat->is_ready());
    combat->clear();
    assert_false(combat->is_ready());
    assert_true(combat->map_data == nullptr);
    assert_true(combat->enemy_actors.is_empty());
}

// --- GameStateData-Integration ---

void TestCombatState::test_begin_combat_sets_active_combat() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<WorldEncounterData> encounter = _encounter(WorldTileTypes::Id::TERRAIN_SWAMP, "Moorleichen"_s, 2);
    state->begin_combat(encounter, _rng(1));
    assert_true(state->has_active_combat());
    assert_eq(state->active_combat->encounter_data, encounter);
    _cleanup_created_state();
}

void TestCombatState::test_begin_combat_ignores_second_call_while_active() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<WorldEncounterData> first = _encounter(WorldTileTypes::Id::TERRAIN_SWAMP, "Moorleichen"_s, 2);
    Ref<WorldEncounterData> second = _encounter(WorldTileTypes::Id::TERRAIN_BRIDGE, "Brueckentrolle"_s, 2);
    state->begin_combat(first, _rng(1));
    state->begin_combat(second, _rng(1));
    assert_eq(state->active_combat->encounter_data, first, "keine doppelte ActiveCombat-Instanz zulaessig"_s);
    _cleanup_created_state();
}

void TestCombatState::test_clear_active_combat_leaves_no_active_combat() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    [&] {
        const Ref<WorldEncounterData> part1 = _encounter(WorldTileTypes::Id::TERRAIN_SWAMP, "Moorleichen"_s);
        const Ref<RandomNumberGenerator> part2 = _rng(1);
        return state->begin_combat(part1, part2);
    }();
    assert_true(state->has_active_combat());
    state->clear_active_combat();
    assert_false(state->has_active_combat());
    _cleanup_created_state();
}

// PendingEncounter und ActiveCombat referenzieren dieselbe WorldEncounterData
// -- keine getrennten, widerspruechlichen Wahrheiten (siehe
// GameStateData.active_combat-Klassendoku).
void TestCombatState::test_pending_encounter_and_active_combat_reference_same_encounter_data() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    Ref<WorldEncounterData> encounter = _encounter(WorldTileTypes::Id::TERRAIN_SWAMP, "Moorleichen"_s, 2);
    state->begin_encounter(encounter);
    state->begin_combat(state->pending_encounter, _rng(1));
    assert_eq(state->active_combat->encounter_data, state->pending_encounter);
    _cleanup_created_state();
}

void TestCombatState::test_complete_encounter_debug_return_clears_both_states_together() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    Ref<WorldEncounterData> encounter = _encounter(WorldTileTypes::Id::TERRAIN_SWAMP, "Moorleichen"_s, 2);
    state->begin_encounter(encounter);
    state->begin_combat(state->pending_encounter, _rng(1));
    assert_true(state->has_pending_encounter());
    assert_true(state->has_active_combat());
    state->complete_encounter_debug_return();
    assert_false(state->has_pending_encounter());
    assert_false(state->has_active_combat());
    _cleanup_created_state();
}

static const ClassBinder<TestCombatState> binder_TestCombatState("TestCombatState", "res://tests/test_combat_state.gd", [](ClassInfo& c) {
    c.test(
        "test_combat_map_data_reports_inside_and_outside_positions",
        &TestCombatState::test_combat_map_data_reports_inside_and_outside_positions);
    c.test("test_combat_map_data_blocked_cells_are_not_walkable", &TestCombatState::test_combat_map_data_blocked_cells_are_not_walkable);
    c.test("test_bridge_template_has_11x11_field_size", &TestCombatState::test_bridge_template_has_11x11_field_size);
    c.test("test_water_template_has_11x11_field_size", &TestCombatState::test_water_template_has_11x11_field_size);
    c.test("test_generic_template_has_11x11_field_size", &TestCombatState::test_generic_template_has_11x11_field_size);
    c.test("test_bridge_player_spawn_is_west_bank", &TestCombatState::test_bridge_player_spawn_is_west_bank);
    c.test("test_water_player_spawn_is_standard_position", &TestCombatState::test_water_player_spawn_is_standard_position);
    c.test(
        "test_water_without_pirate_ship_stays_the_plain_variant", &TestCombatState::test_water_without_pirate_ship_stays_the_plain_variant);
    c.test(
        "test_forest_terrain_player_spawn_is_standard_position", &TestCombatState::test_forest_terrain_player_spawn_is_standard_position);
    c.test(
        "test_truly_generic_terrain_player_spawn_is_standard_position",
        &TestCombatState::test_truly_generic_terrain_player_spawn_is_standard_position);
    c.test("test_water_template_is_deterministic_for_same_seed", &TestCombatState::test_water_template_is_deterministic_for_same_seed);
    c.test(
        "test_combat_state_enemy_placement_is_deterministic_for_same_seed",
        &TestCombatState::test_combat_state_enemy_placement_is_deterministic_for_same_seed);
    c.test("test_enemy_count_matches_encounter_data", &TestCombatState::test_enemy_count_matches_encounter_data);
    c.test("test_enemy_count_is_clamped_to_available_candidates", &TestCombatState::test_enemy_count_is_clamped_to_available_candidates);
    c.test("test_enemy_graphic_matches_confirmed_project_mapping", &TestCombatState::test_enemy_graphic_matches_confirmed_project_mapping);
    c.test("test_unresolved_enemy_uses_placeholder_graphic", &TestCombatState::test_unresolved_enemy_uses_placeholder_graphic);
    c.test("test_no_overlap_between_player_enemies_and_obstacles", &TestCombatState::test_no_overlap_between_player_enemies_and_obstacles);
    c.test(
        "test_can_place_actor_rejects_occupied_and_out_of_bounds",
        &TestCombatState::test_can_place_actor_rejects_occupied_and_out_of_bounds);
    c.test(
        "test_initialize_from_encounter_handles_null_encounter_safely",
        &TestCombatState::test_initialize_from_encounter_handles_null_encounter_safely);
    c.test("test_clear_resets_combat_state", &TestCombatState::test_clear_resets_combat_state);
    c.test("test_begin_combat_sets_active_combat", &TestCombatState::test_begin_combat_sets_active_combat);
    c.test("test_begin_combat_ignores_second_call_while_active", &TestCombatState::test_begin_combat_ignores_second_call_while_active);
    c.test("test_clear_active_combat_leaves_no_active_combat", &TestCombatState::test_clear_active_combat_leaves_no_active_combat);
    c.test(
        "test_pending_encounter_and_active_combat_reference_same_encounter_data",
        &TestCombatState::test_pending_encounter_and_active_combat_reference_same_encounter_data);
    c.test(
        "test_complete_encounter_debug_return_clears_both_states_together",
        &TestCombatState::test_complete_encounter_debug_return_clears_both_states_together);
});

}  // namespace ddd
