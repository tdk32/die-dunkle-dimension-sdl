// Uebersetzt aus tests/test_intro_box_reveal.gd
#include "tests/suite.h"

#include "game/boot/original_intro_catalog.h"
#include "game/boot/original_intro_controller.h"
#include "game/boot/original_intro_phase.h"
#include "game/core/original_timing.h"

namespace ddd {

// Der Kastentext des GDG-Bildschirms baut sich von der MITTE nach außen auf
// (Abweichung Nr. 231).
//
// Routine `$3B89` in `ddd.dcod.prg`, disassembliert 2026-08-29:
//
//     $3B89  DEC $4FF6 / BNE / LDA #$01 / STA $4FF6   ; Index bleibt 1
//     $3B93  LDX $4FF6 / LDA $505F,X / STA $4FF5      ; Einspeisewert
//     $3B9C  ($22) = $D96C, $D994, $D9BC              ; Farb-RAM Zeilen 9-11
//     $3BB2  Zellen  0..15 nach LINKS,  Zelle 15 = neuer Wert
//     $3BC5  Zellen 16..31 nach RECHTS, Zelle 16 = neuer Wert
//
// Also **32 Zellen je Zeile**, zwei gegenläufige Hälften, und der neue Wert
// landet in der **Mitte**. Der eingespeiste Wert ist konstant hellblau
// (Index 14): `$4FF6` wird von der Routine immer wieder auf 1 gesetzt, und
// `$5060` setzt `ddd.dbas.prg` Zeile 16 mit `POKE20576,14`.
//
// Vorher ist das Farb-RAM dort **schwarz** (live belegt) — der Kastentext
// steht die ganze Zeit im Bildschirm-RAM und wird nur eingefärbt. Deshalb
// ist der Nachbau eine Blende und kein Bildwechsel.
//
// Takt: Zähler `$4FFB`, Reload 5, ein Schleifendurchlauf 0,020850 s
// (gemessen) → 0,10425 s je Schritt, 16 Schritte → **1,668 s**.
class TestIntroBoxReveal : public McpTestSuite {
    DDD_CLASS(TestIntroBoxReveal, McpTestSuite)
public:
    TypedArray<Ref<Node>> _created_scenes;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    void teardown() override;
    Ref<OriginalIntroController> _load_intro();
    Ref<OriginalIntroPhase> _gdg_phase();
    void test_the_region_is_three_character_rows_and_thirtytwo_cells();
    void test_sixteen_steps_because_the_colour_enters_in_the_middle();
    void test_the_step_lasts_five_loop_passes();
    void test_the_first_step_covers_the_whole_region();
    void test_it_opens_symmetrically_from_the_middle();
    void test_the_last_step_uncovers_everything();
    void test_a_phase_without_a_reveal_covers_nothing();
    void test_a_phase_change_clears_a_running_reveal();
    void test_the_delayed_graphic_starts_the_reveal();
};

String TestIntroBoxReveal::suite_name() {
    return "intro_box_reveal"_s;
}

Ref<SceneTree> TestIntroBoxReveal::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

void TestIntroBoxReveal::teardown() {
    for (Ref<Node> scene : _created_scenes) {
        if (scene != nullptr) {
            scene->queue_free();
        }
    }
    _created_scenes.clear();
}

Ref<OriginalIntroController> TestIntroBoxReveal::_load_intro() {
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/boot/original_intro.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "original_intro.tscn konnte nicht geladen werden"_s);
    Ref<OriginalIntroController> scene = cast<OriginalIntroController>(packed->instantiate());
    assert_true(scene != nullptr, "original_intro.tscn hat kein OriginalIntroController-Skript"_s);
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
    _created_scenes.append(scene);
    return scene;
}

Ref<OriginalIntroPhase> TestIntroBoxReveal::_gdg_phase() {
    for (Ref<OriginalIntroPhase> phase : OriginalIntroCatalog::build_phases()) {
        if (phase->phase_id == OriginalIntroCatalog::PHASE_GDG_LOGO_PRESENTS) {
            return phase;
        }
    }
    assert_true(false, "Phase GDG_LOGO_PRESENTS fehlt im Katalog"_s);
    return nullptr;
}

// --- Die Katalogwerte kommen aus dem Disassemblat --------------------------

void TestIntroBoxReveal::test_the_region_is_three_character_rows_and_thirtytwo_cells() {
    Ref<OriginalIntroPhase> phase = _gdg_phase();
    // $D96C - $D800 = 364 = 9*40 + 4 -> Zeichenzeile 9, Spalte 4.
    assert_eq(phase->box_reveal_region.position, Vector2i(32, 72), "Spalte 4, Zeichenzeile 9"_s);
    // 32 Zellen a 8 px breit, drei Zeichenzeilen a 8 px hoch.
    assert_eq(phase->box_reveal_region.size, Vector2i(256, 24), "32 Zellen, drei Zeilen"_s);
}

// 32 Zellen, Einspeisung in der Mitte -> 16 Schritte je Seite.
void TestIntroBoxReveal::test_sixteen_steps_because_the_colour_enters_in_the_middle() {
    assert_eq(_gdg_phase()->box_reveal_steps, 16);
}

// Zaehler $4FFB, Reload 5, ein Schleifendurchlauf 0,020850 s.
void TestIntroBoxReveal::test_the_step_lasts_five_loop_passes() {
    Ref<OriginalIntroPhase> phase = _gdg_phase();
    assert_true(
        absf(phase->box_reveal_step_sec - 5.0 * OriginalTiming::INTRO_LOOP_SECONDS) <= 0.0001,
        "phase.box_reveal_step_sec ~ 5.0 * OriginalTiming.INTRO_LOOP_SECONDS"_s);
    // Die ganze Enthuellung: 16 * 0,10425 = 1,668 s.
    assert_true(
        absf(phase->box_reveal_step_sec * double(phase->box_reveal_steps) - 1.668) <= 0.005,
        "phase.box_reveal_step_sec * float(phase.box_reveal_steps) ~ 1.668"_s);
}

// --- Die Blende ------------------------------------------------------------

void TestIntroBoxReveal::test_the_first_step_covers_the_whole_region() {
    Ref<OriginalIntroController> scene = _load_intro();
    Ref<OriginalIntroPhase> phase = _gdg_phase();
    scene->start_box_reveal(phase);
    TypedArray<Ref<ColorRect>> covers = scene->get_box_reveal_covers();
    assert_eq(covers.size(), 2, "zwei Abdeckungen, eine je Seite"_s);
    Ref<ColorRect> left = covers[0];
    Ref<ColorRect> right = covers[1];
    assert_true(left->visible && right->visible, "am Anfang ist der Kasten ganz verdeckt"_s);
    assert_true(absf(left->position.x - 32.0) <= 0.01, "left.position.x ~ 32.0"_s);
    assert_true(absf(left->get_size().x + right->get_size().x - 256.0) <= 0.01, "zusammen der ganze Bereich"_s);
    assert_true(absf(right->position.x + right->get_size().x - 288.0) <= 0.01, "bis zur rechten Kante"_s);
    // Schwarz ist die Originalfarbe des unsichtbaren Zustands, nicht Willkuer.
    assert_eq(left->color, Color::BLACK);
}

// Die Mitte wird zuerst frei, und zwar symmetrisch.
void TestIntroBoxReveal::test_it_opens_symmetrically_from_the_middle() {
    Ref<OriginalIntroController> scene = _load_intro();
    Ref<OriginalIntroPhase> phase = _gdg_phase();
    scene->start_box_reveal(phase);
    for (Int i = 0; i < 4; ++i) {
        scene->_step_box_reveal();
    }
    TypedArray<Ref<ColorRect>> covers = scene->get_box_reveal_covers();
    Ref<ColorRect> left = covers[0];
    Ref<ColorRect> right = covers[1];
    // Nach 4 von 16 Schritten ist ein Viertel je Seite frei.
    assert_true(absf(left->get_size().x - 96.0) <= 0.01, "128 - 4*8 = 96"_s);
    assert_true(absf(right->get_size().x - 96.0) <= 0.01, "gegenlaeufig gleich weit"_s);
    // Die freie Mitte liegt symmetrisch um x = 160.
    assert_true(absf(left->position.x + left->get_size().x - 128.0) <= 0.01, "left.position.x + left.size.x ~ 128.0"_s);
    assert_true(absf(right->position.x - 192.0) <= 0.01, "right.position.x ~ 192.0"_s);
}

// Nach dem letzten Schritt ist nichts mehr verdeckt -- und die Schrittuhr
// steht.
void TestIntroBoxReveal::test_the_last_step_uncovers_everything() {
    Ref<OriginalIntroController> scene = _load_intro();
    Ref<OriginalIntroPhase> phase = _gdg_phase();
    scene->start_box_reveal(phase);
    for (Int i = 0, i_end = phase->box_reveal_steps; i < i_end; ++i) {
        scene->_step_box_reveal();
    }
    TypedArray<Ref<ColorRect>> covers = scene->get_box_reveal_covers();
    assert_false(covers[0]->visible, "linke Abdeckung ist weg"_s);
    assert_false(covers[1]->visible, "rechte Abdeckung ist weg"_s);
    assert_eq(scene->get_box_reveal_step(), -1, "der Reveal ist beendet"_s);
}

// Das bewegliche Prüfmaß: eine Phase ohne Reveal darf nichts verdecken.
// Ohne diesen Test bliebe die Suite auch dann grün, wenn der Reveal
// bedingungslos liefe und jede Phase eine schwarze Fläche bekäme.
void TestIntroBoxReveal::test_a_phase_without_a_reveal_covers_nothing() {
    Ref<OriginalIntroController> scene = _load_intro();
    Ref<OriginalIntroPhase> phase = OriginalIntroPhase::create("TEST_OHNE_REVEAL"_s, array_of<String>({"X"_s}), ""_s);
    scene->start_box_reveal(phase);
    assert_eq(scene->get_box_reveal_step(), -1, "kein Reveal ohne Bereich"_s);
    for (Ref<ColorRect> cover : scene->get_box_reveal_covers()) {
        if (cover != nullptr) {
            assert_false(cover->visible);
        }
    }
}

// Und ein Phasenwechsel raeumt eine laufende Blende ab -- sonst stuende sie
// ueber dem naechsten Bild.
void TestIntroBoxReveal::test_a_phase_change_clears_a_running_reveal() {
    Ref<OriginalIntroController> scene = _load_intro();
    scene->start_box_reveal(_gdg_phase());
    assert_eq(scene->get_box_reveal_step(), 0, "Vorbedingung: der Reveal laeuft"_s);
    scene->_stop_box_reveal();
    assert_eq(scene->get_box_reveal_step(), -1);
    for (Ref<ColorRect> cover : scene->get_box_reveal_covers()) {
        if (cover != nullptr) {
            assert_false(cover->visible);
        }
    }
}

// **Die Verdrahtung**, und das ist der eigentliche Nachweis: die Tests oben
// rufen `start_box_reveal()` selbst auf und zeigen nur, dass die Blende
// stimmt -- nicht, dass sie im Ablauf haengt (ein Katalog ist nicht die
// Abspielkette).
//
// Im Original gehoert der Kastentext zur selben Grafik wie die Ringe und
// wird gleichzeitig eingefaerbt. Der Reveal muss deshalb genau dann
// anlaufen, wenn die verzoegerte Grafik sichtbar wird.
void TestIntroBoxReveal::test_the_delayed_graphic_starts_the_reveal() {
    Ref<OriginalIntroController> scene = _load_intro();
    // GDG_LOGO_PRESENTS ist die erste Phase, `_ready()` hat sie bereits
    // gesetzt -- und dabei einen etwaigen Reveal abgeraeumt.
    assert_eq(scene->get_current_phase()->phase_id, OriginalIntroCatalog::PHASE_GDG_LOGO_PRESENTS, "Vorbedingung: die GDG-Phase laeuft"_s);
    assert_eq(scene->get_box_reveal_step(), -1, "Vorbedingung: noch kein Reveal"_s);
    scene->_on_stage2_timer_timeout();
    assert_eq(scene->get_box_reveal_step(), 1, "der erste Schritt faellt in den ersten Durchlauf (`$3C25`)"_s);
    TypedArray<Ref<ColorRect>> covers = scene->get_box_reveal_covers();
    assert_true(covers[0]->visible && covers[1]->visible, "und deckt noch fast alles ab"_s);
}

static const ClassBinder<TestIntroBoxReveal> binder_TestIntroBoxReveal(
    "TestIntroBoxReveal", "res://tests/test_intro_box_reveal.gd", [](ClassInfo& c) {
        c.test(
            "test_the_region_is_three_character_rows_and_thirtytwo_cells",
            &TestIntroBoxReveal::test_the_region_is_three_character_rows_and_thirtytwo_cells);
        c.test(
            "test_sixteen_steps_because_the_colour_enters_in_the_middle",
            &TestIntroBoxReveal::test_sixteen_steps_because_the_colour_enters_in_the_middle);
        c.test("test_the_step_lasts_five_loop_passes", &TestIntroBoxReveal::test_the_step_lasts_five_loop_passes);
        c.test("test_the_first_step_covers_the_whole_region", &TestIntroBoxReveal::test_the_first_step_covers_the_whole_region);
        c.test("test_it_opens_symmetrically_from_the_middle", &TestIntroBoxReveal::test_it_opens_symmetrically_from_the_middle);
        c.test("test_the_last_step_uncovers_everything", &TestIntroBoxReveal::test_the_last_step_uncovers_everything);
        c.test("test_a_phase_without_a_reveal_covers_nothing", &TestIntroBoxReveal::test_a_phase_without_a_reveal_covers_nothing);
        c.test("test_a_phase_change_clears_a_running_reveal", &TestIntroBoxReveal::test_a_phase_change_clears_a_running_reveal);
        c.test("test_the_delayed_graphic_starts_the_reveal", &TestIntroBoxReveal::test_the_delayed_graphic_starts_the_reveal);
    });

}  // namespace ddd
