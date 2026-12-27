// Uebersetzt aus tests/test_status_panel_after_turn.gd
#include "tests/suite.h"

#include "game/character/character_creation_rules.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/map/world_map_view.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ddd_player_status_panel.h"
#include "game/ui/ingame_screen.h"
#include "game/world/world_encounter_roller.h"

namespace ddd {

// Der Statuskasten muss nach JEDEM Zug stimmen -- im Original schreibt der
// Rundenkopf ihn selbst neu:
//
//   twna Z. 261  POKE49231,HP/256:POKE49230,…:GOTO466   (466 = Statusausgabe)
//   twna Z. 267  POKE49245,J:POKE1449,J+48:POKE55720,13 (gruenes "G<n>")
//   twna Z. 269  POKE49235,AS/256:…                     (Astralzahl)
//   twnm Z. 3262 …:GOTO10000                            (10000 = Statusausgabe)
//
// Im Port haengt der Kasten allein am Signal `GameStateData.character_updated`
// (siehe DddPlayerStatusPanel.bind_game_state()). Fehlt der Emit, bleiben
// Vitalitaet und Giftanzeige stehen, obwohl die Werte laengst stimmen --
// genau so vom Nutzer gemeldet (2026-08-11): "bei Sumpfgas wird der Sound
// abgespielt, aber die Vergiftung wird nicht als gruenes G1 angezeigt und
// die Lebenspunkte sinken scheinbar nicht".
class TestStatusPanelAfterTurn : public McpTestSuite {
    DDD_CLASS(TestStatusPanelAfterTurn, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    void _cleanup();
    Ref<GameStateData> _reset_state();
    Ref<WorldMapView> _load_world_scene();
    void _press(Ref<WorldMapView> scene, Int keycode);
    Ref<DddBitmapLabel> _condition_label(Ref<WorldMapView> scene);
    void test_the_poison_marker_appears_after_the_next_turn();
    void test_vitality_lost_in_a_turn_shows_up_in_the_status_panel();
    void test_even_an_unknown_key_refreshes_the_status_panel();
};

String TestStatusPanelAfterTurn::suite_name() {
    return "status_panel_after_turn"_s;
}

Ref<SceneTree> TestStatusPanelAfterTurn::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestStatusPanelAfterTurn::_game_state() {
    Ref<SceneTree> tree = _scene_tree();
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        return existing;
    }
    _created_game_state = make<GameStateData>();
    _created_game_state->name = "GameState"_s;
    tree->root->add_child(_created_game_state);
    return _created_game_state;
}

void TestStatusPanelAfterTurn::_cleanup() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<GameStateData> TestStatusPanelAfterTurn::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    state->begin_new_game();
    // Grasland westlich der Druidenhuette -- kein Sumpf, keine Lava, damit
    // der Zug selbst nichts wuerfelt, was den Test verrauscht.
    state->player_map_position = Vector2i(65, 89);
    state->character->food = CharacterCreationRules::START_FOOD;
    state->character->poison_level = 0;
    return state;
}

Ref<WorldMapView> TestStatusPanelAfterTurn::_load_world_scene() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/map/world_map.tscn"_s));
    assert_true(packed_scene != nullptr, "world_map.tscn konnte nicht geladen werden"_s);
    Ref<WorldMapView> scene = cast<WorldMapView>(packed_scene->instantiate());
    _scene_tree()->root->add_child(scene);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>();
    Ref<RandomNumberGenerator> encounter_rng = make<RandomNumberGenerator>();
    encounter_rng->set_seed(7);
    roller->rng = encounter_rng;
    scene->set_encounter_roller(roller);
    Ref<RandomNumberGenerator> monster_rng = make<RandomNumberGenerator>();
    monster_rng->set_seed(1);
    scene->set_monster_rng(monster_rng);
    return scene;
}

void TestStatusPanelAfterTurn::_press(Ref<WorldMapView> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

Ref<DddBitmapLabel> TestStatusPanelAfterTurn::_condition_label(Ref<WorldMapView> scene) {
    Ref<DddPlayerStatusPanel> panel = scene->get_ingame_screen()->get_status_panel();
    assert_true(panel != nullptr, "das Statuspanel wurde nicht gefunden"_s);
    return cast<DddBitmapLabel>(panel->get_node("ConditionLabel"_s));
}

// Die Nutzermeldung, als Test: der Giftfaktor steht schon im Charakter, die
// Anzeige muss ihn nach dem naechsten Zug zeigen.
void TestStatusPanelAfterTurn::test_the_poison_marker_appears_after_the_next_turn() {
    Ref<GameStateData> state = _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<DddBitmapLabel> label = _condition_label(scene);
    assert_eq(label->text, "G"_s, "vor der Vergiftung steht dort das weisse G"_s);
    // Wie nach einem Sumpfgaskontakt (SwampGasService), aber ohne den Wurf --
    // der Test prueft die Anzeige, nicht die Wahrscheinlichkeit.
    state->character->poison_level = 1;
    _press(scene, KEY_SPACE);
    assert_eq(label->text, "G1"_s, "der Giftfaktor muss im Statuskasten stehen"_s);
    assert_true(
        label->font_color.is_equal_approx(DddPlayerStatusPanel::COLOR_LIGHT_GREEN), "Z. 267 pokt Farbe 13 (Hellgruen) ins Farb-RAM"_s);
    scene->queue_free();
    _cleanup();
}

// Derselbe fehlende Emit hat auch die Vitalitaet stehen lassen.
void TestStatusPanelAfterTurn::test_vitality_lost_in_a_turn_shows_up_in_the_status_panel() {
    Ref<GameStateData> state = _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<DddPlayerStatusPanel> panel = scene->get_ingame_screen()->get_status_panel();
    Ref<DddBitmapLabel> vitality_label = cast<DddBitmapLabel>(panel->get_node("VitalityLabel"_s));
    String before = vitality_label->text;
    state->character->vitality = state->character->vitality - 7;
    _press(scene, KEY_SPACE);
    assert_ne(vitality_label->text, before, "die Vitalitaetszeile muss dem Zug folgen"_s);
    assert_contains(vitality_label->text, "%03d"_s % state->character->vitality);
    scene->queue_free();
    _cleanup();
}

// Gegenprobe, dass wirklich der ZUG die Anzeige treibt und nicht ein
// Sondereffekt einer bestimmten Taste: eine unbekannte Taste ("WIE BITTE..?",
// Z. 33) ist eine vollwertige Runde und frischt den Kasten genauso auf.
void TestStatusPanelAfterTurn::test_even_an_unknown_key_refreshes_the_status_panel() {
    Ref<GameStateData> state = _reset_state();
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<DddBitmapLabel> label = _condition_label(scene);
    state->character->poison_level = 4;
    _press(scene, KEY_X);
    assert_eq(label->text, "G4"_s);
    scene->queue_free();
    _cleanup();
}

static const ClassBinder<TestStatusPanelAfterTurn> binder_TestStatusPanelAfterTurn(
    "TestStatusPanelAfterTurn", "res://tests/test_status_panel_after_turn.gd", [](ClassInfo& c) {
        c.test(
            "test_the_poison_marker_appears_after_the_next_turn",
            &TestStatusPanelAfterTurn::test_the_poison_marker_appears_after_the_next_turn);
        c.test(
            "test_vitality_lost_in_a_turn_shows_up_in_the_status_panel",
            &TestStatusPanelAfterTurn::test_vitality_lost_in_a_turn_shows_up_in_the_status_panel);
        c.test(
            "test_even_an_unknown_key_refreshes_the_status_panel",
            &TestStatusPanelAfterTurn::test_even_an_unknown_key_refreshes_the_status_panel);
    });

}  // namespace ddd
