// Uebersetzt aus tests/test_dungeon_3d_save_restore.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/death/death_state.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/savegame/save_game_data.h"
#include "game/savegame/save_game_restore_service.h"
#include "game/savegame/save_game_snapshot_service.h"

namespace ddd {

// Stufe 17: Save-/Load-Integration von DungeonRuntimeState ueber die
// echten zentralen Dienste (SaveGameSnapshotService/SaveGameRestoreService),
// nicht nur ueber DungeonRuntimeState.to_dictionary()/from_dictionary()
// direkt (das ist bereits in test_dungeon_3d_map_data.gd abgedeckt). Siehe
// docs/dungeon3d_save_load_integration.md.
class TestDungeon3dSaveRestore : public McpTestSuite {
    DDD_CLASS(TestDungeon3dSaveRestore, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character();
    Ref<DungeonRuntimeState> _dungeon_state();
    void test_dungeon_runtime_state_round_trips_through_real_snapshot_and_restore_services();
    void test_snapshot_omits_dungeon_key_when_no_session_is_active();
    void test_restore_of_legacy_save_without_dungeon_key_succeeds_with_null_state();
    void test_restore_with_active_dungeon_session_still_resets_death_and_encounter_state();
    void test_restore_into_state_copies_dungeon_runtime_state_onto_existing_target();
};

String TestDungeon3dSaveRestore::suite_name() {
    return "dungeon_3d_save_restore"_s;
}

Ref<CharacterData> TestDungeon3dSaveRestore::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "Testheld"_s;
    character->vitality = 80;
    return character;
}

Ref<DungeonRuntimeState> TestDungeon3dSaveRestore::_dungeon_state() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->dungeon_id = "schatzhoehle"_s;
    state->level_index = 3;
    state->row = 5;
    state->col = 7;
    state->facing = DungeonRuntimeState::Facing::WEST;
    state->light_source = DungeonRuntimeState::LightSource::TORCH;
    state->light_remaining = 42;
    state->door_pass_flag = true;
    state->is_active = true;
    return state;
}

void TestDungeon3dSaveRestore::test_dungeon_runtime_state_round_trips_through_real_snapshot_and_restore_services() {
    Ref<GameStateData> game_state = make<GameStateData>();
    game_state->begin_new_game();
    game_state->character = _character();
    game_state->dungeon_runtime_state = _dungeon_state();
    Ref<SaveGameSnapshotService> snapshot_service = make<SaveGameSnapshotService>();
    Ref<SaveGameData> save = snapshot_service->create_snapshot(game_state, game_state->character);
    assert_true(save->locations.has("dungeon"_s), "Snapshot muss den Dungeon-Zustand enthalten, solange eine Sitzung aktiv ist"_s);
    Ref<SaveGameRestoreService> restore_service = make<SaveGameRestoreService>();
    Ref<GameStateData> restored = restore_service->restore_to_new_state(save);
    assert_true(restored != nullptr, "Restore sollte erfolgreich sein"_s);
    assert_true(restored->dungeon_runtime_state != nullptr);
    assert_eq(restored->dungeon_runtime_state->dungeon_id, "schatzhoehle"_s);
    assert_eq(restored->dungeon_runtime_state->level_index, 3);
    assert_eq(restored->dungeon_runtime_state->row, 5);
    assert_eq(restored->dungeon_runtime_state->col, 7);
    assert_eq(restored->dungeon_runtime_state->facing, DungeonRuntimeState::Facing::WEST);
    assert_eq(restored->dungeon_runtime_state->light_source, DungeonRuntimeState::LightSource::TORCH);
    assert_eq(restored->dungeon_runtime_state->light_remaining, 42);
    assert_true(restored->dungeon_runtime_state->door_pass_flag);
}

void TestDungeon3dSaveRestore::test_snapshot_omits_dungeon_key_when_no_session_is_active() {
    Ref<GameStateData> game_state = make<GameStateData>();
    game_state->begin_new_game();
    game_state->character = _character();
    game_state->dungeon_runtime_state = nullptr;
    Ref<SaveGameSnapshotService> snapshot_service = make<SaveGameSnapshotService>();
    Ref<SaveGameData> save = snapshot_service->create_snapshot(game_state, game_state->character);
    assert_false(save->locations.has("dungeon"_s), "Ohne aktive Dungeon-Sitzung darf kein Dungeon-Schluessel geschrieben werden"_s);
}

// Rueckwaertskompatibilitaet (Auftragsvorgabe Stufe 17: "Alte Savegames
// ohne Dungeonfelder muessen weiter funktionieren"): ein Speicherstand ohne
// "dungeon"-Schluessel (aeltere Portierungsversion) darf beim Laden weder
// abstuerzen noch faelschlich einen Dungeon-Zustand erfinden.
void TestDungeon3dSaveRestore::test_restore_of_legacy_save_without_dungeon_key_succeeds_with_null_state() {
    Ref<GameStateData> game_state = make<GameStateData>();
    game_state->begin_new_game();
    game_state->character = _character();
    game_state->dungeon_runtime_state = nullptr;
    Ref<SaveGameSnapshotService> snapshot_service = make<SaveGameSnapshotService>();
    Ref<SaveGameData> save = snapshot_service->create_snapshot(game_state, game_state->character);
    save->locations.erase("dungeon"_s);  // simuliert einen Speicherstand vor Stufe 17
    Ref<SaveGameRestoreService> restore_service = make<SaveGameRestoreService>();
    Ref<GameStateData> restored = restore_service->restore_to_new_state(save);
    assert_true(restored != nullptr);
    assert_true(restored->dungeon_runtime_state == nullptr);
}

// Stufe 18 ("kein alter DeathState/Encounter nach Laden"): der zentrale
// Restore-Pfad setzt dies bereits ortsunabhaengig zurueck -- hier explizit
// fuer ein Savegame mit aktivem Dungeon-Zustand nachgewiesen, damit keine
// versteckte dungeon-spezifische Ausnahme existiert.
void TestDungeon3dSaveRestore::test_restore_with_active_dungeon_session_still_resets_death_and_encounter_state() {
    Ref<GameStateData> game_state = make<GameStateData>();
    game_state->begin_new_game();
    game_state->character = _character();
    game_state->dungeon_runtime_state = _dungeon_state();
    Ref<SaveGameSnapshotService> snapshot_service = make<SaveGameSnapshotService>();
    Ref<SaveGameData> save = snapshot_service->create_snapshot(game_state, game_state->character);
    Ref<SaveGameRestoreService> restore_service = make<SaveGameRestoreService>();
    Ref<GameStateData> restored = restore_service->restore_to_new_state(save);
    assert_true(restored != nullptr);
    assert_false(restored->death_state->is_dead());
    assert_false(restored->has_pending_encounter());
    assert_false(restored->encounter_in_progress);
    // Der wiederhergestellte Dungeon-Zustand bleibt davon unberuehrt.
    assert_true(restored->dungeon_runtime_state != nullptr);
    assert_eq(restored->dungeon_runtime_state->level_index, 3);
}

void TestDungeon3dSaveRestore::test_restore_into_state_copies_dungeon_runtime_state_onto_existing_target() {
    Ref<GameStateData> game_state = make<GameStateData>();
    game_state->begin_new_game();
    game_state->character = _character();
    game_state->dungeon_runtime_state = _dungeon_state();
    Ref<SaveGameSnapshotService> snapshot_service = make<SaveGameSnapshotService>();
    Ref<SaveGameData> save = snapshot_service->create_snapshot(game_state, game_state->character);
    Ref<GameStateData> target = make<GameStateData>();
    target->begin_new_game();
    Ref<SaveGameRestoreService> restore_service = make<SaveGameRestoreService>();
    bool success = restore_service->restore_into_state(target, save);
    assert_true(success);
    assert_true(target->dungeon_runtime_state != nullptr);
    assert_eq(target->dungeon_runtime_state->dungeon_id, "schatzhoehle"_s);
    assert_eq(target->dungeon_runtime_state->col, 7);
}

static const ClassBinder<TestDungeon3dSaveRestore> binder_TestDungeon3dSaveRestore(
    "TestDungeon3dSaveRestore", "res://tests/test_dungeon_3d_save_restore.gd", [](ClassInfo& c) {
        c.test(
            "test_dungeon_runtime_state_round_trips_through_real_snapshot_and_restore_services",
            &TestDungeon3dSaveRestore::test_dungeon_runtime_state_round_trips_through_real_snapshot_and_restore_services);
        c.test(
            "test_snapshot_omits_dungeon_key_when_no_session_is_active",
            &TestDungeon3dSaveRestore::test_snapshot_omits_dungeon_key_when_no_session_is_active);
        c.test(
            "test_restore_of_legacy_save_without_dungeon_key_succeeds_with_null_state",
            &TestDungeon3dSaveRestore::test_restore_of_legacy_save_without_dungeon_key_succeeds_with_null_state);
        c.test(
            "test_restore_with_active_dungeon_session_still_resets_death_and_encounter_state",
            &TestDungeon3dSaveRestore::test_restore_with_active_dungeon_session_still_resets_death_and_encounter_state);
        c.test(
            "test_restore_into_state_copies_dungeon_runtime_state_onto_existing_target",
            &TestDungeon3dSaveRestore::test_restore_into_state_copies_dungeon_runtime_state_onto_existing_target);
    });

}  // namespace ddd
