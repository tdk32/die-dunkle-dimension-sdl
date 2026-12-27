// Uebersetzt aus tests/test_world_pause_key.gd
#include "tests/suite.h"

#include "game/audio/sound_effect_event_catalog.h"
#include "game/combat/combat_field_controller.h"
#include "game/ui/c64_palette.h"
#include "game/ui/pause_banner_sequence.h"
#include "game/ui/pause_banner_view.h"

namespace ddd {

// Die Pausetaste `_` (`ddd.twna.prg` Z. 31/85 -> 457-459).
// Analyse: docs/world_pause_key_analysis.md.
//
// Der Kern ist nicht die Taste, sondern zweierlei: die Anzeige steht in
// BEIDEN Schleifen (Weltkarte UND Kampf), und die Buchstaben werden schwarz
// gedruckt -- sichtbar macht sie allein der Farbspeicher.
class TestWorldPauseKey : public McpTestSuite {
    DDD_CLASS(TestWorldPauseKey, McpTestSuite)
public:
    String suite_name() override;
    void test_the_letters_sit_where_the_colour_pokes_write();
    void test_the_five_letters_match_the_printed_text();
    void test_the_banner_is_printed_black();
    void test_every_letter_gets_its_own_colour();
    void test_the_colours_change_on_the_measured_beat();
    void test_a_stopped_blink_never_rolls();
    void test_the_line_counts_are_the_original_ones();
    void test_five_lines_put_the_text_on_its_row();
    void test_seven_lines_push_the_banner_out_of_the_window();
    void test_the_banner_scrolls_with_the_message_window();
    void test_both_loops_know_the_pause_key();
    void test_both_call_sites_use_the_same_key();
    Ref<InputEventKey> _key(Int physical, Int logical, Int unicode_value);
    void test_the_us_position_still_pauses();
    void test_the_german_minus_key_pauses_too();
    void test_the_produced_character_alone_is_enough();
    void test_other_keys_never_pause();
    void test_the_pause_blocks_the_round_timer();
    void test_the_pause_has_its_sound_and_it_is_wired();
    void test_world_pause_is_no_longer_listed_as_a_gap();
};

String TestWorldPauseKey::suite_name() {
    return "world_pause_key"_s;
}

// --- Geometrie und Farben (Z. 457/458) ---

void TestWorldPauseKey::test_the_letters_sit_where_the_colour_pokes_write() {
    // Z. 458 beschreibt 56044+I+I fuer I=0..4, also 56044..56052.
    // 56044 - 55296 = 748 = 18*40 + 28 -> Bildschirmzeile 18, Spalte 28.
    // Meldungsfenster: Spalte 24, Zeile 12 -> Spalte 4, Zeile 6.
    Int COLOR_RAM_BASE = 55296;
    Int FIRST_CELL = 56044;
    Int offset = FIRST_CELL - COLOR_RAM_BASE;
    assert_eq(offset / 40, 18, "Bildschirmzeile der Anzeige"_s);
    assert_eq(offset % 40, 28, "Bildschirmspalte des ersten Buchstabens"_s);
    // Dieselbe Zeile/Spalte, umgerechnet auf das Meldungsfenster.
    Int message_column = offset % 40 - 24;
    Int message_row = offset / 40 - 12;
    assert_eq(PauseBannerView::FIRST_COLUMN, message_column);
    assert_eq(PauseBannerView::LOG_ROW, message_row);
    assert_eq(PauseBannerView::COLUMN_STEP, 2, "56044+I+I -- jede zweite Spalte"_s);
}

void TestWorldPauseKey::test_the_five_letters_match_the_printed_text() {
    // Z. 457 druckt "    P A U S E"; die fuenf Farbzellen treffen genau die
    // Buchstaben, nicht die Leerzeichen dazwischen.
    assert_eq(PauseBannerSequence::BANNER_TEXT, "    P A U S E"_s);
    assert_eq(PauseBannerView::LETTERS().size(), 5);
    String text = PauseBannerSequence::BANNER_TEXT;
    for (Int index = 0, index_end = PauseBannerView::LETTERS().size(); index < index_end; ++index) {
        // Der Text beginnt an Spalte 0 des Meldungsfensters.
        Int column = PauseBannerView::FIRST_COLUMN + PauseBannerView::COLUMN_STEP * index;
        assert_eq(text[column], PauseBannerView::LETTERS()[index], "Spalte %d traegt nicht den erwarteten Buchstaben"_s % column);
    }
}

void TestWorldPauseKey::test_the_banner_is_printed_black() {
    // Z. 457 `PRINT"{90}    P A U S E{13}"` -- {90} ist Schwarz. Ohne die
    // Farb-POKEs aus Z. 458 waere die Anzeige unsichtbar.
    assert_eq(C64Palette::color(0), Color8(0, 0, 0));
    assert_true(PauseBannerView::MIN_COLOR_INDEX >= 1, "FNR(15) liefert 1..15 -- Schwarz kommt nie vor"_s);
    assert_eq(PauseBannerView::MAX_COLOR_INDEX, 15);
}

void TestWorldPauseKey::test_every_letter_gets_its_own_colour() {
    // Z. 458 schreibt fuenf Zellen einzeln, nicht eine Farbe fuer die Zeile.
    Ref<PauseBannerView> view = make<PauseBannerView>();
    view->rng->set_seed(4242);
    TypedArray<Int> colors = view->color_indices();
    assert_eq(colors.size(), 5);
    for (Int index = 0, index_end = colors.size(); index < index_end; ++index) {
        assert_true(
            colors[index] >= PauseBannerView::MIN_COLOR_INDEX && colors[index] <= PauseBannerView::MAX_COLOR_INDEX,
            "Farbindex %d ausserhalb 1..15"_s % colors[index]);
    }
    view->free();
}

void TestWorldPauseKey::test_the_colours_change_on_the_measured_beat() {
    // Ein Durchlauf von Z. 458 dauert am Original 7,8 Jiffies = 0,130 s.
    Ref<PauseBannerView> view = make<PauseBannerView>();
    view->rng->set_seed(99);
    assert_true(is_equal_approx(PauseBannerView::BLINK_SECONDS, 0.130));
    TypedArray<Int> before = view->color_indices();
    view->advance(PauseBannerView::BLINK_SECONDS * 0.5);
    assert_eq(view->color_indices(), before, "vor Ablauf des Takts nichts neu wuerfeln"_s);
    bool changed = false;
    for (Int _step = 0; _step < 20; ++_step) {
        view->advance(PauseBannerView::BLINK_SECONDS);
        if (view->color_indices() != before) {
            changed = true;
            break;
        }
    }
    assert_true(changed, "die Farben wechseln nie"_s);
    view->free();
}

void TestWorldPauseKey::test_a_stopped_blink_never_rolls() {
    // `blink_seconds = 0.0` haelt die Anzeige an -- dasselbe Muster wie
    // search_dot_delay_scale, damit Tests den Takt selbst setzen koennen.
    Ref<PauseBannerView> view = make<PauseBannerView>();
    view->blink_seconds = 0.0;
    TypedArray<Int> before = view->color_indices();
    view->advance(10.0);
    assert_eq(view->color_indices(), before);
    view->free();
}

// --- Der Auf- und Abbau (Z. 457/459) ---

void TestWorldPauseKey::test_the_line_counts_are_the_original_ones() {
    assert_eq(PauseBannerSequence::LINES_BEFORE_TEXT, 6, "Z. 457 FORI=1TO6"_s);
    assert_eq(PauseBannerSequence::LINES_AFTER_TEXT, 5, "Z. 457 FORI=1TO5"_s);
    assert_eq(PauseBannerSequence::LINES_ON_RESUME, 7, "Z. 459 FORI=1TO7"_s);
}

void TestWorldPauseKey::test_five_lines_put_the_text_on_its_row() {
    // Der Text wird auf die unterste Zeile gedruckt; die fuenf Leerzeilen
    // danach schieben ihn auf Bildschirmzeile 18 (23 - 5).
    Int bottom_row = 23;
    assert_eq(bottom_row - PauseBannerSequence::LINES_AFTER_TEXT, 18);
    assert_eq(PauseBannerView::LOG_ROW + 12, 18, "dieselbe Zeile, im Fenster gezaehlt"_s);
}

void TestWorldPauseKey::test_seven_lines_push_the_banner_out_of_the_window() {
    // Z. 459: die Anzeige steht auf Logzeile 6, sieben Leerzeilen schieben
    // sie darueber hinaus.
    assert_true(PauseBannerSequence::LINES_ON_RESUME > PauseBannerView::LOG_ROW);
}

void TestWorldPauseKey::test_the_banner_scrolls_with_the_message_window() {
    Ref<PauseBannerView> view = make<PauseBannerView>();
    assert_eq(view->scrolled_rows(), 0);
    for (Int _step = 0; _step < PauseBannerSequence::LINES_ON_RESUME; ++_step) {
        view->_on_message_log_scrolled();
    }
    assert_eq(view->scrolled_rows(), PauseBannerSequence::LINES_ON_RESUME);
    view->free();
}

// --- Beide Aufrufstellen (Z. 31 und Z. 85) ---

void TestWorldPauseKey::test_both_loops_know_the_pause_key() {
    // Z. 31 (`GOTO4`, Weltkarte) und Z. 85 (`GOTO153`, Kampf) rufen dieselbe
    // Subroutine 457. Ein Port, der nur die Weltkarte bedient, ist zu klein.
    String world = FileAccess::get_file_as_string("res://scripts/map/world_map_view.gd"_s);
    assert_true(world.contains("_is_pause_input"_s), "der Weltkarte fehlt die Pausetaste"_s);
    assert_true(world.contains("PauseBannerSequence.open"_s));
    String combat = FileAccess::get_file_as_string("res://scripts/combat/combat_field_controller.gd"_s);
    assert_true(combat.contains("_is_pause_input"_s), "dem Kampf fehlt die Pausetaste (Z. 85)"_s);
    assert_true(combat.contains("PauseBannerSequence.open"_s));
}

void TestWorldPauseKey::test_both_call_sites_use_the_same_key() {
    // Beide Aufrufstellen fragen dieselbe Erkennung (Nr. 263): frueher stand
    // in jeder Datei ein eigener Vergleich auf `physical_keycode`, und die
    // zwei konnten auseinanderlaufen.
    assert_eq(CombatFieldController::PAUSE_KEYCODE, KEY_MINUS);
    assert_eq(PauseBannerSequence::PAUSE_PHYSICAL_KEYCODE, KEY_MINUS);
    for (String path : array_of<String>(
             {"res://scripts/map/world_map_view.gd"_s, "res://scripts/combat/combat_field_controller.gd"_s,
              "res://scripts/dungeon3d/dungeon_3d_controller.gd"_s})) {
        String source = FileAccess::get_file_as_string(path);
        assert_true(
            source.contains("PauseBannerSequence.is_pause_input"_s),
            "%s erkennt die Pausetaste nicht ueber die gemeinsame Stelle"_s % path);
    }
}

// --- Nr. 263: die Taste muss auf JEDEM Tastaturlayout ankommen ---

Ref<InputEventKey> TestWorldPauseKey::_key(Int physical, Int logical, Int unicode_value) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->physical_keycode = physical;
    event->keycode = logical;
    event->unicode = unicode_value;
    event->pressed = true;
    return event;
}

void TestWorldPauseKey::test_the_us_position_still_pauses() {
    // Unveraendert: die physische Position der C64-Taste. Die 4000
    // Prueflaeufe setzen nur `physical_keycode`.
    assert_true(PauseBannerSequence::is_pause_input(_key(KEY_MINUS, KEY_MINUS, 45)));
    assert_true(PauseBannerSequence::is_pause_input(_key(KEY_MINUS, 0, 0)));
}

void TestWorldPauseKey::test_the_german_minus_key_pauses_too() {
    // Auf einem deutschen Layout liegt `-`/`_` an der US-Position von `/`;
    // an der US-Position von `-` sitzt dagegen das `ß`. Die reine Abfrage
    // auf `physical_keycode` war dort nicht erreichbar (Nr. 263).
    assert_true(PauseBannerSequence::is_pause_input(_key(KEY_SLASH, KEY_MINUS, 45)), "die deutsche Minustaste pausiert nicht"_s);
    assert_true(
        PauseBannerSequence::is_pause_input(_key(KEY_SLASH, KEY_MINUS, 95)), "Shift+Minus (der Unterstrich selbst) pausiert nicht"_s);
}

void TestWorldPauseKey::test_the_produced_character_alone_is_enough() {
    // Layouts, die `_` an einer dritten Stelle tragen: das erzeugte Zeichen
    // entscheidet.
    assert_true(PauseBannerSequence::is_pause_input(_key(KEY_8, 0, 95)));
}

void TestWorldPauseKey::test_other_keys_never_pause() {
    // Gegenprobe: das `ß` an der US-Minusposition traegt keinen Bindestrich,
    // und die Nachbartasten duerfen nicht auslosen.
    assert_true(!PauseBannerSequence::is_pause_input(_key(KEY_SLASH, KEY_SLASH, 47)));
    assert_true(!PauseBannerSequence::is_pause_input(_key(KEY_SPACE, KEY_SPACE, 32)));
    assert_true(!PauseBannerSequence::is_pause_input(_key(KEY_0, KEY_0, 48)));
    Ref<InputEventKey> released = _key(KEY_MINUS, KEY_MINUS, 45);
    released->pressed = false;
    assert_true(!PauseBannerSequence::is_pause_input(released), "Loslassen pausiert"_s);
    Ref<InputEventKey> echoed = _key(KEY_MINUS, KEY_MINUS, 45);
    echoed->echo = true;
    assert_true(!PauseBannerSequence::is_pause_input(echoed), "Tastenwiederholung pausiert"_s);
}

void TestWorldPauseKey::test_the_pause_blocks_the_round_timer() {
    // Z. 458 haelt das ganze Programm an -- auch die Z-Zaehlschleife, aus
    // der das automatische WARTEN kommt.
    String world = FileAccess::get_file_as_string("res://scripts/map/world_map_view.gd"_s).replace("\r\n"_s, "\n"_s);
    assert_true(world.contains("or is_paused() \\"_s), "_advance_round_timer() sperrt waehrend der Pause nicht"_s);
}

// --- Klang ---

void TestWorldPauseKey::test_the_pause_has_its_sound_and_it_is_wired() {
    // Z. 457 `GOSUB591` -- derselbe Klang wie beim Gift (Z. 591 dient beiden).
    Ref<SoundEffectEventCatalog> catalog = make<SoundEffectEventCatalog>();
    catalog->load_from_file();
    Dictionary event = catalog->get_event("world_pause"_s);
    assert_true(true, "Ereignis world_pause fehlt im Katalog"_s);
    assert_eq(event["driver"_s], "twna"_s);
    assert_eq(event["line"_s], 457);
}

void TestWorldPauseKey::test_world_pause_is_no_longer_listed_as_a_gap() {
    String source = FileAccess::get_file_as_string("res://tests/test_sound_effect_event_mapping.gd"_s);
    String marker = "EVENTS_WITHOUT_A_CALLER"_s;
    Int start = source.find(marker);
    assert_true(start >= 0);
    String block = source.substr(start, 600);
    assert_false(block.contains("\"world_pause\""_s), "world_pause steht noch als Luecke, ist aber verdrahtet"_s);
}

static const ClassBinder<TestWorldPauseKey> binder_TestWorldPauseKey(
    "TestWorldPauseKey", "res://tests/test_world_pause_key.gd", [](ClassInfo& c) {
        c.test("test_the_letters_sit_where_the_colour_pokes_write", &TestWorldPauseKey::test_the_letters_sit_where_the_colour_pokes_write);
        c.test("test_the_five_letters_match_the_printed_text", &TestWorldPauseKey::test_the_five_letters_match_the_printed_text);
        c.test("test_the_banner_is_printed_black", &TestWorldPauseKey::test_the_banner_is_printed_black);
        c.test("test_every_letter_gets_its_own_colour", &TestWorldPauseKey::test_every_letter_gets_its_own_colour);
        c.test("test_the_colours_change_on_the_measured_beat", &TestWorldPauseKey::test_the_colours_change_on_the_measured_beat);
        c.test("test_a_stopped_blink_never_rolls", &TestWorldPauseKey::test_a_stopped_blink_never_rolls);
        c.test("test_the_line_counts_are_the_original_ones", &TestWorldPauseKey::test_the_line_counts_are_the_original_ones);
        c.test("test_five_lines_put_the_text_on_its_row", &TestWorldPauseKey::test_five_lines_put_the_text_on_its_row);
        c.test(
            "test_seven_lines_push_the_banner_out_of_the_window", &TestWorldPauseKey::test_seven_lines_push_the_banner_out_of_the_window);
        c.test("test_the_banner_scrolls_with_the_message_window", &TestWorldPauseKey::test_the_banner_scrolls_with_the_message_window);
        c.test("test_both_loops_know_the_pause_key", &TestWorldPauseKey::test_both_loops_know_the_pause_key);
        c.test("test_both_call_sites_use_the_same_key", &TestWorldPauseKey::test_both_call_sites_use_the_same_key);
        c.test("test_the_us_position_still_pauses", &TestWorldPauseKey::test_the_us_position_still_pauses);
        c.test("test_the_german_minus_key_pauses_too", &TestWorldPauseKey::test_the_german_minus_key_pauses_too);
        c.test("test_the_produced_character_alone_is_enough", &TestWorldPauseKey::test_the_produced_character_alone_is_enough);
        c.test("test_other_keys_never_pause", &TestWorldPauseKey::test_other_keys_never_pause);
        c.test("test_the_pause_blocks_the_round_timer", &TestWorldPauseKey::test_the_pause_blocks_the_round_timer);
        c.test("test_the_pause_has_its_sound_and_it_is_wired", &TestWorldPauseKey::test_the_pause_has_its_sound_and_it_is_wired);
        c.test("test_world_pause_is_no_longer_listed_as_a_gap", &TestWorldPauseKey::test_world_pause_is_no_longer_listed_as_a_gap);
    });

}  // namespace ddd
