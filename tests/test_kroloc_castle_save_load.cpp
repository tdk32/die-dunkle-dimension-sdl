// Uebersetzt aus tests/test_kroloc_castle_save_load.gd
#include "tests/suite.h"

#include "game/dungeon3d/dungeon_catalog.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/kroloc_crypt_combat_service.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/world_flag_catalog.h"

namespace ddd {

// Save-/Load-Tests fuer Burg Kroloc. Der generische Dungeon3D-
// Persistenzpfad (siehe docs/dungeon3d_save_load_integration.md) ist
// bereits dungeon-id-agnostisch -- diese Tests belegen das explizit fuer
// "kroloc_castle" statt nur implizit ueber die Schatzhoehle anzunehmen.
// Zusaetzlich: das permanente Sieg-Flag original_49359_graf_kroloc_defeated
// läuft über den bereits bestehenden GameFlagState-Savegame-Pfad (siehe
// data/quests/world_flags.json) -- kein Sonderpfad noetig.
class TestKrolocCastleSaveLoad : public McpTestSuite {
    DDD_CLASS(TestKrolocCastleSaveLoad, McpTestSuite)
public:
    String suite_name() override;
    void test_dungeon_runtime_state_round_trips_for_kroloc_castle();
    void test_reentering_kroloc_castle_with_matching_dungeon_id_reuses_state();
    void test_graf_kroloc_defeated_flag_persists_via_game_flag_state();
};

String TestKrolocCastleSaveLoad::suite_name() {
    return "kroloc_castle_save_load"_s;
}

void TestKrolocCastleSaveLoad::test_dungeon_runtime_state_round_trips_for_kroloc_castle() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->dungeon_id = "kroloc_castle"_s;
    state->level_index = 2;
    state->row = 5;
    state->col = 9;
    state->facing = DungeonRuntimeState::Facing::WEST;
    state->light_source = DungeonRuntimeState::LightSource::LAMP;
    state->light_remaining = -1;
    state->door_pass_flag = true;
    state->is_active = true;
    Ref<DungeonRuntimeState> restored = DungeonRuntimeState::from_dictionary(state->to_dictionary());
    assert_eq(restored->dungeon_id, "kroloc_castle"_s);
    assert_eq(restored->level_index, 2);
    assert_eq(restored->row, 5);
    assert_eq(restored->col, 9);
    assert_eq(restored->facing, DungeonRuntimeState::Facing::WEST);
    assert_eq(restored->light_source, DungeonRuntimeState::LightSource::LAMP);
    assert_true(restored->door_pass_flag);
    assert_true(restored->is_active);
}

void TestKrolocCastleSaveLoad::test_reentering_kroloc_castle_with_matching_dungeon_id_reuses_state() {
    // Nachbildung der Pruefung aus dungeon_3d_controller.gd::_load_and_start():
    // state.dungeon_id == dungeon_id -> bestehender Zustand wird
    // weiterverwendet statt eines frischen Startzustands.
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_by_id("kroloc_castle"_s);
    assert_true(map_data != nullptr, catalog->last_error);
    Ref<DungeonRuntimeState> saved_state = make<DungeonRuntimeState>();
    saved_state->dungeon_id = "kroloc_castle"_s;
    saved_state->level_index = 3;
    saved_state->row = 1;
    saved_state->col = 16;  // auf der Gruft-Zelle gespeichert
    Ref<DungeonRuntimeState> reused_state =
        saved_state->dungeon_id == "kroloc_castle"_s ? saved_state : map_data->make_start_runtime_state();
    assert_eq(reused_state, saved_state);
    assert_eq(reused_state->row, 1);
    assert_eq(reused_state->col, 16);
}

void TestKrolocCastleSaveLoad::test_graf_kroloc_defeated_flag_persists_via_game_flag_state() {
    Ref<WorldFlagCatalog> catalog = make<WorldFlagCatalog>();
    catalog->load_default();
    Ref<GameFlagState> flag_state = make<GameFlagState>();
    flag_state->configure(catalog);
    flag_state->set_flag(KrolocCryptCombatService::DEFEATED_FLAG, true);
    Dictionary snapshot = flag_state->snapshot();
    assert_true(truthy(snapshot.get(KrolocCryptCombatService::DEFEATED_FLAG, false)));
    // Rueckwaertskompatibilitaet: ein neuer GameFlagState ohne diesen Wert
    // (z.B. ein alter Spielstand vor Einfuehrung dieses Flags) faellt auf
    // den registrierten Default (false) zurueck, kein Fehler.
    Ref<GameFlagState> fresh_flag_state = make<GameFlagState>();
    fresh_flag_state->configure(catalog);
    assert_false(fresh_flag_state->has_flag(KrolocCryptCombatService::DEFEATED_FLAG));
}

static const ClassBinder<TestKrolocCastleSaveLoad> binder_TestKrolocCastleSaveLoad(
    "TestKrolocCastleSaveLoad", "res://tests/test_kroloc_castle_save_load.gd", [](ClassInfo& c) {
        c.test(
            "test_dungeon_runtime_state_round_trips_for_kroloc_castle",
            &TestKrolocCastleSaveLoad::test_dungeon_runtime_state_round_trips_for_kroloc_castle);
        c.test(
            "test_reentering_kroloc_castle_with_matching_dungeon_id_reuses_state",
            &TestKrolocCastleSaveLoad::test_reentering_kroloc_castle_with_matching_dungeon_id_reuses_state);
        c.test(
            "test_graf_kroloc_defeated_flag_persists_via_game_flag_state",
            &TestKrolocCastleSaveLoad::test_graf_kroloc_defeated_flag_persists_via_game_flag_state);
    });

}  // namespace ddd
