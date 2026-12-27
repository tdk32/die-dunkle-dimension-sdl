// Uebersetzt aus tests/test_kroloc_castle_special_battles.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/death/death_cause_data.h"
#include "game/dungeon3d/dungeon_cell_data.h"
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

// Sonderkampf Graf Kroloc (Original Zeile 5600-5645/5300-5385, siehe
// docs/kroloc_castle_original_inventory.md Abschnitt 7.2).
class TestKrolocCastleSpecialBattles : public McpTestSuite {
    DDD_CLASS(TestKrolocCastleSpecialBattles, McpTestSuite)
public:
    String suite_name() override;
    Ref<GameFlagState> _make_flag_state();
    Ref<QuestItemState> _make_quest_item_state_with_dagger();
    void test_has_defeated_defaults_to_false();
    void test_enter_messages_keep_the_room_text_when_already_defeated();
    void test_enter_messages_show_room_text_when_not_defeated();
    void test_player_attack_never_deals_damage();
    void test_player_spell_is_always_absorbed();
    void test_use_word_wrong_keyword_is_not_recognized();
    void test_use_word_eich_without_dagger_fails();
    void test_use_word_eich_with_dagger_wins_and_sets_flag();
    void test_use_word_dolc_is_equivalent_to_eich();
    void test_count_attack_can_kill_player();
    void test_count_attack_damage_reduced_by_armor_and_shield();
    Ref<DungeonMapData> _make_crypt_map();
    void test_moving_onto_locked_cell_starts_crypt_combat();
    void test_moving_onto_locked_cell_after_defeat_does_not_restart_combat();
    void test_process_crypt_use_item_victory_ends_combat();
    void test_process_crypt_flee_leaves_without_ending_the_game();
    void test_process_crypt_attack_can_lead_to_player_death();
    Int _count_attack_message_count(Ref<DungeonTurnResult> result);
    void test_crypt_wait_prints_warten_and_lets_the_count_attack();
    void test_crypt_unknown_key_prints_three_dots_and_lets_the_count_attack();
    void test_crypt_unknown_key_text_differs_from_the_two_other_loops();
    void test_crypt_wait_can_kill_the_player();
    void test_the_crypt_entry_waits_for_a_key_before_the_attack();
    void test_the_crypt_rounds_keep_their_blank_lines();
    Ref<DungeonTurnResult> _resume_in_crypt(Ref<GameFlagState> flag_state, Int col);
    void test_loading_in_the_crypt_starts_the_fight_again();
    void test_loading_in_the_crypt_after_the_victory_stays_quiet();
    void test_loading_beside_the_crypt_changes_nothing();
    void test_leaving_the_empty_crypt_still_names_the_crypt();
};

String TestKrolocCastleSpecialBattles::suite_name() {
    return "kroloc_castle_special_battles"_s;
}

Ref<GameFlagState> TestKrolocCastleSpecialBattles::_make_flag_state() {
    Ref<WorldFlagCatalog> catalog = make<WorldFlagCatalog>();
    catalog->load_default();
    Ref<GameFlagState> flag_state = make<GameFlagState>();
    flag_state->configure(catalog);
    return flag_state;
}

Ref<QuestItemState> TestKrolocCastleSpecialBattles::_make_quest_item_state_with_dagger() {
    Ref<QuestItemState> quest_item_state = make<QuestItemState>();
    quest_item_state->load_default();
    quest_item_state->grant_quest_item(KrolocCryptCombatService::EICHENDOLCH_ITEM);
    return quest_item_state;
}

// ----- KrolocCryptCombatService (reine Logik) -----

void TestKrolocCastleSpecialBattles::test_has_defeated_defaults_to_false() {
    Ref<GameFlagState> flag_state = _make_flag_state();
    assert_false(KrolocCryptCombatService::has_defeated(flag_state));
}

// Z. 5610/5611 stehen vor der Pruefung in Z. 5612 (Nr. 376).
void TestKrolocCastleSpecialBattles::test_enter_messages_keep_the_room_text_when_already_defeated() {
    Ref<GameFlagState> flag_state = _make_flag_state();
    flag_state->set_flag(KrolocCryptCombatService::DEFEATED_FLAG, true);
    assert_eq(KrolocCryptCombatService::enter_messages(flag_state), array_of<String>({KrolocCryptCombatService::MSG_ENTER_1}));
}

void TestKrolocCastleSpecialBattles::test_enter_messages_show_room_text_when_not_defeated() {
    Ref<GameFlagState> flag_state = _make_flag_state();
    TypedArray<String> messages = KrolocCryptCombatService::enter_messages(flag_state);
    assert_true(messages.has(KrolocCryptCombatService::MSG_ENTER_1));
    assert_true(messages.has(KrolocCryptCombatService::MSG_ENTER_2));
}

void TestKrolocCastleSpecialBattles::test_player_attack_never_deals_damage() {
    // Original Zeile 5640-5642: entweder Fehlschlag oder Parade, nie Treffer.
    Ref<CharacterData> character = make<CharacterData>();
    character->attack = 99;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    for (Int seed_value = 0; seed_value < 50; ++seed_value) {
        rng->set_seed(seed_value);
        TypedArray<String> messages = KrolocCryptCombatService::resolve_player_attack(character, rng);
        bool is_miss_or_parry =
            messages.has(KrolocCryptCombatService::MSG_ATTACK_MISS) || messages.has(KrolocCryptCombatService::MSG_ATTACK_PARRIED);
        assert_true(is_miss_or_parry);
    }
}

void TestKrolocCastleSpecialBattles::test_player_spell_is_always_absorbed() {
    TypedArray<String> messages = KrolocCryptCombatService::resolve_player_spell();
    assert_true(messages.has(KrolocCryptCombatService::MSG_SPELL_ABSORBED));
}

void TestKrolocCastleSpecialBattles::test_use_word_wrong_keyword_is_not_recognized() {
    Ref<QuestItemState> quest_item_state = _make_quest_item_state_with_dagger();
    Ref<GameFlagState> flag_state = _make_flag_state();
    Dictionary outcome = KrolocCryptCombatService::resolve_use_word("FLOE"_s, quest_item_state, flag_state);
    assert_false(truthy(outcome.get("victory"_s)));
    assert_true(outcome.get("messages"_s).to<Array>().has(KrolocCryptCombatService::MSG_USE_NOT_RECOGNIZED));
    assert_false(KrolocCryptCombatService::has_defeated(flag_state));
}

void TestKrolocCastleSpecialBattles::test_use_word_eich_without_dagger_fails() {
    Ref<QuestItemState> quest_item_state = make<QuestItemState>();
    quest_item_state->load_default();
    Ref<GameFlagState> flag_state = _make_flag_state();
    Dictionary outcome = KrolocCryptCombatService::resolve_use_word("EICH"_s, quest_item_state, flag_state);
    assert_false(truthy(outcome.get("victory"_s)));
    assert_true(outcome.get("messages"_s).to<Array>().has(KrolocCryptCombatService::MSG_USE_DONT_HAVE));
    assert_false(KrolocCryptCombatService::has_defeated(flag_state));
}

void TestKrolocCastleSpecialBattles::test_use_word_eich_with_dagger_wins_and_sets_flag() {
    Ref<QuestItemState> quest_item_state = _make_quest_item_state_with_dagger();
    Ref<GameFlagState> flag_state = _make_flag_state();
    Dictionary outcome = KrolocCryptCombatService::resolve_use_word("EICH"_s, quest_item_state, flag_state);
    assert_true(truthy(outcome.get("victory"_s)));
    assert_true(outcome.get("messages"_s).to<Array>().has(KrolocCryptCombatService::MSG_KILL_2));
    assert_true(KrolocCryptCombatService::has_defeated(flag_state));
}

void TestKrolocCastleSpecialBattles::test_use_word_dolc_is_equivalent_to_eich() {
    Ref<QuestItemState> quest_item_state = _make_quest_item_state_with_dagger();
    Ref<GameFlagState> flag_state = _make_flag_state();
    Dictionary outcome = KrolocCryptCombatService::resolve_use_word("dolc"_s, quest_item_state, flag_state);
    assert_true(truthy(outcome.get("victory"_s)));
}

void TestKrolocCastleSpecialBattles::test_count_attack_can_kill_player() {
    Ref<CharacterData> character = make<CharacterData>();
    character->vitality = 1;
    character->defense = 0;
    character->equipped_armor_id = 0;
    character->equipped_shield_id = -1;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    bool killed = false;
    for (Int seed_value = 0; seed_value < 100; ++seed_value) {
        rng->set_seed(seed_value);
        character->vitality = 1;
        Dictionary outcome = KrolocCryptCombatService::resolve_count_attack(character, rng);
        if (truthy(outcome.get("is_dead"_s))) {
            killed = true;
            break;
        }
    }
    assert_true(killed, "Bei genuegend Versuchen muss der Graf mit 1 HP irgendwann toedlich treffen"_s);
}

void TestKrolocCastleSpecialBattles::test_count_attack_damage_reduced_by_armor_and_shield() {
    Ref<CharacterData> unarmored = make<CharacterData>();
    unarmored->vitality = 999;
    unarmored->defense = 0;
    unarmored->equipped_armor_id = 0;
    unarmored->equipped_shield_id = -1;
    Ref<CharacterData> armored = make<CharacterData>();
    armored->vitality = 999;
    armored->defense = 0;
    armored->equipped_armor_id = 6;
    armored->equipped_shield_id = 1;
    Ref<RandomNumberGenerator> rng_a = make<RandomNumberGenerator>();
    rng_a->set_seed(123);
    Ref<RandomNumberGenerator> rng_b = make<RandomNumberGenerator>();
    rng_b->set_seed(123);
    // Beide Charaktere erhalten denselben Zufallsstrom (identischer Seed) --
    // nur der Ruestungs-/Schildwert unterscheidet den Schaden.
    Dictionary outcome_unarmored = KrolocCryptCombatService::resolve_count_attack(unarmored, rng_a);
    Dictionary outcome_armored = KrolocCryptCombatService::resolve_count_attack(armored, rng_b);
    if (truthy(outcome_unarmored.get("damage"_s)) && truthy(outcome_armored.get("damage"_s))) {
        assert_true(to_int(outcome_armored.get("damage"_s)) <= to_int(outcome_unarmored.get("damage"_s)));
    }
}

// ----- DungeonTurnProcessor-Integration -----

Ref<DungeonMapData> TestKrolocCastleSpecialBattles::_make_crypt_map() {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, 2, 1);
    level->cells = array_of<Ref<DungeonCellData>>(
        {make<DungeonCellData>(DungeonCellData::FREE, 0, 0), make<DungeonCellData>(DungeonCellData::LOCKED, 0, 1)});
    Ref<DungeonMapData> map_data = make<DungeonMapData>();
    map_data->id = "kroloc_castle"_s;
    map_data->levels = array_of<Ref<DungeonLevelData>>({level});
    return map_data;
}

void TestKrolocCastleSpecialBattles::test_moving_onto_locked_cell_starts_crypt_combat() {
    Ref<DungeonMapData> map_data = _make_crypt_map();
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    state->door_pass_flag = true;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<CharacterData> character = make<CharacterData>();
    Ref<GameFlagState> flag_state = _make_flag_state();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<DungeonTurnResult> result =
        processor->process_action(map_data, state, character, DungeonTurnProcessor::Action::MOVE_FORWARD, rng, nullptr, flag_state);
    assert_true(result->crypt_combat_active);
    assert_true(result->messages.has(KrolocCryptCombatService::MSG_ENTER_1));
}

void TestKrolocCastleSpecialBattles::test_moving_onto_locked_cell_after_defeat_does_not_restart_combat() {
    Ref<DungeonMapData> map_data = _make_crypt_map();
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    state->door_pass_flag = true;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<CharacterData> character = make<CharacterData>();
    Ref<GameFlagState> flag_state = _make_flag_state();
    flag_state->set_flag(KrolocCryptCombatService::DEFEATED_FLAG, true);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<DungeonTurnResult> result =
        processor->process_action(map_data, state, character, DungeonTurnProcessor::Action::MOVE_FORWARD, rng, nullptr, flag_state);
    assert_false(result->crypt_combat_active);
    assert_true(result->messages.has(KrolocCryptCombatService::MSG_ENTER_1), "Z. 5610 steht vor Z. 5612"_s);
    assert_false(result->messages.has(KrolocCryptCombatService::MSG_ENTER_2));
}

void TestKrolocCastleSpecialBattles::test_process_crypt_use_item_victory_ends_combat() {
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    Ref<CharacterData> character = make<CharacterData>();
    Ref<QuestItemState> quest_item_state = _make_quest_item_state_with_dagger();
    Ref<GameFlagState> flag_state = _make_flag_state();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<DungeonTurnResult> result = processor->process_crypt_use_item(state, character, quest_item_state, flag_state, "EICH"_s, rng);
    assert_true(result->crypt_combat_ended);
    assert_true(result->crypt_combat_victory);
    assert_false(result->crypt_combat_active);
    assert_true(KrolocCryptCombatService::has_defeated(flag_state));
}

void TestKrolocCastleSpecialBattles::test_process_crypt_flee_leaves_without_ending_the_game() {
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 1;
    state->facing = DungeonRuntimeState::Facing::EAST;
    Ref<DungeonTurnResult> result = processor->process_crypt_flee(state);
    assert_true(result->crypt_combat_ended);
    assert_false(result->crypt_combat_active);
    assert_eq(state->col, 0);  // ein Schritt rueckwaerts, keine Drehungsaenderung
    assert_eq(state->facing, DungeonRuntimeState::Facing::EAST);
}

void TestKrolocCastleSpecialBattles::test_process_crypt_attack_can_lead_to_player_death() {
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    Ref<GameFlagState> flag_state = _make_flag_state();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    bool found_death = false;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        rng->set_seed(seed_value);
        Ref<CharacterData> character = make<CharacterData>();
        character->vitality = 1;
        character->attack = 0;
        character->defense = 0;
        Ref<DungeonTurnResult> result = processor->process_crypt_attack(state, character, flag_state, rng);
        if (result->is_dead) {
            assert_eq(result->death_cause, DeathCauseData::Cause::MONSTER);
            found_death = true;
            break;
        }
    }
    assert_true(found_death, "Bei 1 HP und genuegend Versuchen muss der Graf irgendwann toedlich treffen"_s);
}

// ----- Warten und unbekannte Taste (Original Zeile 5621/5622/5629/5630) -----

Int TestKrolocCastleSpecialBattles::_count_attack_message_count(Ref<DungeonTurnResult> result) {
    Int count = 0;
    for (String message : result->messages) {
        if (message == KrolocCryptCombatService::MSG_COUNT_ATTACKS) {
            count += 1;
        }
    }
    return count;
}

void TestKrolocCastleSpecialBattles::test_crypt_wait_prints_warten_and_lets_the_count_attack() {
    // Z. 5622 setzt den Zaehler auf 666 und leert die Eingabe; Z. 5629 schickt
    // sie zurueck nach Z. 5621, wo die Schwelle sofort reisst.
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<CharacterData> character = make<CharacterData>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(3);
    Ref<DungeonTurnResult> result = processor->process_crypt_wait(character, rng);
    assert_eq(result->messages[0], KrolocCryptCombatService::MSG_WAIT);
    assert_true(result->crypt_combat_active);
    assert_eq(_count_attack_message_count(result), 1);
}

void TestKrolocCastleSpecialBattles::test_crypt_unknown_key_prints_three_dots_and_lets_the_count_attack() {
    // Z. 5630 `PRINT"WIE BITTE...?{13}` -- drei Punkte, und ohne Sprungziel,
    // also faellt die Zeile in den Grafenangriff von Z. 5631.
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<CharacterData> character = make<CharacterData>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(3);
    Ref<DungeonTurnResult> result = processor->process_crypt_unknown_command(character, rng);
    assert_eq(result->messages[0], "WIE BITTE...?"_s);
    assert_true(result->crypt_combat_active);
    assert_eq(_count_attack_message_count(result), 1);
}

void TestKrolocCastleSpecialBattles::test_crypt_unknown_key_text_differs_from_the_two_other_loops() {
    // Die Gruftschleife ist die einzige Stelle im Treiber mit drei Punkten
    // (Z. 5630 gegen Z. 199 Erkundung und Z. 1190 Kampf).
    assert_eq(KrolocCryptCombatService::MSG_UNKNOWN_COMMAND, "WIE BITTE...?"_s);
    assert_eq(DungeonTurnProcessor::MSG_UNKNOWN_COMMAND, "WIE BITTE..?"_s);
}

void TestKrolocCastleSpecialBattles::test_crypt_wait_can_kill_the_player() {
    // Warten ist in der Gruft kein sicherer Zug: der Graf schlaegt danach zu.
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    bool found_death = false;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        rng->set_seed(seed_value);
        Ref<CharacterData> character = make<CharacterData>();
        character->vitality = 1;
        character->defense = 0;
        Ref<DungeonTurnResult> result = processor->process_crypt_wait(character, rng);
        if (result->is_dead) {
            assert_eq(result->death_cause, DeathCauseData::Cause::MONSTER);
            found_death = true;
            break;
        }
    }
    assert_true(found_death, "Warten schuetzt in der Gruft nicht vor dem Grafenangriff"_s);
}

// ----- Nr. 324: die Leerzeilen der Gruft (am Original gemessen 2026-12-23) -----

// Z. 5614/5616: nach `KROLOC!` die Wartemarke auf Spalte 15, danach zwei
// leere Zeilen (die geraeumte Marke und eine weitere) vor `DER GRAF GREIFT`.
void TestKrolocCastleSpecialBattles::test_the_crypt_entry_waits_for_a_key_before_the_attack() {
    Ref<DungeonMapData> map_data = _make_crypt_map();
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    state->door_pass_flag = true;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<DungeonTurnResult> result = [&] {
        const Ref<DungeonMapData> part1 = map_data;
        const Ref<DungeonRuntimeState> part2 = state;
        const Ref<CharacterData> part3 = make<CharacterData>();
        const Int part4 = DungeonTurnProcessor::Action::MOVE_FORWARD;
        const Ref<RandomNumberGenerator> part5 = rng;
        const Ref<GameFlagState> part7 = _make_flag_state();
        return processor->process_action(part1, part2, part3, part4, part5, nullptr, part7);
    }();
    Int enter = result->messages.find(KrolocCryptCombatService::MSG_ENTER_1);
    assert_true(enter >= 0);
    assert_eq(result->messages[enter + 1], ""_s, "Leerzeile hinter KROLOC!"_s);
    assert_eq(result->messages[enter + 2], KrolocCryptCombatService::MSG_ENTER_2);
    assert_true(result->key_pause_before_message.has(enter + 1), "die Tastenpause steht vor der Leerzeile"_s);
}

// Z. 5640/5644/5631: `SYS5681:SYS5681` hinter dem Aktionswort und hinter
// `DICH AN!` -- je eine Leerzeile.
void TestKrolocCastleSpecialBattles::test_the_crypt_rounds_keep_their_blank_lines() {
    Ref<CharacterData> character = make<CharacterData>();
    character->attack = 10;
    character->vitality = 500;
    character->vitality_max = 500;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(7);
    TypedArray<String> attack = KrolocCryptCombatService::resolve_player_attack(character, rng);
    assert_eq(attack[0], KrolocCryptCombatService::MSG_ATTACK_INTRO);
    assert_eq(attack[1], ""_s, "Leerzeile hinter GRAF KROLOC"_s);
    TypedArray<String> spell = KrolocCryptCombatService::resolve_player_spell();
    assert_eq(spell[0], KrolocCryptCombatService::MSG_SPELL_INTRO);
    assert_eq(spell[1], ""_s, "Leerzeile hinter ZAUBERSPRUCH"_s);
    for (Int seed_value = 0; seed_value < 10; ++seed_value) {
        rng->set_seed(seed_value);
        Array messages = KrolocCryptCombatService::resolve_count_attack(character, rng)["messages"_s].to<Array>();
        assert_eq(messages[0], KrolocCryptCombatService::MSG_COUNT_ATTACKS);
        assert_eq(messages[1], ""_s, "Leerzeile hinter DICH AN!"_s);
        assert_eq(messages.size(), 3);
    }
}

// ----- Nr. 394: Laden in der Gruft -----

Ref<DungeonTurnResult> TestKrolocCastleSpecialBattles::_resume_in_crypt(Ref<GameFlagState> flag_state, Int col) {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = col;
    return [&] {
        const Ref<DungeonMapData> part1 = _make_crypt_map();
        const Ref<DungeonRuntimeState> part2 = state;
        const Ref<CharacterData> part3 = make<CharacterData>();
        const Ref<GameFlagState> part5 = flag_state;
        return make<DungeonTurnProcessor>()->process_special_room_resume(part1, part2, part3, nullptr, part5);
    }();
}

void TestKrolocCastleSpecialBattles::test_loading_in_the_crypt_starts_the_fight_again() {
    Ref<DungeonTurnResult> result = _resume_in_crypt(_make_flag_state(), 1);
    assert_true(result != nullptr && result->crypt_combat_active);
    assert_true(result->entered_special_room);
    assert_false(result->moved, "kein Schritt, kein Lichtverbrauch"_s);
    assert_true(result->messages.has(KrolocCryptCombatService::MSG_ENTER_2));
}

void TestKrolocCastleSpecialBattles::test_loading_in_the_crypt_after_the_victory_stays_quiet() {
    Ref<GameFlagState> flag_state = _make_flag_state();
    flag_state->set_flag(KrolocCryptCombatService::DEFEATED_FLAG, true);
    Ref<DungeonTurnResult> result = _resume_in_crypt(flag_state, 1);
    assert_true(result != nullptr && result->entered_special_room);
    assert_false(result->crypt_combat_active);
}

void TestKrolocCastleSpecialBattles::test_loading_beside_the_crypt_changes_nothing() {
    assert_true(_resume_in_crypt(_make_flag_state(), 0) == nullptr);
}

// `twnp` Z. 5700 (Nr. 462): auch nach dem Tod des Grafen verlaesst man die
// Gruft, nicht "den Raum" der Schatzhoehle.
void TestKrolocCastleSpecialBattles::test_leaving_the_empty_crypt_still_names_the_crypt() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->col = 1;
    state->facing = DungeonRuntimeState::Facing::EAST;
    Ref<DungeonTurnResult> result = [&] {
        const Ref<DungeonMapData> part1 = _make_crypt_map();
        const Ref<DungeonRuntimeState> part2 = state;
        const Ref<CharacterData> part3 = make<CharacterData>();
        const Int part4 = DungeonTurnProcessor::Action::TURN_ABOUT;
        const Ref<RandomNumberGenerator> part5 = make<RandomNumberGenerator>();
        return make<DungeonTurnProcessor>()->process_action(part1, part2, part3, part4, part5);
    }();
    assert_eq(result->messages, KrolocCryptCombatService::leave_messages());
}

static const ClassBinder<TestKrolocCastleSpecialBattles> binder_TestKrolocCastleSpecialBattles(
    "TestKrolocCastleSpecialBattles", "res://tests/test_kroloc_castle_special_battles.gd", [](ClassInfo& c) {
        c.test("test_has_defeated_defaults_to_false", &TestKrolocCastleSpecialBattles::test_has_defeated_defaults_to_false);
        c.test(
            "test_enter_messages_keep_the_room_text_when_already_defeated",
            &TestKrolocCastleSpecialBattles::test_enter_messages_keep_the_room_text_when_already_defeated);
        c.test(
            "test_enter_messages_show_room_text_when_not_defeated",
            &TestKrolocCastleSpecialBattles::test_enter_messages_show_room_text_when_not_defeated);
        c.test("test_player_attack_never_deals_damage", &TestKrolocCastleSpecialBattles::test_player_attack_never_deals_damage);
        c.test("test_player_spell_is_always_absorbed", &TestKrolocCastleSpecialBattles::test_player_spell_is_always_absorbed);
        c.test(
            "test_use_word_wrong_keyword_is_not_recognized",
            &TestKrolocCastleSpecialBattles::test_use_word_wrong_keyword_is_not_recognized);
        c.test("test_use_word_eich_without_dagger_fails", &TestKrolocCastleSpecialBattles::test_use_word_eich_without_dagger_fails);
        c.test(
            "test_use_word_eich_with_dagger_wins_and_sets_flag",
            &TestKrolocCastleSpecialBattles::test_use_word_eich_with_dagger_wins_and_sets_flag);
        c.test("test_use_word_dolc_is_equivalent_to_eich", &TestKrolocCastleSpecialBattles::test_use_word_dolc_is_equivalent_to_eich);
        c.test("test_count_attack_can_kill_player", &TestKrolocCastleSpecialBattles::test_count_attack_can_kill_player);
        c.test(
            "test_count_attack_damage_reduced_by_armor_and_shield",
            &TestKrolocCastleSpecialBattles::test_count_attack_damage_reduced_by_armor_and_shield);
        c.test(
            "test_moving_onto_locked_cell_starts_crypt_combat",
            &TestKrolocCastleSpecialBattles::test_moving_onto_locked_cell_starts_crypt_combat);
        c.test(
            "test_moving_onto_locked_cell_after_defeat_does_not_restart_combat",
            &TestKrolocCastleSpecialBattles::test_moving_onto_locked_cell_after_defeat_does_not_restart_combat);
        c.test(
            "test_process_crypt_use_item_victory_ends_combat",
            &TestKrolocCastleSpecialBattles::test_process_crypt_use_item_victory_ends_combat);
        c.test(
            "test_process_crypt_flee_leaves_without_ending_the_game",
            &TestKrolocCastleSpecialBattles::test_process_crypt_flee_leaves_without_ending_the_game);
        c.test(
            "test_process_crypt_attack_can_lead_to_player_death",
            &TestKrolocCastleSpecialBattles::test_process_crypt_attack_can_lead_to_player_death);
        c.test(
            "test_crypt_wait_prints_warten_and_lets_the_count_attack",
            &TestKrolocCastleSpecialBattles::test_crypt_wait_prints_warten_and_lets_the_count_attack);
        c.test(
            "test_crypt_unknown_key_prints_three_dots_and_lets_the_count_attack",
            &TestKrolocCastleSpecialBattles::test_crypt_unknown_key_prints_three_dots_and_lets_the_count_attack);
        c.test(
            "test_crypt_unknown_key_text_differs_from_the_two_other_loops",
            &TestKrolocCastleSpecialBattles::test_crypt_unknown_key_text_differs_from_the_two_other_loops);
        c.test("test_crypt_wait_can_kill_the_player", &TestKrolocCastleSpecialBattles::test_crypt_wait_can_kill_the_player);
        c.test(
            "test_the_crypt_entry_waits_for_a_key_before_the_attack",
            &TestKrolocCastleSpecialBattles::test_the_crypt_entry_waits_for_a_key_before_the_attack);
        c.test(
            "test_the_crypt_rounds_keep_their_blank_lines", &TestKrolocCastleSpecialBattles::test_the_crypt_rounds_keep_their_blank_lines);
        c.test(
            "test_loading_in_the_crypt_starts_the_fight_again",
            &TestKrolocCastleSpecialBattles::test_loading_in_the_crypt_starts_the_fight_again);
        c.test(
            "test_loading_in_the_crypt_after_the_victory_stays_quiet",
            &TestKrolocCastleSpecialBattles::test_loading_in_the_crypt_after_the_victory_stays_quiet);
        c.test(
            "test_loading_beside_the_crypt_changes_nothing",
            &TestKrolocCastleSpecialBattles::test_loading_beside_the_crypt_changes_nothing);
        c.test(
            "test_leaving_the_empty_crypt_still_names_the_crypt",
            &TestKrolocCastleSpecialBattles::test_leaving_the_empty_crypt_still_names_the_crypt);
    });

}  // namespace ddd
