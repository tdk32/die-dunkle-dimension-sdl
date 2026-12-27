// Uebersetzt aus tests/test_location_direction_messages.gd
#include "tests/suite.h"

#include "game/core/game_state.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Der Richtungsname jedes Ortsschritts (`twnb`-`twnl`, `twno`, `twnq`
// Z. 210/220/230/234, Abweichung Nr. 165):
//
//     210 PRINT"NORDEN{13}":J=PEEK(881):IFJ<3ORJ=5ORJ=9ORJ>11GOTO214
//     214 SYS5681:PRINT"{96}BLOCKIERT!{13}":SYS5681:GOTO100
//
// Zwei Regeln in zwei Zeilen:
//
// 1. Der Name wird **vor** der Kollisionspruefung gedruckt und haengt an der
//    laufenden Cursorzeile ("▶NORDEN"). Er erscheint also auch dann, wenn
//    der Schritt gleich scheitert.
// 2. "BLOCKIERT!" steht auf einer **eigenen** hellroten Zeile darunter,
//    gefolgt von einer Leerzeile -- es ersetzt den Namen nicht.
//
// Bis zum 2026-08-22 kannten nur Druidenhuette und Burg Fulgar diese Regel.
// Stadt, Magierorden und Schaedelfeste druckten gar keinen Richtungsnamen
// und ersetzten die Cursorzeile durch "BLOCKIERT!". Diese Suite prueft alle
// fuenf Umsetzungen gemeinsam, damit sie nicht wieder auseinanderlaufen.
//
// Die Szenen werden mit `CACHE_MODE_IGNORE_DEEP` geladen -- der Editor haelt
// das Skript einer einmal instanzierten Szene sonst ueber die ganze Sitzung
// fest (siehe Kopf von test_city_unknown_key.gd).
class TestLocationDirectionMessages : public McpTestSuite {
    DDD_CLASS(TestLocationDirectionMessages, McpTestSuite)
public:
    static const Dictionary& SCENES();
    static const Dictionary& DIRECTION_KEYS();

    Ref<GameStateData> _created_game_state;
    Ref<Node> _created_scene;

    String suite_name() override;
    void teardown() override;
    void test_every_location_names_the_direction_it_was_asked_for();
    void test_a_blocked_step_keeps_the_direction_above_the_refusal();
    void test_a_successful_step_does_not_print_the_refusal();
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<Node> _load(String path);
    void _press(Ref<Node> scene, Int keycode);
    PackedStringArray _message_lines(Ref<Node> scene);
    String _message_text(Ref<Node> scene);
    Int _index_of(PackedStringArray lines, String needle);
    Int _index_of_containing(PackedStringArray lines, String needle);
    Int _find_blocked_key(Ref<Node> scene);
    Int _find_free_key(Ref<Node> scene);
    Int _find_key_with_movement(Ref<Node> scene, bool want_movement);
};

const Dictionary& TestLocationDirectionMessages::SCENES() {
    static const Dictionary value = dict(
        {{"Stadt (twnd)"_s, "res://scenes/cities/trisdic.tscn"_s},
         {"Magierorden (twnk)"_s, "res://scenes/magic_orders/white_circle_temple.tscn"_s},
         {"Schädelfeste (twnq)"_s, "res://scenes/locations/skull_keep.tscn"_s},
         {"Druidenhütte (twnb)"_s, "res://scenes/locations/druid_cottage.tscn"_s},
         {"Burg Fulgar (twno)"_s, "res://scenes/locations/fire_castle.tscn"_s}});
    return value;
}

const Dictionary& TestLocationDirectionMessages::DIRECTION_KEYS() {
    static const Dictionary value = dict({{KEY_UP, "NORDEN"_s}, {KEY_DOWN, "SÜDEN"_s}, {KEY_LEFT, "WESTEN"_s}, {KEY_RIGHT, "OSTEN"_s}});
    return value;
}

String TestLocationDirectionMessages::suite_name() {
    return "location_direction_messages"_s;
}

void TestLocationDirectionMessages::teardown() {
    if (_created_scene != nullptr) {
        _created_scene->queue_free();
        _created_scene = nullptr;
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

// Jede der fuenf Umsetzungen benennt jeden Schritt -- gelungen oder nicht.
void TestLocationDirectionMessages::test_every_location_names_the_direction_it_was_asked_for() {
    for (String label : each<String>(SCENES().keys())) {
        for (Int keycode : each<Int>(DIRECTION_KEYS().keys())) {
            Ref<Node> scene = _load(SCENES()[label].to<String>());
            if (scene == nullptr) {
                continue;
            }
            _press(scene, keycode);
            String expected = DIRECTION_KEYS()[keycode].to<String>();
            assert_true(_message_text(scene).contains(expected), "%s: Taste %s nennt \"%s\" nicht"_s % array({label, keycode, expected}));
            teardown();
        }
    }
}

// Und der Name bleibt stehen, wenn der Schritt scheitert: Z. 214 schreibt
// "BLOCKIERT!" auf eine eigene Zeile darunter.
void TestLocationDirectionMessages::test_a_blocked_step_keeps_the_direction_above_the_refusal() {
    for (String label : each<String>(SCENES().keys())) {
        Ref<Node> scene = _load(SCENES()[label].to<String>());
        if (scene == nullptr) {
            continue;
        }
        Int blocked_key = _find_blocked_key(scene);
        if (blocked_key < 0) {
            // Nicht jeder Startplatz hat eine gesperrte Nachbarrichtung.
            teardown();
            continue;
        }
        String expected = DIRECTION_KEYS()[blocked_key].to<String>();
        _press(scene, blocked_key);
        PackedStringArray lines = _message_lines(scene);
        Int refusal = _index_of(lines, IngameScreen::BLOCKED_MESSAGE_TEXT);
        assert_true(refusal >= 0, "%s: keine BLOCKIERT!-Zeile"_s % label);
        if (refusal < 0) {
            teardown();
            continue;
        }
        Int name_index = _index_of_containing(lines, expected);
        assert_true(name_index >= 0, "%s: der Richtungsname fehlt"_s % label);
        assert_true(name_index < refusal, "%s: \"%s\" muss ueber \"BLOCKIERT!\" stehen"_s % array({label, expected}));
        teardown();
    }
}

// Bewegliches Pruefmass daneben: ein gelungener Schritt darf KEINE
// Absage erzeugen -- sonst waere der Test oben auch dann gruen, wenn jede
// Bewegung blockiert waere.
void TestLocationDirectionMessages::test_a_successful_step_does_not_print_the_refusal() {
    for (String label : each<String>(SCENES().keys())) {
        Ref<Node> scene = _load(SCENES()[label].to<String>());
        if (scene == nullptr) {
            continue;
        }
        Int free_key = _find_free_key(scene);
        if (free_key < 0) {
            teardown();
            continue;
        }
        _press(scene, free_key);
        assert_false(
            _message_text(scene).contains(IngameScreen::BLOCKED_MESSAGE_TEXT),
            "%s: ein gelungener Schritt meldet keine Blockade"_s % label);
        teardown();
    }
}

// --- Aufbau ---

Ref<SceneTree> TestLocationDirectionMessages::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestLocationDirectionMessages::_game_state() {
    Ref<SceneTree> tree = _scene_tree();
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        existing->reset_for_tests();
        existing->begin_new_game();
        return existing;
    }
    _created_game_state = make<GameStateData>();
    _created_game_state->name = "GameState"_s;
    tree->root->add_child(_created_game_state);
    _created_game_state->begin_new_game();
    return _created_game_state;
}

Ref<Node> TestLocationDirectionMessages::_load(String path) {
    _game_state();
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(path, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "%s konnte nicht geladen werden"_s % path);
    if (packed == nullptr) {
        return nullptr;
    }
    Ref<Node> scene = packed->instantiate();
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
    _created_scene = scene;
    return scene;
}

void TestLocationDirectionMessages::_press(Ref<Node> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    scene->_unhandled_input(event);
}

PackedStringArray TestLocationDirectionMessages::_message_lines(Ref<Node> scene) {
    Ref<IngameScreen> screen = invoke(scene, "get_ingame_screen"_s).to<IngameScreen>();
    assert_true(screen != nullptr, "IngameScreen fehlt"_s);
    if (screen == nullptr) {
        return PackedStringArray();
    }
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_true(label != nullptr, "MessageLabel fehlt"_s);
    if (label == nullptr) {
        return PackedStringArray();
    }
    return label->text.split("\n"_s);
}

String TestLocationDirectionMessages::_message_text(Ref<Node> scene) {
    return "\n"_s.join(_message_lines(scene));
}

Int TestLocationDirectionMessages::_index_of(PackedStringArray lines, String needle) {
    for (Int index = 0, index_end = lines.size(); index < index_end; ++index) {
        if (lines[index] == needle) {
            return index;
        }
    }
    return -1;
}

Int TestLocationDirectionMessages::_index_of_containing(PackedStringArray lines, String needle) {
    for (Int index = 0, index_end = lines.size(); index < index_end; ++index) {
        if (lines[index].contains(needle)) {
            return index;
        }
    }
    return -1;
}

// Eine Richtung, in die der Schritt vom Startfeld aus scheitert -- ohne die
// Karte zu kennen: der Spieler steht danach noch da, wo er stand.
Int TestLocationDirectionMessages::_find_blocked_key(Ref<Node> scene) {
    return _find_key_with_movement(scene, false);
}

Int TestLocationDirectionMessages::_find_free_key(Ref<Node> scene) {
    return _find_key_with_movement(scene, true);
}

// Probiert die vier Richtungen auf einer WEGWERF-Szene durch und liefert die
// erste, bei der sich der Spieler bewegt hat (`want_movement`) bzw. nicht.
// Die eigentliche Messung laeuft danach auf einer frischen Szene, damit die
// Probeschritte den Meldungsverlauf nicht verfaelschen.
Int TestLocationDirectionMessages::_find_key_with_movement(Ref<Node> scene, bool want_movement) {
    String path = scene->scene_file_path;
    for (Int keycode : each<Int>(DIRECTION_KEYS().keys())) {
        Ref<Node> probe = _load(path);
        if (probe == nullptr) {
            return -1;
        }
        Vector2i before = prop(invoke(probe, "get_player"_s), "map_position"_s).to<Vector2i>();
        _press(probe, keycode);
        bool moved = prop(invoke(probe, "get_player"_s), "map_position"_s) != before;
        teardown();
        if (moved == want_movement) {
            _created_scene = scene;
            return keycode;
        }
    }
    _created_scene = scene;
    return -1;
}

static const ClassBinder<TestLocationDirectionMessages> binder_TestLocationDirectionMessages(
    "TestLocationDirectionMessages", "res://tests/test_location_direction_messages.gd", [](ClassInfo& c) {
        c.test(
            "test_every_location_names_the_direction_it_was_asked_for",
            &TestLocationDirectionMessages::test_every_location_names_the_direction_it_was_asked_for);
        c.test(
            "test_a_blocked_step_keeps_the_direction_above_the_refusal",
            &TestLocationDirectionMessages::test_a_blocked_step_keeps_the_direction_above_the_refusal);
        c.test(
            "test_a_successful_step_does_not_print_the_refusal",
            &TestLocationDirectionMessages::test_a_successful_step_does_not_print_the_refusal);
    });

}  // namespace ddd
