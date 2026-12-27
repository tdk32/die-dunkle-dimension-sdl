// Uebersetzt aus tests/test_dungeon_pause_key.gd
#include "tests/suite.h"

#include "game/core/game_state.h"
#include "game/dungeon3d/dungeon_combat_state.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/ui/pause_banner_sequence.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Die Pausetaste der 3D-Dungeons (`twnm`/`twnp` Z. 149 -> 31000, nur G64):
//
//     149 IFU$="_"THENGOSUB31000:GOTO100
//   31000 GOSUB30052:FORI=1TO7:SYS5681:NEXT:PRINT"{1D}x4{90}P A U S E{13}":
//         FORI=1TO5:SYS5681:NEXT
//   31002 FORI=0TO4:POKE56044+I+I,FNR(15):NEXT:GETU$:IFU$=""GOTO31002
//   31004 FORI=1TO7:SYS5681:NEXT:RETURN
//
// Die Referenzauflage kennt sie nur auf der Weltkarte (`twna` Z. 31/457);
// seit der Projektregel "bei Zweifel gilt die G64" (AGENTS.md, 2026-08-23)
// hat der Port sie auch hier.
//
// Unterschiede zur Weltkartenfassung, beide am Treiber nachgezaehlt:
// SIEBEN Leerzeilen vor dem Text statt sechs, und kein `PRINT"{9D}  "`
// davor -- der Klang (`GOSUB30052`) ist mit `GOSUB591` zeilengleich.
//
// Die Szene wird mit `CACHE_MODE_IGNORE_DEEP` geladen (siehe Kopf von
// test_city_unknown_key.gd).
class TestDungeonPauseKey : public McpTestSuite {
    DDD_CLASS(TestDungeonPauseKey, McpTestSuite)
public:
    inline static const String DUNGEON_SCENE_PATH = "res://scenes/dungeon3d/schatzhoehle.tscn"_s;

    Ref<Node> _created_scene;
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    void teardown() override;
    Ref<Node> _load_dungeon();
    void _press(Ref<Node> scene, Int keycode);
    PackedStringArray _message_lines(Ref<Node> scene);
    void test_the_underscore_opens_the_pause_banner();
    void test_any_key_closes_it_again();
    void test_the_closing_key_does_not_also_move();
    void test_the_dungeon_banner_sits_one_line_lower_than_the_world_map_one();
    void test_the_pause_also_works_inside_a_dungeon_fight();
    void test_closing_it_lands_on_the_combat_round_head();
};

String TestDungeonPauseKey::suite_name() {
    return "dungeon_pause_key"_s;
}

Ref<SceneTree> TestDungeonPauseKey::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestDungeonPauseKey::_game_state() {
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

void TestDungeonPauseKey::teardown() {
    if (_created_scene != nullptr) {
        _scene_tree()->current_scene = nullptr;
        _created_scene->queue_free();
        _created_scene = nullptr;
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<Node> TestDungeonPauseKey::_load_dungeon() {
    _game_state();
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(DUNGEON_SCENE_PATH, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "schatzhoehle.tscn konnte nicht geladen werden"_s);
    if (packed == nullptr) {
        return nullptr;
    }
    Ref<Node> scene = packed->instantiate();
    set_prop(scene, "combat_flash_seconds"_s, 0.0);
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
    // `_ready()` ueberspringt `_load_and_start()` im Editor-Hint (siehe Kopf
    // von test_dungeon_3d_controller.gd) -- hier nachgeholt.
    invoke(scene, "_load_and_start"_s);
    return scene;
}

void TestDungeonPauseKey::_press(Ref<Node> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    scene->_unhandled_input(event);
}

PackedStringArray TestDungeonPauseKey::_message_lines(Ref<Node> scene) {
    Ref<IngameScreen> screen = cast<IngameScreen>(scene->get_node_or_null("IngameScreen"_s));
    if (screen == nullptr) {
        return PackedStringArray();
    }
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    if (label == nullptr) {
        return PackedStringArray();
    }
    return label->text.split("\n"_s);
}

void TestDungeonPauseKey::test_the_underscore_opens_the_pause_banner() {
    Ref<Node> scene = _load_dungeon();
    if (scene == nullptr) {
        return;
    }
    assert_false(invoke(scene, "is_paused"_s).to<bool>(), "vor dem Tastendruck laeuft keine Pause"_s);
    _press(scene, KEY_MINUS);
    assert_true(invoke(scene, "is_paused"_s).to<bool>(), "Z. 149 oeffnet die Pause"_s);
    assert_true(invoke(scene, "get_pause_banner"_s) != nullptr, "die Blinkflaeche fehlt"_s);
}

void TestDungeonPauseKey::test_any_key_closes_it_again() {
    Ref<Node> scene = _load_dungeon();
    if (scene == nullptr) {
        return;
    }
    _press(scene, KEY_MINUS);
    assert_true(invoke(scene, "is_paused"_s).to<bool>());
    // Z. 31002 `GETU$:IFU$=""GOTO31002` nimmt JEDE Taste -- hier eine, die
    // sonst eine Bewegung waere.
    _press(scene, KEY_UP);
    assert_false(invoke(scene, "is_paused"_s).to<bool>(), "jede Taste beendet die Pause"_s);
    assert_true(invoke(scene, "get_pause_banner"_s) == nullptr);
}

// Bewegliches Pruefmass: waehrend der Pause darf die Taste NICHT als
// Bewegung wirken -- sonst waere der Test oben auch dann gruen, wenn die
// Pause nur nebenher liefe.
void TestDungeonPauseKey::test_the_closing_key_does_not_also_move() {
    Ref<Node> scene = _load_dungeon();
    if (scene == nullptr) {
        return;
    }
    // Ein Schritt nach vorn meldet sich im Fenster ("VORWÄRTS", `twnm`
    // Z. 210). Beendet die Taste nur die Pause, steht dort nichts davon.
    _press(scene, KEY_MINUS);
    _press(scene, KEY_UP);
    assert_false(invoke(scene, "is_paused"_s).to<bool>());
    String text = "\n"_s.join(_message_lines(scene));
    assert_false(text.contains("VORWÄRTS"_s), "die schliessende Taste beendet die Pause, sie bewegt nicht: %s"_s % text);
}

// Z. 31000 schiebt SIEBEN Leerzeilen vor den Text, Z. 457 der Weltkarte nur
// sechs. Geprueft wird die Zeile, in der "P A U S E" landet.
void TestDungeonPauseKey::test_the_dungeon_banner_sits_one_line_lower_than_the_world_map_one() {
    assert_eq(
        PauseBannerSequence::DUNGEON_LINES_BEFORE_TEXT, PauseBannerSequence::LINES_BEFORE_TEXT + 1,
        "Z. 31000 hat eine Leerzeile mehr als twna Z. 457"_s);
    Ref<Node> scene = _load_dungeon();
    if (scene == nullptr) {
        return;
    }
    _press(scene, KEY_MINUS);
    PackedStringArray lines = _message_lines(scene);
    Int banner_index = -1;
    for (Int index = 0, index_end = lines.size(); index < index_end; ++index) {
        if (lines[index].contains("P A U S E"_s)) {
            banner_index = index;
            break;
        }
    }
    assert_true(banner_index >= 0, "der Schriftzug fehlt im Fenster: %s"_s % array({lines}));
    // Fuenf Leerzeilen danach (Z. 31000), also fuenf Zeilen ueber der
    // untersten -- dieselbe Lage wie auf der Weltkarte.
    assert_eq(lines.size() - 1 - banner_index, PauseBannerSequence::LINES_AFTER_TEXT);
}

// Abweichung Nr. 173. Die G64 hat die Pausetaste ZWEIMAL: einmal in der
// Erkundungsschleife (Z. 149) und einmal in der Kampfschleife.
//
//   1138 IFU$="_"THENGOSUB31000:GOTO2000
//
// Der Ruecksprung geht auf 2000, den Rundenkopf des KAMPFES -- die Pause
// kostet dort also eine Kampfrunde, nicht eine Erkundungsrunde.
void TestDungeonPauseKey::test_the_pause_also_works_inside_a_dungeon_fight() {
    Ref<Node> scene = _load_dungeon();
    if (scene == nullptr) {
        return;
    }
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("dungeon_pause_key"_s);
    encounter->dungeon_monster_index = 1;
    encounter->dungeon_level_number = 3;
    invoke(scene, "_begin_encounter"_s, encounter);
    Ref<DungeonCombatState> combat = invoke(scene, "get_dungeon_combat"_s).to<DungeonCombatState>();
    assert_true(combat != nullptr, "Vorbedingung: der Kampf laeuft"_s);
    _press(scene, KEY_MINUS);
    assert_true(invoke(scene, "is_paused"_s).to<bool>(), "Z. 1138 oeffnet die Pause auch im Kampf"_s);
}

// Und sie landet auf dem Rundenkopf des KAMPFES, nicht auf dem der
// Erkundung. Das Unterscheidungsmerkmal ist die Meldung: die Leertaste
// (Z. 1134) druckt "WARTEN...", eine unbekannte Taste (Z. 1190) antwortet
// "WIE BITTE..?" -- `GOTO2000` aus Z. 1138 druckt gar nichts, genau wie
// der Ausgang aus Waffenwechsel (Z. 1136) und Inventur (Z. 1140).
//
// Das ist zugleich das bewegliche Pruefmass: ein Test nur auf "die Pause
// geht auf" waere auch dann gruen, wenn das Schliessen in der
// Erkundungsrunde landete oder eine Wartemeldung druckte.
void TestDungeonPauseKey::test_closing_it_lands_on_the_combat_round_head() {
    Ref<Node> scene = _load_dungeon();
    if (scene == nullptr) {
        return;
    }
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("dungeon_pause_key"_s);
    encounter->dungeon_monster_index = 1;
    encounter->dungeon_level_number = 3;
    invoke(scene, "_begin_encounter"_s, encounter);
    Ref<DungeonCombatState> combat = invoke(scene, "get_dungeon_combat"_s).to<DungeonCombatState>();
    assert_true(combat != nullptr);
    _press(scene, KEY_MINUS);
    _press(scene, KEY_UP);
    assert_false(invoke(scene, "is_paused"_s).to<bool>(), "jede Taste beendet die Pause"_s);
    String joined = " "_s.join(PackedStringArray(combat->last_messages));
    assert_false(joined.contains("WARTEN..."_s), "das waere die Leertaste aus Z. 1134"_s);
    assert_false(joined.contains("WIE BITTE..?"_s), "das waere die unbekannte Taste aus Z. 1190"_s);
}

static const ClassBinder<TestDungeonPauseKey> binder_TestDungeonPauseKey(
    "TestDungeonPauseKey", "res://tests/test_dungeon_pause_key.gd", [](ClassInfo& c) {
        c.test("test_the_underscore_opens_the_pause_banner", &TestDungeonPauseKey::test_the_underscore_opens_the_pause_banner);
        c.test("test_any_key_closes_it_again", &TestDungeonPauseKey::test_any_key_closes_it_again);
        c.test("test_the_closing_key_does_not_also_move", &TestDungeonPauseKey::test_the_closing_key_does_not_also_move);
        c.test(
            "test_the_dungeon_banner_sits_one_line_lower_than_the_world_map_one",
            &TestDungeonPauseKey::test_the_dungeon_banner_sits_one_line_lower_than_the_world_map_one);
        c.test("test_the_pause_also_works_inside_a_dungeon_fight", &TestDungeonPauseKey::test_the_pause_also_works_inside_a_dungeon_fight);
        c.test("test_closing_it_lands_on_the_combat_round_head", &TestDungeonPauseKey::test_closing_it_lands_on_the_combat_round_head);
    });

}  // namespace ddd
