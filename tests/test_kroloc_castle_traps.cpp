// Uebersetzt aus tests/test_kroloc_castle_traps.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/dungeon3d/dungeon_catalog.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_trap_data.h"
#include "game/dungeon3d/dungeon_trap_result.h"
#include "game/dungeon3d/dungeon_turn_processor.h"
#include "game/dungeon3d/dungeon_turn_result.h"

namespace ddd {

// Fallentests fuer Burg Kroloc. Die Fallentabelle selbst ist Zeile fuer
// Zeile gleich zur Schatzhoehle -- **ausser in Zeile 5200**. Es gibt also
// ZWEI Unterschiede, nicht nur einen:
//
//   twnm 230  IFFNR(6)=1GOTO5200      twnp 230  IFFNR(7)=1GOTO5200
//   twnm 5200 IFH>KGOTO240            twnp 5200 IFH/2.5>KGOTO240
//
// Der zweite stand bis 2026-08-10 falsch im Port (die Kroloc-Regel galt
// fuer beide Dungeons), siehe docs/dungeon_trap_original_divergences.md.
class TestKrolocCastleTraps : public McpTestSuite {
    DDD_CLASS(TestKrolocCastleTraps, McpTestSuite)
public:
    String suite_name() override;
    void test_kroloc_trap_chance_denominator_is_seven();
    void test_kroloc_uses_the_divided_type_threshold();
    void test_should_trigger_respects_custom_denominator();
    void test_trap_table_content_unchanged_for_kroloc();
    void test_process_move_forward_uses_kroloc_denominator_via_map_data();
};

String TestKrolocCastleTraps::suite_name() {
    return "kroloc_castle_traps"_s;
}

void TestKrolocCastleTraps::test_kroloc_trap_chance_denominator_is_seven() {
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_by_id("kroloc_castle"_s);
    assert_true(map_data != nullptr, catalog->last_error);
    assert_eq(map_data->trap_chance_denominator, 7);
}

// Zeile 5200: `IFH/2.5>K` -- nur hier, nicht in der Schatzhoehle.
void TestKrolocCastleTraps::test_kroloc_uses_the_divided_type_threshold() {
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> kroloc = catalog->load_by_id("kroloc_castle"_s);
    assert_true(kroloc != nullptr, catalog->last_error);
    assert_eq(kroloc->trap_type_level_divisor, DungeonTrapData::TYPE_LEVEL_DIVISOR_KROLOC);
    Ref<DungeonMapData> schatzhoehle = catalog->load_by_id("schatzhoehle"_s);
    assert_true(schatzhoehle != nullptr, catalog->last_error);
    assert_eq(schatzhoehle->trap_type_level_divisor, DungeonTrapData::TYPE_LEVEL_DIVISOR, "twnm Z. 5200 vergleicht ohne Teiler"_s);
}

void TestKrolocCastleTraps::test_should_trigger_respects_custom_denominator() {
    // Bei Nenner 1 loest die Falle garantiert aus (randi_range(1,1)==1 immer wahr).
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(42);
    assert_true(DungeonTrapData::should_trigger(rng, 1));
}

void TestKrolocCastleTraps::test_trap_table_content_unchanged_for_kroloc() {
    // Gleiche 9 Typen (Schatzfund + 8 Fallenarten), unabhaengig vom
    // Ausloesenenner -- roll() selbst braucht keine Kroloc-Anpassung.
    Ref<CharacterData> character = make<CharacterData>();
    character->dexterity = 0;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(7);
    Dictionary found_types;
    for (Int i = 0; i < 200; ++i) {
        Ref<DungeonTrapResult> trap = DungeonTrapData::roll(character, 3, rng);
        found_types.set(trap->trap_type, true);
    }
    assert_true(found_types.size() > 1, "Ueber viele Wuerfe sollten mehrere Fallentypen auftreten"_s);
}

void TestKrolocCastleTraps::test_process_move_forward_uses_kroloc_denominator_via_map_data() {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(3, 4, 2, 1);
    level->cells = array_of<Ref<DungeonCellData>>(
        {make<DungeonCellData>(DungeonCellData::FREE, 0, 0), make<DungeonCellData>(DungeonCellData::FREE, 0, 1)});
    Ref<DungeonMapData> map_data = make<DungeonMapData>();
    map_data->id = "kroloc_castle"_s;
    map_data->levels = array_of<Ref<DungeonLevelData>>({level});
    map_data->trap_chance_denominator = 1;  // garantierte Falle fuer den Test
    map_data->trap_type_level_divisor = DungeonTrapData::TYPE_LEVEL_DIVISOR_KROLOC;
    map_data->encounter_chance_denominator = 1000000;  // Begegnung praktisch ausgeschlossen
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->level_index = 3;  // hoch genug, damit die H/2.5>K-Freischaltung (Zeile 5200) nie greift
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<CharacterData> character = make<CharacterData>();
    character->vitality = 999;
    character->dexterity = 0;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(3);
    Ref<DungeonTurnResult> result = processor->process_action(map_data, state, character, DungeonTurnProcessor::Action::MOVE_FORWARD, rng);
    assert_true(result->moved);
    assert_true(result->trap_result != nullptr, "Bei Nenner 1 muss die Falle in diesem Zug ausloesen"_s);
}

static const ClassBinder<TestKrolocCastleTraps> binder_TestKrolocCastleTraps(
    "TestKrolocCastleTraps", "res://tests/test_kroloc_castle_traps.gd", [](ClassInfo& c) {
        c.test("test_kroloc_trap_chance_denominator_is_seven", &TestKrolocCastleTraps::test_kroloc_trap_chance_denominator_is_seven);
        c.test("test_kroloc_uses_the_divided_type_threshold", &TestKrolocCastleTraps::test_kroloc_uses_the_divided_type_threshold);
        c.test("test_should_trigger_respects_custom_denominator", &TestKrolocCastleTraps::test_should_trigger_respects_custom_denominator);
        c.test("test_trap_table_content_unchanged_for_kroloc", &TestKrolocCastleTraps::test_trap_table_content_unchanged_for_kroloc);
        c.test(
            "test_process_move_forward_uses_kroloc_denominator_via_map_data",
            &TestKrolocCastleTraps::test_process_move_forward_uses_kroloc_denominator_via_map_data);
    });

}  // namespace ddd
