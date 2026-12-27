// Uebersetzt aus tests/test_world_location_entry_announcement.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/locations/location_farewell_pause.h"
#include "game/locations/location_registry.h"
#include "game/map/world_map_view.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Die Ortsansage beim Betreten (`ddd.twna.prg` Z. 391-416, byte-genau aus dem
// PRG detokenisiert -- siehe docs/location_entry_analysis.md Abschnitt 5.1).
//
// ```
// 391 NEXT:PRINT"BETRETE ";:IFPEEK(2)=14GOTO401
// 400 PRINT"{9D}{9D}{9D}{9D}{9D}{9D}{9D}{9D}";:GOTO33
// 401 PRINT"HÜTTE{13}":POKE2,1
// 408 SYS5681:PRINT"DRACHENHORT{13}":POKE2,13:GOTO402
// 410 PRINT"STADT{9E}{13}":SYS5681:IF...THENPRINT"*** TRISDIC ***{13}"
// ```
//
// Geprueft wird genau das, was der Spieler sieht: an welcher Zeile die Ansage
// haengt, wann die Ortsart eine eigene Zeile bekommt, welches Schild in
// welcher Farbe darunter steht -- und dass eine Kachel ohne Ort auf die
// Sammelantwort "WIE BITTE..?" zurueckfaellt.
class TestWorldLocationEntryAnnouncement : public McpTestSuite {
    DDD_CLASS(TestWorldLocationEntryAnnouncement, McpTestSuite)
public:
    // Weltkoordinaten, alle gegen data/maps/world_map.json geprueft (die
    // Original-Literale liegen um x+3 daneben, siehe LocationRegistry).
    static constexpr Vector2i DRUID_COTTAGE = Vector2i(64, 89);
    static constexpr Vector2i TRISDIC = Vector2i(79, 49);
    static constexpr Vector2i DAMRASKAN = Vector2i(101, 58);
    static constexpr Vector2i DRAGON_LAIR = Vector2i(130, 99);
    static constexpr Vector2i SKULL_KEEP = Vector2i(118, 138);

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    Ref<WorldMapView> _load_world_scene();
    void _cleanup(Ref<WorldMapView> scene);
    void _press_b(Ref<WorldMapView> scene);
    Ref<DddBitmapLabel> _message_label(Ref<WorldMapView> scene);
    PackedStringArray _message_lines(Ref<WorldMapView> scene);
    String _line_from_bottom(Ref<WorldMapView> scene, Int offset);
    Ref<WorldMapView> _enter_at(Vector2i position);
    void test_cottage_announcement_hangs_on_the_cursor_line();
    void test_town_announcement_prints_the_sign_on_its_own_line();
    void test_town_sign_is_yellow_and_the_line_above_is_not();
    void test_damraskan_sign_follows_the_later_edition();
    void test_dragon_lair_kind_gets_its_own_line();
    void test_skull_keep_kind_gets_its_own_line();
    void test_no_fresh_cursor_line_follows_the_announcement();
    void test_a_tile_without_a_location_falls_back_to_the_generic_answer();
    void test_all_seven_town_signs_match_the_original_literals();
    void test_every_location_tile_names_its_kind();
    void test_the_scene_change_waits_for_the_measured_delay();
    void test_entering_waits_as_long_as_leaving();
    void test_a_plain_tile_has_no_entry_kind();
};

String TestWorldLocationEntryAnnouncement::suite_name() {
    return "world_location_entry_announcement"_s;
}

Ref<SceneTree> TestWorldLocationEntryAnnouncement::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestWorldLocationEntryAnnouncement::_game_state() {
    Ref<SceneTree> tree = _scene_tree();
    if (tree == nullptr) {
        return nullptr;
    }
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        return existing;
    }
    _created_game_state = make<GameStateData>();
    _created_game_state->name = "GameState"_s;
    tree->root->add_child(_created_game_state);
    return _created_game_state;
}

// Der Platzhaltercharakter hungert sonst in jedem Zug los und schiebt eigene
// Zeilen ins Fenster (siehe [[feedback_the_default_character_starves]]).
Ref<GameStateData> TestWorldLocationEntryAnnouncement::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    state->begin_new_game();
    state->character->food = 99;
    return state;
}

Ref<WorldMapView> TestWorldLocationEntryAnnouncement::_load_world_scene() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/map/world_map.tscn"_s));
    assert_true(packed_scene != nullptr, "world_map.tscn konnte nicht geladen werden"_s);
    Ref<WorldMapView> scene = cast<WorldMapView>(packed_scene->instantiate());
    assert_true(scene != nullptr, "world_map.tscn hat kein WorldMapView-Skript"_s);
    // Ohne die Wartezeit laeuft der Szenenwechsel synchron durch -- in Tests
    // ist er ohnehin wirkungslos (siehe _perform_scene_transition()), aber so
    // bleibt kein Timer stehen.
    scene->location_entry_delay_seconds = 0.0;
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
    return scene;
}

void TestWorldLocationEntryAnnouncement::_cleanup(Ref<WorldMapView> scene) {
    if (scene != nullptr) {
        scene->queue_free();
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

void TestWorldLocationEntryAnnouncement::_press_b(Ref<WorldMapView> scene) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = KEY_B;
    event->physical_keycode = KEY_B;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

Ref<DddBitmapLabel> TestWorldLocationEntryAnnouncement::_message_label(Ref<WorldMapView> scene) {
    return cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
}

PackedStringArray TestWorldLocationEntryAnnouncement::_message_lines(Ref<WorldMapView> scene) {
    return _message_label(scene)->text.split("\n"_s);
}

// Die unterste beschriebene Zeile und die darueber -- das Fenster ist oben mit
// Leerzeilen aufgefuellt, gezaehlt wird deshalb von unten.
String TestWorldLocationEntryAnnouncement::_line_from_bottom(Ref<WorldMapView> scene, Int offset) {
    PackedStringArray lines = _message_lines(scene);
    return lines[lines.size() - 1 - offset];
}

Ref<WorldMapView> TestWorldLocationEntryAnnouncement::_enter_at(Vector2i position) {
    Ref<GameStateData> state = _reset_state();
    state->player_map_position = position;
    Ref<WorldMapView> scene = _load_world_scene();
    _press_b(scene);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_ENTERED);
    return scene;
}

// Z. 391 + 401: "BETRETE " und die Ortsart stehen in EINER Zeile, und zwar in
// der stehenden Cursorzeile aus Z. 9 -- vor Z. 391 steht kein `SYS5681`.
void TestWorldLocationEntryAnnouncement::test_cottage_announcement_hangs_on_the_cursor_line() {
    Ref<WorldMapView> scene = _enter_at(DRUID_COTTAGE);
    assert_eq(_line_from_bottom(scene, 0), "%sBETRETE HÜTTE"_s % IngameScreen::MOVEMENT_CURSOR);
    _cleanup(scene);
}

// Z. 410: die Stadt nennt nur die Gattung, ihr Eigenname steht als Schild
// darunter -- eingeleitet durch das `SYS5681` in derselben Zeile.
void TestWorldLocationEntryAnnouncement::test_town_announcement_prints_the_sign_on_its_own_line() {
    Ref<WorldMapView> scene = _enter_at(TRISDIC);
    assert_eq(_line_from_bottom(scene, 1), "%sBETRETE STADT"_s % IngameScreen::MOVEMENT_CURSOR);
    assert_eq(_line_from_bottom(scene, 0), "*** TRISDIC ***"_s);
    _cleanup(scene);
}

// Das `{9E}` am Ende von Z. 410 steht HINTER "STADT" und faerbt deshalb erst
// das Schild gelb (eine PETSCII-Farbe gilt bis zur naechsten).
void TestWorldLocationEntryAnnouncement::test_town_sign_is_yellow_and_the_line_above_is_not() {
    Ref<WorldMapView> scene = _enter_at(TRISDIC);
    Ref<DddBitmapLabel> label = _message_label(scene);
    Int last = label->line_colors.size() - 1;
    assert_eq(label->line_colors[last], IngameScreen::YELLOW_MESSAGE_COLOR());
    assert_eq(label->line_colors[last - 1], IngameScreen::DEFAULT_MESSAGE_COLOR);
    _cleanup(scene);
}

// Z. 415: Damraskan hat nur zwei Sterne je Seite -- das Schild fuellt NICHT
// durchgaengig auf 16 Zeichen auf. Die Schreibweise folgt seit Abweichung
// Nr. 171 der G64 (Referenzauflage: MADRASKAN); beide sind 15 Zeichen lang,
// an der Sternzahl aendert sich also nichts.
void TestWorldLocationEntryAnnouncement::test_damraskan_sign_follows_the_later_edition() {
    Ref<WorldMapView> scene = _enter_at(DAMRASKAN);
    assert_eq(_line_from_bottom(scene, 0), "** DAMRASKAN **"_s);
    _cleanup(scene);
}

// Z. 408: "BETRETE DRACHENHORT" waeren 19 Zeichen -- das Original setzt
// deshalb ein `SYS5681` davor und gibt der Ortsart eine eigene Zeile. Das
// Leerzeichen von "BETRETE " bleibt am Ende der ersten stehen.
void TestWorldLocationEntryAnnouncement::test_dragon_lair_kind_gets_its_own_line() {
    Ref<WorldMapView> scene = _enter_at(DRAGON_LAIR);
    assert_eq(_line_from_bottom(scene, 1), "%sBETRETE "_s % IngameScreen::MOVEMENT_CURSOR);
    assert_eq(_line_from_bottom(scene, 0), "DRACHENHORT"_s);
    _cleanup(scene);
}

// Z. 409, derselbe Fall wie der Drachenhort.
void TestWorldLocationEntryAnnouncement::test_skull_keep_kind_gets_its_own_line() {
    Ref<WorldMapView> scene = _enter_at(SKULL_KEEP);
    assert_eq(_line_from_bottom(scene, 0), "SCHÄDELFESTE"_s);
    _cleanup(scene);
}

// Z. 402 laedt nach der Ansage nach -- die Hauptschleife und damit der
// naechste Cursor werden nie wieder erreicht.
void TestWorldLocationEntryAnnouncement::test_no_fresh_cursor_line_follows_the_announcement() {
    Ref<WorldMapView> scene = _enter_at(DRUID_COTTAGE);
    assert_true(
        !_line_from_bottom(scene, 0).begins_with(IngameScreen::MOVEMENT_CURSOR) || _line_from_bottom(scene, 0).length() > 1,
        "Nach der Ansage darf keine leere Cursorzeile mehr folgen"_s);
    assert_eq(_line_from_bottom(scene, 0), "%sBETRETE HÜTTE"_s % IngameScreen::MOVEMENT_CURSOR);
    _cleanup(scene);
}

// Z. 400 nimmt "BETRETE " mit acht `{9D}` wieder zurueck und springt auf
// Z. 33. Auf einer Kachel ohne Ort bleibt also nur die Sammelantwort stehen.
void TestWorldLocationEntryAnnouncement::test_a_tile_without_a_location_falls_back_to_the_generic_answer() {
    Ref<GameStateData> state = _reset_state();
    // Feld direkt neben der Druidenhuette, kartenverifiziert kein Ortstile.
    state->player_map_position = Vector2i(64, 88);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_b(scene);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_NOT_A_LOCATION);
    assert_eq(_line_from_bottom(scene, 1), "%s%s"_s % array({IngameScreen::MOVEMENT_CURSOR, WorldMapView::UNKNOWN_COMMAND_TEXT()}));
    _cleanup(scene);
}

// Die Schilder aus Z. 410-416, Sternzahl abgezaehlt statt gerundet: vier
// Staedte sind 16 Zeichen breit, drei nur 15.
void TestWorldLocationEntryAnnouncement::test_all_seven_town_signs_match_the_original_literals() {
    Dictionary expected = dict(
        {{Vector2i(79, 49), "*** TRISDIC ***"_s},
         {Vector2i(45, 36), "*** WORTHAL ***"_s},
         {Vector2i(22, 46), "****  GAHT  ****"_s},
         {Vector2i(28, 113), "***  ACKBAH  ***"_s},
         {Vector2i(9, 61), "***  MUBRAK  ***"_s},
         {Vector2i(101, 58), "** DAMRASKAN **"_s},
         {Vector2i(105, 25), "***  MUSPEL  ***"_s}});
    for (Vector2i position : each<Vector2i>(expected.keys())) {
        Ref<LocationRegistry::LookupResult> lookup = LocationRegistry::lookup(12, position);
        assert_eq(lookup->entry_kind, LocationRegistry::ENTRY_KIND_TOWN);
        assert_eq(lookup->entry_sign, expected[position]);
        assert_true(
            lookup->entry_sign.length() <= IngameScreen::MESSAGE_LOG_LINE_WIDTH,
            "Ein Schild passt nicht ins Textfenster: %s"_s % lookup->entry_sign);
    }
}

// Jede Ortskachel 12..19 nennt eine Ortsart; nur die beiden langen bekommen
// eine eigene Zeile (Z. 408/409).
void TestWorldLocationEntryAnnouncement::test_every_location_tile_names_its_kind() {
    Array cases = array(
        {array({14, DRUID_COTTAGE, LocationRegistry::ENTRY_KIND_COTTAGE, false}),
         array({13, Vector2i(0, 0), LocationRegistry::ENTRY_KIND_CASTLE, false}),
         array({12, TRISDIC, LocationRegistry::ENTRY_KIND_TOWN, false}),
         array({16, Vector2i(0, 0), LocationRegistry::ENTRY_KIND_TEMPLE, false}),
         array({15, Vector2i(0, 0), LocationRegistry::ENTRY_KIND_TOWER, false}),
         array({19, Vector2i(31, 137), LocationRegistry::ENTRY_KIND_CAVE, false}),
         array({19, DRAGON_LAIR, LocationRegistry::ENTRY_KIND_DRAGON_LAIR, true}),
         array({18, Vector2i(85, 116), LocationRegistry::ENTRY_KIND_KEEP, false}),
         array({18, Vector2i(108, 14), LocationRegistry::ENTRY_KIND_KEEP, false}),
         array({17, SKULL_KEEP, LocationRegistry::ENTRY_KIND_SKULL_KEEP, true})});
    for (Array entry : each<Array>(cases)) {
        Ref<LocationRegistry::LookupResult> lookup = LocationRegistry::lookup(to_int(entry[0]), entry[1].to<Vector2i>());
        assert_eq(lookup->entry_kind, to_string(entry[2]), "Kachel %s"_s % entry[0]);
        assert_eq(lookup->entry_kind_on_own_line, truthy(entry[3]), "Zeilenaufteilung von Kachel %s"_s % entry[0]);
    }
}

// Z. 402 `FORI=0TO2E3:NEXT`: der Szenenwechsel haengt an einem Timer von
// 124 Jiffies, nicht am selben Frame -- sonst waere die Ansage unsichtbar.
// Das Ablaufen selbst ist hier nicht pruefbar (der Runner ruft Testmethoden
// ohne `await` auf), belegt wird die Verdrahtung.
void TestWorldLocationEntryAnnouncement::test_the_scene_change_waits_for_the_measured_delay() {
    Ref<GameStateData> state = _reset_state();
    state->player_map_position = DRUID_COTTAGE;
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/map/world_map.tscn"_s));
    Ref<WorldMapView> scene = cast<WorldMapView>(packed_scene->instantiate());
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
    _press_b(scene);
    assert_eq(scene->last_enter_result, WorldMapView::ENTER_RESULT_ENTERED);
    Ref<SceneTreeTimer> timer = scene->get_pending_entry_timer();
    assert_true(timer != nullptr, "Nach der Ansage muss ein Wartetimer laufen"_s);
    assert_true(
        timer->time_left > 0.0 && timer->time_left <= WorldMapView::ENTER_ANNOUNCEMENT_DELAY_SECONDS,
        "Restzeit %s passt nicht zu den gemessenen 124 Jiffies"_s % timer->time_left);
    assert_eq(timer->timeout.get_connections().size(), 1);
    _cleanup(scene);
}

// Das Original wartet hier 126,137 Jiffies (Nr. 245). Der Port wartet bewusst
// kuerzer: 0,5 s, so lange wie beim Verlassen (Abweichung Nr. 403).
void TestWorldLocationEntryAnnouncement::test_entering_waits_as_long_as_leaving() {
    assert_eq(WorldMapView::ENTER_ANNOUNCEMENT_DELAY_SECONDS, 0.5);
    assert_eq(WorldMapView::ENTER_ANNOUNCEMENT_DELAY_SECONDS, LocationFarewellPause::SECONDS);
}

// Eine Kachel ohne Ort liefert gar keine Ortsart -- Z. 400 druckt nichts.
void TestWorldLocationEntryAnnouncement::test_a_plain_tile_has_no_entry_kind() {
    Ref<LocationRegistry::LookupResult> lookup = LocationRegistry::lookup(1, Vector2i(64, 88));
    assert_false(lookup->is_location_tile);
    assert_eq(lookup->entry_kind, ""_s);
    assert_eq(lookup->entry_sign, ""_s);
}

static const ClassBinder<TestWorldLocationEntryAnnouncement> binder_TestWorldLocationEntryAnnouncement(
    "TestWorldLocationEntryAnnouncement", "res://tests/test_world_location_entry_announcement.gd", [](ClassInfo& c) {
        c.test(
            "test_cottage_announcement_hangs_on_the_cursor_line",
            &TestWorldLocationEntryAnnouncement::test_cottage_announcement_hangs_on_the_cursor_line);
        c.test(
            "test_town_announcement_prints_the_sign_on_its_own_line",
            &TestWorldLocationEntryAnnouncement::test_town_announcement_prints_the_sign_on_its_own_line);
        c.test(
            "test_town_sign_is_yellow_and_the_line_above_is_not",
            &TestWorldLocationEntryAnnouncement::test_town_sign_is_yellow_and_the_line_above_is_not);
        c.test(
            "test_damraskan_sign_follows_the_later_edition",
            &TestWorldLocationEntryAnnouncement::test_damraskan_sign_follows_the_later_edition);
        c.test("test_dragon_lair_kind_gets_its_own_line", &TestWorldLocationEntryAnnouncement::test_dragon_lair_kind_gets_its_own_line);
        c.test("test_skull_keep_kind_gets_its_own_line", &TestWorldLocationEntryAnnouncement::test_skull_keep_kind_gets_its_own_line);
        c.test(
            "test_no_fresh_cursor_line_follows_the_announcement",
            &TestWorldLocationEntryAnnouncement::test_no_fresh_cursor_line_follows_the_announcement);
        c.test(
            "test_a_tile_without_a_location_falls_back_to_the_generic_answer",
            &TestWorldLocationEntryAnnouncement::test_a_tile_without_a_location_falls_back_to_the_generic_answer);
        c.test(
            "test_all_seven_town_signs_match_the_original_literals",
            &TestWorldLocationEntryAnnouncement::test_all_seven_town_signs_match_the_original_literals);
        c.test("test_every_location_tile_names_its_kind", &TestWorldLocationEntryAnnouncement::test_every_location_tile_names_its_kind);
        c.test(
            "test_the_scene_change_waits_for_the_measured_delay",
            &TestWorldLocationEntryAnnouncement::test_the_scene_change_waits_for_the_measured_delay);
        c.test("test_entering_waits_as_long_as_leaving", &TestWorldLocationEntryAnnouncement::test_entering_waits_as_long_as_leaving);
        c.test("test_a_plain_tile_has_no_entry_kind", &TestWorldLocationEntryAnnouncement::test_a_plain_tile_has_no_entry_kind);
    });

}  // namespace ddd
