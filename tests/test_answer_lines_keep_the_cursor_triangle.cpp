// Uebersetzt aus tests/test_answer_lines_keep_the_cursor_triangle.gd
#include "tests/suite.h"

#include "game/core/game_state.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Abweichung Nr. 280 -- das bewegliche Prüfmaß über alle vier Ortstreiber.
//
// `Z. 105` (bzw. `Z. 500` im Wächterkampf) setzt bei JEDEM Schleifendurchlauf
// die Cursormarke:
//
//   105 SYS5681:PRINT"{05}@{C7}{9D}";:Z=0:IFY=37GOTO3300
//
// `{05}` weiss, `@` das Dreieck, `{C7}` die Cursorzelle, `{9D}` ein Schritt
// nach links -- der Cursor steht damit AUF der Zelle direkt hinter dem
// Dreieck. Jedes folgende `PRINT` ohne eigenes `SYS5681` schreibt dorthin:
//
//   190 PRINT"WIE BITTE..?{13}":GOTO100
//   200 PRINT"WARTEN...{13}":GOTO100
//
// Beides ist in `twnb`/`twnd`/`twnk`/`twnl`/`twnq` zeichengleich. Trisdic und
// Burg Fulgar hatten es richtig (`append_movement_result()`), Tempel, Turm
// und Schädelfeste liefen über `show_message()` -- und das **ersetzt** die
// unterste Zeile, das Dreieck ging also verloren. Am laufenden Port gemessen
// (2026-09-07): `▶SÜDEN`, aber `WARTEN...` ohne Dreieck.
//
// Die Suiten aller vier Orte waren dabei grün. Deshalb prüft dieses Maß die
// Regel über alle Orte in einer Schleife -- ein fünfter Ort ohne Dreieck oder
// ein Rückfall meldet sich hier.
class TestAnswerLinesKeepTheCursorTriangle : public McpTestSuite {
    DDD_CLASS(TestAnswerLinesKeepTheCursorTriangle, McpTestSuite)
public:
    static const TypedArray<Dictionary>& LOCATIONS();

    TypedArray<Ref<Node>> _created;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<Node> _load(String path);
    void teardown() override;
    void _press(Ref<Node> scene, Int keycode, Int unicode = 0);
    String _last_content_line(Ref<Node> scene);
    void test_the_wait_line_keeps_its_triangle_everywhere();
    void test_the_unknown_key_line_keeps_its_triangle_everywhere();
    void test_no_controller_replaces_the_cursor_line_for_the_wait_message();
};

const TypedArray<Dictionary>& TestAnswerLinesKeepTheCursorTriangle::LOCATIONS() {
    static const TypedArray<Dictionary> value = array_of<Dictionary>(
        {dict({{"id"_s, "trisdic"_s}, {"scene"_s, "res://scenes/cities/trisdic.tscn"_s}, {"source"_s, "twnd Z. 190/200"_s}}),
         dict({{"id"_s, "fire_castle"_s}, {"scene"_s, "res://scenes/locations/fire_castle.tscn"_s}, {"source"_s, "twno Z. 190/200"_s}}),
         dict(
             {{"id"_s, "white_circle_temple"_s},
              {"scene"_s, "res://scenes/magic_orders/white_circle_temple.tscn"_s},
              {"source"_s, "twnk Z. 190/200"_s}}),
         dict(
             {{"id"_s, "black_circle_tower"_s},
              {"scene"_s, "res://scenes/magic_orders/black_circle_tower.tscn"_s},
              {"source"_s, "twnl Z. 190/200"_s}}),
         dict({{"id"_s, "skull_keep"_s}, {"scene"_s, "res://scenes/locations/skull_keep.tscn"_s}, {"source"_s, "twnq Z. 190/200"_s}}),
         dict(
             {{"id"_s, "druid_cottage"_s},
              {"scene"_s, "res://scenes/locations/druid_cottage.tscn"_s},
              {"source"_s, "twnb Z. 190/200"_s}})});
    return value;
}

String TestAnswerLinesKeepTheCursorTriangle::suite_name() {
    return "answer_lines_keep_the_cursor_triangle"_s;
}

Ref<SceneTree> TestAnswerLinesKeepTheCursorTriangle::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestAnswerLinesKeepTheCursorTriangle::_game_state() {
    Ref<SceneTree> tree = _scene_tree();
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        return existing;
    }
    Ref<GameStateData> created = make<GameStateData>();
    created->name = "GameState"_s;
    tree->root->add_child(created);
    _created.append(created);
    return created;
}

Ref<Node> TestAnswerLinesKeepTheCursorTriangle::_load(String path) {
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(path, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "%s konnte nicht geladen werden"_s % path);
    Ref<Node> scene = packed->instantiate();
    _scene_tree()->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    _created.append(scene);
    return scene;
}

void TestAnswerLinesKeepTheCursorTriangle::teardown() {
    for (Ref<Node> node : _created) {
        if (is_instance_valid(node)) {
            node->queue_free();
        }
    }
    _created.clear();
}

void TestAnswerLinesKeepTheCursorTriangle::_press(Ref<Node> scene, Int keycode, Int unicode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    if (unicode > 0) {
        event->unicode = unicode;
    }
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

String TestAnswerLinesKeepTheCursorTriangle::_last_content_line(Ref<Node> scene) {
    Variant screen = invoke(scene, "get_ingame_screen"_s);
    if (screen == nullptr) {
        return ""_s;
    }
    Array lines = prop(screen, "_message_lines"_s).to<Array>();
    for (Int i = lines.size() - 1; i > -1; --i) {
        String line = to_string(lines[i]);
        if (line.strip_edges() != ""_s && line.strip_edges() != IngameScreen::MOVEMENT_CURSOR) {
            return line;
        }
    }
    return ""_s;
}

// Z. 200 `PRINT"WARTEN...{13}"` -- die Leertaste schreibt auf die Cursorzeile.
void TestAnswerLinesKeepTheCursorTriangle::test_the_wait_line_keeps_its_triangle_everywhere() {
    Ref<GameStateData> state = _game_state();
    for (Dictionary entry : LOCATIONS()) {
        state->reset_for_tests();
        state->begin_new_game();
        Ref<Node> scene = _load(entry["scene"_s].to<String>());
        _press(scene, KEY_SPACE);
        String line = _last_content_line(scene);
        assert_true(
            line.begins_with(IngameScreen::MOVEMENT_CURSOR),
            "%s (%s): WARTEN... hat sein Dreieck verloren -- `show_message()` ersetzt die Zeile, statt anzuhaengen (Nr. 280). Zeile: %s"_s
                % array({entry["id"_s].to<String>(), entry["source"_s].to<String>(), line}));
        assert_true(
            line.contains("WARTEN"_s), "%s: die Leertaste hat kein WARTEN... erzeugt: %s"_s % array({entry["id"_s].to<String>(), line}));
    }
}

// Z. 190 `PRINT"WIE BITTE..?{13}"` -- dieselbe Regel fuer die Sammelantwort
// auf jede unbekannte Taste.
void TestAnswerLinesKeepTheCursorTriangle::test_the_unknown_key_line_keeps_its_triangle_everywhere() {
    Ref<GameStateData> state = _game_state();
    for (Dictionary entry : LOCATIONS()) {
        state->reset_for_tests();
        state->begin_new_game();
        Ref<Node> scene = _load(entry["scene"_s].to<String>());
        // `X` ist in keinem der sechs Treiber belegt.
        _press(scene, KEY_X, 88);
        String line = _last_content_line(scene);
        assert_true(
            line.begins_with(IngameScreen::MOVEMENT_CURSOR),
            "%s (%s): WIE BITTE..? hat sein Dreieck verloren (Nr. 280). Zeile: %s"_s
                % array({entry["id"_s].to<String>(), entry["source"_s].to<String>(), line}));
    }
}

// Das Prüfmaß auf die QUELLE: der Wartezweig darf in keinem der vier
// Controller wieder über den ersetzenden Weg laufen.
void TestAnswerLinesKeepTheCursorTriangle::test_no_controller_replaces_the_cursor_line_for_the_wait_message() {
    Array paths = array(
        {"res://scripts/cities/city_controller.gd"_s, "res://scripts/fire_castle/fire_castle_controller.gd"_s,
         "res://scripts/magic_orders/magic_order_controller.gd"_s, "res://scripts/locations/skull_keep_controller.gd"_s});
    for (Variant path : paths) {
        Ref<FileAccess> file = FileAccess::open(path.to<String>(), FileAccess::READ);
        assert_true(file != nullptr, "%s nicht lesbar"_s % path);
        if (file == nullptr) {
            continue;
        }
        String source = file->get_as_text();
        file->close();
        Int start = source.find("func _perform_wait("_s);
        assert_true(start >= 0, "%s hat kein _perform_wait()"_s % path);
        if (start < 0) {
            continue;
        }
        Int body_end = source.find("\nfunc "_s, start + 1);
        if (body_end < 0) {
            body_end = source.length();
        }
        String body = source.substr(start, body_end - start);
        assert_true(
            body.contains("append_movement_result"_s) || body.contains("_show_lines_at_cursor"_s)
                || body.contains("_answer_and_end_turn"_s),
            "%s schreibt WARTEN... wieder auf eine eigene Zeile (Nr. 280)"_s % path);
    }
}

static const ClassBinder<TestAnswerLinesKeepTheCursorTriangle> binder_TestAnswerLinesKeepTheCursorTriangle(
    "TestAnswerLinesKeepTheCursorTriangle", "res://tests/test_answer_lines_keep_the_cursor_triangle.gd", [](ClassInfo& c) {
        c.test(
            "test_the_wait_line_keeps_its_triangle_everywhere",
            &TestAnswerLinesKeepTheCursorTriangle::test_the_wait_line_keeps_its_triangle_everywhere);
        c.test(
            "test_the_unknown_key_line_keeps_its_triangle_everywhere",
            &TestAnswerLinesKeepTheCursorTriangle::test_the_unknown_key_line_keeps_its_triangle_everywhere);
        c.test(
            "test_no_controller_replaces_the_cursor_line_for_the_wait_message",
            &TestAnswerLinesKeepTheCursorTriangle::test_no_controller_replaces_the_cursor_line_for_the_wait_message);
    });

}  // namespace ddd
