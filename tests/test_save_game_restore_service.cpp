// Uebersetzt aus tests/test_save_game_restore_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/items/equipment_catalog.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_state_service.h"
#include "game/savegame/save_game_data.h"
#include "game/savegame/save_game_restore_service.h"
#include "game/savegame/save_game_serializer.h"
#include "game/savegame/save_game_snapshot_service.h"

namespace ddd {

class TestSaveGameRestoreService : public McpTestSuite {
    DDD_CLASS(TestSaveGameRestoreService, McpTestSuite)
public:
    inline static const String QUEST_ID = "king_mubrak_location_reward"_s;
    inline static const String MUBRAK_FLAG = "original_49352_mubrak_reported_to_king"_s;
    // Beliebiges Beispielflag fuer den Speicher-/Ladedurchlauf. Frueher
    // stand hier ein BANNBRECHER-Flag -- das gibt es nicht mehr, weil die
    // Bannbrecher-Kartenwirkung im Original nicht dauerhaft ist (siehe
    // docs/bannbrecher_persistence_measurement.md).
    inline static const String WORLD_FLAG = "original_49353_treasure_uyrp_found"_s;

    String suite_name() override;
    Ref<SaveGameData> _saved_state();
    void test_restore_creates_fresh_runtime_state();
    void test_the_torches_survive_the_save_file();
    void test_restore_into_state_keeps_current_state_on_failure();
    void test_unowned_equipment_is_cleaned_on_load();
    void test_owned_equipment_survives_the_load();
};

String TestSaveGameRestoreService::suite_name() {
    return "save_game_restore_service"_s;
}

Ref<SaveGameData> TestSaveGameRestoreService::_saved_state() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "RESTORE"_s;
    state->character->gold = 2100;
    state->character->food = 33;
    state->character->vitality = 50;
    state->character->vitality_max = 99;
    state->character->astral_energy = 70;
    state->character->astral_energy_max = 100;
    state->character->known_spell_ids = array_of<Int>({5});
    state->character->ingredient_quantities = array_of<Int>({0, 0, 0, 0, 1, 1, 0, 1});
    state->character->equipped_weapon_id = 1;
    state->character->owned_weapon_ids = array_of<Int>({1});
    state->player_map_position = Vector2i(72, 81);
    state->enter_location(GameStateData::AREA_TRISDIC, Vector2i(3, 4));
    state->game_flag_state->set_flag(MUBRAK_FLAG, true);
    state->game_flag_state->set_flag(WORLD_FLAG, true);
    state->quest_state_service->mark_completed(QUEST_ID);
    return make<SaveGameSnapshotService>()->create_snapshot(state, state->character, 1);
}

void TestSaveGameRestoreService::test_restore_creates_fresh_runtime_state() {
    Ref<GameStateData> restored = make<SaveGameRestoreService>()->restore_to_new_state(_saved_state());
    assert_true(restored != nullptr);
    assert_eq(restored->character->character_name, "RESTORE"_s);
    assert_eq(restored->character->gold, 2100);
    assert_eq(restored->character->known_spell_ids, array({5}));
    assert_true(restored->game_flag_state->has_flag(MUBRAK_FLAG));
    assert_true(restored->game_flag_state->has_flag(WORLD_FLAG));
    assert_true(restored->quest_state_service->is_completed(QUEST_ID));
    assert_eq(restored->player_map_position, Vector2i(72, 81));
    assert_eq(restored->current_area_id, GameStateData::AREA_TRISDIC);
    assert_false(restored->has_active_combat());
    assert_false(restored->has_pending_encounter());
}

// Abweichung Nr. 487: JSON kennt keine Ganzzahlen. Die Zahl der Fackeln
// kam als `40.0` zurueck, und der Katalog lehnte sie stillschweigend ab.
void TestSaveGameRestoreService::test_the_torches_survive_the_save_file() {
    String TORCH_FLAG = "original_49356_fackel_count"_s;
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    assert_true(state->game_flag_state->set_value(TORCH_FLAG, 40));
    Ref<SaveGameSerializer> serializer = make<SaveGameSerializer>();
    Ref<SaveGameData> saved = make<SaveGameSnapshotService>()->create_snapshot(state, state->character, 1);
    Ref<GameStateData> restored = make<SaveGameRestoreService>()->restore_to_new_state(serializer->from_json(serializer->to_json(saved)));
    assert_eq(restored->game_flag_state->get_value(TORCH_FLAG), 40);
}

void TestSaveGameRestoreService::test_restore_into_state_keeps_current_state_on_failure() {
    Ref<GameStateData> target = make<GameStateData>();
    target->begin_new_game();
    target->character->character_name = "UNCHANGED"_s;
    Ref<SaveGameData> bad = make<SaveGameData>();
    bad->format_version = 999;
    bool ok = make<SaveGameRestoreService>()->restore_into_state(target, bad);
    assert_false(ok);
    assert_eq(target->character->character_name, "UNCHANGED"_s);
}

// --- Nr. 206: die Startpruefung des Originals beim Laden --------------------

// `twna` Z. 471-473 (und Z. 11001/11003/11005 in drei weiteren Treibern)
// setzen beim Start Waffe, Ruestung und Schild auf die Grundausstattung
// zurueck, wenn das zugehoerige Besitz-Byte leer ist.
//
// Der laufende Spielbetrieb des Ports stellt diesen Zustand nie her --
// `InventoryService.revoke_item()` legt die Ausruestung sofort mit ab.
// Eine SPIELSTANDSDATEI kann ihn sehr wohl enthalten, und dort kommen die
// drei Werte roh herein. Im Original faengt genau das dieselbe Zeile ab:
// Z. 471-473 laufen bei jedem `RUN` von `twna`, also auch nach dem Laden.
void TestSaveGameRestoreService::test_unowned_equipment_is_cleaned_on_load() {
    Ref<SaveGameData> data = _saved_state();
    // Der Spielstand behauptet eine Zauberschwinge, eine Magische Ruestung
    // und einen grossen Schild -- besessen wird nichts davon.
    Dictionary inventory = data->inventory;
    inventory.set("equipment"_s, dict({{"weapon_id"_s, 18}, {"armor_id"_s, 6}, {"shield_id"_s, 1}}));
    inventory.set("owned_weapon_ids"_s, Array());
    inventory.set("owned_armor_ids"_s, Array());
    inventory.set("owned_shield_ids"_s, Array());
    data->inventory = inventory;
    Ref<GameStateData> restored = make<SaveGameRestoreService>()->restore_to_new_state(data);
    assert_true(restored != nullptr && restored->character != nullptr);
    assert_eq(
        restored->character->equipped_weapon_id, EquipmentCatalog::UNARMED_WEAPON_INDEX,
        "Z. 471 setzt eine nicht besessene Waffe auf HAENDE zurueck"_s);
    assert_eq(restored->character->equipped_armor_id, EquipmentCatalog::DEFAULT_ARMOR_INDEX, "Z. 472 dasselbe fuer die Ruestung"_s);
    assert_eq(restored->character->equipped_shield_id, EquipmentCatalog::NO_SHIELD_INDEX, "Z. 473 dasselbe fuer den Schild"_s);
}

// Gegenprobe: ein stimmiger Spielstand kommt unveraendert an. Ohne sie waere
// auch eine Fassung gruen, die beim Laden ALLES zuruecksetzt.
void TestSaveGameRestoreService::test_owned_equipment_survives_the_load() {
    Ref<SaveGameData> data = _saved_state();
    Dictionary inventory = data->inventory;
    inventory.set("equipment"_s, dict({{"weapon_id"_s, 1}, {"armor_id"_s, 0}, {"shield_id"_s, -1}}));
    inventory.set("owned_weapon_ids"_s, array({1}));
    data->inventory = inventory;
    Ref<GameStateData> restored = make<SaveGameRestoreService>()->restore_to_new_state(data);
    assert_true(restored != nullptr && restored->character != nullptr);
    assert_eq(restored->character->equipped_weapon_id, 1, "was rechtmaessig getragen wird, bleibt"_s);
}

static const ClassBinder<TestSaveGameRestoreService> binder_TestSaveGameRestoreService(
    "TestSaveGameRestoreService", "res://tests/test_save_game_restore_service.gd", [](ClassInfo& c) {
        c.test("test_restore_creates_fresh_runtime_state", &TestSaveGameRestoreService::test_restore_creates_fresh_runtime_state);
        c.test("test_the_torches_survive_the_save_file", &TestSaveGameRestoreService::test_the_torches_survive_the_save_file);
        c.test(
            "test_restore_into_state_keeps_current_state_on_failure",
            &TestSaveGameRestoreService::test_restore_into_state_keeps_current_state_on_failure);
        c.test("test_unowned_equipment_is_cleaned_on_load", &TestSaveGameRestoreService::test_unowned_equipment_is_cleaned_on_load);
        c.test("test_owned_equipment_survives_the_load", &TestSaveGameRestoreService::test_owned_equipment_survives_the_load);
    });

}  // namespace ddd
