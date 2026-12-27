// Uebersetzt aus tests/test_intro_scroller.gd
#include "tests/suite.h"

#include "game/boot/original_intro_catalog.h"
#include "game/boot/original_intro_phase.h"
#include "game/boot/original_intro_scroller.h"

namespace ddd {

// Bewegung und Farben der Intro-Laufschriften (Abweichung Nr. 551), gemessen an
// `ddd.dcod` der Golden Disk (`$3810`, `$38DC`) und der G64 (`$10E7`).
class TestIntroScroller : public McpTestSuite {
    DDD_CLASS(TestIntroScroller, McpTestSuite)
public:
    Ref<OriginalIntroScroller> _scroller;

    String suite_name() override;
    void setup() override;
    void teardown() override;
    Ref<OriginalIntroPhase> _phase(String phase_id);
    void test_the_golden_disk_text_enters_from_the_right_after_eight_loops();
    void test_the_g64_text_enters_from_the_right_edge_in_double_pixels();
    void test_the_colour_table_runs_backwards_across_the_screen();
    void test_the_colour_table_wraps_after_its_41_entries();
};

String TestIntroScroller::suite_name() {
    return "intro_scroller"_s;
}

void TestIntroScroller::setup() {
    _scroller = make<OriginalIntroScroller>();
    _scroller->set_size(Vector2(320.0, 8.0));
    _scroller->set_text("*** TEST"_s);
}

void TestIntroScroller::teardown() {
    _scroller->free();
}

Ref<OriginalIntroPhase> TestIntroScroller::_phase(String phase_id) {
    return OriginalIntroCatalog::find_phase(OriginalIntroCatalog::build_phases(), phase_id);
}

void TestIntroScroller::test_the_golden_disk_text_enters_from_the_right_after_eight_loops() {
    _scroller->lead_in_pixels = _phase(OriginalIntroCatalog::PHASE_GDG_LOGO_PRESENTS)->scroll_lead_in_pixels;
    assert_eq(_scroller->text_start_x(), 328, "das erste Zeichen steht noch rechts neben dem Bild"_s);
    _scroller->advance_pixels(8.0);
    assert_eq(_scroller->text_start_x(), 320, "nach acht Durchlaeufen geladen, noch unsichtbar"_s);
    _scroller->advance_pixels(1.0);
    assert_eq(_scroller->text_start_x(), 319, "der neunte zeigt die erste Pixelspalte"_s);
}

void TestIntroScroller::test_the_g64_text_enters_from_the_right_edge_in_double_pixels() {
    Ref<OriginalIntroPhase> phase = _phase(OriginalIntroCatalog::PHASE_TITLE_PICTURE);
    _scroller->lead_in_pixels = phase->scroll_lead_in_pixels;
    _scroller->glyph_horizontal_scale = phase->scroll_glyph_horizontal_scale;
    _scroller->advance_pixels(3.9);
    assert_eq(_scroller->text_start_x(), 320, "ein Bit sind zwei Pixel"_s);
    _scroller->advance_pixels(0.2);
    assert_eq(_scroller->text_start_x(), 318, "das zweite Bit schiebt das Zeichen ins Bild"_s);
}

// Am Original gelesen: nach 280 Durchlaeufen stand der Verlauf von links nach
// rechts in der FALLENDEN Reihenfolge der Tabelle.
void TestIntroScroller::test_the_colour_table_runs_backwards_across_the_screen() {
    _scroller->advance_pixels(1.0);
    assert_eq(_scroller->color_index_at(39), OriginalIntroScroller::COLOR_TABLE()[16], "erster Wert rechts"_s);
    _scroller->advance_pixels(1.0);
    assert_eq(_scroller->color_index_at(38), OriginalIntroScroller::COLOR_TABLE()[16], "er rueckt nach links"_s);
    assert_eq(_scroller->color_index_at(39), OriginalIntroScroller::COLOR_TABLE()[15], "der Zeiger zaehlt abwaerts"_s);
}

void TestIntroScroller::test_the_colour_table_wraps_after_its_41_entries() {
    _scroller->advance_pixels(18.0);
    assert_eq(_scroller->color_index_at(39), OriginalIntroScroller::COLOR_TABLE()[40], "nach dem Eintrag 0 folgt der letzte"_s);
}

static const ClassBinder<TestIntroScroller> binder_TestIntroScroller(
    "TestIntroScroller", "res://tests/test_intro_scroller.gd", [](ClassInfo& c) {
        c.test(
            "test_the_golden_disk_text_enters_from_the_right_after_eight_loops",
            &TestIntroScroller::test_the_golden_disk_text_enters_from_the_right_after_eight_loops);
        c.test(
            "test_the_g64_text_enters_from_the_right_edge_in_double_pixels",
            &TestIntroScroller::test_the_g64_text_enters_from_the_right_edge_in_double_pixels);
        c.test(
            "test_the_colour_table_runs_backwards_across_the_screen",
            &TestIntroScroller::test_the_colour_table_runs_backwards_across_the_screen);
        c.test("test_the_colour_table_wraps_after_its_41_entries", &TestIntroScroller::test_the_colour_table_wraps_after_its_41_entries);
    });

}  // namespace ddd
