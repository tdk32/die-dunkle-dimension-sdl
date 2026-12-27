// Uebersetzt aus tests/test_new_game_start.gd
#include "tests/suite.h"

#include "game/combat/combat_enemy_stats.h"
#include "game/core/game_state.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_enemy_data.h"
#include "game/world/world_monster_service.h"
#include "game/world/world_monster_slot.h"
#include "game/world/world_monster_state.h"

namespace ddd {

// Startposition und feste Startseeschlange gegen ddd.prep.prg Z. 1430/1450
// (siehe docs/new_game_start_analysis.md).
class TestNewGameStart : public McpTestSuite {
    DDD_CLASS(TestNewGameStart, McpTestSuite)
public:
    inline static const String MAP_PATH = "res://data/maps/world_map.json"_s;
    // ddd.prep.prg Z. 1430: POKE49154,64 / POKE49155,89 -- Peek-Koordinaten.
    static constexpr Vector2i ORIGINAL_PEEK_START = Vector2i(64, 89);
    // Versatz zwischen Peek-Literal und extrahiertem Raster (json_x = peek_x - 3).
    static constexpr Int PEEK_TO_JSON_X_OFFSET = -3;

    String suite_name() override;
    Array _map_rows();
    Int _tile_at(Array rows, Vector2i position);
    void test_start_position_is_the_original_literal_minus_the_column_offset();
    void test_start_tile_is_shallow_water();
    void test_druid_hut_is_three_fields_east_and_unique();
    void test_path_east_reaches_land_before_the_hut();
    void test_new_game_state_holds_exactly_one_preset_slot();
    void test_preset_slot_is_the_sea_serpent();
    void test_preset_movement_type_matches_the_stat_table();
    void test_preset_offset_matches_the_pokes();
    void test_preset_ignores_the_minimum_level_gate();
    void test_preset_starts_outside_the_visible_frame_but_inside_the_moving_frame();
    void test_preset_can_swim_east_into_the_lake();
    Ref<GameStateData> _game_state();
    void test_begin_new_game_places_the_sea_serpent();
    void test_character_creation_reset_also_places_it();
    void test_saved_state_round_trip_keeps_the_slot_count();
};

String TestNewGameStart::suite_name() {
    return "new_game_start"_s;
}

Array TestNewGameStart::_map_rows() {
    Ref<FileAccess> file = FileAccess::open(MAP_PATH, FileAccess::READ);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    return parsed.to<Array>();
}

Int TestNewGameStart::_tile_at(Array rows, Vector2i position) {
    return to_int(rows[position.y][position.x]);
}

// --- Startposition ---

void TestNewGameStart::test_start_position_is_the_original_literal_minus_the_column_offset() {
    assert_eq(GameStateData::NEW_GAME_START_POSITION, Vector2i(ORIGINAL_PEEK_START.x + PEEK_TO_JSON_X_OFFSET, ORIGINAL_PEEK_START.y));
    assert_eq(GameStateData::NEW_GAME_START_POSITION, Vector2i(61, 89));
}

// Der Spieler startet im See -- das Loesungsheft Z. 98 sagt "verlasse sofort
// den See in Richtung Osten".
void TestNewGameStart::test_start_tile_is_shallow_water() {
    Array rows = _map_rows();
    assert_eq(_tile_at(rows, GameStateData::NEW_GAME_START_POSITION), WorldTileTypes::Id::TERRAIN_WATER_SHALLOW);
}

// Gegenprobe des Versatzes: die Druidenhuette (Tile 14) kommt kartenweit genau
// einmal vor und liegt drei Felder oestlich des Startfelds. Bis 2026-08-09
// setzte der Port den Spieler genau dorthin.
void TestNewGameStart::test_druid_hut_is_three_fields_east_and_unique() {
    Array rows = _map_rows();
    TypedArray<Vector2i> hut_positions;
    for (Int y = 0, y_end = rows.size(); y < y_end; ++y) {
        Array row = rows[y].to<Array>();
        for (Int x = 0, x_end = row.size(); x < x_end; ++x) {
            if (to_int(row[x]) == WorldTileTypes::Id::LOCATION_DRUID_HUT) {
                hut_positions.append(Vector2i(x, y));
            }
        }
    }
    assert_eq(hut_positions.size(), 1, "Tile 14 muss kartenweit einmalig sein"_s);
    assert_eq(hut_positions[0], Vector2i(64, 89));
    assert_eq(
        hut_positions[0] - GameStateData::NEW_GAME_START_POSITION, Vector2i(3, 0), "die Huette liegt drei Felder oestlich des Starts"_s);
}

// Der Weg nach Osten muss aus dem Wasser heraus auf Land fuehren (Z. 98).
void TestNewGameStart::test_path_east_reaches_land_before_the_hut() {
    Array rows = _map_rows();
    Vector2i start = GameStateData::NEW_GAME_START_POSITION;
    for (Int step : array_of<Int>({1, 2})) {
        Int tile = _tile_at(rows, start + Vector2i(step, 0));
        assert_eq(tile, WorldTileTypes::Id::TERRAIN_GRASSLAND, "Schritt %d nach Osten"_s % step);
    }
}

// --- Feste Startseeschlange ---

void TestNewGameStart::test_new_game_state_holds_exactly_one_preset_slot() {
    Ref<WorldMonsterState> state = WorldMonsterState::for_new_game();
    assert_eq(state->active_count(), 1, "nur Slot 1 wird vorbelegt (Z. 1450)"_s);
    assert_eq(state->slots.size(), WorldMonsterSlot::SLOT_COUNT);
    assert_true(state->slots[0]->is_active(), "das Original belegt den ersten benutzten Slot"_s);
}

// POKE49168,35 -> 35 = 32 + 3, Index 3 = SEESCHLANGE.
void TestNewGameStart::test_preset_slot_is_the_sea_serpent() {
    Ref<WorldMonsterSlot> slot = WorldMonsterState::for_new_game()->slots[0];
    assert_eq(slot->enemy_index, 3);
    assert_eq(slot->tile_id(), 35, "Kachelwert muss dem gepokten 35 entsprechen"_s);
    Dictionary stats = CombatEnemyStats::get_stats_by_index(slot->enemy_index);
    assert_eq(to_string(stats["name"_s]), "SEESCHLANGE"_s);
}

// POKE49178,1 -- und die Kampfwerttabelle muss dasselbe sagen.
void TestNewGameStart::test_preset_movement_type_matches_the_stat_table() {
    Ref<WorldMonsterSlot> slot = WorldMonsterState::for_new_game()->slots[0];
    assert_eq(slot->movement_type, WorldEnemyData::MovementType::SWIM);
    Dictionary stats = CombatEnemyStats::get_stats_by_index(slot->enemy_index);
    assert_eq(to_int(stats["movement_type"_s]), slot->movement_type);
}

// POKE49188,250 (Zweierkomplement -6) und POKE49198,2.
void TestNewGameStart::test_preset_offset_matches_the_pokes() {
    Ref<WorldMonsterSlot> slot = WorldMonsterState::for_new_game()->slots[0];
    assert_eq(slot->offset, Vector2i(-6, 2));
    assert_eq(250 - 256, slot->offset.x, "250 als Zweierkomplement ist -6"_s);
}

// Die Mindeststufe 5 der Seeschlange wird bewusst umgangen -- der Spieler
// beginnt auf Stufe 1. Das Loesungsheft warnt genau deshalb vor ihr.
void TestNewGameStart::test_preset_ignores_the_minimum_level_gate() {
    Dictionary stats = CombatEnemyStats::get_stats_by_index(WorldMonsterState::START_SEA_SERPENT_ENEMY_INDEX);
    assert_true(to_int(stats["minimum_level"_s]) > 1, "sonst waere hier nichts zu umgehen"_s);
}

// `|dx| = 6`: ausserhalb des Zeichenrahmens (+-5), innerhalb des
// Bewegungsrahmens (+-6). Die Schlange ist im ersten Zug unsichtbar.
void TestNewGameStart::test_preset_starts_outside_the_visible_frame_but_inside_the_moving_frame() {
    Ref<WorldMonsterState> state = WorldMonsterState::for_new_game();
    assert_true(WorldMonsterService::visible_slots(state).is_empty(), "im ersten Zug nicht sichtbar"_s);
    assert_eq(absi(state->slots[0]->offset.x), 6);
}

// Sie steht auf Gebirge, darf aber nach Osten auf Wasser ziehen -- die
// Bewegungsregel prueft nur das Zielfeld.
void TestNewGameStart::test_preset_can_swim_east_into_the_lake() {
    Array rows = _map_rows();
    Ref<WorldMonsterSlot> slot = WorldMonsterState::for_new_game()->slots[0];
    Vector2i serpent = GameStateData::NEW_GAME_START_POSITION + slot->offset;
    assert_eq(serpent, Vector2i(55, 91));
    assert_eq(_tile_at(rows, serpent), WorldTileTypes::Id::TERRAIN_MOUNTAIN);
    Vector2i target = serpent + Vector2i(1, 0);
    assert_eq(_tile_at(rows, target), WorldTileTypes::Id::TERRAIN_WATER_SHALLOW);
    assert_true(
        WorldMonsterService::can_move_onto(slot->movement_type, _tile_at(rows, target)),
        "eine Wasserkreatur muss auf flaches Wasser ziehen koennen"_s);
}

// --- Verdrahtung im GameState ---

Ref<GameStateData> TestNewGameStart::_game_state() {
    Ref<SceneTree> tree = cast<SceneTree>(Engine::get_main_loop());
    if (tree == nullptr) {
        return nullptr;
    }
    return cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
}

void TestNewGameStart::test_begin_new_game_places_the_sea_serpent() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    state->begin_new_game();
    assert_eq(state->player_map_position, GameStateData::NEW_GAME_START_POSITION);
    assert_eq(state->world_monster_state->active_count(), 1);
    assert_eq(state->world_monster_state->slots[0]->enemy_index, 3);
    assert_eq(state->world_monster_state->slots[0]->offset, Vector2i(-6, 2));
}

void TestNewGameStart::test_character_creation_reset_also_places_it() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->prepare_for_character_creation();
    assert_eq(state->player_map_position, GameStateData::NEW_GAME_START_POSITION);
    assert_eq(state->world_monster_state->active_count(), 1);
    state->reset_for_tests();
}

// Ein geladener Spielstand darf die Schlange NICHT erneut hinzufuegen -- der
// Slotzustand wird gespeichert und wiederhergestellt.
void TestNewGameStart::test_saved_state_round_trip_keeps_the_slot_count() {
    Ref<WorldMonsterState> state = WorldMonsterState::for_new_game();
    Ref<WorldMonsterState> restored = WorldMonsterState::from_dict(state->to_dict());
    assert_eq(restored->active_count(), 1);
    assert_eq(restored->slots[0]->enemy_index, 3);
    assert_eq(restored->slots[0]->offset, Vector2i(-6, 2));
    // Nach dem Toeten bleibt der Slot leer, auch ueber einen Rundlauf.
    restored->slots[0]->clear();
    Ref<WorldMonsterState> again = WorldMonsterState::from_dict(restored->to_dict());
    assert_eq(again->active_count(), 0, "geladener Zustand darf nichts nachlegen"_s);
}

static const ClassBinder<TestNewGameStart> binder_TestNewGameStart(
    "TestNewGameStart", "res://tests/test_new_game_start.gd", [](ClassInfo& c) {
        c.test(
            "test_start_position_is_the_original_literal_minus_the_column_offset",
            &TestNewGameStart::test_start_position_is_the_original_literal_minus_the_column_offset);
        c.test("test_start_tile_is_shallow_water", &TestNewGameStart::test_start_tile_is_shallow_water);
        c.test("test_druid_hut_is_three_fields_east_and_unique", &TestNewGameStart::test_druid_hut_is_three_fields_east_and_unique);
        c.test("test_path_east_reaches_land_before_the_hut", &TestNewGameStart::test_path_east_reaches_land_before_the_hut);
        c.test("test_new_game_state_holds_exactly_one_preset_slot", &TestNewGameStart::test_new_game_state_holds_exactly_one_preset_slot);
        c.test("test_preset_slot_is_the_sea_serpent", &TestNewGameStart::test_preset_slot_is_the_sea_serpent);
        c.test("test_preset_movement_type_matches_the_stat_table", &TestNewGameStart::test_preset_movement_type_matches_the_stat_table);
        c.test("test_preset_offset_matches_the_pokes", &TestNewGameStart::test_preset_offset_matches_the_pokes);
        c.test("test_preset_ignores_the_minimum_level_gate", &TestNewGameStart::test_preset_ignores_the_minimum_level_gate);
        c.test(
            "test_preset_starts_outside_the_visible_frame_but_inside_the_moving_frame",
            &TestNewGameStart::test_preset_starts_outside_the_visible_frame_but_inside_the_moving_frame);
        c.test("test_preset_can_swim_east_into_the_lake", &TestNewGameStart::test_preset_can_swim_east_into_the_lake);
        c.test("test_begin_new_game_places_the_sea_serpent", &TestNewGameStart::test_begin_new_game_places_the_sea_serpent);
        c.test("test_character_creation_reset_also_places_it", &TestNewGameStart::test_character_creation_reset_also_places_it);
        c.test("test_saved_state_round_trip_keeps_the_slot_count", &TestNewGameStart::test_saved_state_round_trip_keeps_the_slot_count);
    });

}  // namespace ddd
