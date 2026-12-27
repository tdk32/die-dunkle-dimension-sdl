// Uebersetzt aus tests/test_dungeon_entry_description.gd
#include "tests/suite.h"

#include "game/core/game_state.h"
#include "game/dungeon3d/dungeon_catalog.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Abweichung Nr. 102: die Ortsbeschreibung beim Betreten der beiden
// Ego-3D-Dungeons (`twnm`/`twnp` Z. 20 `GOSUB15000`, Unterprogramm
// Z. 15000/15001) fehlte im Port vollstaendig.
//
//   twnm 15000 SYS5681:PRINT"{9E}DU BIST IN EINEM{13}":SYS5681:PRINT"TIEFEN, FEUCHTEN{13}
//   twnm 15001 SYS5681:PRINT"GANGSYSTEM.{13}":SYS5681:RETURN
//   twnp 15000 SYS5681:PRINT"{9E}DU BIST IN DEN{13}":SYS5681:PRINT"DUNKLEN, FEUCH-{13}
//   twnp 15001 SYS5681:PRINT"TEN GÄNGEN DER{13}":SYS5681:PRINT"BURG.{13}":SYS5681:RETURN
//
// Geprueft wird die REGEL ("jeder Dungeon zeigt beim Betreten SEINE eigene
// Beschreibung, und zwar vor dem Eintrittszug"), nicht eine eingefrorene
// Zeichenkette. Das bewegliche Pruefmass dazu ist
// `test_a_map_without_a_description_prints_nothing()`: eine Karte ohne
// `entry_description_lines` darf gar nichts drucken -- auch keine
// Leerzeile. Ohne diesen Gegenfall waere ein "drucke immer irgendetwas"
// gruen.
class TestDungeonEntryDescription : public McpTestSuite {
    DDD_CLASS(TestDungeonEntryDescription, McpTestSuite)
public:
    static constexpr Int NO_RANDOM_EVENT_DENOMINATOR = Int(1) << 30;

    Ref<GameStateData> _created_game_state;
    Ref<Node> _created_scene;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<Node> _load_dungeon_scene(String scene_path);
    void teardown() override;
    PackedStringArray _message_lines(Ref<Node> ctrl);
    Int _line_index(PackedStringArray lines, String text);
    void test_entering_the_treasure_cave_prints_its_own_description();
    void test_each_dungeon_prints_its_own_description_not_a_shared_one();
    void test_a_blank_line_follows_the_description();
    void test_a_map_without_a_description_prints_nothing();
    void test_the_description_stands_above_the_entry_turn_messages();
    void test_the_entry_has_one_cursor_and_none_above_the_description();
};

String TestDungeonEntryDescription::suite_name() {
    return "dungeon_entry_description"_s;
}

Ref<SceneTree> TestDungeonEntryDescription::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestDungeonEntryDescription::_game_state() {
    Ref<SceneTree> tree = _scene_tree();
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        return existing;
    }
    _created_game_state = make<GameStateData>();
    _created_game_state->name = "GameState"_s;
    tree->root->add_child(_created_game_state);
    return _created_game_state;
}

// CACHE_MODE_IGNORE_DEEP, damit die Szene samt Skripten frisch von der
// Platte kommt -- `load()` liefert im Editor die Vorgaengerfassung und
// misst dann die alte Verdrahtung (siehe Uebergabe 54. Sitzung, 2.4.7).
Ref<Node> TestDungeonEntryDescription::_load_dungeon_scene(String scene_path) {
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(scene_path, "PackedScene"_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "%s konnte nicht geladen werden"_s % scene_path);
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
    _scene_tree()->current_scene = scene;
    _created_scene = scene;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260820);
    set_prop(scene, "_rng"_s, rng);
    // Ausserhalb des Editors hat `_ready()` den Ort schon gestartet.
    if (prop(scene, "_map_data"_s) == nullptr) {
        invoke(scene, "_load_and_start"_s);
    }
    Ref<DungeonMapData> map_data = prop(scene, "_map_data"_s).to<DungeonMapData>();
    assert_true(map_data != nullptr, "Kartendaten muessen nach _load_and_start() vorliegen"_s);
    map_data->encounter_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    map_data->trap_chance_denominator = NO_RANDOM_EVENT_DENOMINATOR;
    return scene;
}

void TestDungeonEntryDescription::teardown() {
    if (_created_scene != nullptr) {
        _created_scene->queue_free();
        _created_scene = nullptr;
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

PackedStringArray TestDungeonEntryDescription::_message_lines(Ref<Node> ctrl) {
    Ref<IngameScreen> screen = prop(ctrl, "_ingame_screen"_s).to<IngameScreen>();
    assert_true(screen != nullptr, "IngameScreen fehlt"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_true(label != nullptr, "MessageLabel fehlt"_s);
    return label->text.split("\n"_s);
}

Int TestDungeonEntryDescription::_line_index(PackedStringArray lines, String text) {
    for (Int i = 0, i_end = lines.size(); i < i_end; ++i) {
        if (lines[i] == text) {
            return i;
        }
    }
    return -1;
}

// Die Regel, Teil 1: die Beschreibung der GELADENEN Karte steht nach dem
// Betreten im Meldungsfenster, Zeile fuer Zeile in der Reihenfolge des
// Originals.
void TestDungeonEntryDescription::test_entering_the_treasure_cave_prints_its_own_description() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    Ref<Node> ctrl = _load_dungeon_scene("res://scenes/dungeon3d/schatzhoehle.tscn"_s);
    TypedArray<String> expected = prop(prop(ctrl, "_map_data"_s), "entry_description_lines"_s).to<TypedArray<String>>();
    assert_false(expected.is_empty(), "Die Schatzhoehle muss eine Eintrittsbeschreibung mitbringen"_s);
    PackedStringArray lines = _message_lines(ctrl);
    Int first = _line_index(lines, expected[0]);
    assert_true(first >= 0, "Erste Beschreibungszeile fehlt im Meldungsfenster: %s"_s % expected[0]);
    for (Int offset = 0, offset_end = expected.size(); offset < offset_end; ++offset) {
        assert_eq(lines[first + offset], expected[offset], "Beschreibungszeile %d steht nicht an ihrer Stelle"_s % offset);
    }
}

// Die Regel, Teil 2: JEDER Dungeon bringt seine eigene mit. Das Pruefmass
// bewegt sich -- waere die Beschreibung fest im Controller verdrahtet,
// stuende in Burg Kroloc der Schatzhoehlentext.
void TestDungeonEntryDescription::test_each_dungeon_prints_its_own_description_not_a_shared_one() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    TypedArray<String> cave_lines = make<DungeonCatalog>()->load_by_id("schatzhoehle"_s)->entry_description_lines;
    TypedArray<String> castle_lines = make<DungeonCatalog>()->load_by_id("kroloc_castle"_s)->entry_description_lines;
    assert_false(cave_lines.is_empty(), "Schatzhoehle ohne Beschreibung"_s);
    assert_false(castle_lines.is_empty(), "Burg Kroloc ohne Beschreibung"_s);
    assert_true(cave_lines != castle_lines, "Beide Dungeons haben denselben Eintrittstext -- im Original nicht"_s);
    Ref<Node> ctrl = _load_dungeon_scene("res://scenes/dungeon3d/kroloc_castle.tscn"_s);
    PackedStringArray lines = _message_lines(ctrl);
    assert_true(_line_index(lines, castle_lines[0]) >= 0, "Burg Kroloc zeigt ihre eigene Beschreibung nicht"_s);
    assert_eq(_line_index(lines, cave_lines[0]), -1, "Burg Kroloc zeigt den Text der Schatzhoehle"_s);
}

// Die Regel, Teil 3: das `SYS5681` hinter dem letzten `PRINT` (Z. 15001)
// laesst eine Leerzeile stehen, bevor der Cursor aus Z. 106 kommt.
void TestDungeonEntryDescription::test_a_blank_line_follows_the_description() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    Ref<Node> ctrl = _load_dungeon_scene("res://scenes/dungeon3d/schatzhoehle.tscn"_s);
    TypedArray<String> expected = prop(prop(ctrl, "_map_data"_s), "entry_description_lines"_s).to<TypedArray<String>>();
    PackedStringArray lines = _message_lines(ctrl);
    Int last = _line_index(lines, expected[expected.size() - 1]);
    assert_true(last >= 0, "Letzte Beschreibungszeile fehlt"_s);
    assert_true(last + 1 < lines.size(), "Hinter der Beschreibung steht gar nichts mehr"_s);
    assert_eq(lines[last + 1], ""_s, "Zwischen Beschreibung und Cursor fehlt die Leerzeile aus Z. 15001"_s);
}

// Bewegliches Pruefmass: ohne Beschreibung darf NICHTS gedruckt werden --
// weder Text noch die Leerzeile. Eine Umsetzung, die pauschal eine
// Leerzeile schiebt, wird hier rot.
void TestDungeonEntryDescription::test_a_map_without_a_description_prints_nothing() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    Ref<Node> ctrl = _load_dungeon_scene("res://scenes/dungeon3d/schatzhoehle.tscn"_s);
    PackedStringArray before = _message_lines(ctrl);
    set_prop(prop(ctrl, "_map_data"_s), "entry_description_lines"_s, TypedArray<String>());
    invoke(ctrl, "_show_entry_description"_s);
    PackedStringArray after = _message_lines(ctrl);
    assert_eq(after, before, "Eine Karte ohne Eintrittsbeschreibung darf das Meldungsfenster nicht anfassen"_s);
}

// Der Eintrittszug laeuft NACH der Beschreibung (Z. 20 vor Z. 99/100):
// seine Meldungen stehen deshalb unter ihr, nicht darueber.
void TestDungeonEntryDescription::test_the_description_stands_above_the_entry_turn_messages() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    Ref<Node> ctrl = _load_dungeon_scene("res://scenes/dungeon3d/schatzhoehle.tscn"_s);
    TypedArray<String> expected = prop(prop(ctrl, "_map_data"_s), "entry_description_lines"_s).to<TypedArray<String>>();
    PackedStringArray lines_before = _message_lines(ctrl);
    Int last = _line_index(lines_before, expected[expected.size() - 1]);
    assert_true(last >= 0, "Letzte Beschreibungszeile fehlt"_s);
    invoke(prop(ctrl, "_ingame_screen"_s), "append_message_line"_s, "DU HUNGERST!"_s);
    PackedStringArray lines_after = _message_lines(ctrl);
    Int hunger = _line_index(lines_after, "DU HUNGERST!"_s);
    Int last_after = _line_index(lines_after, expected[expected.size() - 1]);
    assert_true(hunger >= 0, "Rundenkopfmeldung fehlt"_s);
    assert_true(last_after >= 0, "Beschreibung ist verschwunden"_s);
    assert_true(last_after < hunger, "Die Rundenkopfmeldung muss UNTER der Beschreibung stehen"_s);
}

// Nr. 311, am G64-Original (Schatzhoehle) gemessen: leer / Beschreibung /
// leer / `▶` -- GENAU ein Cursor, und ueber der Beschreibung keiner. Der
// Port liess den Startcursor des Meldungsfensters ueber der Beschreibung
// stehen und setzte unten zwei.
void TestDungeonEntryDescription::test_the_entry_has_one_cursor_and_none_above_the_description() {
    Ref<GameStateData> gs = _game_state();
    gs->reset_for_tests();
    gs->begin_new_game();
    Ref<Node> ctrl = _load_dungeon_scene("res://scenes/dungeon3d/schatzhoehle.tscn"_s);
    TypedArray<String> lines = prop(prop(ctrl, "_ingame_screen"_s), "_message_lines"_s).to<TypedArray<String>>();
    TypedArray<String> desc = prop(prop(ctrl, "_map_data"_s), "entry_description_lines"_s).to<TypedArray<String>>();
    Int at = lines.find(desc[0]);
    assert_true(at > 0, "Beschreibung fehlt: %s"_s % array({lines}));
    if (at <= 0) {
        return;
    }
    assert_eq(lines[at - 1], ""_s, "ueber der Beschreibung kein Cursor, war: %s"_s % array({lines}));
    assert_eq(
        lines.slice(at + desc.size()), array_of<String>({""_s, IngameScreen::MOVEMENT_CURSOR}),
        "Leerzeile und genau ein Cursor, war: %s"_s % array({lines}));
}

static const ClassBinder<TestDungeonEntryDescription> binder_TestDungeonEntryDescription(
    "TestDungeonEntryDescription", "res://tests/test_dungeon_entry_description.gd", [](ClassInfo& c) {
        c.test(
            "test_entering_the_treasure_cave_prints_its_own_description",
            &TestDungeonEntryDescription::test_entering_the_treasure_cave_prints_its_own_description);
        c.test(
            "test_each_dungeon_prints_its_own_description_not_a_shared_one",
            &TestDungeonEntryDescription::test_each_dungeon_prints_its_own_description_not_a_shared_one);
        c.test("test_a_blank_line_follows_the_description", &TestDungeonEntryDescription::test_a_blank_line_follows_the_description);
        c.test(
            "test_a_map_without_a_description_prints_nothing",
            &TestDungeonEntryDescription::test_a_map_without_a_description_prints_nothing);
        c.test(
            "test_the_description_stands_above_the_entry_turn_messages",
            &TestDungeonEntryDescription::test_the_description_stands_above_the_entry_turn_messages);
        c.test(
            "test_the_entry_has_one_cursor_and_none_above_the_description",
            &TestDungeonEntryDescription::test_the_entry_has_one_cursor_and_none_above_the_description);
    });

}  // namespace ddd
