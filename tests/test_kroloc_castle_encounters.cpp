// Uebersetzt aus tests/test_kroloc_castle_encounters.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/dungeon3d/dungeon_catalog.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_encounter_service.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_monster_stats.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_turn_processor.h"
#include "game/dungeon3d/dungeon_turn_result.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Begegnungstests fuer Burg Kroloc (Original Zeile 240: `FNR(5)=1`,
// Freischaltteiler `INT(idx/11)<Ebene` -- siehe
// docs/kroloc_castle_original_inventory.md Abschnitt 9).
class TestKrolocCastleEncounters : public McpTestSuite {
    DDD_CLASS(TestKrolocCastleEncounters, McpTestSuite)
public:
    String suite_name() override;
    void test_kroloc_encounter_parameters();
    void test_should_trigger_respects_custom_denominator();
    void test_level_divisor_widens_candidate_pool_on_early_levels();
    void test_process_action_with_guaranteed_encounter_chance_creates_real_encounter();
};

String TestKrolocCastleEncounters::suite_name() {
    return "kroloc_castle_encounters"_s;
}

void TestKrolocCastleEncounters::test_kroloc_encounter_parameters() {
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_by_id("kroloc_castle"_s);
    assert_true(map_data != nullptr, catalog->last_error);
    assert_eq(map_data->encounter_chance_denominator, 5);
    assert_eq(map_data->encounter_level_divisor, 11);
}

void TestKrolocCastleEncounters::test_should_trigger_respects_custom_denominator() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(11);
    assert_true(DungeonEncounterService::should_trigger(rng, 1));
}

// Original-Freischaltteiler 11 (statt 4 bei der Schatzhoehle) laesst bei
// niedrigen Ebenen mehr Original-Monsterindizes zu (`INT(idx/11)<Ebene`
// ist bei gleichem idx seltener wahr als `INT(idx/4)<Ebene`) -- der
// Kroloc-Teiler ist also grosszuegiger je Ebene, nie enger. Direkte
// Nachbildung der Original-Freischaltformel (siehe
// DungeonEncounterService.build_encounter()) statt eines privaten
// Hilfsaufrufs -- die vormals bestehende private
// `_candidates_for_level()`-Methode wurde mit der Katalogkorrektur
// entfernt (siehe docs/dungeon_encounter_service_correction.md).
void TestKrolocCastleEncounters::test_level_divisor_widens_candidate_pool_on_early_levels() {
    Callable eligible_count = lambda(this, [=, this](Int level_divisor, Int dungeon_level_number) mutable -> Int {
        Int count = 0;
        for (Int m = 0; m < DungeonMonsterStats::MONSTER_COUNT; ++m) {
            if (idiv(m, level_divisor) < dungeon_level_number) {
                count += 1;
            }
        }
        return count;
    });
    Int eligible_kroloc = eligible_count.call(11, 1).to<Int>();
    Int eligible_default = eligible_count.call(4, 1).to<Int>();
    assert_true(eligible_kroloc >= eligible_default);
}

// Seit der Katalogkorrektur (siehe docs/dungeon_encounter_service_correction.md)
// liefert build_encounter() bei garantiertem Begegnungswurf (Nenner 1) und
// ausreichend hoher Ebenenfreischaltung tatsaechlich ein echtes
// Begegnungsobjekt mit einem der 32 Original-Dungeonmonster -- vorher
// (siehe Git-Historie) lieferte der fehlerhafte Weltkarten-Katalogzugriff
// hier IMMER null. `encounter_level_divisor=32` (statt des realistischen
// Kroloc-Werts 11, der bereits in test_kroloc_encounter_parameters()
// geprueft wird) garantiert, dass JEDER der 32 moeglichen Wuerfe
// (`int(idx/32)<1` fuer alle idx 0..31) bereits auf `level_index=0`
// freigeschaltet ist -- kein Seed-abhaengiges Flackern zwischen
// "Begegnung"/"keine Begegnung". `level_index` bleibt bei 0, damit
// `map_data.get_level()` die einzige definierte Testebene findet.
void TestKrolocCastleEncounters::test_process_action_with_guaranteed_encounter_chance_creates_real_encounter() {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, 2, 1);
    level->cells = array_of<Ref<DungeonCellData>>(
        {make<DungeonCellData>(DungeonCellData::FREE, 0, 0), make<DungeonCellData>(DungeonCellData::FREE, 0, 1)});
    Ref<DungeonMapData> map_data = make<DungeonMapData>();
    map_data->id = "kroloc_castle"_s;
    map_data->levels = array_of<Ref<DungeonLevelData>>({level});
    map_data->trap_chance_denominator = 1000000;  // Falle praktisch ausgeschlossen
    map_data->encounter_chance_denominator = 1;   // Begegnungswurf wird garantiert ausgeloest
    map_data->encounter_level_divisor = 32;
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->level_index = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<CharacterData> character = make<CharacterData>();
    character->level = 5;
    character->vitality = 999;
    character->astral_energy = 999;
    character->food = 99;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(9);
    Ref<DungeonTurnResult> result = processor->process_action(map_data, state, character, DungeonTurnProcessor::Action::MOVE_FORWARD, rng);
    assert_true(result->moved);
    assert_false(result->is_dead);
    assert_true(result->encounter != nullptr, "bei garantiertem Wurf und voller Ebenenfreischaltung muss eine echte Begegnung entstehen"_s);
    assert_true(result->encounter->dungeon_monster_index >= 0 && result->encounter->dungeon_monster_index <= 31);
    assert_false(result->encounter->resolved_stats.is_empty());
}

static const ClassBinder<TestKrolocCastleEncounters> binder_TestKrolocCastleEncounters(
    "TestKrolocCastleEncounters", "res://tests/test_kroloc_castle_encounters.gd", [](ClassInfo& c) {
        c.test("test_kroloc_encounter_parameters", &TestKrolocCastleEncounters::test_kroloc_encounter_parameters);
        c.test(
            "test_should_trigger_respects_custom_denominator",
            &TestKrolocCastleEncounters::test_should_trigger_respects_custom_denominator);
        c.test(
            "test_level_divisor_widens_candidate_pool_on_early_levels",
            &TestKrolocCastleEncounters::test_level_divisor_widens_candidate_pool_on_early_levels);
        c.test(
            "test_process_action_with_guaranteed_encounter_chance_creates_real_encounter",
            &TestKrolocCastleEncounters::test_process_action_with_guaranteed_encounter_chance_creates_real_encounter);
    });

}  // namespace ddd
