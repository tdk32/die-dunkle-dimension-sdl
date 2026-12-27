// Uebersetzt aus tests/test_dungeon_mid_output_blank_lines.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_door_service.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_turn_processor.h"
#include "game/dungeon3d/dungeon_turn_result.h"
#include "game/dungeon3d/kroloc_crypt_combat_service.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"
#include "game/quests/world_flag_catalog.h"

namespace ddd {

// Abweichung Nr. 325: Leerzeilen MITTEN in Dungeon-Ausgaben -- zwei
// `SYS5681` ohne `PRINT` dazwischen (Sweep `tools/find_mid_output_blank_lines.py`)
// und die Wartemarke aus `GOSUB6230` bzw. Z. 5382.
class TestDungeonMidOutputBlankLines : public McpTestSuite {
    DDD_CLASS(TestDungeonMidOutputBlankLines, McpTestSuite)
public:
    String suite_name() override;
    Ref<GameFlagState> _flag_state();
    Ref<DungeonLevelData> _door_level();
    Ref<DungeonRuntimeState> _east_state();
    Ref<CharacterData> _armoured();
    void test_the_magic_door_reaction_has_its_blank_line_and_key_pause();
    void test_the_heavy_door_reaction_has_its_blank_lines_and_key_pause();
    void test_the_door_without_armour_has_no_key_pause();
    void test_the_search_turn_carries_the_door_pause();
    void test_the_treasure_room_keeps_its_blank_lines();
    void test_the_count_dies_with_blank_lines_pause_and_cyan();
};

String TestDungeonMidOutputBlankLines::suite_name() {
    return "dungeon_mid_output_blank_lines"_s;
}

Ref<GameFlagState> TestDungeonMidOutputBlankLines::_flag_state() {
    Ref<WorldFlagCatalog> catalog = make<WorldFlagCatalog>();
    catalog->load_default();
    Ref<GameFlagState> flag_state = make<GameFlagState>();
    flag_state->configure(catalog);
    return flag_state;
}

Ref<DungeonLevelData> TestDungeonMidOutputBlankLines::_door_level() {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, 3, 1);
    level->cells = array_of<Ref<DungeonCellData>>(
        {make<DungeonCellData>(DungeonCellData::FREE, 0, 0), make<DungeonCellData>(DungeonCellData::LOCKED, 0, 1),
         make<DungeonCellData>(DungeonCellData::WALL, 0, 2)});
    return level;
}

Ref<DungeonRuntimeState> TestDungeonMidOutputBlankLines::_east_state() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    return state;
}

Ref<CharacterData> TestDungeonMidOutputBlankLines::_armoured() {
    Ref<CharacterData> character = make<CharacterData>();
    character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    return character;
}

// `twnm` Z. 6207 `SYS5681:SYS5681` vor `DU TRÄGST DIE`, Z. 6210
// `GOSUB6230:PRINT"{9F}ES ERSCHEINT"` -- Wartemarke, keine zweite Leerzeile.
void TestDungeonMidOutputBlankLines::test_the_magic_door_reaction_has_its_blank_line_and_key_pause() {
    TypedArray<Int> pauses;
    TypedArray<String> messages = [&] {
        const Ref<DungeonLevelData> part1 = _door_level();
        const Ref<DungeonRuntimeState> part2 = _east_state();
        const Ref<CharacterData> part3 = _armoured();
        const TypedArray<Int> part8 = pauses;
        return DungeonDoorService::search(part1, part2, part3, true, ""_s, TypedArray<String>(), Dictionary(), part8);
    }();
    Int first = messages.find(DungeonDoorService::MSG_MAGIC_ARMOR_REACTION_1_LINES()[0]);
    assert_eq(messages[first - 1], ""_s, "Leerzeile vor DU TRÄGST DIE"_s);
    assert_eq(messages[first - 2], DungeonDoorService::MSG_FOUND_MAGIC_DOOR_LINES()[1]);
    Int second = messages.find(DungeonDoorService::MSG_MAGIC_ARMOR_REACTION_2_LINES()[0]);
    assert_eq(messages[second - 1], "RIESENLINDWURMS."_s, "ES ERSCHEINT folgt ohne Leerzeile"_s);
    assert_eq(pauses, array_of<Int>({second}), "die Wartemarke steht vor ES ERSCHEINT"_s);
}

// `twnp` Z. 6207 `SYS5681:SYS5681` vor `OB SIE WOHL VER-`; 6230 endet auf
// `SYS5681`, Z. 6211 beginnt damit -- Wartemarke UND eine Leerzeile.
void TestDungeonMidOutputBlankLines::test_the_heavy_door_reaction_has_its_blank_lines_and_key_pause() {
    TypedArray<Int> pauses;
    TypedArray<String> messages = [&] {
        const Ref<DungeonLevelData> part1 = _door_level();
        const Ref<DungeonRuntimeState> part2 = _east_state();
        const Ref<CharacterData> part3 = _armoured();
        const String part5 = DungeonDoorService::KROLOC_DUNGEON_ID;
        const TypedArray<Int> part8 = pauses;
        return DungeonDoorService::search(part1, part2, part3, true, part5, TypedArray<String>(), Dictionary(), part8);
    }();
    Int first = messages.find(DungeonDoorService::MSG_KROLOC_ARMOR_REACTION_1_LINES()[0]);
    assert_eq(messages[first - 1], ""_s, "Leerzeile vor OB SIE WOHL VER-"_s);
    Int second = messages.find(DungeonDoorService::MSG_KROLOC_ARMOR_REACTION_2_LINES()[0]);
    assert_eq(messages[second - 1], ""_s, "Leerzeile vor NEIN, EIN DRUCK"_s);
    assert_eq(messages[second - 2], "SCHLOSSEN IST?"_s);
    assert_eq(pauses, array_of<Int>({second - 1}), "die Wartemarke steht vor der Leerzeile"_s);
}

// Ohne Ruestung keine Reaktion -- und dann auch keine Pause.
void TestDungeonMidOutputBlankLines::test_the_door_without_armour_has_no_key_pause() {
    TypedArray<Int> pauses;
    TypedArray<String> messages = [&] {
        const Ref<DungeonLevelData> part1 = _door_level();
        const Ref<DungeonRuntimeState> part2 = _east_state();
        const Ref<CharacterData> part3 = make<CharacterData>();
        const TypedArray<Int> part8 = pauses;
        return DungeonDoorService::search(part1, part2, part3, true, ""_s, TypedArray<String>(), Dictionary(), part8);
    }();
    assert_false(messages.has(""_s));
    assert_true(pauses.is_empty());
}

// Der Verarbeiter verschiebt die Pausenindizes um die Meldungen davor.
void TestDungeonMidOutputBlankLines::test_the_search_turn_carries_the_door_pause() {
    Ref<DungeonMapData> map_data = make<DungeonMapData>();
    map_data->id = "test_dungeon"_s;
    map_data->levels = array_of<Ref<DungeonLevelData>>({_door_level()});
    Ref<DungeonRuntimeState> state = _east_state();
    state->light_source = DungeonRuntimeState::LightSource::LAMP;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<DungeonTurnResult> result = [&] {
        const Ref<DungeonMapData> part1 = map_data;
        const Ref<DungeonRuntimeState> part2 = state;
        const Ref<CharacterData> part3 = _armoured();
        const Int part4 = DungeonTurnProcessor::Action::SEARCH;
        const Ref<RandomNumberGenerator> part5 = rng;
        const Ref<GameFlagState> part7 = _flag_state();
        return processor->process_action(part1, part2, part3, part4, part5, nullptr, part7);
    }();
    Int second = result->messages.find(DungeonDoorService::MSG_MAGIC_ARMOR_REACTION_2_LINES()[0]);
    assert_true(second > 0, "Tuerreaktion fehlt: %s"_s % array({result->messages}));
    assert_true(result->key_pause_before_message.has(second));
}

// `twnm` Z. 5618 `SYS5681:SYS5681` vor `DANN BEMERKST DU`; Z. 5620 endet auf
// `SYS5681`, Z. 5621 setzt ein zweites -- Wartemarke und eine Leerzeile.
void TestDungeonMidOutputBlankLines::test_the_treasure_room_keeps_its_blank_lines() {
    Ref<DungeonMapData> map_data = make<DungeonMapData>();
    map_data->id = "test_dungeon"_s;
    map_data->levels = array_of<Ref<DungeonLevelData>>({_door_level()});
    Ref<GameFlagState> flag_state = _flag_state();
    Ref<QuestItemState> quest_item_state = make<QuestItemState>();
    quest_item_state->load_default();
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    for (Int visit = 0; visit < 2; ++visit) {
        Ref<DungeonRuntimeState> state = _east_state();
        state->door_pass_flag = true;
        state->door_pass_from_claw = true;
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(1);
        Ref<DungeonTurnResult> result = processor->process_action(
            map_data, state, make<CharacterData>(), DungeonTurnProcessor::Action::MOVE_FORWARD, rng, quest_item_state, flag_state);
        Int hint_1 = result->messages.find(DungeonTurnProcessor::MSG_TREASURE_ROOM_SHARD_HINT_1);
        assert_eq(result->messages[hint_1 - 1], ""_s, "Besuch %d: Leerzeile vor DANN BEMERKST"_s % visit);
        Int hint_2 = result->messages.find(DungeonTurnProcessor::MSG_TREASURE_ROOM_SHARD_HINT_2);
        assert_eq(result->messages[hint_2 - 1], ""_s, "Besuch %d: Leerzeile vor ES IST DER"_s % visit);
        assert_true(result->key_pause_before_message.has(hint_2 - 1), "Besuch %d: die Wartemarke steht vor der Leerzeile"_s % visit);
    }
}

// `twnp` Z. 5380-5385, am Original gemessen: Leerzeile, Stossszene,
// Wartemarke, `GRAF KROLOC / IST TOT!` in Cyan, eine Leerzeile (Nr. 389).
void TestDungeonMidOutputBlankLines::test_the_count_dies_with_blank_lines_pause_and_cyan() {
    Ref<QuestItemState> quest_item_state = make<QuestItemState>();
    quest_item_state->load_default();
    quest_item_state->grant_quest_item(KrolocCryptCombatService::EICHENDOLCH_ITEM);
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<DungeonTurnResult> result = [&] {
        const Ref<DungeonRuntimeState> part1 = make<DungeonRuntimeState>();
        const Ref<CharacterData> part2 = make<CharacterData>();
        const Ref<QuestItemState> part3 = quest_item_state;
        const Ref<GameFlagState> part4 = _flag_state();
        const Ref<RandomNumberGenerator> part6 = rng;
        return processor->process_crypt_use_item(part1, part2, part3, part4, "DOLC"_s, part6);
    }();
    assert_true(result->crypt_combat_victory);
    assert_eq(result->messages, array_of<String>({""_s, KrolocCryptCombatService::MSG_KILL_1, KrolocCryptCombatService::MSG_KILL_2, ""_s}));
    assert_eq(result->key_pause_before_message, array_of<Int>({2}));
    assert_eq(to_int(result->message_color_indices.get(2, -1)), DungeonTurnResult::COLOR_CYAN);
}

static const ClassBinder<TestDungeonMidOutputBlankLines> binder_TestDungeonMidOutputBlankLines(
    "TestDungeonMidOutputBlankLines", "res://tests/test_dungeon_mid_output_blank_lines.gd", [](ClassInfo& c) {
        c.test(
            "test_the_magic_door_reaction_has_its_blank_line_and_key_pause",
            &TestDungeonMidOutputBlankLines::test_the_magic_door_reaction_has_its_blank_line_and_key_pause);
        c.test(
            "test_the_heavy_door_reaction_has_its_blank_lines_and_key_pause",
            &TestDungeonMidOutputBlankLines::test_the_heavy_door_reaction_has_its_blank_lines_and_key_pause);
        c.test(
            "test_the_door_without_armour_has_no_key_pause",
            &TestDungeonMidOutputBlankLines::test_the_door_without_armour_has_no_key_pause);
        c.test("test_the_search_turn_carries_the_door_pause", &TestDungeonMidOutputBlankLines::test_the_search_turn_carries_the_door_pause);
        c.test(
            "test_the_treasure_room_keeps_its_blank_lines", &TestDungeonMidOutputBlankLines::test_the_treasure_room_keeps_its_blank_lines);
        c.test(
            "test_the_count_dies_with_blank_lines_pause_and_cyan",
            &TestDungeonMidOutputBlankLines::test_the_count_dies_with_blank_lines_pause_and_cyan);
    });

}  // namespace ddd
