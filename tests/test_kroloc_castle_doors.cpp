// Uebersetzt aus tests/test_kroloc_castle_doors.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_door_service.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"

namespace ddd {

// Tuertests fuer die Gruft-Tuer in Burg Kroloc (Original Zeile 6012,
// 6200-6212, siehe docs/kroloc_castle_original_inventory.md Abschnitt
// 7.1). Abweichend von der Schatzhoehle: eigener Text ("SCHWERE
// HOLZTUER"), und die Tuer oeffnet sich bereits durch das Suchen selbst
// (kein separates BENUTZE-Wort noetig).
class TestKrolocCastleDoors : public McpTestSuite {
    DDD_CLASS(TestKrolocCastleDoors, McpTestSuite)
public:
    String suite_name() override;
    Ref<DungeonLevelData> _make_level_with_target(Int target_tile);
    Ref<DungeonRuntimeState> _facing_east_state();
    void test_search_finds_heavy_door_with_light_and_opens_it();
    void test_search_finds_nothing_without_light();
    void test_search_with_magic_armor_shows_lock_flavor_text_but_door_already_open();
    void test_search_without_magic_armor_skips_flavor_text_but_door_still_opens();
    void test_schatzhoehle_door_text_unaffected_by_kroloc_addition();
};

String TestKrolocCastleDoors::suite_name() {
    return "kroloc_castle_doors"_s;
}

Ref<DungeonLevelData> TestKrolocCastleDoors::_make_level_with_target(Int target_tile) {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, 3, 1);
    level->cells = array_of<Ref<DungeonCellData>>(
        {make<DungeonCellData>(DungeonCellData::FREE, 0, 0), make<DungeonCellData>(target_tile, 0, 1),
         make<DungeonCellData>(DungeonCellData::WALL, 0, 2)});
    return level;
}

Ref<DungeonRuntimeState> TestKrolocCastleDoors::_facing_east_state() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    return state;
}

void TestKrolocCastleDoors::test_search_finds_heavy_door_with_light_and_opens_it() {
    Ref<DungeonLevelData> level = _make_level_with_target(DungeonCellData::LOCKED);
    Ref<DungeonRuntimeState> state = _facing_east_state();
    TypedArray<String> messages = DungeonDoorService::search(level, state, nullptr, true, "kroloc_castle"_s);
    assert_true(messages.has(DungeonDoorService::MSG_FOUND_HEAVY_DOOR_LINES()[1]));
    assert_false(messages.has(DungeonDoorService::MSG_FOUND_MAGIC_DOOR_LINES()[1]));
    // Abweichend von der Schatzhoehlen-Tuer: hier oeffnet SUCHEN die Tuer
    // bereits (Original Zeile 6204: T=1 vor der Ruestungspruefung).
    assert_true(state->door_pass_flag);
}

void TestKrolocCastleDoors::test_search_finds_nothing_without_light() {
    Ref<DungeonLevelData> level = _make_level_with_target(DungeonCellData::LOCKED);
    Ref<DungeonRuntimeState> state = _facing_east_state();
    TypedArray<String> messages = DungeonDoorService::search(level, state, nullptr, false, "kroloc_castle"_s);
    assert_true(messages.has(DungeonDoorService::MSG_NOTHING));
    assert_false(messages.has(DungeonDoorService::MSG_FOUND_HEAVY_DOOR_LINES()[1]));
    assert_false(state->door_pass_flag);
}

void TestKrolocCastleDoors::test_search_with_magic_armor_shows_lock_flavor_text_but_door_already_open() {
    Ref<DungeonLevelData> level = _make_level_with_target(DungeonCellData::LOCKED);
    Ref<DungeonRuntimeState> state = _facing_east_state();
    Ref<CharacterData> character = make<CharacterData>();
    character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    TypedArray<String> messages = DungeonDoorService::search(level, state, character, true, "kroloc_castle"_s);
    assert_true(messages.has(DungeonDoorService::MSG_FOUND_HEAVY_DOOR_LINES()[1]));
    assert_true(messages.has(DungeonDoorService::MSG_KROLOC_ARMOR_REACTION_1_LINES()[0]));
    assert_true(messages.has(DungeonDoorService::MSG_KROLOC_ARMOR_REACTION_2_LINES()[0]));
    assert_true(state->door_pass_flag);
}

void TestKrolocCastleDoors::test_search_without_magic_armor_skips_flavor_text_but_door_still_opens() {
    Ref<DungeonLevelData> level = _make_level_with_target(DungeonCellData::LOCKED);
    Ref<DungeonRuntimeState> state = _facing_east_state();
    Ref<CharacterData> character = make<CharacterData>();
    character->equipped_armor_id = 0;
    TypedArray<String> messages = DungeonDoorService::search(level, state, character, true, "kroloc_castle"_s);
    assert_true(messages.has(DungeonDoorService::MSG_FOUND_HEAVY_DOOR_LINES()[1]));
    assert_false(messages.has(DungeonDoorService::MSG_KROLOC_ARMOR_REACTION_1_LINES()[0]));
    assert_true(state->door_pass_flag);
}

// Schatzhoehle (kein dungeon_id-Argument bzw. anderer Wert) bleibt
// unveraendert -- Regressionsschutz fuer die Parametrisierung. Der
// Passierschein wird hier (ohne magische Ruestung) gesetzt -- siehe
// Korrektur in dungeon_door_service.gd (ddd.twnm.prg Zeile 6204).
void TestKrolocCastleDoors::test_schatzhoehle_door_text_unaffected_by_kroloc_addition() {
    Ref<DungeonLevelData> level = _make_level_with_target(DungeonCellData::LOCKED);
    Ref<DungeonRuntimeState> state = _facing_east_state();
    TypedArray<String> messages = DungeonDoorService::search(level, state, nullptr, true);
    assert_true(messages.has(DungeonDoorService::MSG_FOUND_MAGIC_DOOR_LINES()[1]));
    assert_false(messages.has(DungeonDoorService::MSG_FOUND_HEAVY_DOOR_LINES()[1]));
    assert_true(state->door_pass_flag);
}

static const ClassBinder<TestKrolocCastleDoors> binder_TestKrolocCastleDoors(
    "TestKrolocCastleDoors", "res://tests/test_kroloc_castle_doors.gd", [](ClassInfo& c) {
        c.test(
            "test_search_finds_heavy_door_with_light_and_opens_it",
            &TestKrolocCastleDoors::test_search_finds_heavy_door_with_light_and_opens_it);
        c.test("test_search_finds_nothing_without_light", &TestKrolocCastleDoors::test_search_finds_nothing_without_light);
        c.test(
            "test_search_with_magic_armor_shows_lock_flavor_text_but_door_already_open",
            &TestKrolocCastleDoors::test_search_with_magic_armor_shows_lock_flavor_text_but_door_already_open);
        c.test(
            "test_search_without_magic_armor_skips_flavor_text_but_door_still_opens",
            &TestKrolocCastleDoors::test_search_without_magic_armor_skips_flavor_text_but_door_still_opens);
        c.test(
            "test_schatzhoehle_door_text_unaffected_by_kroloc_addition",
            &TestKrolocCastleDoors::test_schatzhoehle_door_text_unaffected_by_kroloc_addition);
    });

}  // namespace ddd
