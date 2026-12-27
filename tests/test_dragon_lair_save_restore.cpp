// Uebersetzt aus tests/test_dragon_lair_save_restore.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/kings/king_dragon_claw_reward_service.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"
#include "game/savegame/save_game_restore_service.h"
#include "game/savegame/save_game_snapshot_service.h"

namespace ddd {

// Stufe 21 des Drachenhort-Auftrags: nur dauerhafte Zustaende (Drachenkralle,
// Koenigsbelohnung, Flugfreischaltung) muessen den Save-/Restore-Zyklus
// ueberstehen. Der Kampfzustand (DragonLairEncounterState) ist bewusst NICHT
// Teil von GameStateData/SaveGameData (siehe
// docs/giant_lindworm_escape_and_regeneration.md Abschnitt 6) -- dieser Test
// prueft daher nur die Flag-/Questitem-Seite, keine Kopfvitalitaet.
//
// Save/Load nutzt bereits die generische, datengetriebene Snapshot-Pipeline
// (GameFlagState.snapshot(), QuestItemState.amounts) -- keine
// drachenhort-spezifische Save-Logik noetig, nur Verifikation.
class TestDragonLairSaveRestore : public McpTestSuite {
    DDD_CLASS(TestDragonLairSaveRestore, McpTestSuite)
public:
    String suite_name() override;
    Ref<SaveGameData> _saved_state_after_full_dragon_lair_completion();
    void test_dragon_claw_and_king_reward_flags_survive_save_restore();
    void test_fresh_save_before_dragon_lair_has_no_claw_or_reward_flags();
    void test_loaded_state_with_claw_blocks_repeat_battle();
};

String TestDragonLairSaveRestore::suite_name() {
    return "dragon_lair_save_restore"_s;
}

Ref<SaveGameData> TestDragonLairSaveRestore::_saved_state_after_full_dragon_lair_completion() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "DRACHENTOETER"_s;
    state->character->gold = 500;
    state->quest_item_state->grant_quest_item("dragon_claw"_s);
    state->game_flag_state->set_flag("original_49358_dragon_claw_obtained_from_princess"_s, true);
    state->game_flag_state->set_flag(KingDragonClawRewardService::REWARD_CLAIMED_FLAG, true);
    state->character->gold += KingDragonClawRewardService::REWARD_GOLD_AMOUNT;
    state->game_flag_state->set_flag("flight_mount_available"_s, true);
    return make<SaveGameSnapshotService>()->create_snapshot(state, state->character, 1);
}

void TestDragonLairSaveRestore::test_dragon_claw_and_king_reward_flags_survive_save_restore() {
    Ref<GameStateData> restored = make<SaveGameRestoreService>()->restore_to_new_state(_saved_state_after_full_dragon_lair_completion());
    assert_true(restored != nullptr);
    assert_true(restored->quest_item_state->has_quest_item("dragon_claw"_s));
    assert_true(restored->game_flag_state->has_flag("original_49358_dragon_claw_obtained_from_princess"_s));
    assert_true(restored->game_flag_state->has_flag(KingDragonClawRewardService::REWARD_CLAIMED_FLAG));
    assert_true(restored->game_flag_state->has_flag("flight_mount_available"_s));
    assert_eq(restored->character->gold, 500 + KingDragonClawRewardService::REWARD_GOLD_AMOUNT);
}

void TestDragonLairSaveRestore::test_fresh_save_before_dragon_lair_has_no_claw_or_reward_flags() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    Ref<SaveGameData> save = make<SaveGameSnapshotService>()->create_snapshot(state, state->character, 1);
    Ref<GameStateData> restored = make<SaveGameRestoreService>()->restore_to_new_state(save);
    assert_false(restored->quest_item_state->has_quest_item("dragon_claw"_s));
    assert_false(restored->game_flag_state->has_flag(KingDragonClawRewardService::REWARD_CLAIMED_FLAG));
    assert_false(restored->game_flag_state->has_flag("flight_mount_available"_s));
}

// Original: nur der Kralle-Besitz entscheidet ueber die Wiederholungssperre
// im Drachenhort selbst (siehe DragonLairController._start()) -- ein
// geladener Spielstand mit Kralle, aber ohne laufenden Kampf, darf beim
// erneuten Betreten NICHT wieder in den Kampf fuehren.
void TestDragonLairSaveRestore::test_loaded_state_with_claw_blocks_repeat_battle() {
    Ref<GameStateData> restored = make<SaveGameRestoreService>()->restore_to_new_state(_saved_state_after_full_dragon_lair_completion());
    assert_true(restored->quest_item_state->has_quest_item("dragon_claw"_s));
}

static const ClassBinder<TestDragonLairSaveRestore> binder_TestDragonLairSaveRestore(
    "TestDragonLairSaveRestore", "res://tests/test_dragon_lair_save_restore.gd", [](ClassInfo& c) {
        c.test(
            "test_dragon_claw_and_king_reward_flags_survive_save_restore",
            &TestDragonLairSaveRestore::test_dragon_claw_and_king_reward_flags_survive_save_restore);
        c.test(
            "test_fresh_save_before_dragon_lair_has_no_claw_or_reward_flags",
            &TestDragonLairSaveRestore::test_fresh_save_before_dragon_lair_has_no_claw_or_reward_flags);
        c.test(
            "test_loaded_state_with_claw_blocks_repeat_battle",
            &TestDragonLairSaveRestore::test_loaded_state_with_claw_blocks_repeat_battle);
    });

}  // namespace ddd
