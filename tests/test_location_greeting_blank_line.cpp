// Uebersetzt aus tests/test_location_greeting_blank_line.gd
#include "tests/suite.h"

#include "game/cities/peep_show_conversation.h"
#include "game/core/game_state.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Abweichung Nr. 267 -- die Leerzeile zwischen Richtungsabfrage und Anrede.
//
//     260 J=PEEK(892+J):SYS5681:H=0:IFJ=21THENH=1
//     279 IFH=.THENPRINT"{96}KEINE ANTWORT!{13}":SYS5681:GOTO100
//     280 SYS5681:PRINT"{9F}DU SPRICHST{13}":SYS5681:IFH=1THENPRINT"EINE WACHE ";
//
// Z. 260 beendet die Richtungszeile mit `SYS5681`; Z. 280 schiebt einen
// ZWEITEN Umbruch davor, ehe "DU SPRICHST" gedruckt wird. Die Zeile
// dazwischen bleibt leer.
//
// **Die Gegenprobe steht im selben Treiber:** Z. 279 druckt "KEINE
// ANTWORT!" OHNE eigenen Umbruch -- die Absage steht deshalb direkt unter
// der Richtungszeile. Beide Faelle stehen hier nebeneinander, damit die
// Leerzeile nicht einfach ueberall eingezogen wird: ein Bau, der vor jeder
// Antwort umbricht, faellt an der Gegenprobe durch.
//
// Zeichengleich in allen zwoelf Ortstreibern (`twnb`, `twnc`-`twnl`,
// `twno`) und in BEIDEN Auflagen -- Referenz-`.prg` und G64 am 2026-09-06
// nebeneinandergelegt. Die Schaedelfeste (`twnq`) hat keine
// Richtungsabfrage ("KOMMUNIZIERE / DAS HAT HIER / KEINEN SINN!") und
// steht deshalb nicht in dieser Liste.
//
// **Gemessen wird die Aufrufreihenfolge, nicht der Fensterinhalt**
// (`tests/greeting_screen_recorder.gd`). Das Textfenster ist zwoelf Zeilen
// hoch; eine Anrede mit Sprecherkopf und Selbstvorstellung schiebt die
// Richtungszeile oben heraus, bevor irgendjemand sie vergleichen kann. Im
// Original ist die Leerzeile ohnehin kein Zeicheninhalt, sondern der
// zweite `SYS5681`.
//
// Die Szenen werden mit `CACHE_MODE_IGNORE_DEEP` geladen -- der Editor
// haelt das Skript einer einmal instanzierten Szene sonst ueber die ganze
// Sitzung fest (siehe Kopf von test_city_unknown_key.gd).
class TestLocationGreetingBlankLine : public McpTestSuite {
    DDD_CLASS(TestLocationGreetingBlankLine, McpTestSuite)
public:
    // Die vier Umsetzungen mit Richtungsabfrage. Die Druidenhuette baut die
    // Leerzeile schon seit Vergleich C und ist hier das Gegenstueck: sie zeigt,
    // dass die drei anderen jetzt dasselbe tun.
    static const Dictionary& SCENES();
    inline static const String RECORDER_PATH = "res://tests/greeting_screen_recorder.gd"_s;
    // Z. 280 -- der Anfang jeder Anrede, wortgleich in allen zwoelf Treibern.
    inline static const String GREETING_HEAD = "line:DU SPRICHST"_s;
    // Z. 279.
    inline static const String REFUSAL = "line:KEINE ANTWORT!"_s;
    // Z. 254-257 haengen "NORD" an die Richtungsabfrage.
    inline static const String DIRECTION_APPEND = "append:NORD"_s;

    Ref<GameStateData> _created_game_state;
    Ref<Node> _created_scene;

    String suite_name() override;
    void teardown() override;
    void test_every_location_puts_a_blank_line_before_the_greeting();
    void test_the_peep_show_hatch_gets_the_same_blank_line();
    void test_a_refusal_follows_the_direction_without_a_blank_line();
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<Node> _load(String path);
    Ref<Node> _recorder(Ref<Node> scene);
    void _press(Ref<Node> scene, Int keycode);
    void _talk(Ref<Node> scene, Vector2i direction);
    Int _keycode_for(Vector2i direction);
    Vector2i _place_player_next_to_an_npc(Ref<Node> scene);
    Vector2i _find_empty_direction(Ref<Node> scene);
    Vector2i _find_talkable_npc(Ref<Node> scene);
};

const Dictionary& TestLocationGreetingBlankLine::SCENES() {
    static const Dictionary value = dict(
        {{"Stadt (twnd)"_s, "res://scenes/cities/trisdic.tscn"_s},
         {"Magierorden (twnk)"_s, "res://scenes/magic_orders/white_circle_temple.tscn"_s},
         {"Burg Fulgar (twno)"_s, "res://scenes/locations/fire_castle.tscn"_s},
         {"Druidenhütte (twnb)"_s, "res://scenes/locations/druid_cottage.tscn"_s}});
    return value;
}

String TestLocationGreetingBlankLine::suite_name() {
    return "location_greeting_blank_line"_s;
}

void TestLocationGreetingBlankLine::teardown() {
    if (_created_scene != nullptr) {
        _created_scene->queue_free();
        _created_scene = nullptr;
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

// Z. 260 + Z. 280: genau EINE Leerzeile zwischen Richtungszeile und Anrede.
void TestLocationGreetingBlankLine::test_every_location_puts_a_blank_line_before_the_greeting() {
    for (String label : each<String>(SCENES().keys())) {
        Ref<Node> scene = _load(SCENES()[label].to<String>());
        if (scene == nullptr) {
            continue;
        }
        Ref<Node> screen = _recorder(scene);
        if (screen == nullptr) {
            teardown();
            continue;
        }
        Vector2i direction = _place_player_next_to_an_npc(scene);
        assert_ne(direction, Vector2i::ZERO, "%s: kein ansprechbarer NPC gefunden"_s % label);
        if (direction == Vector2i::ZERO) {
            teardown();
            continue;
        }
        invoke(screen, "reset_calls"_s);
        _talk(scene, direction);
        TypedArray<String> calls = prop(screen, "calls"_s).to<TypedArray<String>>();
        Int direction_index = invoke(screen, "index_of_call"_s, DIRECTION_APPEND).to<Int>();
        assert_true(direction_index >= 0, "%s: die Richtung wurde nicht angehaengt: %s"_s % array({label, str(calls)}));
        Int greeting_index = invoke(screen, "index_of_call"_s, GREETING_HEAD).to<Int>();
        assert_true(greeting_index >= 0, "%s: die Anrede fehlt: %s"_s % array({label, str(calls)}));
        if (direction_index < 0 || greeting_index < 0) {
            teardown();
            continue;
        }
        assert_eq(
            greeting_index, direction_index + 2,
            "%s: zwischen Richtung und Anrede gehoert genau EIN Umbruch "_s % label + "(Z. 260 + Z. 280): %s"_s % str(calls));
        assert_eq(calls[direction_index + 1], "blank"_s, "%s: der zweite SYS5681 der Z. 280 fehlt: %s"_s % array({label, str(calls)}));
        teardown();
    }
}

// Dieselbe Leerzeile an der Peep-Show-Luke von Mubrak. `twnj` Z. 277
// (`IFJ=32GOTO1110`) springt an der Rollenzuweisung VORBEI, verlaesst
// Z. 260 aber genauso -- und Z. 1110 beginnt wieder mit einem eigenen
// `SYS5681`:
//
//     1110 SYS5681:PRINT"{9E}WILLST DU EINE{13}":SYS5681:PRINT"MÜNZE EIN-{13}
//
// Der Bau sitzt deshalb an beiden Zweigen des Stadtverteilers.
void TestLocationGreetingBlankLine::test_the_peep_show_hatch_gets_the_same_blank_line() {
    Ref<Node> scene = _load("res://scenes/cities/mubrak.tscn"_s);
    if (scene == nullptr) {
        return;
    }
    Ref<Node> screen = _recorder(scene);
    if (screen == nullptr) {
        teardown();
        return;
    }
    // Die rechte Luke steht auf (32|4), der Spieler eine Zeile darunter
    // (siehe tests/test_peep_show.gd).
    set_prop(invoke(scene, "get_player"_s), "map_position"_s, Vector2i(32, 5));
    invoke(screen, "reset_calls"_s);
    _talk(scene, Vector2i::UP);
    TypedArray<String> calls = prop(screen, "calls"_s).to<TypedArray<String>>();
    Int direction_index = invoke(screen, "index_of_call"_s, DIRECTION_APPEND).to<Int>();
    Int question_index = invoke(screen, "index_of_call"_s, "line:%s"_s % PeepShowConversation::MSG_ASK_COIN()[0]).to<Int>();
    assert_true(direction_index >= 0, "die Richtung wurde nicht angehaengt: %s"_s % str(calls));
    assert_true(question_index >= 0, "die Muenzfrage fehlt -- steht der Spieler an der Luke? %s"_s % str(calls));
    if (direction_index < 0 || question_index < 0) {
        teardown();
        return;
    }
    assert_eq(
        question_index, direction_index + 2,
        "Z. 277 -> Z. 1110: zwischen Richtung und Muenzfrage gehoert genau "_s + "EIN Umbruch: %s"_s % str(calls));
    assert_eq(calls[direction_index + 1], "blank"_s, "der SYS5681 am Anfang der Z. 1110 fehlt: %s"_s % str(calls));
    teardown();
}

// Das bewegliche Gegenstueck: Z. 279 druckt OHNE eigenen Umbruch. Vor
// "KEINE ANTWORT!" darf deshalb KEINE Leerzeile stehen -- sonst waere der
// Test oben auch dann gruen, wenn ein Bau vor jeder Antwort umbricht.
void TestLocationGreetingBlankLine::test_a_refusal_follows_the_direction_without_a_blank_line() {
    for (String label : each<String>(SCENES().keys())) {
        Ref<Node> scene = _load(SCENES()[label].to<String>());
        if (scene == nullptr) {
            continue;
        }
        Ref<Node> screen = _recorder(scene);
        if (screen == nullptr) {
            teardown();
            continue;
        }
        Vector2i direction = _find_empty_direction(scene);
        assert_ne(direction, Vector2i::ZERO, "%s: kein leeres Nachbarfeld gefunden"_s % label);
        if (direction == Vector2i::ZERO) {
            teardown();
            continue;
        }
        invoke(screen, "reset_calls"_s);
        _talk(scene, direction);
        TypedArray<String> calls = prop(screen, "calls"_s).to<TypedArray<String>>();
        Int refusal_index = invoke(screen, "index_of_call"_s, REFUSAL).to<Int>();
        assert_true(refusal_index >= 1, "%s: die Absage fehlt: %s"_s % array({label, str(calls)}));
        if (refusal_index < 1) {
            teardown();
            continue;
        }
        // Der Eintrag DAVOR ist der angehaengte Richtungsname (Z. 254-257) --
        // kein Umbruch dazwischen. Welche der vier Richtungen frei ist,
        // haengt am Startplatz des Ortes, deshalb nur die Art des Eintrags.
        assert_true(
            calls[refusal_index - 1].begins_with("append:"_s), "%s: Z. 279 druckt ohne eigenen Umbruch -- die Absage gehoert "_s % label
                                                                   + "direkt unter die Richtungszeile: %s"_s % str(calls));
        teardown();
    }
}

// --- Aufbau ---

Ref<SceneTree> TestLocationGreetingBlankLine::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestLocationGreetingBlankLine::_game_state() {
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

// Schiebt dem IngameScreen der Szene den Mitschreiber unter, BEVOR die
// Szene in den Baum kommt -- danach wuerde `set_script()` den bereits
// aufgebauten Zustand zuruecksetzen.
Ref<Node> TestLocationGreetingBlankLine::_load(String path) {
    _game_state();
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(path, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "%s konnte nicht geladen werden"_s % path);
    if (packed == nullptr) {
        return nullptr;
    }
    Ref<Node> scene = packed->instantiate();
    Ref<Node> screen = scene->get_node_or_null("IngameScreen"_s);
    assert_true(screen != nullptr, "%s hat keinen Knoten IngameScreen"_s % path);
    if (screen != nullptr) {
        Ref<Script> recorder = cast<Script>(load(RECORDER_PATH));
        assert_true(recorder != nullptr, "%s fehlt"_s % RECORDER_PATH);
        if (recorder != nullptr) {
            screen->set_script(recorder);
        }
    }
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

Ref<Node> TestLocationGreetingBlankLine::_recorder(Ref<Node> scene) {
    Ref<IngameScreen> screen = invoke(scene, "get_ingame_screen"_s).to<IngameScreen>();
    assert_true(screen != nullptr, "der Ortscontroller hat den IngameScreen nicht gefunden"_s);
    if (screen == nullptr) {
        return nullptr;
    }
    assert_true(prop(screen->get_script(), "resource_path"_s) == RECORDER_PATH, "der Mitschreiber sitzt nicht auf dem IngameScreen"_s);
    return screen;
}

void TestLocationGreetingBlankLine::_press(Ref<Node> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    scene->_unhandled_input(event);
}

// Z. 128 (`IFU$="K"GOTO240`) und dann eine der vier Richtungstasten.
void TestLocationGreetingBlankLine::_talk(Ref<Node> scene, Vector2i direction) {
    _press(scene, KEY_K);
    _press(scene, _keycode_for(direction));
}

Int TestLocationGreetingBlankLine::_keycode_for(Vector2i direction) {
    if (direction == Vector2i::UP) {
        return KEY_UP;
    } else if (direction == Vector2i::DOWN) {
        return KEY_DOWN;
    } else if (direction == Vector2i::LEFT) {
        return KEY_LEFT;
    }
    return KEY_RIGHT;
}

// Setzt den Spieler auf ein Nachbarfeld eines ansprechbaren NPC und
// liefert die Richtung, in der dieser NPC dann steht. Die Karte wird dafuer
// abgesucht statt hingelaufen -- ein Fussweg wuerde Zuege ziehen und die
// NPC dabei verschieben.
Vector2i TestLocationGreetingBlankLine::_place_player_next_to_an_npc(Ref<Node> scene) {
    Vector2i npc_position = _find_talkable_npc(scene);
    if (npc_position == Vector2i(-1, -1)) {
        return Vector2i::ZERO;
    }
    // Der Spieler steht suedlich davon und spricht nach Norden.
    set_prop(invoke(scene, "get_player"_s), "map_position"_s, npc_position - Vector2i::UP);
    return Vector2i::UP;
}

// Ein Nachbarfeld ohne NPC -- fuer die Gegenprobe (Z. 279).
Vector2i TestLocationGreetingBlankLine::_find_empty_direction(Ref<Node> scene) {
    Variant map_data = invoke(scene, "get_map_data"_s);
    if (map_data == nullptr) {
        return Vector2i::ZERO;
    }
    Vector2i origin = prop(invoke(scene, "get_player"_s), "map_position"_s).to<Vector2i>();
    for (Vector2i direction : array_of<Vector2i>({Vector2i::UP, Vector2i::DOWN, Vector2i::LEFT, Vector2i::RIGHT})) {
        if (invoke(map_data, "get_npc_at"_s, origin + direction).to<Dictionary>().is_empty()) {
            return direction;
        }
    }
    return Vector2i::ZERO;
}

// Die zwei Kartenklassen fuehren ihre NPC verschieden (CityMapData ueber
// Laufzeitzustaende, LocationMapData ueber eine Positionsliste). Beide
// beantworten aber `get_npc_at()`, also wird die Karte damit abgesucht.
Vector2i TestLocationGreetingBlankLine::_find_talkable_npc(Ref<Node> scene) {
    Variant map_data = invoke(scene, "get_map_data"_s);
    if (map_data == nullptr) {
        return Vector2i(-1, -1);
    }
    for (Int y = 1; y < 60; ++y) {
        for (Int x = 0; x < 60; ++x) {
            Vector2i position = Vector2i(x, y);
            Dictionary npc = invoke(map_data, "get_npc_at"_s, position).to<Dictionary>();
            if (npc.is_empty()) {
                continue;
            }
            // Abweichung Nr. 213: wer keine Rollennummer bekommt, bekommt
            // auch kein Gespraech -- solche NPC fuehren auf Z. 279.
            if (!truthy(npc.get("interaction_supported"_s, true))) {
                continue;
            }
            return position;
        }
    }
    return Vector2i(-1, -1);
}

static const ClassBinder<TestLocationGreetingBlankLine> binder_TestLocationGreetingBlankLine(
    "TestLocationGreetingBlankLine", "res://tests/test_location_greeting_blank_line.gd", [](ClassInfo& c) {
        c.test(
            "test_every_location_puts_a_blank_line_before_the_greeting",
            &TestLocationGreetingBlankLine::test_every_location_puts_a_blank_line_before_the_greeting);
        c.test(
            "test_the_peep_show_hatch_gets_the_same_blank_line",
            &TestLocationGreetingBlankLine::test_the_peep_show_hatch_gets_the_same_blank_line);
        c.test(
            "test_a_refusal_follows_the_direction_without_a_blank_line",
            &TestLocationGreetingBlankLine::test_a_refusal_follows_the_direction_without_a_blank_line);
    });

}  // namespace ddd
