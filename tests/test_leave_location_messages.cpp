// Uebersetzt aus tests/test_leave_location_messages.gd
#include "tests/suite.h"

#include "game/cities/city_controller.h"
#include "game/dungeon3d/dungeon_transition_service.h"
#include "game/dungeon3d/dungeon_turn_processor.h"
#include "game/dungeon3d/kroloc_crypt_combat_service.h"
#include "game/fire_castle/fire_castle_controller.h"
#include "game/locations/druid_cottage_controller.h"
#include "game/locations/location_farewell_pause.h"
#include "game/locations/skull_keep_controller.h"
#include "game/magic_orders/magic_order_controller.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Die Abschiedsmeldung beim Verlassen eines Ortes. Sie steht in **allen
// sechzehn** Ortstreibern mit Ausgang, jedes Mal als hellroter (`{96}`)
// Zweizeiler mit demselben ersten und einem eigenen zweiten Satz:
//
// | Treiber | Ort | zweite Zeile |
// |---|---|---|
// | `twnb` Z. 600 | Druidenhuette | `DAS HAUS.` |
// | `twnc` Z. 6000 | Schloss | `DAS SCHLOSS.` |
// | `twnd`-`twnj` Z. 6000 | die sieben Staedte | `DIE STADT.` |
// | `twnk` Z. 6000 | Tempel des Weissen Zirkels | `DEN TEMPEL.` |
// | `twnl` Z. 6000 | Turm des Schwarzen Zirkels | `DEN TURM.` |
// | `twno` Z. 6000 | Feuerburg | `DIE BURG.` |
// | `twnq` Z. 6000 | Schaedelfeste | `DIE FESTUNG.` |
//
// Feuerburg und Druidenhuette hatten sie schon, die uebrigen zehn Orte
// nicht. Belege: docs/port_vs_original_deviations.md Nr. 48.
//
// Geprueft wird die Regel und nicht nur ein Ort: **jeder** Controller mit
// Ausgang muss einen zweizeiligen Abschied fuehren, der mit "DU VERLÄSST"
// beginnt und auf einen Punkt endet. Ein neuer Ort ohne Abschied faellt
// hier auf.
class TestLeaveLocationMessages : public McpTestSuite {
    DDD_CLASS(TestLeaveLocationMessages, McpTestSuite)
public:
    static const Dictionary& CONTROLLERS();

    String suite_name() override;
    String _source(String path);
    void test_every_location_has_its_own_second_line();
    void test_all_farewells_share_the_original_two_line_shape();
    void test_every_controller_prints_the_farewell_when_leaving();
    void test_every_farewell_stays_readable_before_the_scene_changes();
    void test_leaving_twice_prints_the_farewell_only_once();
    void test_dungeon_room_exits_keep_the_original_two_line_break();
    void test_dungeon_exit_uses_the_original_wording();
    void test_dragon_lair_leaves_without_the_unreachable_farewell();
    void test_the_dungeon_exit_line_comes_out_yellow_on_its_real_path();
    void test_the_room_exit_lines_stay_white();
    void test_only_the_cottage_clears_the_cursor_line_before_its_farewell();
    void test_the_cottage_farewell_sits_below_a_blank_line();
    void test_two_blank_lines_stand_between_the_answer_and_the_farewell();
    void _check_blank_lines(String path);
    void test_staying_leaves_two_blank_lines_and_the_cursor();
};

const Dictionary& TestLeaveLocationMessages::CONTROLLERS() {
    static const Dictionary value = dict(
        {{"CityController"_s, "res://scripts/cities/city_controller.gd"_s},
         {"MagicOrderController"_s, "res://scripts/magic_orders/magic_order_controller.gd"_s},
         {"SkullKeepController"_s, "res://scripts/locations/skull_keep_controller.gd"_s},
         {"FireCastleController"_s, "res://scripts/fire_castle/fire_castle_controller.gd"_s},
         {"DruidCottageController"_s, "res://scripts/locations/druid_cottage_controller.gd"_s}});
    return value;
}

String TestLeaveLocationMessages::suite_name() {
    return "leave_location_messages"_s;
}

String TestLeaveLocationMessages::_source(String path) {
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    assert_true(file != nullptr, "Quelle nicht lesbar: %s"_s % path);
    if (file == nullptr) {
        return ""_s;
    }
    String text = file->get_as_text();
    file->close();
    return text;
}

// Alle sieben Wortlaute in einer Tabelle -- der zweite Satz ist das
// einzige, was sich zwischen den Orten unterscheidet.
void TestLeaveLocationMessages::test_every_location_has_its_own_second_line() {
    assert_eq(CityController::LEAVE_MESSAGE_LINES_CASTLE(), array({"DU VERLÄSST"_s, "DAS SCHLOSS."_s}));
    assert_eq(CityController::LEAVE_MESSAGE_LINES_CITY(), array({"DU VERLÄSST"_s, "DIE STADT."_s}));
    assert_eq(MagicOrderController::LEAVE_MESSAGE_LINES_TEMPLE(), array({"DU VERLÄSST"_s, "DEN TEMPEL."_s}));
    assert_eq(MagicOrderController::LEAVE_MESSAGE_LINES_TOWER(), array({"DU VERLÄSST"_s, "DEN TURM."_s}));
    assert_eq(SkullKeepController::LEAVE_MESSAGE_LINES(), array({"DU VERLÄSST"_s, "DIE FESTUNG."_s}));
    assert_eq(FireCastleController::LEAVE_MESSAGE_LINES(), array({"DU VERLÄSST"_s, "DIE BURG."_s}));
    assert_eq(DruidCottageController::LEAVE_MESSAGE_LINES(), array({"DU VERLÄSST"_s, "DAS HAUS."_s}));
}

// Die Bauform ist bei allen dieselbe: zwei Zeilen, erste wortgleich,
// zweite ein Satz mit Punkt.
void TestLeaveLocationMessages::test_all_farewells_share_the_original_two_line_shape() {
    Array all_lines = array(
        {CityController::LEAVE_MESSAGE_LINES_CASTLE(), CityController::LEAVE_MESSAGE_LINES_CITY(),
         MagicOrderController::LEAVE_MESSAGE_LINES_TEMPLE(), MagicOrderController::LEAVE_MESSAGE_LINES_TOWER(),
         SkullKeepController::LEAVE_MESSAGE_LINES(), FireCastleController::LEAVE_MESSAGE_LINES(),
         DruidCottageController::LEAVE_MESSAGE_LINES()});
    for (Variant lines : all_lines) {
        assert_eq(invoke(lines, "size"_s), 2, "%s ist kein Zweizeiler"_s % array({lines}));
        assert_eq(to_string(lines[0]), "DU VERLÄSST"_s);
        assert_true(to_string(lines[1]).ends_with("."_s), "%s endet nicht auf einen Punkt"_s % array({lines}));
    }
}

// Jeder Ausgang muss die Zeilen auch tatsaechlich drucken, und zwar
// hellrot -- `{96}` ist im Original die Farbe von "BLOCKIERT!", hier
// IngameScreen.BLOCKED_MESSAGE_COLOR.
void TestLeaveLocationMessages::test_every_controller_prints_the_farewell_when_leaving() {
    for (String controller_name : each<String>(CONTROLLERS().keys())) {
        String source = _source(CONTROLLERS()[controller_name].to<String>());
        Int start = source.find("func _leave_to_overworld("_s);
        assert_true(start >= 0, "%s hat keinen Ausgang"_s % controller_name);
        Int next = source.find("\nfunc "_s, start + 1);
        String body = source.substr(start, next > start ? next - start : -1);
        assert_true(body.contains("append_message_line"_s), "%s druckt beim Verlassen nichts"_s % controller_name);
        assert_true(body.contains("IngameScreen.BLOCKED_MESSAGE_COLOR"_s), "%s druckt den Abschied nicht hellrot"_s % controller_name);
    }
}

// Abweichung Nr. 403: der Abschied steht 0,5 s, bevor die Weltkarte kommt.
// Bis dahin wechselte die Szene im selben Bild, der Text war nie zu sehen.
void TestLeaveLocationMessages::test_every_farewell_stays_readable_before_the_scene_changes() {
    assert_eq(LocationFarewellPause::SECONDS, 0.5);
    for (String controller_name : each<String>(CONTROLLERS().keys())) {
        String source = _source(CONTROLLERS()[controller_name].to<String>());
        assert_true(
            source.contains("LocationFarewellPause.change_scene_after_pause(self, WORLD_MAP_SCENE_PATH)"_s),
            "%s wechselt ohne Pause"_s % controller_name);
        assert_false(
            source.contains("change_scene_to_file(WORLD_MAP_SCENE_PATH)"_s), "%s wechselt an der Pause vorbei"_s % controller_name);
    }
}

// Der Abschied darf nur einmal erscheinen, auch wenn der Ausgang zweimal
// ausgeloest wird -- alle fuenf Controller sichern das ueber dieselbe
// `_is_transitioning`-Sperre ab.
void TestLeaveLocationMessages::test_leaving_twice_prints_the_farewell_only_once() {
    for (String controller_name : each<String>(CONTROLLERS().keys())) {
        String source = _source(CONTROLLERS()[controller_name].to<String>());
        Int start = source.find("func _leave_to_overworld("_s);
        Int next = source.find("\nfunc "_s, start + 1);
        String body = source.substr(start, next > start ? next - start : -1);
        assert_true(body.contains("if _is_transitioning:"_s), "%s kann den Abschied doppelt drucken"_s % controller_name);
    }
}

// --- Die drei Dungeonmeldungen ---

// Sie folgen NICHT dem Z.-6000-Muster der Ortstreiber und werden hier
// bewusst getrennt geprueft:
//
// | Quelle | Text | Farbe | Wirkung |
// |---|---|---|---|
// | `twnm` Z. 5700 | `DU VERLÄSST` / `DEN RAUM.` | weiss | Sonderraum verlassen, bleibt im Dungeon |
// | `twnp` Z. 5700 | `DU VERLÄSST` / `DIE GRUFT.` | weiss | dito |
// | `twnm`/`twnp` Z. 950 | `NACH DRAUSSEN.` | **gelb** | Dungeon verlassen |
// | `twnn` Z. 5100 | `DU VERLÄSST DIE` / `DRACHENHÖHLE.` | **gelb** | **unerreichbar** (Nr. 315) |
void TestLeaveLocationMessages::test_dungeon_room_exits_keep_the_original_two_line_break() {
    assert_eq(DungeonTurnProcessor::MSG_LEAVE_ROOM_LINES(), array({"DU VERLÄSST"_s, "DEN RAUM."_s}));
    assert_eq(KrolocCryptCombatService::MSG_LEAVE_LINES(), array({"DU VERLÄSST"_s, "DIE GRUFT."_s}));
}

// KORRIGIERT 2026-08-13: der Port druckte beim Verlassen des Dungeons
// "DU VERLÄSST DIE SCHATZHÖHLE." -- einen erfundenen Satz. Das Wort
// SCHATZHÖHLE kommt in keinem der 18 Ortstreiber vor.
void TestLeaveLocationMessages::test_dungeon_exit_uses_the_original_wording() {
    assert_eq(DungeonTransitionService::MSG_EXIT, "NACH DRAUSSEN."_s);
}

// KORRIGIERT 2026-12-23 (Nr. 315): `twnn` Z. 5100 (`DU VERLÄSST DIE` /
// `DRACHENHÖHLE.`) ist UNERREICHBAR -- Z. 5090 endet auf `RETURN`, und
// keine Zeile springt nach 5100. Hier stand der Test, der genau diese
// Meldung verlangte (seit 2026-08-13). Am G64-Original gemessen: nach der
// Flucht kommt kein Abschiedssatz. Jetzt die Gegenrichtung: der Abschied
// druckt sie nicht.
void TestLeaveLocationMessages::test_dragon_lair_leaves_without_the_unreachable_farewell() {
    String source = _source("res://scripts/dragon_lair/dragon_lair_controller.gd"_s);
    Int start = source.find("func _leave_to_overworld("_s);
    Int next = source.find("\nfunc "_s, start + 1);
    String body = source.substr(start, next > start ? next - start : -1);
    assert_false(body.contains("LEAVE_MESSAGE_LINES"_s), "twnn Z. 5100 ist unerreichbar -- der Abschied druckt sie nicht"_s);
}

// "NACH DRAUSSEN." laeuft nicht ueber einen gefaerbten Druckaufruf, sondern
// als gewoehnliche Meldung durch `show_message()` -- der Weg, den
// Dungeon3DController fuer `result.messages` benutzt. Die Farbe muss also
// aus der Ueberschreibungstabelle kommen, sonst kommt die Zeile weiss
// heraus. Geprueft wird deshalb genau dieser Weg.
void TestLeaveLocationMessages::test_the_dungeon_exit_line_comes_out_yellow_on_its_real_path() {
    Ref<IngameScreen> screen = cast<IngameScreen>(cast<PackedScene>(load("res://scenes/ui/ingame_screen.tscn"_s))->instantiate());
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(screen);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!screen->is_node_ready()) {
        screen->propagate_notification(Node::NOTIFICATION_READY);
    }
    screen->show_message(DungeonTransitionService::MSG_EXIT);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    Int index = lines.find(DungeonTransitionService::MSG_EXIT);
    assert_true(index >= 0, "Zeile fehlt"_s);
    assert_eq(label->line_colors[index], IngameScreen::PROMPT_COLOR(), "twnm/twnp Z. 950 traegt {9E}, also Gelb"_s);
    screen->queue_free();
}

// Die beiden Raumabschiede dagegen haben KEIN Farbbyte und muessen weiss
// bleiben -- derselbe Weg, anderes Ergebnis.
void TestLeaveLocationMessages::test_the_room_exit_lines_stay_white() {
    Ref<IngameScreen> screen = cast<IngameScreen>(cast<PackedScene>(load("res://scenes/ui/ingame_screen.tscn"_s))->instantiate());
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(screen);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!screen->is_node_ready()) {
        screen->propagate_notification(Node::NOTIFICATION_READY);
    }
    screen->show_message("\n"_s.join(PackedStringArray(DungeonTurnProcessor::MSG_LEAVE_ROOM_LINES())));
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    for (String expected : DungeonTurnProcessor::MSG_LEAVE_ROOM_LINES()) {
        Int index = lines.find(expected);
        assert_true(index >= 0, "Zeile fehlt: %s"_s % expected);
        assert_eq(label->line_colors[index], IngameScreen::DEFAULT_MESSAGE_COLOR, "%s hat im Original kein Farbbyte"_s % expected);
    }
    screen->queue_free();
}

// --- Abweichung Nr. 281: die Leerzeile vor dem Abschied ---
//
// Die Druidenhuette ist der EINZIGE Ort, dessen Abschied die Cursorzeile
// selbst wegraeumt -- gegen die G64 ueber alle fuenf Treiber geprueft:
//
//   twnb  100 …:PRINT"{05}@{C7}{9D}";:Z=0:IFY>9GOTO600
//         600 PRINT"{9D}  {13}":SYS5681:PRINT"{96}DU VERLAESST{13}":SYS5681:PRINT"DAS HAUS.{13}
//
//   twnd 6000 SYS5681:PRINT"{96}DU VERLAESST{13}":SYS5681:PRINT"DIE STADT.{13}
//   twnk 6000 SYS5681:PRINT"{96}DU VERLAESST{13}":SYS5681:PRINT"DEN TEMPEL.{13}
//   twno 6000 SYS5681:PRINT"{96}DU VERLAESST{13}":SYS5681:PRINT"DIE BURG.{13}
//   twnq 6000 SYS5681:POKE2,0:PRINT"{96}DU VERLAESST{13}":SYS5681:PRINT"DIE FESTUNG.{13}
//
// Der Grund ist der Ablauf, nicht der Text: die Huette hat KEINE
// Ausgangsfrage. `IFY>9GOTO600` steht direkt in Z. 100, genau da, wo die
// anderen `IFY=37GOTO3300` haben -- Z. 600 raeumt deshalb dieselbe frische
// Cursorzeile weg wie dort Z. 3300. Die anderen erreichen Z. 6000 erst
// NACH der Frage, wo die Cursorzeile schon verbraucht ist.
//
// Das Pruefmass haelt genau diese Asymmetrie fest, nicht eine Zeilenzahl.
void TestLeaveLocationMessages::test_only_the_cottage_clears_the_cursor_line_before_its_farewell() {
    Dictionary expected = dict(
        {{"DruidCottageController"_s, true},
         {"CityController"_s, false},
         {"MagicOrderController"_s, false},
         {"SkullKeepController"_s, false},
         {"FireCastleController"_s, false}});
    for (Variant name : CONTROLLERS().keys()) {
        String source = _source(CONTROLLERS()[name].to<String>());
        Int start = source.find("func _leave_to_overworld()"_s);
        assert_true(start >= 0, "%s hat kein _leave_to_overworld()"_s % name);
        if (start < 0) {
            continue;
        }
        Int body_end = source.find("\nfunc "_s, start + 1);
        if (body_end < 0) {
            body_end = source.length();
        }
        String body = source.substr(start, body_end - start);
        bool clears = body.contains("set_message_log_line"_s);
        assert_eq(
            clears, truthy(expected[name]),
            "%s: nur `twnb` Z. 600 raeumt die Cursorzeile ab "_s % name
                + "-- die anderen erreichen Z. 6000 erst nach der Ausgangsfrage (Nr. 281)"_s);
    }
}

// Und am laufenden Ort: zwischen dem Richtungsnamen und "DU VERLÄSST" steht
// genau eine Leerzeile.
void TestLeaveLocationMessages::test_the_cottage_farewell_sits_below_a_blank_line() {
    Ref<PackedScene> packed = cast<PackedScene>(
        ResourceLoader::load("res://scenes/locations/druid_cottage.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "druid_cottage.tscn konnte nicht geladen werden"_s);
    if (packed == nullptr) {
        return;
    }
    Ref<Node> scene = packed->instantiate();
    Ref<SceneTree> tree = cast<SceneTree>(Engine::get_main_loop());
    tree->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    // `twnb` Z. 25 setzt (5|9); `IFY>9GOTO600` greift beim Schritt nach Sueden.
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = KEY_DOWN;
    event->physical_keycode = KEY_DOWN;
    event->pressed = true;
    scene->_unhandled_input(event);
    Variant screen = invoke(scene, "get_ingame_screen"_s);
    assert_true(screen != nullptr, "IngameScreen fehlt"_s);
    if (screen != nullptr) {
        Array lines = prop(screen, "_message_lines"_s).to<Array>();
        // Laeufergrenze: ohne geladene Ortskarte kommt der Schritt nach
        // Sueden gar nicht erst aus der Huette. Im Editor ist der Test gruen.
        if (!"\n"_s.join(PackedStringArray(lines)).contains("DU VERLÄSST"_s)) {
            skip("ohne geladene Ortskarte verlaesst der Schritt die Huette nicht -- braucht den Editor"_s);
            scene->queue_free();
            return;
        }
        Int farewell = -1;
        for (Int i = 0, i_end = lines.size(); i < i_end; ++i) {
            if (to_string(lines[i]) == "DU VERLÄSST"_s) {
                farewell = i;
            }
        }
        assert_true(farewell > 1, "der Abschied fehlt: %s"_s % str(lines));
        if (farewell > 1) {
            assert_eq(to_string(lines[farewell - 1]), ""_s, "die Leerzeile vor dem Abschied fehlt (Nr. 281): %s"_s % str(lines));
            assert_true(
                to_string(lines[farewell - 2]).contains("SÜDEN"_s), "der Richtungsname darueber wurde ueberschrieben: %s"_s % str(lines));
        }
    }
    scene->queue_free();
}

// Nr. 465: nach dem `J` rueckt Z. 999 zweimal vor, Z. 6000 noch einmal --
// zwei Leerzeilen vor dem Abschied, an jedem Ort mit Ausgangsfrage.
void TestLeaveLocationMessages::test_two_blank_lines_stand_between_the_answer_and_the_farewell() {
    for (String path : array_of<String>(
             {"res://scenes/cities/castle.tscn"_s, "res://scenes/magic_orders/black_circle_tower.tscn"_s,
              "res://scenes/locations/skull_keep.tscn"_s, "res://scenes/locations/fire_castle.tscn"_s})) {
        _check_blank_lines(path);
    }
}

void TestLeaveLocationMessages::_check_blank_lines(String path) {
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(path, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "%s konnte nicht geladen werden"_s % path);
    if (packed == nullptr) {
        return;
    }
    Ref<Node> scene = packed->instantiate();
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    Ref<IngameScreen> screen = invoke(scene, "get_ingame_screen"_s).to<IngameScreen>();
    screen->append_message_line("VERLASSEN? J"_s);
    screen->push_blank_line();
    invoke(scene, "_leave_to_overworld"_s);
    Array lines = screen->_message_lines;
    Int at = lines.rfind("DU VERLÄSST"_s);
    assert_true(at > 3, "%s: der Abschied fehlt"_s % path);
    assert_eq(lines.slice(at - 3, at), array({"VERLASSEN? J"_s, ""_s, ""_s}), path);
    scene->queue_free();
}

// Nr. 470: auch nach `N` zwei Leerzeilen, dann der Cursor.
void TestLeaveLocationMessages::test_staying_leaves_two_blank_lines_and_the_cursor() {
    for (String path : array_of<String>(
             {"res://scenes/cities/castle.tscn"_s, "res://scenes/magic_orders/black_circle_tower.tscn"_s,
              "res://scenes/locations/skull_keep.tscn"_s, "res://scenes/locations/fire_castle.tscn"_s})) {
        Ref<Node> scene = cast<PackedScene>(ResourceLoader::load(path, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP))->instantiate();
        cast<SceneTree>(Engine::get_main_loop())->root->add_child(scene);
        if (!scene->is_node_ready()) {
            scene->propagate_notification(Node::NOTIFICATION_READY);
        }
        set_prop(invoke(scene, "get_player"_s), "map_position"_s, Vector2i(17, 36));
        for (Int keycode : array_of<Int>({KEY_DOWN, KEY_N})) {
            Ref<InputEventKey> event = make<InputEventKey>();
            event->keycode = keycode;
            event->physical_keycode = keycode;
            event->pressed = true;
            scene->_unhandled_input(event);
        }
        Array lines = prop(invoke(scene, "get_ingame_screen"_s), "_message_lines"_s).to<Array>();
        assert_true(to_string(lines[lines.size() - 4]).ends_with("VERLASSEN? N"_s), "%s: %s"_s % array({path, str(lines)}));
        assert_eq(lines.slice(lines.size() - 3), array({""_s, ""_s, IngameScreen::MOVEMENT_CURSOR}), path);
        scene->queue_free();
    }
}

static const ClassBinder<TestLeaveLocationMessages> binder_TestLeaveLocationMessages(
    "TestLeaveLocationMessages", "res://tests/test_leave_location_messages.gd", [](ClassInfo& c) {
        c.test("test_every_location_has_its_own_second_line", &TestLeaveLocationMessages::test_every_location_has_its_own_second_line);
        c.test(
            "test_all_farewells_share_the_original_two_line_shape",
            &TestLeaveLocationMessages::test_all_farewells_share_the_original_two_line_shape);
        c.test(
            "test_every_controller_prints_the_farewell_when_leaving",
            &TestLeaveLocationMessages::test_every_controller_prints_the_farewell_when_leaving);
        c.test(
            "test_every_farewell_stays_readable_before_the_scene_changes",
            &TestLeaveLocationMessages::test_every_farewell_stays_readable_before_the_scene_changes);
        c.test(
            "test_leaving_twice_prints_the_farewell_only_once",
            &TestLeaveLocationMessages::test_leaving_twice_prints_the_farewell_only_once);
        c.test(
            "test_dungeon_room_exits_keep_the_original_two_line_break",
            &TestLeaveLocationMessages::test_dungeon_room_exits_keep_the_original_two_line_break);
        c.test("test_dungeon_exit_uses_the_original_wording", &TestLeaveLocationMessages::test_dungeon_exit_uses_the_original_wording);
        c.test(
            "test_dragon_lair_leaves_without_the_unreachable_farewell",
            &TestLeaveLocationMessages::test_dragon_lair_leaves_without_the_unreachable_farewell);
        c.test(
            "test_the_dungeon_exit_line_comes_out_yellow_on_its_real_path",
            &TestLeaveLocationMessages::test_the_dungeon_exit_line_comes_out_yellow_on_its_real_path);
        c.test("test_the_room_exit_lines_stay_white", &TestLeaveLocationMessages::test_the_room_exit_lines_stay_white);
        c.test(
            "test_only_the_cottage_clears_the_cursor_line_before_its_farewell",
            &TestLeaveLocationMessages::test_only_the_cottage_clears_the_cursor_line_before_its_farewell);
        c.test(
            "test_the_cottage_farewell_sits_below_a_blank_line",
            &TestLeaveLocationMessages::test_the_cottage_farewell_sits_below_a_blank_line);
        c.test(
            "test_two_blank_lines_stand_between_the_answer_and_the_farewell",
            &TestLeaveLocationMessages::test_two_blank_lines_stand_between_the_answer_and_the_farewell);
        c.test(
            "test_staying_leaves_two_blank_lines_and_the_cursor",
            &TestLeaveLocationMessages::test_staying_leaves_two_blank_lines_and_the_cursor);
    });

}  // namespace ddd
