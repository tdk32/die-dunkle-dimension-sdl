// Uebersetzt aus tests/test_status_panel_hold.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/dialogue/status_panel_hold.h"
#include "game/healing/healer_catalog.h"
#include "game/healing/healing_conversation.h"
#include "game/kings/king_catalog.h"
#include "game/kings/king_conversation.h"
#include "game/locations/cerfax_conversation.h"
#include "game/locations/cerfax_dialogue_loader.h"
#include "game/quests/quest_item_state.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ddd_player_status_panel.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Abweichung Nr. 542: in Gespraechen zeigt der Statuskasten beim Bezahlen nur
// das neue Gold; geheilte und gesteigerte Werte erscheinen erst dort, wo das
// Original `GOSUB10000` ruft -- hinter Klang und Blitz.
class TestStatusPanelHold : public McpTestSuite {
    DDD_CLASS(TestStatusPanelHold, McpTestSuite)
public:
    inline static const String DIALOGUE_PATH = "res://data/locations/cerfax_dialogue.json"_s;

    Ref<IngameScreen> _screen;

    String suite_name() override;
    Ref<GameStateData> _state();
    Ref<DddPlayerStatusPanel> _panel(Ref<GameStateData> state);
    String _vitality(Ref<DddPlayerStatusPanel> panel);
    String _gold(Ref<DddPlayerStatusPanel> panel);
    Int _position(TypedArray<Ref<LocationDialogueStep>> steps, String text);
    void test_a_paid_treatment_shows_the_gold_first();
    void test_the_kings_gift_shows_everything_but_the_gold();
    void test_a_new_panel_never_starts_held();
    void test_other_effects_are_left_to_the_place();
    void test_the_healer_shows_the_values_behind_the_sentence();
    void test_the_king_shows_the_new_rank_behind_the_flash();
    void test_the_kings_gold_appears_behind_its_announcement();
    void test_the_druid_shows_the_new_maximum_behind_the_flash();
};

String TestStatusPanelHold::suite_name() {
    return "status_panel_hold"_s;
}

Ref<GameStateData> TestStatusPanelHold::_state() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->vitality = 40;
    state->character->vitality_max = 100;
    state->character->poison_level = 5;
    state->character->gold = 500;
    return state;
}

Ref<DddPlayerStatusPanel> TestStatusPanelHold::_panel(Ref<GameStateData> state) {
    _screen = cast<IngameScreen>(cast<PackedScene>(load("res://scenes/ui/ingame_screen.tscn"_s))->instantiate());
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(_screen);
    if (!_screen->is_node_ready()) {
        _screen->propagate_notification(Node::NOTIFICATION_READY);
    }
    Ref<DddPlayerStatusPanel> panel = _screen->get_status_panel();
    panel->bind_game_state(state);
    return panel;
}

String TestStatusPanelHold::_vitality(Ref<DddPlayerStatusPanel> panel) {
    return cast<DddBitmapLabel>(panel->get_node("VitalityLabel"_s))->text;
}

String TestStatusPanelHold::_gold(Ref<DddPlayerStatusPanel> panel) {
    return cast<DddBitmapLabel>(panel->get_node("GoldLabel"_s))->text;
}

Int TestStatusPanelHold::_position(TypedArray<Ref<LocationDialogueStep>> steps, String text) {
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        if (steps[index]->text == text) {
            return index;
        }
    }
    return -1;
}

void TestStatusPanelHold::test_a_paid_treatment_shows_the_gold_first() {
    Ref<GameStateData> state = _state();
    Ref<DddPlayerStatusPanel> panel = _panel(state);
    TypedArray<Ref<LocationDialogueStep>> steps = array_of<Ref<LocationDialogueStep>>({StatusPanelHold::show_values_step()});
    StatusPanelHold::begin(state, steps);
    state->character->gold = 420;
    state->character->vitality = 100;
    state->character_updated.emit(state->character);
    assert_eq(_gold(panel), "GOLDSTCK.:00420"_s);
    assert_eq(_vitality(panel), "VITAL.:040(100)"_s, "der Blitz laeuft noch"_s);
    assert_true(StatusPanelHold::release(state, StatusPanelHold::SHOW_VALUES));
    assert_eq(_vitality(panel), "VITAL.:100(100)"_s);
    _screen->free();
    state->free();
}

void TestStatusPanelHold::test_the_kings_gift_shows_everything_but_the_gold() {
    Ref<GameStateData> state = _state();
    Ref<DddPlayerStatusPanel> panel = _panel(state);
    TypedArray<Ref<LocationDialogueStep>> steps = array_of<Ref<LocationDialogueStep>>({StatusPanelHold::show_gold_step()});
    StatusPanelHold::begin(state, steps);
    state->character->gold = 1500;
    state->character->vitality = 90;
    state->character_updated.emit(state->character);
    assert_eq(_gold(panel), "GOLDSTCK.:00500"_s);
    assert_eq(_vitality(panel), "VITAL.:090(100)"_s);
    StatusPanelHold::release(state, StatusPanelHold::SHOW_GOLD);
    assert_eq(_gold(panel), "GOLDSTCK.:01500"_s);
    _screen->free();
    state->free();
}

void TestStatusPanelHold::test_a_new_panel_never_starts_held() {
    Ref<GameStateData> state = _state();
    state->status_values_held = true;
    state->status_gold_held = true;
    Ref<DddPlayerStatusPanel> panel = _panel(state);
    state->character->vitality = 77;
    state->character_updated.emit(state->character);
    assert_eq(_vitality(panel), "VITAL.:077(100)"_s);
    _screen->free();
    state->free();
}

void TestStatusPanelHold::test_other_effects_are_left_to_the_place() {
    assert_false(StatusPanelHold::release(nullptr, HealingConversation::EFFECT_TREATMENT));
}

void TestStatusPanelHold::test_the_healer_shows_the_values_behind_the_sentence() {
    // Z. 1034-1037: Klang und Blitz, "GEHEILT.", dann `GOSUB10000`.
    Ref<GameStateData> state = _state();
    Ref<HealingConversation> conversation = make<HealingConversation>(HealerCatalog::get_healer("hypochondrius"_s), state->character);
    conversation->start();
    for (String letter : "REGE"_s) {
        conversation->handle_letter(letter);
    }
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    Int shown = _position(steps, StatusPanelHold::SHOW_VALUES);
    assert_true(_position(steps, HealingConversation::EFFECT_TREATMENT_VITALITY) < shown);
    assert_eq(steps[shown - 1]->kind, LocationDialogueStep::Kind::LINE, "direkt hinter dem Satz"_s);
    state->free();
}

void TestStatusPanelHold::test_the_king_shows_the_new_rank_behind_the_flash() {
    // Z. 1211 -> 1034-1036.
    Ref<GameStateData> state = _state();
    state->character->level = 1;
    state->character->experience = 100;
    TypedArray<Ref<LocationDialogueStep>> steps =
        make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), state->character, nullptr, state)->start();
    assert_true(_position(steps, KingConversation::EFFECT_LEVEL_UP) < _position(steps, StatusPanelHold::SHOW_VALUES));
    assert_false(state->status_gold_held, "ohne Geschenk bleibt das Gold frei"_s);
    state->free();
}

void TestStatusPanelHold::test_the_kings_gold_appears_behind_its_announcement() {
    // Z. 7015 `1OOO GOLDSTÜCKE.`, Z. 7020 `GOSUB9004`.
    Ref<GameStateData> state = _state();
    state->quest_item_state->grant_quest_item("dragon_claw"_s);
    Ref<DddPlayerStatusPanel> panel = _panel(state);
    TypedArray<Ref<LocationDialogueStep>> steps =
        make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), state->character, nullptr, state)->start();
    assert_eq(state->character->gold, 1500);
    assert_eq(_gold(panel), "GOLDSTCK.:00500"_s, "die Begruessung verraet das Geschenk nicht"_s);
    assert_eq(_position(steps, StatusPanelHold::SHOW_GOLD), _position(steps, "1OOO GOLDSTÜCKE."_s) + 1);
    _screen->free();
    state->free();
}

void TestStatusPanelHold::test_the_druid_shows_the_new_maximum_behind_the_flash() {
    // Z. 1005/1006.
    Ref<GameStateData> state = _state();
    state->character->level = 4;
    state->character->astral_energy_max = 10;
    Ref<DddPlayerStatusPanel> panel = _panel(state);
    Ref<CerfaxDialogueData> dialogue = make<CerfaxDialogueLoader>()->load_from_file(DIALOGUE_PATH);
    TypedArray<Ref<LocationDialogueStep>> steps = make<CerfaxConversation>(dialogue, state)->start();
    assert_eq(state->character->astral_energy_max, 74);
    assert_true(cast<DddBitmapLabel>(panel->get_node("AstralLabel"_s))->text.contains("(010)"_s));
    assert_true(_position(steps, CerfaxConversation::EFFECT_MAGIC) < _position(steps, StatusPanelHold::SHOW_VALUES));
    _screen->free();
    state->free();
}

static const ClassBinder<TestStatusPanelHold> binder_TestStatusPanelHold(
    "TestStatusPanelHold", "res://tests/test_status_panel_hold.gd", [](ClassInfo& c) {
        c.test("test_a_paid_treatment_shows_the_gold_first", &TestStatusPanelHold::test_a_paid_treatment_shows_the_gold_first);
        c.test(
            "test_the_kings_gift_shows_everything_but_the_gold", &TestStatusPanelHold::test_the_kings_gift_shows_everything_but_the_gold);
        c.test("test_a_new_panel_never_starts_held", &TestStatusPanelHold::test_a_new_panel_never_starts_held);
        c.test("test_other_effects_are_left_to_the_place", &TestStatusPanelHold::test_other_effects_are_left_to_the_place);
        c.test(
            "test_the_healer_shows_the_values_behind_the_sentence",
            &TestStatusPanelHold::test_the_healer_shows_the_values_behind_the_sentence);
        c.test(
            "test_the_king_shows_the_new_rank_behind_the_flash", &TestStatusPanelHold::test_the_king_shows_the_new_rank_behind_the_flash);
        c.test(
            "test_the_kings_gold_appears_behind_its_announcement",
            &TestStatusPanelHold::test_the_kings_gold_appears_behind_its_announcement);
        c.test(
            "test_the_druid_shows_the_new_maximum_behind_the_flash",
            &TestStatusPanelHold::test_the_druid_shows_the_new_maximum_behind_the_flash);
    });

}  // namespace ddd
