// Uebersetzt aus tests/test_king_sheila_reward.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/dialogue/status_panel_hold.h"
#include "game/kings/king_catalog.h"
#include "game/kings/king_conversation.h"
#include "game/kings/king_dragon_claw_reward_service.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"

namespace ddd {

// Koenigsbelohnung fuer Sheilas Rettung (source/full/ddd.twnc.prg Zeile
// 7000-7020, siehe docs/dragon_claw_and_king_reward_flow.md Abschnitt 2).
// Laeuft automatisch bei jeder Koenig-Begruessung (KingConversation.start()),
// kein eigenes Schluesselwort.
class TestKingSheilaReward : public McpTestSuite {
    DDD_CLASS(TestKingSheilaReward, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<GameStateData> _game_state();
    void teardown() override;
    Ref<CharacterData> _character(Int level = 1, Int experience = 0);
    void test_no_reward_without_dragon_claw();
    TypedArray<String> _texts(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_reward_granted_automatically_when_claw_is_owned();
    void test_the_reward_line_keeps_the_original_typo();
    void test_the_typo_is_only_in_the_text_not_in_the_amount();
    void test_reward_is_not_granted_twice();
    void test_reward_has_no_gold_cap_unlike_general_combat_loot();
    void test_try_claim_without_game_state_is_a_safe_no_op();
    void test_the_reward_has_a_page_break_after_sheila_was_rescued();
    void test_no_second_page_break_inside_the_reward();
    void test_no_blank_line_follows_the_reward();
};

String TestKingSheilaReward::suite_name() {
    return "king_sheila_reward"_s;
}

Ref<GameStateData> TestKingSheilaReward::_game_state() {
    Ref<SceneTree> tree = cast<SceneTree>(Engine::get_main_loop());
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        return existing;
    }
    _created_game_state = make<GameStateData>();
    _created_game_state->name = "GameState"_s;
    tree->root->add_child(_created_game_state);
    return _created_game_state;
}

void TestKingSheilaReward::teardown() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<CharacterData> TestKingSheilaReward::_character(Int level, Int experience) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = level;
    character->experience = experience;
    character->vitality = 50;
    character->vitality_max = 99;
    character->gold = 0;
    return character;
}

void TestKingSheilaReward::test_no_reward_without_dragon_claw() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    Ref<CharacterData> character = _character();
    Ref<KingConversation> conversation = make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), character, nullptr, gs);
    conversation->start();
    assert_eq(character->gold, 0);
    assert_false(gs->game_flag_state->has_flag(KingDragonClawRewardService::REWARD_CLAIMED_FLAG));
}

// Seit der Umstellung auf das originalgetreue Textfenster liefert
// KingConversation LocationDialogueStep statt Fliesstext.
TypedArray<String> TestKingSheilaReward::_texts(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        }
    }
    return out;
}

void TestKingSheilaReward::test_reward_granted_automatically_when_claw_is_owned() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->quest_item_state->grant_quest_item("dragon_claw"_s);
    Ref<CharacterData> character = _character();
    Ref<KingConversation> conversation = make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), character, nullptr, gs);
    TypedArray<String> lines = _texts(conversation->start());
    assert_eq(character->gold, 1000);
    assert_true(gs->game_flag_state->has_flag(KingDragonClawRewardService::REWARD_CLAIMED_FLAG));
    assert_contains(lines, KingDragonClawRewardService::MSG_REWARD_GOLD_TYPO);
}

// **Der Original-Tippfehler bleibt stehen** (Abweichung Nr. 130): Z. 7015
// druckt "1OOO GOLDSTÜCKE." mit drei BUCHSTABEN-O. Am PRG nachgezaehlt
// (`ddd.twnc.prg` Offset 18279: `31 4F 4F 4F`), waehrend dieselbe Datei bei
// Offset 17174 mit `32 30 30 30` echte Nullen schreibt.
void TestKingSheilaReward::test_the_reward_line_keeps_the_original_typo() {
    String line = KingDragonClawRewardService::MSG_REWARD_GOLD_TYPO;
    assert_eq(line, "1OOO GOLDSTÜCKE."_s);
    assert_false(line.contains("1000"_s), "die Ziffernfassung waere eine stille Korrektur"_s);
    assert_contains(KingDragonClawRewardService::MSG_REWARD_LINES(), line);
}

// Bewegliches Pruefmass zum Test darueber: der VERGEBENE Betrag traegt den
// Tippfehler NICHT. Wer beides gleichsetzte, verschenkte kein Gold mehr --
// Z. 7020 rechnet mit `1E3`, nicht mit dem Anzeigetext.
void TestKingSheilaReward::test_the_typo_is_only_in_the_text_not_in_the_amount() {
    assert_eq(KingDragonClawRewardService::REWARD_GOLD_AMOUNT, 1000);
}

void TestKingSheilaReward::test_reward_is_not_granted_twice() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->quest_item_state->grant_quest_item("dragon_claw"_s);
    Ref<CharacterData> character = _character();
    make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), character, nullptr, gs)->start();
    assert_eq(character->gold, 1000);
    // Zweite Begruessung (z.B. nach erneutem Ansprechen des Koenigs).
    make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), character, nullptr, gs)->start();
    assert_eq(character->gold, 1000, "Belohnung darf nicht doppelt vergeben werden"_s);
}

void TestKingSheilaReward::test_reward_has_no_gold_cap_unlike_general_combat_loot() {
    // Original Zeile 7020 (GOSUB9004 direkt) hat keinen Deckel, im
    // Gegensatz zum allgemeinen Kampf-Loot-Deckel (data/loot/gold_tables.json,
    // 50000) -- siehe docs/dragon_claw_and_king_reward_flow.md Abschnitt 2.4.
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    gs->quest_item_state->grant_quest_item("dragon_claw"_s);
    Ref<CharacterData> character = _character();
    character->gold = 49500;
    make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), character, nullptr, gs)->start();
    assert_eq(character->gold, 50500, "Belohnung darf den allgemeinen Kampf-Loot-Deckel ueberschreiten"_s);
}

void TestKingSheilaReward::test_try_claim_without_game_state_is_a_safe_no_op() {
    Ref<CharacterData> character = _character();
    TypedArray<String> messages = KingDragonClawRewardService::try_claim(character, nullptr);
    assert_true(messages.is_empty());
    assert_eq(character->gold, 0);
}

// Abweichung Nr. 151. `twnc` Z. 7014 traegt mitten im Belohnungsblock
// einen Wartepunkt:
//
//     7014 SYS5681:PRINT"SHEILA GERETTET.{13}":GOSUB960:PRINT"ZUM DANK DAFÜR{13}
//
// `GOSUB960` wartet auf eine Taste und trennt die beiden Absaetze. Der Port
// zeigte alle acht Zeilen am Stueck -- und der Kommentar an der Konstante
// sagte es selbst ("der Port zeigt sie am Stueck"). Derselbe `GOSUB960` aus
// Z. 1204 war zwei Zeilen weiter im selben Gespraech laengst gebaut.
void TestKingSheilaReward::test_the_reward_has_a_page_break_after_sheila_was_rescued() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->quest_item_state->grant_quest_item("dragon_claw"_s);
    Ref<KingConversation> conversation =
        make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), state->character, nullptr, state);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->start();
    Int wait_index = -1;
    Int sheila_index = -1;
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        if (steps[index]->kind == LocationDialogueStep::Kind::LINE && steps[index]->text.contains("SHEILA GERETTET."_s)) {
            sheila_index = index;
        } else if (steps[index]->kind == LocationDialogueStep::Kind::WAIT && sheila_index >= 0 && wait_index < 0) {
            wait_index = index;
        }
    }
    assert_true(sheila_index >= 0, "die Belohnung muss ausgeloest werden"_s);
    assert_eq(wait_index, sheila_index + 1, "Z. 7014: GOSUB960 steht direkt dahinter"_s);
}

// Das bewegliche Pruefmass: der Wartepunkt sitzt NUR dort. Zwischen
// "ZUM DANK DAFÜR" und "SCHENKE ICH DIR" steht keiner -- Z. 7015 hat kein
// `GOSUB960`. Ohne diesen Gegenfall waere der Test darueber auch dann
// gruen, wenn nach jeder Zeile gewartet wuerde.
void TestKingSheilaReward::test_no_second_page_break_inside_the_reward() {
    assert_eq(KingDragonClawRewardService::MSG_REWARD_PAGE_BREAK_AFTER().size(), 1, "Z. 7014 ist der einzige GOSUB960 des Blocks"_s);
    assert_eq(KingDragonClawRewardService::MSG_REWARD_PAGE_BREAK_AFTER()[0], 4, "hinter 'SHEILA GERETTET.'"_s);
}

// Z. 7020 endet auf `SYS5681:PRINT"{99}";` -- die Rede geht ohne Leerzeile
// weiter (Abweichung Nr. 404).
void TestKingSheilaReward::test_no_blank_line_follows_the_reward() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->quest_item_state->grant_quest_item("dragon_claw"_s);
    TypedArray<Ref<LocationDialogueStep>> steps =
        make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), state->character, nullptr, state)->start();
    TypedArray<String> texts;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->text == StatusPanelHold::SHOW_GOLD) {
            continue;
        }
        texts.append(step->kind == LocationDialogueStep::Kind::LINE ? step->text : ""_s);
    }
    Int gold = texts.find("1OOO GOLDSTÜCKE."_s);
    assert_true(gold >= 0, "die Belohnung muss ausgeloest werden"_s);
    assert_eq(texts[gold + 1], "VERSUCHE, NOCH"_s);
    state->free();
}

static const ClassBinder<TestKingSheilaReward> binder_TestKingSheilaReward(
    "TestKingSheilaReward", "res://tests/test_king_sheila_reward.gd", [](ClassInfo& c) {
        c.test("test_no_reward_without_dragon_claw", &TestKingSheilaReward::test_no_reward_without_dragon_claw);
        c.test(
            "test_reward_granted_automatically_when_claw_is_owned",
            &TestKingSheilaReward::test_reward_granted_automatically_when_claw_is_owned);
        c.test("test_the_reward_line_keeps_the_original_typo", &TestKingSheilaReward::test_the_reward_line_keeps_the_original_typo);
        c.test(
            "test_the_typo_is_only_in_the_text_not_in_the_amount",
            &TestKingSheilaReward::test_the_typo_is_only_in_the_text_not_in_the_amount);
        c.test("test_reward_is_not_granted_twice", &TestKingSheilaReward::test_reward_is_not_granted_twice);
        c.test(
            "test_reward_has_no_gold_cap_unlike_general_combat_loot",
            &TestKingSheilaReward::test_reward_has_no_gold_cap_unlike_general_combat_loot);
        c.test(
            "test_try_claim_without_game_state_is_a_safe_no_op", &TestKingSheilaReward::test_try_claim_without_game_state_is_a_safe_no_op);
        c.test(
            "test_the_reward_has_a_page_break_after_sheila_was_rescued",
            &TestKingSheilaReward::test_the_reward_has_a_page_break_after_sheila_was_rescued);
        c.test("test_no_second_page_break_inside_the_reward", &TestKingSheilaReward::test_no_second_page_break_inside_the_reward);
        c.test("test_no_blank_line_follows_the_reward", &TestKingSheilaReward::test_no_blank_line_follows_the_reward);
    });

}  // namespace ddd
