// Uebersetzt aus tests/test_attribute_values_view.gd
#include "tests/suite.h"

#include "game/character/attribute_values_view.h"
#include "game/ui/ddd_bitmap_label.h"

namespace ddd {

// Prueft die pixelgenaue Eigenschaftswerte-Anzeige inkl. der animierten
// Zufallsbonus-Enthuellung (siehe docs/character_creation_analysis.md
// Abschnitt 2.4-2.7 und
// docs/assets/character_creation/attribute_screen_state.json).
class TestAttributeValuesView : public McpTestSuite {
    DDD_CLASS(TestAttributeValuesView, McpTestSuite)
public:
    // --- Das fuehrende Leerzeichen der BASIC-Zahl ---
    //
    // `PRINT"STÄRKE:"A(0)` gibt in Commodore BASIC **nicht** "STÄRKE:5" aus:
    // jede positive Zahl bekommt den Vorzeichenplatz als fuehrendes Leerzeichen
    // (und ein weiteres dahinter). Der Bildschirmspeicher der laufenden
    // Originalpartie belegt es Zeichen fuer Zeichen -- Zeile 10 lautet dort:
    //
    //     "        STÄRKE: 5  GESCHICKL.: 5        "
    //
    // Der Port schrieb bis zum 2026-08-22 "STÄRKE:5"; alle sechs Werte standen
    // damit eine Spalte zu weit links (Abweichung Nr. 166).
    //
    // Geprueft wird gegen den Abzug selbst, nicht gegen ein neues Literal:
    // `docs/assets/character_creation/attribute_screen_ram.json` ist die
    // Antwort von `vice_memory_read` auf $0400, 1000 Byte, aufgenommen am
    // Attributschirm einer weiblichen Figur (5/5/5/6).

    // Zeile und erwarteter Text je Beschriftung -- die Werte stammen aus dem
    // Abzug, die Spalte aus der Szene.
    inline static const String SCREEN_RAM_PATH = "res://docs/assets/character_creation/attribute_screen_ram.json"_s;
    inline static const String SCENE_PATH = "res://scenes/character/character_creation.tscn"_s;
    // Knotenname -> Bildschirmzeile im Abzug.
    static const Dictionary& LABEL_ROWS();
    // --- Und das Leerzeichen DAHINTER (Abweichung Nr. 185) ---
    //
    // Nr. 166 hat den Vorzeichenplatz VOR der Zahl nachgezogen. Das Original
    // druckt aber auch eines DAHINTER -- und das sieht man erst, wenn ein Wert
    // zweistellig wird: `" 10 "` ist vier Zeichen breit, `" 5 "` nur drei, also
    // wandert die rechte Beschriftung derselben Zeile eine Spalte weiter.
    //
    // Der bisherige Abzug (5/5/5/6) konnte das nicht zeigen, weil dort kein
    // einziger Wert zweistellig ist. `attribute_screen_ram_two_digit.json` ist
    // derselbe Bildschirm einer maennlichen Figur mit STÄRKE 10 (Zufallsbonus
    // "mittel"), aufgenommen am 2026-08-25 mit `vice_memory_read($0400, 1000)`.
    inline static const String SCREEN_RAM_TWO_DIGIT_PATH = "res://docs/assets/character_creation/attribute_screen_ram_two_digit.json"_s;
    // Der Abzug zeigt 10/7/6/6, Attacke 9, Parade 6 (Referenzauflage).
    static const TypedArray<Int>& TWO_DIGIT_VALUES();

    String suite_name() override;
    Ref<AttributeValuesView> _make_view();
    void test_default_values_are_five();
    void test_set_values_updates_immediately();
    void test_animate_bonus_points_starts_at_base_values();
    void test_advance_bonus_reveal_applies_one_point_per_call();
    void test_animate_bonus_points_ends_at_correct_final_values();
    void test_process_reveals_points_after_measured_duration();
    void test_set_combat_values_updates_labels();
    void test_every_label_matches_the_original_screen_memory();
    void test_the_space_is_what_makes_the_columns_line_up();
    void test_the_combat_values_carry_the_space_too();
    Array _original_screen_rows();
    String _screen_char(Int code);
    Ref<AttributeValuesView> _scene_attribute_view();
    void test_two_digit_value_pushes_the_right_label_one_column();
    void test_the_shift_is_exactly_one_column_and_only_for_two_digits();
    void test_digit_count_follows_the_printed_number();
    Array _rows_from(String path);
};

String TestAttributeValuesView::suite_name() {
    return "attribute_values_view"_s;
}

Ref<AttributeValuesView> TestAttributeValuesView::_make_view() {
    Ref<AttributeValuesView> view = make<AttributeValuesView>();
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(view);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!view->is_node_ready()) {
        view->propagate_notification(Node::NOTIFICATION_READY);
    }
    return view;
}

void TestAttributeValuesView::test_default_values_are_five() {
    Ref<AttributeValuesView> view = _make_view();
    assert_eq(view->get_values(), array({5, 5, 5, 5}));
    view->queue_free();
}

void TestAttributeValuesView::test_set_values_updates_immediately() {
    Ref<AttributeValuesView> view = _make_view();
    view->set_values(6, 5, 5, 6);
    assert_eq(view->get_values(), array({6, 5, 5, 6}));
    view->queue_free();
}

void TestAttributeValuesView::test_animate_bonus_points_starts_at_base_values() {
    Ref<AttributeValuesView> view = _make_view();
    view->set_values(8, 7, 9, 5);
    view->animate_bonus_points(array_of<Int>({6, 5, 7, 5}), array_of<Int>({0, 2, 0}));
    // Original Zeile 1372-1374: Inkrement zuerst, dann Verzoegerung, dann
    // Anzeige-Update -- die Anzeige faellt sofort auf die Basiswerte zurueck
    // und zaehlt danach einzeln wieder hoch.
    assert_eq(view->get_values(), array({6, 5, 7, 5}));
    assert_true(view->has_pending_bonus_reveal());
    view->queue_free();
}

void TestAttributeValuesView::test_advance_bonus_reveal_applies_one_point_per_call() {
    Ref<AttributeValuesView> view = _make_view();
    view->animate_bonus_points(array_of<Int>({5, 5, 5, 5}), array_of<Int>({1, 1}));
    assert_true(view->advance_bonus_reveal());
    assert_eq(view->get_values(), array({5, 6, 5, 5}));
    assert_true(view->advance_bonus_reveal());
    assert_eq(view->get_values(), array({5, 7, 5, 5}));
    assert_false(view->advance_bonus_reveal());
    assert_false(view->has_pending_bonus_reveal());
    view->queue_free();
}

void TestAttributeValuesView::test_animate_bonus_points_ends_at_correct_final_values() {
    Ref<AttributeValuesView> view = _make_view();
    view->animate_bonus_points(array_of<Int>({6, 5, 7, 5}), array_of<Int>({0, 2, 0}));
    while (view->advance_bonus_reveal()) {
    }
    assert_eq(view->get_values(), array({8, 5, 8, 5}));
    view->queue_free();
}

void TestAttributeValuesView::test_process_reveals_points_after_measured_duration() {
    Ref<AttributeValuesView> view = _make_view();
    view->animate_bonus_points(array_of<Int>({5, 5, 5, 5}), array_of<Int>({0, 3}));
    view->_process(0.5);
    assert_eq(view->get_values(), array({6, 5, 5, 5}));
    view->_process(0.5);
    assert_eq(view->get_values(), array({6, 5, 5, 6}));
    view->queue_free();
}

void TestAttributeValuesView::test_set_combat_values_updates_labels() {
    Ref<AttributeValuesView> view = _make_view();
    view->set_combat_values(9, 6);
    Ref<Node> attack_label = view->has_node("AttackLabel"_s) ? view->get_node("AttackLabel"_s) : Ref<Node>(nullptr);
    // AttackLabel/DefenseLabel existieren nur in der echten Szene (nicht bei
    // einer freistehenden AttributeValuesView.new()) -- hier wird nur
    // geprueft, dass der Aufruf ohne Fehler durchlaeuft.
    assert_true(attack_label == nullptr);
    view->queue_free();
}

const Dictionary& TestAttributeValuesView::LABEL_ROWS() {
    static const Dictionary value =
        dict({{"StrengthLabel"_s, 10}, {"DexterityLabel"_s, 10}, {"IntelligenceLabel"_s, 12}, {"CharismaLabel"_s, 12}});
    return value;
}

void TestAttributeValuesView::test_every_label_matches_the_original_screen_memory() {
    Array rows = _original_screen_rows();
    if (rows.is_empty()) {
        return;
    }
    Ref<AttributeValuesView> view = _scene_attribute_view();
    if (view == nullptr) {
        return;
    }
    // Der Abzug zeigt eine weibliche Figur: 5/5/5/6.
    view->set_values(5, 5, 5, 6);
    for (String node_name : each<String>(LABEL_ROWS().keys())) {
        Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(view->get_node_or_null(node_name));
        assert_true(label != nullptr, "Beschriftung fehlt: %s"_s % node_name);
        if (label == nullptr) {
            continue;
        }
        Int column = Int(label->position.x) / 8;
        String row = rows[LABEL_ROWS()[node_name].to<Int>()].to<String>();
        String expected = row.substr(column, label->text.length());
        assert_eq(label->text, expected, "%s steht in Spalte %d; das Original zeigt dort \"%s\""_s % array({node_name, column, expected}));
    }
    view->get_parent()->queue_free();
}

// Und der Gegenfall: ohne das Leerzeichen passt nichts mehr. Ein Test, der
// nur `contains("STÄRKE")` prueft, waere auch mit dem alten Text gruen.
void TestAttributeValuesView::test_the_space_is_what_makes_the_columns_line_up() {
    Array rows = _original_screen_rows();
    if (rows.is_empty()) {
        return;
    }
    String row = rows[10].to<String>();
    assert_eq(row.substr(8, 9), "STÄRKE: 5"_s, "so steht es im Bildschirmspeicher"_s);
    assert_false(row.contains("STÄRKE:5"_s), "ohne Leerzeichen kommt es dort nicht vor"_s);
}

// Auch die Kampfwerte (Z. 1392) tragen es.
void TestAttributeValuesView::test_the_combat_values_carry_the_space_too() {
    Ref<AttributeValuesView> view = _scene_attribute_view();
    if (view == nullptr) {
        return;
    }
    view->set_combat_values(9, 6);
    Ref<DddBitmapLabel> attack = cast<DddBitmapLabel>(view->get_node_or_null("AttackLabel"_s));
    Ref<DddBitmapLabel> defense = cast<DddBitmapLabel>(view->get_node_or_null("DefenseLabel"_s));
    assert_true(attack != nullptr && defense != nullptr);
    if (attack == nullptr || defense == nullptr) {
        return;
    }
    assert_eq(attack->text, "ATTACKE: 9"_s);
    assert_eq(defense->text, "PARADE: 6"_s);
    view->get_parent()->queue_free();
}

// --- Aufbau ---

// Die 25 Bildschirmzeilen des Abzugs als Text. Screencodes: 1-26 sind A-Z,
// 32 das Leerzeichen, 48-57 die Ziffern; alles Uebrige (Umlaute, Grafik)
// wird zu "?" -- fuer den Spaltenvergleich reicht das, und die geprueften
// Stellen enthalten nichts davon ausser dem Ä in STÄRKE, das hier deshalb
// eigens zurueckuebersetzt wird.
Array TestAttributeValuesView::_original_screen_rows() {
    return _rows_from(SCREEN_RAM_PATH);
}

String TestAttributeValuesView::_screen_char(Int code) {
    if (code >= 1 && code <= 26) {
        return chr(64 + code);
    }
    if (code >= 48 && code <= 57) {
        return chr(code);
    }
    if (code == 32) {
        return " "_s;
    }
    if (code == 58) {
        return ":"_s;
    }
    if (code == 46) {
        return "."_s;
    }
    // Der Ortszeichensatz legt Ä auf denselben Platz wie der Standardsatz.
    if (code == 27) {
        return "Ä"_s;
    }
    return "?"_s;
}

// Die Ansicht MIT ihren Beschriftungen -- `AttributeValuesView.new()` haette
// keine, die Knoten stehen in der Szene.
Ref<AttributeValuesView> TestAttributeValuesView::_scene_attribute_view() {
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(SCENE_PATH, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "character_creation.tscn konnte nicht geladen werden"_s);
    if (packed == nullptr) {
        return nullptr;
    }
    Ref<Node> scene = packed->instantiate();
    set_prop(scene, "change_scene_on_finish"_s, false);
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
    Ref<AttributeValuesView> view = cast<AttributeValuesView>(scene->get_node_or_null("AttributeValuesView"_s));
    assert_true(view != nullptr, "AttributeValuesView fehlt in der Szene"_s);
    if (view == nullptr) {
        scene->queue_free();
    }
    return view;
}

const TypedArray<Int>& TestAttributeValuesView::TWO_DIGIT_VALUES() {
    static const TypedArray<Int> value = array_of<Int>({10, 7, 6, 6});
    return value;
}

void TestAttributeValuesView::test_two_digit_value_pushes_the_right_label_one_column() {
    Array rows = _rows_from(SCREEN_RAM_TWO_DIGIT_PATH);
    if (rows.is_empty()) {
        return;
    }
    Ref<AttributeValuesView> view = _scene_attribute_view();
    if (view == nullptr) {
        return;
    }
    view->set_values(TWO_DIGIT_VALUES()[0], TWO_DIGIT_VALUES()[1], TWO_DIGIT_VALUES()[2], TWO_DIGIT_VALUES()[3]);
    for (String node_name : each<String>(LABEL_ROWS().keys())) {
        Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(view->get_node_or_null(node_name));
        assert_true(label != nullptr, "Beschriftung fehlt: %s"_s % node_name);
        if (label == nullptr) {
            continue;
        }
        Int column = Int(label->position.x) / 8;
        String row = rows[LABEL_ROWS()[node_name].to<Int>()].to<String>();
        String expected = row.substr(column, label->text.length());
        assert_eq(label->text, expected, "%s steht in Spalte %d; das Original zeigt dort \"%s\""_s % array({node_name, column, expected}));
    }
    view->get_parent()->queue_free();
}

// Das bewegliche Pruefmass daneben: der Abstand ist genau EINE Spalte, und
// er entsteht nur durch die zweite Stelle. Ein Test, der bloss die Spalte 20
// festschreibt, waere auch dann gruen, wenn jemand die Beschriftung fest auf
// 20 naegelte und damit den einstelligen Fall zerschoesse.
void TestAttributeValuesView::test_the_shift_is_exactly_one_column_and_only_for_two_digits() {
    Ref<AttributeValuesView> view = _scene_attribute_view();
    if (view == nullptr) {
        return;
    }
    Ref<DddBitmapLabel> dexterity = cast<DddBitmapLabel>(view->get_node_or_null("DexterityLabel"_s));
    Ref<DddBitmapLabel> charisma = cast<DddBitmapLabel>(view->get_node_or_null("CharismaLabel"_s));
    assert_true(dexterity != nullptr && charisma != nullptr);
    if (dexterity == nullptr || charisma == nullptr) {
        return;
    }
    view->set_values(9, 5, 9, 5);
    Int dexterity_single = Int(dexterity->position.x) / 8;
    Int charisma_single = Int(charisma->position.x) / 8;
    view->set_values(10, 5, 10, 5);
    Int dexterity_double = Int(dexterity->position.x) / 8;
    Int charisma_double = Int(charisma->position.x) / 8;
    assert_eq(dexterity_double - dexterity_single, 1, "GESCHICKL. muss bei STÄRKE 10 genau eine Spalte weiter stehen"_s);
    assert_eq(charisma_double - charisma_single, 1, "CHARISMA muss bei KLUGHEIT 10 genau eine Spalte weiter stehen"_s);
    // Und zurueck: der einstellige Fall darf nicht mitwandern.
    view->set_values(9, 5, 9, 5);
    assert_eq(Int(dexterity->position.x) / 8, dexterity_single);
    assert_eq(Int(charisma->position.x) / 8, charisma_single);
    view->get_parent()->queue_free();
}

// Die Stellenzahl ist die ganze Regel -- hier ohne Szene, damit ein
// Fehlgriff sofort sichtbar wird.
void TestAttributeValuesView::test_digit_count_follows_the_printed_number() {
    assert_eq(AttributeValuesView::digit_count(5), 1);
    assert_eq(AttributeValuesView::digit_count(9), 1);
    assert_eq(AttributeValuesView::digit_count(10), 2);
    assert_eq(AttributeValuesView::digit_count(12), 2);
}

// Wie `_original_screen_rows`, nur mit frei waehlbarem Abzug.
Array TestAttributeValuesView::_rows_from(String path) {
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    assert_true(file != nullptr, "Bildschirmabzug fehlt: %s"_s % path);
    if (file == nullptr) {
        return Array();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (!is<Dictionary>(parsed)) {
        return Array();
    }
    String hex = to_string(invoke(parsed.to<Dictionary>().get("result"_s, Dictionary()), "get"_s, "data_hex"_s, ""_s));
    if (hex.is_empty()) {
        return Array();
    }
    Array rows;
    for (Int row_index = 0; row_index < 25; ++row_index) {
        String line = ""_s;
        for (Int column = 0; column < 40; ++column) {
            Int offset = (row_index * 40 + column) * 2;
            if (offset + 2 > hex.length()) {
                break;
            }
            line += _screen_char(hex.substr(offset, 2).hex_to_int());
        }
        rows.append(line);
    }
    return rows;
}

static const ClassBinder<TestAttributeValuesView> binder_TestAttributeValuesView(
    "TestAttributeValuesView", "res://tests/test_attribute_values_view.gd", [](ClassInfo& c) {
        c.test("test_default_values_are_five", &TestAttributeValuesView::test_default_values_are_five);
        c.test("test_set_values_updates_immediately", &TestAttributeValuesView::test_set_values_updates_immediately);
        c.test(
            "test_animate_bonus_points_starts_at_base_values", &TestAttributeValuesView::test_animate_bonus_points_starts_at_base_values);
        c.test(
            "test_advance_bonus_reveal_applies_one_point_per_call",
            &TestAttributeValuesView::test_advance_bonus_reveal_applies_one_point_per_call);
        c.test(
            "test_animate_bonus_points_ends_at_correct_final_values",
            &TestAttributeValuesView::test_animate_bonus_points_ends_at_correct_final_values);
        c.test(
            "test_process_reveals_points_after_measured_duration",
            &TestAttributeValuesView::test_process_reveals_points_after_measured_duration);
        c.test("test_set_combat_values_updates_labels", &TestAttributeValuesView::test_set_combat_values_updates_labels);
        c.test(
            "test_every_label_matches_the_original_screen_memory",
            &TestAttributeValuesView::test_every_label_matches_the_original_screen_memory);
        c.test(
            "test_the_space_is_what_makes_the_columns_line_up", &TestAttributeValuesView::test_the_space_is_what_makes_the_columns_line_up);
        c.test("test_the_combat_values_carry_the_space_too", &TestAttributeValuesView::test_the_combat_values_carry_the_space_too);
        c.test(
            "test_two_digit_value_pushes_the_right_label_one_column",
            &TestAttributeValuesView::test_two_digit_value_pushes_the_right_label_one_column);
        c.test(
            "test_the_shift_is_exactly_one_column_and_only_for_two_digits",
            &TestAttributeValuesView::test_the_shift_is_exactly_one_column_and_only_for_two_digits);
        c.test("test_digit_count_follows_the_printed_number", &TestAttributeValuesView::test_digit_count_follows_the_printed_number);
    });

}  // namespace ddd
