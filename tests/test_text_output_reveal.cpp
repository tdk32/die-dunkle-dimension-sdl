// Uebersetzt aus tests/test_text_output_reveal.gd
#include "tests/suite.h"

#include "game/core/original_timing.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Zeichenweiser Textaufbau des Meldungsfensters (Abweichung Nr. 211).
//
// Grundlage sind die am laufenden Original gemessenen Werte in
// OriginalTiming.TEXT_OUTPUT_* : ein Zeichen kostet 0,51 ms, ein
// **Zeilenwechsel** 29,4 ms. Das Verhaeltnis 1:57 ist der eigentliche
// Befund -- eine Umsetzung, die nur je Zeichen verzoegert, waere falsch,
// und genau das prueft test_two_short_lines_take_longer_than_one_long_line().
class TestTextOutputReveal : public McpTestSuite {
    DDD_CLASS(TestTextOutputReveal, McpTestSuite)
public:
    String suite_name() override;
    Ref<IngameScreen> _load_screen(double speed_factor = 1.0);
    Ref<DddBitmapLabel> _label(Ref<IngameScreen> screen);
    void _advance(Ref<IngameScreen> screen, double seconds);
    double _char_seconds(double factor = 1.0);
    double _break_seconds(double factor = 1.0);
    void test_measured_constants_match_the_live_measurement();
    void test_a_line_break_costs_far_more_than_a_character();
    void test_a_new_line_is_not_drawn_immediately();
    void test_the_label_text_stays_complete_while_the_reveal_runs();
    void test_the_label_hides_exactly_the_pending_characters();
    void test_nothing_appears_before_the_line_break_is_paid();
    void test_the_whole_line_is_revealed_after_its_measured_duration();
    void test_two_short_lines_take_longer_than_one_long_line();
    void test_speed_factor_two_is_twice_as_fast();
    void test_the_default_speed_factor_is_twice_the_original();
    void test_disabled_reveal_shows_everything_at_once();
    void test_a_zero_speed_factor_disables_the_reveal();
    void test_an_empty_line_still_costs_its_line_break();
    void test_input_finishes_the_reveal();
    void test_clearing_the_window_cancels_a_running_reveal();
    void test_more_lines_than_the_window_holds_never_blank_it();
};

String TestTextOutputReveal::suite_name() {
    return "text_output_reveal"_s;
}

Ref<IngameScreen> TestTextOutputReveal::_load_screen(double speed_factor) {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/ui/ingame_screen.tscn"_s));
    assert_true(packed_scene != nullptr, "ingame_screen.tscn konnte nicht geladen werden"_s);
    Ref<IngameScreen> scene = cast<IngameScreen>(packed_scene->instantiate());
    assert_true(scene != nullptr, "ingame_screen.tscn hat kein IngameScreen-Skript"_s);
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(scene);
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
    // Nach dem Szenenaufbau setzen: _ready() liest sonst die
    // Projekteinstellung und ueberschreibt den Testwert.
    scene->text_output_reveal_enabled = true;
    scene->set_text_output_speed_factor(speed_factor);
    return scene;
}

Ref<DddBitmapLabel> TestTextOutputReveal::_label(Ref<IngameScreen> screen) {
    return cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
}

// Treibt den Aufbau um `seconds` voran, ohne echte Wartezeit.
void TestTextOutputReveal::_advance(Ref<IngameScreen> screen, double seconds) {
    screen->_process(seconds);
}

double TestTextOutputReveal::_char_seconds(double factor) {
    return OriginalTiming::TEXT_OUTPUT_SECONDS_PER_CHARACTER / factor;
}

double TestTextOutputReveal::_break_seconds(double factor) {
    return OriginalTiming::TEXT_OUTPUT_SECONDS_PER_LINE_BREAK / factor;
}

void TestTextOutputReveal::test_measured_constants_match_the_live_measurement() {
    // 500 bzw. 29000 Zyklen, live im laufenden Original gemessen.
    assert_eq(OriginalTiming::TEXT_OUTPUT_CYCLES_PER_CHARACTER, 500.0);
    assert_eq(OriginalTiming::TEXT_OUTPUT_CYCLES_PER_LINE_BREAK, 29000.0);
}

void TestTextOutputReveal::test_a_line_break_costs_far_more_than_a_character() {
    // Der Kern des Messbefunds: Verhaeltnis rund 1:57.
    double ratio = OriginalTiming::TEXT_OUTPUT_SECONDS_PER_LINE_BREAK / OriginalTiming::TEXT_OUTPUT_SECONDS_PER_CHARACTER;
    assert_true(ratio > 50.0 && ratio < 65.0, "Verhaeltnis war %f, erwartet rund 57"_s % ratio);
}

void TestTextOutputReveal::test_a_new_line_is_not_drawn_immediately() {
    Ref<IngameScreen> screen = _load_screen();
    screen->append_new_lines(array_of<String>({"HALLO"_s}));
    assert_eq(screen->get_hidden_character_count(), 5, "die Zeile darf nicht sofort dastehen"_s);
    assert_true(screen->is_text_revealing(), "der Aufbau muss laufen"_s);
    screen->queue_free();
}

void TestTextOutputReveal::test_the_label_text_stays_complete_while_the_reveal_runs() {
    // Zusicherung, auf der jede andere Suite beruht: der LOGISCHE
    // Fensterinhalt ist sofort vollstaendig, nur das Bild hinkt hinterher.
    Ref<IngameScreen> screen = _load_screen();
    screen->append_new_lines(array_of<String>({"HALLO"_s}));
    PackedStringArray lines = _label(screen)->text.split("\n"_s);
    assert_eq(lines[lines.size() - 1], "HALLO"_s, "label.text muss sofort vollstaendig sein"_s);
    screen->queue_free();
}

void TestTextOutputReveal::test_the_label_hides_exactly_the_pending_characters() {
    Ref<IngameScreen> screen = _load_screen();
    screen->append_new_lines(array_of<String>({"HALLO"_s}));
    assert_eq(_label(screen)->hidden_tail_characters, 5);
    // Zeilenwechsel abwarten, dann zwei Zeichen aufdecken.
    _advance(screen, _break_seconds() + 2.0 * _char_seconds());
    assert_eq(screen->get_hidden_character_count(), 3, "nach zwei Zeichen fehlen noch drei"_s);
    assert_eq(_label(screen)->hidden_tail_characters, 3);
    screen->queue_free();
}

void TestTextOutputReveal::test_nothing_appears_before_the_line_break_is_paid() {
    // Gegenprobe zur Kostenordnung: kurz VOR Ablauf des Zeilenwechsels
    // darf noch kein einziges Zeichen sichtbar sein.
    Ref<IngameScreen> screen = _load_screen();
    screen->append_new_lines(array_of<String>({"HALLO"_s}));
    _advance(screen, _break_seconds() * 0.9);
    assert_eq(screen->get_hidden_character_count(), 5, "vor dem Zeilenwechsel darf nichts erscheinen"_s);
    screen->queue_free();
}

void TestTextOutputReveal::test_the_whole_line_is_revealed_after_its_measured_duration() {
    Ref<IngameScreen> screen = _load_screen();
    screen->append_new_lines(array_of<String>({"HALLO"_s}));
    _advance(screen, _break_seconds() + 5.0 * _char_seconds());
    assert_eq(screen->get_hidden_character_count(), 0, "nach der vollen Dauer muss alles stehen"_s);
    assert_false(screen->is_text_revealing(), "der Aufbau ist beendet"_s);
    assert_eq(_label(screen)->hidden_tail_characters, 0);
    screen->queue_free();
}

void TestTextOutputReveal::test_two_short_lines_take_longer_than_one_long_line() {
    // Das bewegliche Pruefmass fuer den 1:57-Befund. Beide Faelle zeigen
    // GENAU 16 Zeichen -- wer nur je Zeichen verzoegert, braeuchte fuer
    // beide gleich lang. Das Original braucht fuer zwei Zeilen einen
    // zweiten Zeilenwechsel, also 29,4 ms mehr.
    Ref<IngameScreen> one_line = _load_screen();
    one_line->append_new_lines(array_of<String>({"ABCDEFGHIJKLMNOP"_s}));
    Ref<IngameScreen> two_lines = _load_screen();
    two_lines->append_new_lines(array_of<String>({"ABCDEFGH"_s, "IJKLMNOP"_s}));
    double budget = _break_seconds() + 16.0 * _char_seconds();
    _advance(one_line, budget);
    _advance(two_lines, budget);
    assert_eq(one_line->get_hidden_character_count(), 0, "eine Zeile ist nach ihrer Dauer fertig"_s);
    assert_true(two_lines->get_hidden_character_count() > 0, "zwei Zeilen brauchen laenger -- der zweite Zeilenwechsel kostet extra"_s);
    // Und mit dem zweiten Zeilenwechsel im Budget wird auch sie fertig.
    _advance(two_lines, _break_seconds());
    assert_eq(two_lines->get_hidden_character_count(), 0);
    one_line->queue_free();
    two_lines->queue_free();
}

void TestTextOutputReveal::test_speed_factor_two_is_twice_as_fast() {
    // Die Auftraggebervorgabe: doppelt so schnell wie das Original.
    Ref<IngameScreen> fast = _load_screen(2.0);
    fast->append_new_lines(array_of<String>({"HALLO"_s}));
    double half = (_break_seconds() + 5.0 * _char_seconds()) * 0.5;
    _advance(fast, half);
    assert_eq(fast->get_hidden_character_count(), 0, "bei Faktor 2 reicht die halbe Zeit"_s);
    fast->queue_free();
    // Gegenprobe: bei Originaltempo reicht dieselbe Zeit NICHT -- ohne sie
    // waere der Test auch mit einem wirkungslosen Faktor gruen.
    Ref<IngameScreen> normal = _load_screen(1.0);
    normal->append_new_lines(array_of<String>({"HALLO"_s}));
    _advance(normal, half);
    assert_true(normal->get_hidden_character_count() > 0, "bei Faktor 1 darf die halbe Zeit nicht genuegen"_s);
    normal->queue_free();
}

void TestTextOutputReveal::test_the_default_speed_factor_is_twice_the_original() {
    assert_eq(IngameScreen::DEFAULT_TEXT_OUTPUT_SPEED_FACTOR, 2.0);
}

void TestTextOutputReveal::test_disabled_reveal_shows_everything_at_once() {
    Ref<IngameScreen> screen = _load_screen();
    screen->text_output_reveal_enabled = false;
    screen->append_new_lines(array_of<String>({"HALLO"_s}));
    assert_eq(screen->get_hidden_character_count(), 0, "abgeschaltet erscheint Text sofort"_s);
    assert_eq(_label(screen)->hidden_tail_characters, 0);
    screen->queue_free();
}

void TestTextOutputReveal::test_a_zero_speed_factor_disables_the_reveal() {
    Ref<IngameScreen> screen = _load_screen();
    screen->set_text_output_speed_factor(0.0);
    screen->append_new_lines(array_of<String>({"HALLO"_s}));
    assert_eq(screen->get_hidden_character_count(), 0, "Faktor 0 gilt als sofort"_s);
    screen->queue_free();
}

void TestTextOutputReveal::test_an_empty_line_still_costs_its_line_break() {
    // Im Original kostet SYS5681 auch fuer eine Leerzeile die vollen
    // 29,4 ms -- die Leerzeile ist ein Zeilenwechsel ohne Zeichen.
    Ref<IngameScreen> screen = _load_screen();
    screen->append_new_lines(array_of<String>({""_s, "AB"_s}));
    _advance(screen, _break_seconds() + 2.0 * _char_seconds());
    assert_true(screen->get_hidden_character_count() > 0, "der Zeilenwechsel der Leerzeile muss mitbezahlt werden"_s);
    _advance(screen, _break_seconds());
    assert_eq(screen->get_hidden_character_count(), 0);
    screen->queue_free();
}

void TestTextOutputReveal::test_input_finishes_the_reveal() {
    // Wer tippt, hat die Ausgabe davor gesehen.
    Ref<IngameScreen> screen = _load_screen();
    screen->append_new_lines(array_of<String>({"HALLO"_s}));
    assert_true(screen->is_text_revealing(), "Vorbedingung: der Aufbau laeuft"_s);
    screen->set_input_line("X"_s);
    assert_eq(screen->get_hidden_character_count(), 0, "eine Eingabe schliesst den Aufbau ab"_s);
    assert_false(screen->is_text_revealing());
    screen->queue_free();
}

void TestTextOutputReveal::test_clearing_the_window_cancels_a_running_reveal() {
    Ref<IngameScreen> screen = _load_screen();
    screen->append_new_lines(array_of<String>({"HALLO"_s}));
    screen->clear_message();
    assert_eq(screen->get_hidden_character_count(), 0);
    assert_false(screen->is_text_revealing());
    screen->queue_free();
}

void TestTextOutputReveal::test_more_lines_than_the_window_holds_never_blank_it() {
    // Sicherheitsnetz: kommen mehr Zeilen auf einmal, als das Fenster
    // fasst, sind die aeltesten schon herausgescrollt. Ohne Deckelung
    // wuerde die Grenze groesser als der Fensterinhalt und das Fenster
    // bliebe dauerhaft leer.
    Ref<IngameScreen> screen = _load_screen();
    TypedArray<String> many;
    for (Int i = 0; i < 30; ++i) {
        many.append("ZEILE%02d"_s % i);
    }
    screen->append_new_lines(many);
    Ref<DddBitmapLabel> label = _label(screen);
    assert_true(
        label->hidden_tail_characters <= label->get_total_character_count(), "die Grenze darf den Fensterinhalt nie uebersteigen"_s);
    _advance(screen, 30.0 * (_break_seconds() + 8.0 * _char_seconds()));
    assert_eq(screen->get_hidden_character_count(), 0, "am Ende steht alles"_s);
    screen->queue_free();
}

static const ClassBinder<TestTextOutputReveal> binder_TestTextOutputReveal(
    "TestTextOutputReveal", "res://tests/test_text_output_reveal.gd", [](ClassInfo& c) {
        c.test(
            "test_measured_constants_match_the_live_measurement",
            &TestTextOutputReveal::test_measured_constants_match_the_live_measurement);
        c.test(
            "test_a_line_break_costs_far_more_than_a_character", &TestTextOutputReveal::test_a_line_break_costs_far_more_than_a_character);
        c.test("test_a_new_line_is_not_drawn_immediately", &TestTextOutputReveal::test_a_new_line_is_not_drawn_immediately);
        c.test(
            "test_the_label_text_stays_complete_while_the_reveal_runs",
            &TestTextOutputReveal::test_the_label_text_stays_complete_while_the_reveal_runs);
        c.test(
            "test_the_label_hides_exactly_the_pending_characters",
            &TestTextOutputReveal::test_the_label_hides_exactly_the_pending_characters);
        c.test(
            "test_nothing_appears_before_the_line_break_is_paid",
            &TestTextOutputReveal::test_nothing_appears_before_the_line_break_is_paid);
        c.test(
            "test_the_whole_line_is_revealed_after_its_measured_duration",
            &TestTextOutputReveal::test_the_whole_line_is_revealed_after_its_measured_duration);
        c.test(
            "test_two_short_lines_take_longer_than_one_long_line",
            &TestTextOutputReveal::test_two_short_lines_take_longer_than_one_long_line);
        c.test("test_speed_factor_two_is_twice_as_fast", &TestTextOutputReveal::test_speed_factor_two_is_twice_as_fast);
        c.test(
            "test_the_default_speed_factor_is_twice_the_original",
            &TestTextOutputReveal::test_the_default_speed_factor_is_twice_the_original);
        c.test("test_disabled_reveal_shows_everything_at_once", &TestTextOutputReveal::test_disabled_reveal_shows_everything_at_once);
        c.test("test_a_zero_speed_factor_disables_the_reveal", &TestTextOutputReveal::test_a_zero_speed_factor_disables_the_reveal);
        c.test("test_an_empty_line_still_costs_its_line_break", &TestTextOutputReveal::test_an_empty_line_still_costs_its_line_break);
        c.test("test_input_finishes_the_reveal", &TestTextOutputReveal::test_input_finishes_the_reveal);
        c.test(
            "test_clearing_the_window_cancels_a_running_reveal", &TestTextOutputReveal::test_clearing_the_window_cancels_a_running_reveal);
        c.test(
            "test_more_lines_than_the_window_holds_never_blank_it",
            &TestTextOutputReveal::test_more_lines_than_the_window_holds_never_blank_it);
    });

}  // namespace ddd
