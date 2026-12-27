// Uebersetzt aus tests/test_death_scene_controller.gd
#include "tests/suite.h"

#include "game/audio/death_screen_music_renderer.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/death/death_animation_player.h"
#include "game/death/death_cause_data.h"
#include "game/death/death_result.h"
#include "game/death/death_scene_controller.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ddd_player_status_panel.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Prueft DeathSceneController (siehe docs/death_scene_implementation.md):
// Originaltext, Eingabe (beliebige Taste, Key-Repeat-Schutz), genau ein
// Rueckkehrsignal.
class TestDeathSceneController : public McpTestSuite {
    DDD_CLASS(TestDeathSceneController, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    Ref<DeathSceneController> _load_death_scene();
    Ref<InputEventKey> _key_event(Int keycode, bool echo = false);
    void test_build_box_text_matches_live_verified_layout();
    void test_build_turns_text_contains_turn_count_and_original_line();
    void test_build_turns_text_without_result_shows_zero();
    void test_build_cause_text_contains_source_name_and_cause();
    void test_the_cause_colour_follows_the_original_colour_bytes();
    void test_build_cause_text_without_result_shows_keine();
    void test_scene_loads_death_result_from_game_state();
    void test_status_panel_is_bound_and_shows_zero_vitality();
    void test_any_key_starts_skull_phase_exactly_once();
    void test_key_repeat_echo_does_not_trigger_skull_phase();
    void test_skull_phase_shows_skull_and_hides_box();
    void test_skull_phase_is_idempotent();
    void test_skull_hold_timeout_returns_exactly_once();
    void test_confirm_continue_is_idempotent();
    void test_the_skull_message_is_light_green_with_two_spaces_on_row_18();
    Ref<DeathSceneController> _skull_scene();
    void test_the_skull_phase_starts_with_the_soul_and_without_the_skull();
    void test_the_skull_fades_in_and_the_soul_rises();
    void test_the_ending_fades_out_scrolls_the_window_and_returns();
    void test_the_skull_fades_in_right_after_the_first_verse_ends();
    void test_no_input_cursor_blinks_in_the_death_window();
    void test_the_death_box_waits_with_the_corner_marker();
    void test_a_long_monster_name_runs_over_the_edge_of_the_window();
};

String TestDeathSceneController::suite_name() {
    return "death_scene_controller"_s;
}

Ref<SceneTree> TestDeathSceneController::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestDeathSceneController::_game_state() {
    Ref<SceneTree> tree = _scene_tree();
    if (tree == nullptr) {
        return nullptr;
    }
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        return existing;
    }
    _created_game_state = make<GameStateData>();
    _created_game_state->name = "GameState"_s;
    tree->root->add_child(_created_game_state);
    return _created_game_state;
}

Ref<GameStateData> TestDeathSceneController::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    return state;
}

void TestDeathSceneController::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<DeathSceneController> TestDeathSceneController::_load_death_scene() {
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/death/death_scene.tscn"_s));
    assert_true(packed != nullptr, "death_scene.tscn konnte nicht geladen werden"_s);
    Ref<DeathSceneController> scene = cast<DeathSceneController>(packed->instantiate());
    assert_true(scene != nullptr, "death_scene.tscn hat kein DeathSceneController-Skript"_s);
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
    return scene;
}

Ref<InputEventKey> TestDeathSceneController::_key_event(Int keycode, bool echo) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = echo;
    return event;
}

// Live per vice-mcp gegen das Original abgeglichen (Hungertod, KARLOS, 111
// Zuege): Box hat nur 1 Leerzeile ueber/unter der Kopfzeile, die Kopfzeile
// ist von Sternchen auf derselben Zeile eingerahmt (siehe
// docs/death_and_game_over_validation.md).
void TestDeathSceneController::test_build_box_text_matches_live_verified_layout() {
    String text = DeathSceneController::build_box_text();
    PackedStringArray lines = text.split("\n"_s);
    assert_eq(lines.size(), 5);
    assert_eq(lines[0], DeathSceneController::BOX_BORDER);
    assert_eq(lines[1], DeathSceneController::BOX_SIDE);
    assert_eq(lines[2], "* %s *"_s % DeathSceneController::DEATH_HEADLINE);
    assert_eq(lines[3], DeathSceneController::BOX_SIDE);
    assert_eq(lines[4], DeathSceneController::BOX_BORDER);
}

void TestDeathSceneController::test_build_turns_text_contains_turn_count_and_original_line() {
    Ref<DeathResult> result = make<DeathResult>();
    result->turns_played = 42;
    String text = DeathSceneController::build_turns_text(result);
    assert_contains(text, "DU HAST 42"_s);
    assert_contains(text, "ZÜGE GESPIELT."_s);
}

void TestDeathSceneController::test_build_turns_text_without_result_shows_zero() {
    assert_contains(DeathSceneController::build_turns_text(nullptr), "DU HAST 0"_s);
}

void TestDeathSceneController::test_build_cause_text_contains_source_name_and_cause() {
    Ref<DeathResult> result = make<DeathResult>();
    result->cause = DeathCauseData::Cause::MONSTER;
    result->source_id = "TROLL"_s;
    String text = DeathSceneController::build_cause_text(result);
    assert_contains(text, "TROLL HAT"_s);
    assert_contains(text, "DICH GETÖTET."_s);
}

// Nr. 320: die Farbe der Ursache haengt an der Ursache und, wo der Treiber
// seinen Gegner selbst nennt, am Gegner (siehe MONSTER_CAUSE_COLOURS).
void TestDeathSceneController::test_the_cause_colour_follows_the_original_colour_bytes() {
    Array expected = array(
        {array({DeathCauseData::Cause::POISON, ""_s, IngameScreen::LIGHT_GREEN_MESSAGE_COLOR(), "twna 530 {99}GIFT"_s}),
         array({DeathCauseData::Cause::STARVATION, ""_s, IngameScreen::CYAN_MESSAGE_COLOR(), "twna 531 {9F}VERHUNGERT"_s}),
         array({DeathCauseData::Cause::MONSTER, "TROLL"_s, IngameScreen::BLOCKED_MESSAGE_COLOR(), "twna 532 {96}"_s}),
         array({DeathCauseData::Cause::BURNED, ""_s, IngameScreen::CYAN_MESSAGE_COLOR(), "twna 533 {9F}VERBRANNT"_s}),
         array({DeathCauseData::Cause::TRAP, ""_s, IngameScreen::CYAN_MESSAGE_COLOR(), "twnm 13028 {9F}"_s}),
         array({DeathCauseData::Cause::DRAGON_FIRE, ""_s, IngameScreen::BLOCKED_MESSAGE_COLOR(), "twnn 13022 {96}"_s}),
         array({DeathCauseData::Cause::MONSTER, "EIN PHANTOM"_s, IngameScreen::LIGHT_GREEN_MESSAGE_COLOR(), "twnq 13022 {99}"_s}),
         array({DeathCauseData::Cause::MONSTER, "EIN GOLEM"_s, IngameScreen::CYAN_MESSAGE_COLOR(), "twnq 13024 {9F}"_s}),
         array({DeathCauseData::Cause::MONSTER, "DER DÄMON"_s, IngameScreen::CYAN_MESSAGE_COLOR(), "twnq 13025 {9F}"_s}),
         array({DeathCauseData::Cause::MONSTER, "GRAF KROLOC"_s, IngameScreen::CYAN_MESSAGE_COLOR(), "twnp 13029 {9F}"_s})});
    for (Variant row : expected) {
        Ref<DeathResult> result = make<DeathResult>();
        result->cause = to_int(row[0]);
        result->source_id = to_string(row[1]);
        assert_eq(DeathSceneController::cause_color(result), row[2].to<Color>(), to_string(row[3]));
    }
}

void TestDeathSceneController::test_build_cause_text_without_result_shows_keine() {
    assert_contains(DeathSceneController::build_cause_text(nullptr), "KEINE"_s);
}

void TestDeathSceneController::test_scene_loads_death_result_from_game_state() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->vitality = 0;
    state->request_death(DeathCauseData::Cause::STARVATION);
    Ref<DeathSceneController> scene = _load_death_scene();
    assert_true(scene->death_result != nullptr);
    assert_eq(scene->death_result->cause, DeathCauseData::Cause::STARVATION);
    scene->queue_free();
    _cleanup_created_state();
}

// Live per vice-mcp bestaetigt: das Charakter-Statuspanel (VITAL./ASTRAL/
// etc.) bleibt waehrend der Todesanzeige sichtbar (siehe
// docs/death_and_game_over_validation.md).
void TestDeathSceneController::test_status_panel_is_bound_and_shows_zero_vitality() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->character_name = "KARLOS"_s;
    state->character->vitality = 0;
    state->request_death(DeathCauseData::Cause::STARVATION);
    Ref<DeathSceneController> scene = _load_death_scene();
    Ref<IngameScreen> ingame_screen = cast<IngameScreen>(scene->get_node("IngameScreen"_s));
    Ref<DddPlayerStatusPanel> status_panel = ingame_screen->get_status_panel();
    assert_true(status_panel != nullptr);
    assert_eq(status_panel->_bound_game_state, state);
    scene->queue_free();
    _cleanup_created_state();
}

// Live per vice-mcp auf Golden_Disk_89-05_s1.d64 verifiziert (siehe
// docs/death_scene_implementation.md): "beliebige Taste" startet die
// Totenkopf-Phase (kein sofortiges Rueckkehrsignal mehr -- das Original
// zeigt danach noch den Totenkopf, bevor es automatisch zum Startmenue
// zurueckkehrt, siehe test_skull_hold_timeout_returns_exactly_once()).
void TestDeathSceneController::test_any_key_starts_skull_phase_exactly_once() {
    Ref<DeathSceneController> scene = _load_death_scene();
    Array received = array({0});
    scene->continue_requested.connect(lambda(this, [=, this]() mutable -> void { received.set(0, received[0] + 1); }));
    scene->_unhandled_input(_key_event(KEY_ENTER));
    scene->_unhandled_input(_key_event(KEY_SPACE));
    assert_eq(received[0], 0, "beliebige Taste loest noch kein Rueckkehrsignal aus, sondern die Totenkopf-Phase"_s);
    assert_true(scene->_skull_phase_active);
    scene->queue_free();
}

void TestDeathSceneController::test_key_repeat_echo_does_not_trigger_skull_phase() {
    Ref<DeathSceneController> scene = _load_death_scene();
    scene->_unhandled_input(_key_event(KEY_ENTER, true));
    assert_false(scene->_skull_phase_active, "Taste-Halten (echo) darf keinen Wechsel ausloesen"_s);
    scene->queue_free();
}

// Live per vice-mcp verifiziert: Sternchen-Box verschwindet, Totenkopf
// (Kachel-Mosaik, assets/death/death_skull_map_image.png) und "TOT" in der
// Statuszeile erscheinen, "DU BIST TOT!" steht unverrahmt im
// Meldungsbereich (siehe docs/death_scene_implementation.md Abschnitt 2).
void TestDeathSceneController::test_skull_phase_shows_skull_and_hides_box() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->vitality = 0;
    state->request_death(DeathCauseData::Cause::STARVATION);
    Ref<DeathSceneController> scene = _load_death_scene();
    scene->begin_skull_phase();
    assert_false(scene->_box_label->visible);
    assert_false(scene->_turns_label->visible);
    assert_false(scene->_cause_header_label->visible);
    assert_false(scene->_cause_label->visible);
    // Nr. 338: der Totenkopf blendet erst mit Z. 3021 ein -- siehe unten.
    assert_false(scene->_skull_image->visible);
    assert_true(scene->_skull_message_label->visible);
    assert_contains(scene->_skull_message_label->text, "TOT"_s);
    Ref<DddPlayerStatusPanel> status_panel = scene->_get_status_panel();
    assert_eq(status_panel->_condition_label->text, "TOT"_s);
    scene->queue_free();
    _cleanup_created_state();
}

void TestDeathSceneController::test_skull_phase_is_idempotent() {
    Ref<DeathSceneController> scene = _load_death_scene();
    scene->begin_skull_phase();
    scene->begin_skull_phase();
    assert_true(scene->_skull_phase_active);
    scene->queue_free();
}

// Live per vice-mcp bestaetigt: das Original kehrt nach der Totenkopf-
// Anzeige vollautomatisch zum Startmenue zurueck, ohne weiteren
// Tastendruck (siehe SKULL_HOLD_SECONDS-Klassendoku). Im Testlauf
// (Engine.is_editor_hint() == true) wird kein echter Timer gestartet --
// confirm_continue() simuliert hier den Timer-Ablauf.
void TestDeathSceneController::test_skull_hold_timeout_returns_exactly_once() {
    Ref<DeathSceneController> scene = _load_death_scene();
    Array received = array({0});
    scene->continue_requested.connect(lambda(this, [=, this]() mutable -> void { received.set(0, received[0] + 1); }));
    scene->begin_skull_phase();
    scene->confirm_continue();
    scene->confirm_continue();
    assert_eq(received[0], 1, "genau ein Rueckkehrsignal nach der Totenkopf-Phase"_s);
    scene->queue_free();
}

void TestDeathSceneController::test_confirm_continue_is_idempotent() {
    Ref<DeathSceneController> scene = _load_death_scene();
    Array received = array({0});
    scene->continue_requested.connect(lambda(this, [=, this]() mutable -> void { received.set(0, received[0] + 1); }));
    scene->confirm_continue();
    scene->confirm_continue();
    assert_eq(received[0], 1);
    scene->queue_free();
}

// Abweichung Nr. 336, am Original gemessen (D81, Bildschirm- und Farb-RAM):
//
//   twnr 40 SYS5681:PRINT"{99}  DU BIST TOT!{13}":FORI=1TO5:SYS5681:NEXT
//
// zwei Leerzeichen, hellgruen (Farbe 13), und fuenf Vorschuebe darunter --
// Bildschirmzeile 18. Das Meldungsfenster beginnt in Zeile 12, und dort liegt
// im Meldungsbereich y = 8 (Nr. 499).
void TestDeathSceneController::test_the_skull_message_is_light_green_with_two_spaces_on_row_18() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->vitality = 0;
    state->request_death(DeathCauseData::Cause::STARVATION);
    Ref<DeathSceneController> scene = _load_death_scene();
    scene->begin_skull_phase();
    Ref<DddBitmapLabel> label = scene->_skull_message_label;
    assert_eq(label->text, "  DU BIST TOT!"_s, "zwei Leerzeichen"_s);
    assert_eq(label->font_color, C64Palette::color(13), "{99} hellgruen"_s);
    // Nr. 499: nachgemessen an der Bildschirmzeile, nicht am Zahlenwert.
    assert_eq(
        label->get_global_position().y - prop(prop(scene->_ingame_screen->get_node("ContentRoot"_s), "global_position"_s), "y"_s), 18 * 8.0,
        "Bildschirmzeile 18"_s);
    scene->get_animation()->_scroll_window();
    for (Int _i = 0; _i < 5; ++_i) {
        scene->get_animation()->_scroll_window();
    }
    assert_true(label->visible, "nach sechs Vorschueben oberste Fensterzeile 12"_s);
    scene->get_animation()->_scroll_window();
    assert_false(label->visible, "der siebte schiebt die Zeile hinaus"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// ----- Die Animation des Todesbildschirms (Abweichung Nr. 338) -----

Ref<DeathSceneController> TestDeathSceneController::_skull_scene() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->vitality = 0;
    state->request_death(DeathCauseData::Cause::STARVATION);
    Ref<DeathSceneController> scene = _load_death_scene();
    scene->begin_skull_phase();
    return scene;
}

// `twnr` Z. 40/4022: Sprite 1 steht unten (VIC 112|212 = Bildschirm 88|162),
// der Totenkopf ist noch nicht da (er kommt mit Z. 3021), Sprite 2 erst mit
// Z. 3028. Am Original gemessen: vor Z. 3021 ist das Kartenfeld leer.
void TestDeathSceneController::test_the_skull_phase_starts_with_the_soul_and_without_the_skull() {
    Ref<DeathSceneController> scene = _skull_scene();
    assert_true(scene->get_animation() != nullptr, "Animation fehlt"_s);
    assert_false(scene->_skull_image->visible, "der Totenkopf blendet erst mit Z. 3021 ein"_s);
    Ref<Sprite2D> soul = scene->get_soul_sprite();
    assert_true(soul != nullptr && soul->visible, "Sprite 1"_s);
    assert_eq(soul->position, Vector2(88.0, 162.0), "VIC 112|212"_s);
    assert_false(scene->get_bar_sprite()->visible, "Sprite 2 erst mit Z. 3028"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Z. 3021 blendet in vier Farben ein ({97}{98}{9B}{05}), Z. 3028 schaltet
// Sprite 2 zu, die Schlusspassage hebt Sprite 1 um 84 Zeilen (TR(5..9)
// zweimal), Z. 3046 schaltet beide ab.
void TestDeathSceneController::test_the_skull_fades_in_and_the_soul_rises() {
    Ref<DeathSceneController> scene = _skull_scene();
    Ref<DeathScreenMusicRenderer> renderer = make<DeathScreenMusicRenderer>();
    renderer->load_default();
    TypedArray<double> starts = renderer->section_start_seconds();
    Ref<DeathAnimationPlayer> animation = scene->get_animation();
    animation->advance_to(starts[1]);
    assert_true(scene->_skull_image->visible, "eingeblendet"_s);
    assert_eq(scene->_skull_image->modulate, C64Palette::color(1), "zuletzt weiss ({05})"_s);
    animation->advance_to(starts[2]);
    assert_true(scene->get_bar_sprite()->visible, "Z. 3028 POKEV+21,7"_s);
    assert_eq(scene->get_bar_sprite()->position, Vector2(81.0, 100.0), "VIC 105|150"_s);
    animation->advance_to(starts[3] - 0.001);
    assert_eq(scene->get_soul_sprite()->position.y, 162.0 - 84.0, "84 Schritte, gemessen 212 -> 128"_s);
    animation->advance_to(starts[3]);
    assert_false(scene->get_soul_sprite()->visible, "Z. 3046 POKEV+21,."_s);
    assert_false(scene->get_bar_sprite()->visible);
    scene->queue_free();
    _cleanup_created_state();
}

// Z. 50/60: ausblenden bis Schwarz, je Farbe ein Vorschub, drei weitere --
// "DU BIST TOT!" faellt oben aus dem Fenster. Danach `FORI=0TO2E3` und der
// Rueckweg ins Menue (Nr. 348, direkt gemessen): Z. 50 beginnt 0,79 J
// nach dem letzten Gate-aus, vier Farbstufen je 5,60 J, dann 130,4 J bis
// zum Bildschirmloeschen in Z. 610 -- 153,6 J nach dem Ende der Musik.
void TestDeathSceneController::test_the_ending_fades_out_scrolls_the_window_and_returns() {
    Ref<DeathSceneController> scene = _skull_scene();
    Array emitted = array({false});
    scene->continue_requested.connect(lambda(this, [=, this]() mutable -> void { emitted.set(0, true); }));
    Ref<DeathAnimationPlayer> animation = scene->get_animation();
    Ref<DeathScreenMusicRenderer> renderer = make<DeathScreenMusicRenderer>();
    renderer->load_default();
    double music_end = renderer->section_start_seconds()[4];
    animation->advance_to(music_end + 0.6);
    assert_eq(scene->_skull_image->modulate, C64Palette::color(0), "{90} zuletzt schwarz"_s);
    assert_false(scene->_skull_message_label->visible, "sieben Vorschuebe, aus dem Fenster"_s);
    assert_false(emitted[0].to<bool>(), "die Schlusspause steht noch"_s);
    animation->advance_to(music_end + 153.6 / 60.0 + 0.01);
    assert_true(emitted[0].to<bool>(), "zurueck ins Menue"_s);
    [&] {
        const bool part1 = absf(animation->total_seconds() - (music_end + 153.6 / 60.0)) < 0.05;
        const String part2 = "Gesamtdauer %f"_s % animation->total_seconds();
        return assert_true(part1, part2);
    }();
    scene->queue_free();
    _cleanup_created_state();
}

// Nachgemessen 2026-12-24 (Nr. 343/346, Kosten der Messhaken
// herausgerechnet): der erste Farbwechsel von Z. 3021 kommt 0,8 J NACH dem
// letzten Gate-aus der Strophe 1 und 25,3 J vor dem ersten Ton der
// Wiederholung, die vier Stufen je 4,22 J auseinander. Vorlauf und
// Uebergang gehoeren zusammen: stimmt nur einer, faellt das Einblenden vor
// das Ende der Strophe.
void TestDeathSceneController::test_the_skull_fades_in_right_after_the_first_verse_ends() {
    Ref<DeathScreenMusicRenderer> renderer = make<DeathScreenMusicRenderer>();
    renderer->load_default();
    TypedArray<double> starts = renderer->section_start_seconds();
    TypedArray<Dictionary> notes = renderer->build_note_sequence();
    double verse_end = 0.0;
    for (Dictionary note : notes) {
        if (to_int(note.get("section"_s, 0)) != 0) {
            break;
        }
        verse_end += to_float(note["seconds"_s]) + to_float(note.get("gap_seconds"_s, 0.0));
    }
    double last_gap = 0.0;
    for (Dictionary note : notes) {
        if (to_int(note.get("section"_s, 0)) == 0) {
            last_gap = to_float(note.get("gap_seconds"_s, 0.0));
        }
    }
    double gate_off = verse_end - last_gap;
    Dictionary skull = DeathAnimationPlayer::load_data().get("skull"_s, Dictionary()).to<Dictionary>();
    double first = starts[1] - to_float(skull.get("fade_in_lead_seconds"_s, 0.0));
    double jiffies_after_gate_off = (first - gate_off) * 60.0;
    assert_true(
        jiffies_after_gate_off > 0.0 && jiffies_after_gate_off < 1.5,
        "erster Farbwechsel %.2f J nach dem letzten Gate-aus (gemessen 0,8)"_s % jiffies_after_gate_off);
    assert_true(
        absf(to_float(skull.get("fade_in_step_seconds"_s, 0.0)) * 60.0 - 4.22) < 0.05,
        "Stufenabstand %.3f J"_s % (to_float(skull.get("fade_in_step_seconds"_s, 0.0)) * 60.0));
}

// Nr. 500: Z. 534 wartet mit `WAIT198,1`, `twnr` gar nicht -- im Fenster
// blinkt kein Eingabezeichen.
void TestDeathSceneController::test_no_input_cursor_blinks_in_the_death_window() {
    Ref<DeathSceneController> scene = _skull_scene();
    assert_eq(invoke(prop(scene->_ingame_screen->get_node("ContentRoot/MessageArea/MessageLabel"_s), "text"_s), "strip_edges"_s), ""_s);
    assert_false(scene->_ingame_screen->is_idle_cursor_showing());
    scene->queue_free();
    _cleanup_created_state();
}

// Nr. 501: Z. 534 `POKE56295,1:POKE2023,71` -- waehrend die Todesmeldung auf
// die Taste wartet, steht das Wellenzeichen in der untersten Zeile.
void TestDeathSceneController::test_the_death_box_waits_with_the_corner_marker() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->vitality = 0;
    state->request_death(DeathCauseData::Cause::STARVATION);
    Ref<DeathSceneController> scene = _load_death_scene();
    assert_true(scene->_ingame_screen->has_corner_wait_marker());
    scene->begin_skull_phase();
    assert_false(scene->_ingame_screen->has_corner_wait_marker(), "twnr loescht den Bildschirm"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Nr. 503: `PRINTM$(M)" HAT{13}"` bricht nicht um -- was nicht mehr ins
// Fenster passt, steht in der untersten Bildschirmzeile ganz links.
void TestDeathSceneController::test_a_long_monster_name_runs_over_the_edge_of_the_window() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->vitality = 0;
    state->request_death(DeathCauseData::Cause::MONSTER, "LEBENDE STATUE"_s);
    Ref<DeathSceneController> scene = _load_death_scene();
    assert_eq(scene->_cause_label->text, "LEBENDE STATUE H\nDICH GETÖTET."_s);
    Ref<DddBitmapLabel> rest = cast<DddBitmapLabel>(scene->_ingame_screen->get_node("ContentRoot/StatusLine/CauseOverflowLabel"_s));
    assert_eq(rest->text, "AT"_s);
    assert_eq(rest->font_color, DeathSceneController::COLOR_CAUSE_MONSTER());
    scene->begin_skull_phase();
    assert_eq(rest->text, ""_s);
    scene->queue_free();
    _cleanup_created_state();
}

static const ClassBinder<TestDeathSceneController> binder_TestDeathSceneController(
    "TestDeathSceneController", "res://tests/test_death_scene_controller.gd", [](ClassInfo& c) {
        c.test(
            "test_build_box_text_matches_live_verified_layout",
            &TestDeathSceneController::test_build_box_text_matches_live_verified_layout);
        c.test(
            "test_build_turns_text_contains_turn_count_and_original_line",
            &TestDeathSceneController::test_build_turns_text_contains_turn_count_and_original_line);
        c.test(
            "test_build_turns_text_without_result_shows_zero", &TestDeathSceneController::test_build_turns_text_without_result_shows_zero);
        c.test(
            "test_build_cause_text_contains_source_name_and_cause",
            &TestDeathSceneController::test_build_cause_text_contains_source_name_and_cause);
        c.test(
            "test_the_cause_colour_follows_the_original_colour_bytes",
            &TestDeathSceneController::test_the_cause_colour_follows_the_original_colour_bytes);
        c.test(
            "test_build_cause_text_without_result_shows_keine",
            &TestDeathSceneController::test_build_cause_text_without_result_shows_keine);
        c.test("test_scene_loads_death_result_from_game_state", &TestDeathSceneController::test_scene_loads_death_result_from_game_state);
        c.test(
            "test_status_panel_is_bound_and_shows_zero_vitality",
            &TestDeathSceneController::test_status_panel_is_bound_and_shows_zero_vitality);
        c.test("test_any_key_starts_skull_phase_exactly_once", &TestDeathSceneController::test_any_key_starts_skull_phase_exactly_once);
        c.test(
            "test_key_repeat_echo_does_not_trigger_skull_phase",
            &TestDeathSceneController::test_key_repeat_echo_does_not_trigger_skull_phase);
        c.test("test_skull_phase_shows_skull_and_hides_box", &TestDeathSceneController::test_skull_phase_shows_skull_and_hides_box);
        c.test("test_skull_phase_is_idempotent", &TestDeathSceneController::test_skull_phase_is_idempotent);
        c.test("test_skull_hold_timeout_returns_exactly_once", &TestDeathSceneController::test_skull_hold_timeout_returns_exactly_once);
        c.test("test_confirm_continue_is_idempotent", &TestDeathSceneController::test_confirm_continue_is_idempotent);
        c.test(
            "test_the_skull_message_is_light_green_with_two_spaces_on_row_18",
            &TestDeathSceneController::test_the_skull_message_is_light_green_with_two_spaces_on_row_18);
        c.test(
            "test_the_skull_phase_starts_with_the_soul_and_without_the_skull",
            &TestDeathSceneController::test_the_skull_phase_starts_with_the_soul_and_without_the_skull);
        c.test("test_the_skull_fades_in_and_the_soul_rises", &TestDeathSceneController::test_the_skull_fades_in_and_the_soul_rises);
        c.test(
            "test_the_ending_fades_out_scrolls_the_window_and_returns",
            &TestDeathSceneController::test_the_ending_fades_out_scrolls_the_window_and_returns);
        c.test(
            "test_the_skull_fades_in_right_after_the_first_verse_ends",
            &TestDeathSceneController::test_the_skull_fades_in_right_after_the_first_verse_ends);
        c.test(
            "test_no_input_cursor_blinks_in_the_death_window", &TestDeathSceneController::test_no_input_cursor_blinks_in_the_death_window);
        c.test(
            "test_the_death_box_waits_with_the_corner_marker", &TestDeathSceneController::test_the_death_box_waits_with_the_corner_marker);
        c.test(
            "test_a_long_monster_name_runs_over_the_edge_of_the_window",
            &TestDeathSceneController::test_a_long_monster_name_runs_over_the_edge_of_the_window);
    });

}  // namespace ddd
