// Uebersetzt aus tests/test_death_message_is_in_the_message_window.gd
#include "tests/suite.h"

#include "game/death/death_scene_controller.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Abweichung Nr. 289 — die Todesmeldung (Phase 1) steht im
// **Meldungsfenster**, nicht im Kartenviewport.
//
// **Am Gerät gemeldet (2026-09-08):** „wieso steht in Godot die Todesmeldung
// mitten im Kartenscreen? das sollte doch im Nachrichtenfenster sein."
//
// **Im Maschinencode entschieden.** `twna` Z. 527/528/530-533 setzen vor
// JEDES `PRINT` ein `SYS5681`, und `SYS5681` ($1631) ist die Scrollroutine
// des Meldungsfensters — live disassembliert:
//
//   $1631  LDA #$1F / STA $22 …   Zeiger $061F  = Zeile 13, Spalte 23
//          LDA #$F7 / STA $24 …   Zeiger $05F7  = Zeile 12, Spalte 23
//   $164D  LDX #$0C               12 Zeilen  (= MESSAGE_LOG_LINE_COUNT)
//   $164F  LDY #$10               Y = 16..1  -> Spalten 24-39
//   $1651  LDA ($57),Y / STA ($59),Y   Bildschirm UND Farb-RAM ($DA1F/$D9F7)
//   $167C  LDA #$13 -> HOME
//   $1683  LDA #$11, 23x          CURSOR DOWN  -> Zeile 23
//   $168D  LDA #$1D, 24x          CURSOR RIGHT -> Spalte 24
//
// Der Cursor steht danach auf **(23|24)** — der untersten Zeile des
// Meldungsfensters. Jedes folgende `PRINT` landet dort. Und der Sternenkasten
// ist **16 Zeichen** breit, weil das die Fensterbreite ist.
//
// Der Kartenviewport bleibt in Phase 1 unberührt; erst **Phase 2** (`twnr`,
// nach der Bestätigungstaste) ersetzt ihn durch den Totenkopf — das war
// schon vorher richtig gebaut und bleibt.
//
// Die frühere Gegenbehauptung („im linken Kartenviewport, deckt sich mit
// VICE", `docs/death_scene_implementation.md`) stammt aus einer Messung an
// der **Golden Disk 89-05**, einer anderen Auflage. **Es gilt die G64.**
class TestDeathMessageIsInTheMessageWindow : public McpTestSuite {
    DDD_CLASS(TestDeathMessageIsInTheMessageWindow, McpTestSuite)
public:
    inline static const String MESSAGE_AREA_PATH = "IngameScreen/ContentRoot/MessageArea"_s;
    inline static const String VIEWPORT_PATH = "IngameScreen/ContentRoot/GameViewportContainer"_s;
    // Die elf Zeilen aus Z. 530-533, in dieser Reihenfolge:
    //   527  ****************
    //   528  *              *
    //   528  * DU BIST TOT! *   (14x {9D}, dann die Kopfzeile darüber)
    //   528  *              *
    //   527  ****************
    //        (SYS5681:SYS5681 -> Leerzeile)
    //        DU HAST <n> / ZÜGE GESPIELT.
    //        (SYS5681:SYS5681 -> Leerzeile)
    //        TODESURSACHE:
    //        <Ursache>
    static constexpr double LINE_HEIGHT = 8.0;

    String suite_name() override;
    Ref<Node> _load_scene();
    void test_the_phase_one_labels_live_in_the_message_area();
    void test_the_skull_stays_in_the_map_viewport();
    void test_the_box_is_exactly_the_window_width();
    void test_the_labels_sit_on_the_message_line_grid();
};

String TestDeathMessageIsInTheMessageWindow::suite_name() {
    return "death_message_is_in_the_message_window"_s;
}

Ref<Node> TestDeathMessageIsInTheMessageWindow::_load_scene() {
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/death/death_scene.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "death_scene.tscn konnte nicht geladen werden"_s);
    if (packed == nullptr) {
        return nullptr;
    }
    Ref<Node> scene = packed->instantiate();
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    return scene;
}

// Die vier Beschriftungen der Phase 1 hängen im Meldungsfenster.
void TestDeathMessageIsInTheMessageWindow::test_the_phase_one_labels_live_in_the_message_area() {
    Ref<Node> scene = _load_scene();
    if (scene == nullptr) {
        return;
    }
    for (String label_name : array_of<String>({"BoxLabel"_s, "TurnsLabel"_s, "CauseHeaderLabel"_s, "CauseLabel"_s})) {
        assert_true(
            scene->get_node_or_null("%s/%s"_s % array({MESSAGE_AREA_PATH, label_name})) != nullptr,
            "%s gehoert ins Meldungsfenster -- SYS5681 setzt den Cursor auf Spalte 24 (Nr. 289)"_s % label_name);
        assert_true(
            scene->get_node_or_null("%s/%s"_s % array({VIEWPORT_PATH, label_name})) == nullptr,
            "%s darf NICHT im Kartenviewport haengen (Nr. 289)"_s % label_name);
    }
    scene->queue_free();
}

// Der Totenkopf der **Phase 2** bleibt dagegen im Kartenviewport — das ist
// `twnr` und ein anderer Bildschirm.
void TestDeathMessageIsInTheMessageWindow::test_the_skull_stays_in_the_map_viewport() {
    Ref<Node> scene = _load_scene();
    if (scene == nullptr) {
        return;
    }
    assert_true(
        scene->get_node_or_null("%s/SkullImage"_s % VIEWPORT_PATH) != nullptr,
        "Phase 2 (twnr) ersetzt den Kartenviewport durch den Totenkopf"_s);
    assert_true(
        scene->get_node_or_null("%s/SkullMessageLabel"_s % MESSAGE_AREA_PATH) != nullptr,
        "und `DU BIST TOT!` steht dabei unverrahmt im Meldungsbereich"_s);
    scene->queue_free();
}

// Die Fensterbreite ist der zweite, unabhängige Beleg: der Kasten ist genau
// 16 Zeichen breit, weil `SYS5681` 16 Spalten scrollt.
void TestDeathMessageIsInTheMessageWindow::test_the_box_is_exactly_the_window_width() {
    PackedStringArray lines = DeathSceneController::build_box_text().split("\n"_s);
    assert_eq(lines.size(), 5, "Z. 530: 527/528/528+Kopfzeile/528/527"_s);
    for (String line : lines) {
        assert_eq(
            line.length(), IngameScreen::MESSAGE_LOG_LINE_WIDTH, "\"%s\" muss genau die Fensterbreite haben ($164F LDY #$10)"_s % line);
    }
    assert_eq(lines[2], "* DU BIST TOT! *"_s, "Z. 530: 14x {9D} vor der Kopfzeile"_s);
}

// Und die Zeilen liegen auf dem Raster des Meldungsfensters, ohne den
// Einzug, den sie im Kartenviewport hatten.
void TestDeathMessageIsInTheMessageWindow::test_the_labels_sit_on_the_message_line_grid() {
    Ref<Node> scene = _load_scene();
    if (scene == nullptr) {
        return;
    }
    Dictionary expected = dict(
        {{"BoxLabel"_s, array({8.0, 48.0})},
         {"TurnsLabel"_s, array({56.0, 72.0})},
         {"CauseHeaderLabel"_s, array({80.0, 88.0})},
         {"CauseLabel"_s, array({88.0, 104.0})}});
    // Nr. 424: der Block haengt an der untersten Fensterzeile. Eine
    // einzeilige Ursache schiebt ihn gegenueber der Szene um eine Zeile.
    Int cause_lines = cast<DddBitmapLabel>(scene->get("_cause_label"_s))->text.count("\n"_s) + 1;
    double shift = (2 - cause_lines) * 8.0;
    for (Variant label_name : expected.keys()) {
        Ref<Control> node = cast<Control>(scene->get_node_or_null("%s/%s"_s % array({MESSAGE_AREA_PATH, label_name})));
        assert_true(node != nullptr, "%s fehlt"_s % label_name);
        if (node == nullptr) {
            continue;
        }
        Array bounds = expected[label_name].to<Array>();
        assert_eq(node->get_offset_left(), 0.0, "%s: im Meldungsfenster gibt es keinen Einzug -- Spalte 24 IST Spalte 0"_s % label_name);
        assert_eq(node->get_offset_right(), 128.0, "%s: 16 Zeichen zu 8 Pixeln"_s % label_name);
        assert_eq(
            node->get_offset_top(), to_float(bounds[0]) + shift,
            "%s: Zeilenraster (%s bis %s, %d Zeilen)"_s
                % array({label_name, node->get_offset_top(), node->get_offset_bottom(), cause_lines}));
        assert_eq(
            node->get_offset_bottom(), to_float(bounds[1]) + shift,
            "%s: Zeilenraster (%s bis %s, %d Zeilen)"_s
                % array({label_name, node->get_offset_top(), node->get_offset_bottom(), cause_lines}));
    }
    scene->queue_free();
}

static const ClassBinder<TestDeathMessageIsInTheMessageWindow> binder_TestDeathMessageIsInTheMessageWindow(
    "TestDeathMessageIsInTheMessageWindow", "res://tests/test_death_message_is_in_the_message_window.gd", [](ClassInfo& c) {
        c.test(
            "test_the_phase_one_labels_live_in_the_message_area",
            &TestDeathMessageIsInTheMessageWindow::test_the_phase_one_labels_live_in_the_message_area);
        c.test("test_the_skull_stays_in_the_map_viewport", &TestDeathMessageIsInTheMessageWindow::test_the_skull_stays_in_the_map_viewport);
        c.test("test_the_box_is_exactly_the_window_width", &TestDeathMessageIsInTheMessageWindow::test_the_box_is_exactly_the_window_width);
        c.test(
            "test_the_labels_sit_on_the_message_line_grid",
            &TestDeathMessageIsInTheMessageWindow::test_the_labels_sit_on_the_message_line_grid);
    });

}  // namespace ddd
