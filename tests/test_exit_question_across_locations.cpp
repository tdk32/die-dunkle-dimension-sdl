// Uebersetzt aus tests/test_exit_question_across_locations.gd
#include "tests/suite.h"

#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/core/game_state.h"

namespace ddd {

// Abweichung Nr. 279 -- **das bewegliche Prüfmaß gegen genau den Fehler, der
// sie erzeugt hat.**
//
// `Z. 3300/3301` steht in FÜNF Treibern zeichengleich; nur der Ortsname
// wechselt (gegen die G64 geprüft, 2026-09-07):
//
//   twnd 3300 PRINT"{9D}  {13}":SYS5681:PRINT"{9E}MÖCHTEST DU{13}":SYS5681:PRINT"TRISDIC{13}
//   twnk 3300 …"{9E}MÖCHTEST DU{13}":SYS5681:PRINT"DEN TEMPEL{13}
//   twnl 3300 …"{9E}MÖCHTEST DU{13}":SYS5681:PRINT"DEN TURM{13}
//   twno 3300 …"{9E}MÖCHTEST DU{13}":SYS5681:PRINT"DIE FEUERBURG{13}
//   twnq 3300 …"{9E}MÖCHTEST DU DIE{13}":SYS5681:PRINT"SCHÄDELFESTE{13}
//
//   alle 3301 SYS5681:PRINT"VERLASSEN?";:GOSUB970:IFU$="N"THENY=Y-1:GOTO100
//         970 PRINT" {05}{C7}{9D}";:POKE198,0
//
// Der Port hat dafür VIER `_start_exit_confirmation()`. Abweichung Nr. 265
// (2026-09-06) hat nur `city_controller` gebaut; die anderen drei standen bis
// zum 2026-09-07 auf dem alten Stand -- am laufenden Port gemessen:
//
//   Trisdic       Leerzeile ja    Cursor inline
//   Burg Fulgar   Leerzeile NEIN  Cursor inline
//   Tempel        Leerzeile NEIN  Cursor auf eigener Zeile
//   Schädelfeste  Leerzeile NEIN  Cursor auf eigener Zeile
//
// **Die Suiten der drei Orte waren dabei durchweg grün.** Deshalb prüft diese
// Suite alle vier Umsetzungen in EINER Schleife: eine fünfte Umsetzung oder
// ein Ort, der wieder herausfällt, meldet sich hier -- nicht erst am Gerät.
class TestExitQuestionAcrossLocations : public McpTestSuite {
    DDD_CLASS(TestExitQuestionAcrossLocations, McpTestSuite)
public:
    static const TypedArray<Dictionary>& LOCATIONS();

    TypedArray<Ref<Node>> _created;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<Node> _load(String path);
    void teardown() override;
    void _press(Ref<Node> scene, Int keycode);
    void _walk_to_exit(Ref<Node> scene);
    bool _reached_the_exit(Ref<Node> scene);
    Array _lines(Ref<Node> scene);
    void test_every_location_puts_a_blank_line_above_the_exit_question();
    void test_every_location_keeps_the_cursor_behind_the_question();
    void test_every_location_puts_the_answer_behind_the_question();
    void test_no_controller_routes_the_exit_question_through_last_message();
    void test_the_question_names_the_place_in_every_column();
};

const TypedArray<Dictionary>& TestExitQuestionAcrossLocations::LOCATIONS() {
    static const TypedArray<Dictionary> value = array_of<Dictionary>(
        {dict(
             {{"id"_s, "trisdic"_s},
              {"scene"_s, "res://scenes/cities/trisdic.tscn"_s},
              {"first_line"_s, "MÖCHTEST DU"_s},
              {"source"_s, "twnd Z. 3300/3301"_s}}),
         dict(
             {{"id"_s, "fire_castle"_s},
              {"scene"_s, "res://scenes/locations/fire_castle.tscn"_s},
              {"first_line"_s, "MÖCHTEST DU"_s},
              {"source"_s, "twno Z. 3300/3301"_s}}),
         dict(
             {{"id"_s, "white_circle_temple"_s},
              {"scene"_s, "res://scenes/magic_orders/white_circle_temple.tscn"_s},
              {"first_line"_s, "MÖCHTEST DU"_s},
              {"source"_s, "twnk Z. 3300/3301"_s}}),
         dict(
             {{"id"_s, "black_circle_tower"_s},
              {"scene"_s, "res://scenes/magic_orders/black_circle_tower.tscn"_s},
              {"first_line"_s, "MÖCHTEST DU"_s},
              {"source"_s, "twnl Z. 3300/3301"_s}}),
         dict(
             {{"id"_s, "skull_keep"_s},
              {"scene"_s, "res://scenes/locations/skull_keep.tscn"_s},
              {"first_line"_s, "MÖCHTEST DU DIE"_s},
              {"source"_s, "twnq Z. 3300/3301"_s}})});
    return value;
}

String TestExitQuestionAcrossLocations::suite_name() {
    return "exit_question_across_locations"_s;
}

Ref<SceneTree> TestExitQuestionAcrossLocations::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestExitQuestionAcrossLocations::_game_state() {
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

Ref<Node> TestExitQuestionAcrossLocations::_load(String path) {
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(path, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "%s konnte nicht geladen werden"_s % path);
    Ref<Node> scene = packed->instantiate();
    _scene_tree()->root->add_child(scene);
    // Siehe test_city_unknown_key.gd: headless stellt `add_child()` READY
    // nicht zu, der Editor sofort.
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    _created.append(scene);
    return scene;
}

void TestExitQuestionAcrossLocations::teardown() {
    for (Ref<Node> node : _created) {
        if (is_instance_valid(node)) {
            node->queue_free();
        }
    }
    _created.clear();
}

void TestExitQuestionAcrossLocations::_press(Ref<Node> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

// Alle fünf Treiber starten auf (17|36) bzw. (16|36); der Ausgang liegt eine
// Zeile tiefer, und Z. 105 prüft `IFY=37GOTO3300` beim NÄCHSTEN Durchlauf.
void TestExitQuestionAcrossLocations::_walk_to_exit(Ref<Node> scene) {
    _press(scene, KEY_DOWN);
}

// Unter dem headless-Ersatzläufer lädt keine Ortskarte, der Schritt nach
// Süden endet dort auf "BLOCKIERT!" statt am Ausgang. Das ist eine
// Läufergrenze, kein Befund -- im Editor sind alle fünf Orte grün. Statt eine
// Fehlerzeile zu erben, meldet sich die Suite dort ab.
//
// **Der Wächter hängt bewusst an Trisdic**, dem ERSTEN Eintrag: das ist die
// Umsetzung, die seit Nr. 265 (2026-09-06) richtig ist. Kommt sie nicht an
// den Ausgang, liegt es an der Umgebung. Kommt sie an, aber ein anderer Ort
// nicht, ist das ein Befund -- und der soll melden, nicht schweigen.
bool TestExitQuestionAcrossLocations::_reached_the_exit(Ref<Node> scene) {
    String joined = "\n"_s.join(PackedStringArray(_lines(scene)));
    return joined.contains("VERLASSEN?"_s);
}

Array TestExitQuestionAcrossLocations::_lines(Ref<Node> scene) {
    Variant screen = invoke(scene, "get_ingame_screen"_s);
    assert_true(screen != nullptr, "IngameScreen fehlt"_s);
    if (screen == nullptr) {
        return Array();
    }
    return prop(screen, "_message_lines"_s).to<Array>();
}

// `3300 PRINT"{9D}  {13}"` macht aus der frischen Cursorzeile (Z. 105) eine
// LEERZEILE -- die Frage beginnt eine Zeile tiefer, und die Bewegungszeile
// darüber bleibt stehen.
void TestExitQuestionAcrossLocations::test_every_location_puts_a_blank_line_above_the_exit_question() {
    Ref<GameStateData> state = _game_state();
    for (Dictionary entry : LOCATIONS()) {
        state->reset_for_tests();
        state->begin_new_game();
        Ref<Node> scene = _load(entry["scene"_s].to<String>());
        _walk_to_exit(scene);
        if (!_reached_the_exit(scene) && entry["id"_s].to<String>() == "trisdic"_s) {
            skip("ohne geladene Ortskarte erreicht der Schritt den Ausgang nicht -- braucht den Editor"_s);
            return;
        }
        Array lines = _lines(scene);
        String first_line = entry["first_line"_s].to<String>();
        Int question_index = -1;
        for (Int i = 0, i_end = lines.size(); i < i_end; ++i) {
            if (to_string(lines[i]) == first_line) {
                question_index = i;
            }
        }
        assert_true(
            question_index > 0,
            "%s (%s): die Ausgangsfrage fehlt: %s"_s % array({entry["id"_s].to<String>(), entry["source"_s].to<String>(), str(lines)}));
        if (question_index <= 0) {
            continue;
        }
        assert_eq(
            to_string(lines[question_index - 1]), ""_s,
            "%s (%s): die Leerzeile vor der Frage fehlt: %s"_s
                % array({entry["id"_s].to<String>(), entry["source"_s].to<String>(), str(lines)}));
        assert_true(
            to_string(lines[question_index - 2]).contains("SÜDEN"_s),
            "%s: die Bewegungszeile darueber wurde ueberschrieben: %s"_s % array({entry["id"_s].to<String>(), str(lines)}));
    }
}

// Z. 970 `PRINT" {05}{C7}{9D}"` -- der Cursor steht INLINE hinter der Frage.
// Erkennbar am abschliessenden Leerschritt: `"VERLASSEN? "`, nicht
// `"VERLASSEN?"` plus eigene Dreieckszeile.
void TestExitQuestionAcrossLocations::test_every_location_keeps_the_cursor_behind_the_question() {
    Ref<GameStateData> state = _game_state();
    for (Dictionary entry : LOCATIONS()) {
        state->reset_for_tests();
        state->begin_new_game();
        Ref<Node> scene = _load(entry["scene"_s].to<String>());
        _walk_to_exit(scene);
        if (!_reached_the_exit(scene) && entry["id"_s].to<String>() == "trisdic"_s) {
            skip("ohne geladene Ortskarte erreicht der Schritt den Ausgang nicht -- braucht den Editor"_s);
            return;
        }
        Array lines = _lines(scene);
        if (lines.is_empty()) {
            continue;
        }
        assert_eq(
            to_string(lines[lines.size() - 1]), "VERLASSEN? "_s,
            "%s (%s): die Frage traegt keinen Inline-Cursor: %s"_s
                % array({entry["id"_s].to<String>(), entry["source"_s].to<String>(), str(lines)}));
    }
}

// Z. 971 quittiert mit dem BUCHSTABEN, und zwar an derselben Stelle -- nicht
// in einer eigenen Zeile mit Dreieck.
void TestExitQuestionAcrossLocations::test_every_location_puts_the_answer_behind_the_question() {
    Ref<GameStateData> state = _game_state();
    for (Dictionary entry : LOCATIONS()) {
        state->reset_for_tests();
        state->begin_new_game();
        Ref<Node> scene = _load(entry["scene"_s].to<String>());
        _walk_to_exit(scene);
        if (!_reached_the_exit(scene) && entry["id"_s].to<String>() == "trisdic"_s) {
            skip("ohne geladene Ortskarte erreicht der Schritt den Ausgang nicht -- braucht den Editor"_s);
            return;
        }
        _press(scene, KEY_N);
        String joined = "\n"_s.join(PackedStringArray(_lines(scene)));
        assert_true(
            joined.contains("VERLASSEN? N"_s), "%s (%s): die Antwort steht nicht hinter der Frage: %s"_s
                                                   % array({entry["id"_s].to<String>(), entry["source"_s].to<String>(), joined}));
        assert_true(
            !joined.contains("▶N"_s),
            "%s: die Antwort steht in einer eigenen Cursorzeile: %s"_s % array({entry["id"_s].to<String>(), joined}));
    }
}

// Das Prüfmaß auf die QUELLE: keine der vier Umsetzungen darf die Frage
// wieder über `_last_message` schicken. Die Schrittlisten der Orte kennen den
// Controller nicht -- ihre Tests würden von einem Rückfall nicht rot.
void TestExitQuestionAcrossLocations::test_no_controller_routes_the_exit_question_through_last_message() {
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
        Int start = source.find("func _start_exit_confirmation()"_s);
        assert_true(start >= 0, "%s hat kein _start_exit_confirmation()"_s % path);
        if (start < 0) {
            continue;
        }
        Int body_end = source.find("\nfunc "_s, start + 1);
        if (body_end < 0) {
            body_end = source.length();
        }
        String body = source.substr(start, body_end - start);
        assert_true(!body.contains("_last_message"_s), "%s schickt die Ausgangsfrage wieder ueber _last_message (Nr. 279)"_s % path);
        assert_true(
            body.contains("set_message_log_line"_s),
            "%s raeumt die Cursorzeile nicht ab -- Z. 3300 `PRINT\"{9D}  {13}\"` (Nr. 279)"_s % path);
    }
}

// Nr. 446: Z. 105 fragt in jeder Spalte der Zeile 37 (Nr. 273), und Z. 3300
// nennt dabei immer den Ort.
void TestExitQuestionAcrossLocations::test_the_question_names_the_place_in_every_column() {
    for (String city :
         array_of<String>({"castle"_s, "trisdic"_s, "worthal"_s, "gaht"_s, "ackbah"_s, "damraskan"_s, "muspel"_s, "mubrak"_s})) {
        Ref<CityMapData> map_data = make<CityMapLoader>()->load_city(city);
        assert_true(map_data != nullptr, city);
        for (Int x = 0, x_end = map_data->width; x < x_end; ++x) {
            assert_eq(map_data->get_exit_prompt_lines(Vector2i(x, 37)).size(), 3, "%s Spalte %d"_s % array({city, x}));
        }
    }
}

static const ClassBinder<TestExitQuestionAcrossLocations> binder_TestExitQuestionAcrossLocations(
    "TestExitQuestionAcrossLocations", "res://tests/test_exit_question_across_locations.gd", [](ClassInfo& c) {
        c.test(
            "test_every_location_puts_a_blank_line_above_the_exit_question",
            &TestExitQuestionAcrossLocations::test_every_location_puts_a_blank_line_above_the_exit_question);
        c.test(
            "test_every_location_keeps_the_cursor_behind_the_question",
            &TestExitQuestionAcrossLocations::test_every_location_keeps_the_cursor_behind_the_question);
        c.test(
            "test_every_location_puts_the_answer_behind_the_question",
            &TestExitQuestionAcrossLocations::test_every_location_puts_the_answer_behind_the_question);
        c.test(
            "test_no_controller_routes_the_exit_question_through_last_message",
            &TestExitQuestionAcrossLocations::test_no_controller_routes_the_exit_question_through_last_message);
        c.test(
            "test_the_question_names_the_place_in_every_column",
            &TestExitQuestionAcrossLocations::test_the_question_names_the_place_in_every_column);
    });

}  // namespace ddd
