// Uebersetzt aus tests/test_spell_prompt_keeps_its_line.gd
#include "tests/suite.h"

#include "game/character/character_creation_rules.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/magic/non_combat_spell_conversation.h"
#include "game/map/world_map_view.h"
#include "game/turns/round_timer_service.h"
#include "game/ui/ingame_screen.h"
#include "game/world/world_encounter_roller.h"

namespace ddd {

// Abweichung Nr. 303 — **„KEINER" hängt an der Eingabezeile, es ersetzt sie
// nicht.**
//
// Gefunden beim Ablaufvergleich J (Zauberablauf auf der Weltkarte,
// 2026-09-14) am **laufenden Original**: `ddd.twna` von Hand geladen,
// Taste `Z` gedrückt, die Buchstabenabfrage auslaufen lassen. Das
// Meldungsfenster zeigte danach zeichengenau:
//
// ```
// ▶ZAUBERSPRUCH
// -WELCHER? KEINER
// ```
//
// ## Warum das so ist
//
// ```
// 291 PRINT"ZAUBERSPRUCH{13}":SYS5681:PRINT"{9E}-WELCHER? {05}{C7}{9D}";:Z=0
// 292 Z=Z+1:GETU$:IFZ<600ANDU$=""GOTO292
// 293 IFU$=>"A"ANDU$<="P"GOTO295
// 294 PRINT"{9E}KEINER{13}":RETURN
// ```
//
// Z. 291 endet auf `;` — die Eingabezeile hat **kein** Zeilenende. Alles,
// was danach gedruckt wird, läuft auf derselben Zeile weiter. Bei einem
// gültigen Buchstaben ist das `PRINTU$;` aus Z. 295 (der Buchstabe), bei
// einem ungültigen oder bei Zeitablauf das `KEINER` aus Z. 294. **Z. 293
// echot den ungültigen Buchstaben nicht** — deshalb steht `KEINER`
// unmittelbar hinter dem Fragezeichen und nicht hinter einem Zeichen.
//
// ## Was der Port tat
//
// `_show_non_combat_spell_answer()` hängte nur dann an, wenn ein Echo
// vorlag. Ohne Echo lief es über `show_message()`, und das **ersetzt** die
// unterste Zeile (`_message_lines[size-1] = ...`). Aus
// `-WELCHER? KEINER` wurde damit ein blankes `KEINER`, und die Frage, auf
// die es antwortet, war verschwunden.
//
// Betroffen waren beide Wege ohne Echo: der Zeitablauf (Z. 292 -> 294) und
// die ungültige Taste (Z. 293 -> 294).
class TestSpellPromptKeepsItsLine : public McpTestSuite {
    DDD_CLASS(TestSpellPromptKeepsItsLine, McpTestSuite)
public:
    class NoEncounterRoller : public WorldEncounterRoller {
        DDD_CLASS(TestSpellPromptKeepsItsLine::NoEncounterRoller, WorldEncounterRoller)
    public:
        Ref<WorldEncounterData> roll(Vector2i _world_position, Int _terrain_id, Ref<CharacterData> _character, Int _travel_mode) override;
    };

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    void teardown() override;
    Ref<GameStateData> _reset_state();
    Ref<WorldMapView> _load_world_scene();
    void _press_key(Ref<WorldMapView> scene, Int keycode);
    String _last_message_line(Ref<WorldMapView> scene);
    void test_the_timeout_appends_keiner_to_the_standing_prompt();
    void test_an_invalid_key_appends_keiner_without_echoing_itself();
    void test_a_valid_letter_still_echoes_on_the_prompt_line();
    void test_the_prompt_opens_on_two_lines();
    void test_the_dungeon_prompt_keeps_its_line_too();
    void _press_dungeon_key(Ref<Node> scene, Int keycode);
    String _dump(Variant screen);
    String _last_line(Variant screen);
};

String TestSpellPromptKeepsItsLine::suite_name() {
    return "spell_prompt_keeps_its_line"_s;
}

Ref<SceneTree> TestSpellPromptKeepsItsLine::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestSpellPromptKeepsItsLine::_game_state() {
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

void TestSpellPromptKeepsItsLine::teardown() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<GameStateData> TestSpellPromptKeepsItsLine::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    if (state == nullptr) {
        return nullptr;
    }
    state->reset_for_tests();
    state->begin_new_game();
    state->character->food = CharacterCreationRules::START_FOOD;
    return state;
}

Ref<WorldMapView> TestSpellPromptKeepsItsLine::_load_world_scene() {
    Ref<PackedScene> packed_scene =
        cast<PackedScene>(ResourceLoader::load("res://scenes/map/world_map.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed_scene != nullptr, "world_map.tscn konnte nicht geladen werden"_s);
    if (packed_scene == nullptr) {
        return nullptr;
    }
    Ref<WorldMapView> scene = cast<WorldMapView>(packed_scene->instantiate());
    assert_true(scene != nullptr, "world_map.tscn hat kein WorldMapView-Skript"_s);
    if (scene == nullptr) {
        return nullptr;
    }
    scene->set_encounter_roller(make<TestSpellPromptKeepsItsLine::NoEncounterRoller>());
    _scene_tree()->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    return scene;
}

void TestSpellPromptKeepsItsLine::_press_key(Ref<WorldMapView> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

// Die unterste beschriebene Zeile des Meldungsfensters.
String TestSpellPromptKeepsItsLine::_last_message_line(Ref<WorldMapView> scene) {
    return _last_line(scene->get_ingame_screen());
}

// --- Die zwei Wege ohne Echo -------------------------------------------------

// Zeitablauf: Z. 292 zählt bis 600, Z. 294 druckt `KEINER` auf die stehende
// Zeile. Der Timerweg ist der echte -- `_advance_round_timer()` ist genau
// der Aufruf, den `_process()` macht.
void TestSpellPromptKeepsItsLine::test_the_timeout_appends_keiner_to_the_standing_prompt() {
    if (_reset_state() == nullptr) {
        return;
    }
    Ref<WorldMapView> scene = _load_world_scene();
    if (scene == nullptr) {
        return;
    }
    _press_key(scene, KEY_Z);
    assert_eq(
        _last_message_line(scene), NonCombatSpellConversation::SPELL_SELECTION_PROMPT,
        "Vorbedingung: Z. 291 hat die Eingabezeile gesetzt"_s);
    scene->_advance_round_timer(0.0);
    scene->_advance_round_timer(RoundTimerService::LETTER_PROMPT_DURATION_SECONDS + 0.1);
    assert_eq(
        _last_message_line(scene), NonCombatSpellConversation::SPELL_SELECTION_PROMPT + "KEINER"_s,
        "Z. 291 endet auf `;` -- Z. 294 haengt an, es ersetzt nicht, war: %s"_s % _dump(scene->get_ingame_screen()));
    scene->queue_free();
}

// Ungültige Taste: Z. 293 lässt sie durchfallen, **ohne sie zu echoen**, und
// Z. 294 hängt `KEINER` an dieselbe Zeile. `1` liegt ausserhalb von A-P.
void TestSpellPromptKeepsItsLine::test_an_invalid_key_appends_keiner_without_echoing_itself() {
    if (_reset_state() == nullptr) {
        return;
    }
    Ref<WorldMapView> scene = _load_world_scene();
    if (scene == nullptr) {
        return;
    }
    _press_key(scene, KEY_Z);
    _press_key(scene, KEY_1);
    assert_eq(
        _last_message_line(scene), NonCombatSpellConversation::SPELL_SELECTION_PROMPT + "KEINER"_s,
        "Z. 293 echot die ungueltige Taste nicht, Z. 294 haengt KEINER an, war: %s"_s % _dump(scene->get_ingame_screen()));
    scene->queue_free();
}

// Die Gegenprobe: ein GÜLTIGER Buchstabe hängt sein Echo an dieselbe Zeile
// (Z. 295 `PRINTU$;`) -- das konnte der Port schon, und es darf beim Bau
// nicht verlorengehen. `A` ist MAG. LICHT und endet auf der Weltkarte in
// `WOZU JETZT?` (Z. 295 `IFJ=1ORJ=5GOTO302`); geprüft wird hier nur die
// Eingabezeile.
void TestSpellPromptKeepsItsLine::test_a_valid_letter_still_echoes_on_the_prompt_line() {
    if (_reset_state() == nullptr) {
        return;
    }
    Ref<WorldMapView> scene = _load_world_scene();
    if (scene == nullptr) {
        return;
    }
    _press_key(scene, KEY_Z);
    _press_key(scene, KEY_A);
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    String joined = "\n"_s.join(PackedStringArray(screen->_message_lines));
    assert_true(
        joined.contains(NonCombatSpellConversation::SPELL_SELECTION_PROMPT + "A"_s),
        "Z. 295 `PRINTU$;`: der Buchstabe gehoert hinter das Fragezeichen, war: %s"_s % joined);
    scene->queue_free();
}

// Der Kopf des Menüs, zum Vergleich mit dem Original:
//
//     ▶ZAUBERSPRUCH
//     -WELCHER?
//
// Z. 291 druckt "ZAUBERSPRUCH" MIT Zeilenende (`{13}`) und die
// Eingabeaufforderung OHNE.
void TestSpellPromptKeepsItsLine::test_the_prompt_opens_on_two_lines() {
    if (_reset_state() == nullptr) {
        return;
    }
    Ref<WorldMapView> scene = _load_world_scene();
    if (scene == nullptr) {
        return;
    }
    _press_key(scene, KEY_Z);
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    TypedArray<String> lines;
    for (String line : screen->_message_lines) {
        if (!line.strip_edges().is_empty()) {
            lines.append(line);
        }
    }
    assert_true(lines.size() >= 2, "zwei Zeilen erwartet, waren: %s"_s % str(lines));
    if (lines.size() >= 2) {
        // Nr. 314: der Kopf haengt an der Cursorzeile -- wie der Kommentar
        // oben es immer zeigte; die Pruefung verlangte bis 2026-12-23 den
        // Kopf OHNE `▶` und hielt damit den ersetzten Cursor fest.
        assert_eq(
            lines[lines.size() - 2], IngameScreen::MOVEMENT_CURSOR + "ZAUBERSPRUCH"_s, "Z. 291, erste Zeile, war: %s"_s % array({lines}));
        assert_eq(
            lines[lines.size() - 1], NonCombatSpellConversation::SPELL_SELECTION_PROMPT, "Z. 291, die Eingabezeile ohne Zeilenende"_s);
    }
    scene->queue_free();
}

// --- Dasselbe im Dungeon (twnm/twnp Z. 4000-4030) -----------------------------

// `twnm` Z. 4000 ist mit `twna` Z. 291 zeilengleich aufgebaut -- auch dort
// endet die Eingabeaufforderung auf `;`, und Z. 4030 haengt `KEINER` an.
// Der Zeitablauf nimmt denselben Weg: der Controller schickt ein
// Tastenereignis mit `KEY_NONE` durch den regulaeren Handler.
void TestSpellPromptKeepsItsLine::test_the_dungeon_prompt_keeps_its_line_too() {
    if (_reset_state() == nullptr) {
        return;
    }
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/dungeon3d/schatzhoehle.tscn"_s));
    assert_true(packed != nullptr, "schatzhoehle.tscn konnte nicht geladen werden"_s);
    if (packed == nullptr) {
        return;
    }
    Ref<Node> scene = packed->instantiate();
    _scene_tree()->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    _scene_tree()->current_scene = scene;
    invoke(scene, "_load_and_start"_s);
    if (prop(scene, "_ingame_screen"_s) == nullptr) {
        skip("ohne aufgebauten Bildschirm ist nichts zu messen -- braucht den Editor"_s);
        scene->queue_free();
        return;
    }
    _press_dungeon_key(scene, KEY_Z);
    Variant screen = prop(scene, "_ingame_screen"_s);
    assert_eq(
        _last_line(screen), NonCombatSpellConversation::SPELL_SELECTION_PROMPT, "Vorbedingung: Z. 4000 hat die Eingabezeile gesetzt"_s);
    _press_dungeon_key(scene, KEY_1);
    assert_eq(
        _last_line(screen), NonCombatSpellConversation::SPELL_SELECTION_PROMPT + "KEINER"_s,
        "Z. 4020 echot die ungueltige Taste nicht, Z. 4030 haengt KEINER an, war: %s"_s % _dump(screen));
    scene->queue_free();
}

void TestSpellPromptKeepsItsLine::_press_dungeon_key(Ref<Node> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

String TestSpellPromptKeepsItsLine::_dump(Variant screen) {
    if (screen == nullptr) {
        return "<kein Bildschirm>"_s;
    }
    return str(prop(screen, "_message_lines"_s));
}

// Die unterste **beschriebene** Zeile -- leere Zeilen und die reine
// Cursorzeile "▶" zaehlen nicht.
//
// Der Cursor ist der Grund, warum diese Suite beim ersten vollen `test_run`
// rot war, obwohl der Bau stimmte: jeder Ausgang der Buchstabenabfrage
// kostet einen Zug (Z. 25 `GOTO4`), und der Rundenkopf legt danach eine
// frische Zeile mit "▶" an. Sie steht unter der Antwort und ist keine
// Meldung. Im headless-Ersatzlaeufer entsteht sie nicht -- deshalb war er
// gruen (siehe [[reference_headless_test_runner]]).
String TestSpellPromptKeepsItsLine::_last_line(Variant screen) {
    if (screen == nullptr) {
        return ""_s;
    }
    for (Int index = (invoke(prop(screen, "_message_lines"_s), "size"_s) - 1).to<Int>(); index > -1; --index) {
        String line = prop(screen, "_message_lines"_s)[index].to<String>();
        String bare = line.strip_edges();
        if (bare.is_empty() || bare == IngameScreen::MOVEMENT_CURSOR) {
            continue;
        }
        return line;
    }
    return ""_s;
}

static const ClassBinder<TestSpellPromptKeepsItsLine> binder_TestSpellPromptKeepsItsLine(
    "TestSpellPromptKeepsItsLine", "res://tests/test_spell_prompt_keeps_its_line.gd", [](ClassInfo& c) {
        c.test(
            "test_the_timeout_appends_keiner_to_the_standing_prompt",
            &TestSpellPromptKeepsItsLine::test_the_timeout_appends_keiner_to_the_standing_prompt);
        c.test(
            "test_an_invalid_key_appends_keiner_without_echoing_itself",
            &TestSpellPromptKeepsItsLine::test_an_invalid_key_appends_keiner_without_echoing_itself);
        c.test(
            "test_a_valid_letter_still_echoes_on_the_prompt_line",
            &TestSpellPromptKeepsItsLine::test_a_valid_letter_still_echoes_on_the_prompt_line);
        c.test("test_the_prompt_opens_on_two_lines", &TestSpellPromptKeepsItsLine::test_the_prompt_opens_on_two_lines);
        c.test("test_the_dungeon_prompt_keeps_its_line_too", &TestSpellPromptKeepsItsLine::test_the_dungeon_prompt_keeps_its_line_too);
    });

Ref<WorldEncounterData> TestSpellPromptKeepsItsLine::NoEncounterRoller::roll(
    Vector2i _world_position, Int _terrain_id, Ref<CharacterData> _character, Int _travel_mode) {
    return nullptr;
}

static const ClassBinder<TestSpellPromptKeepsItsLine::NoEncounterRoller> binder_TestSpellPromptKeepsItsLine_NoEncounterRoller(
    "TestSpellPromptKeepsItsLine::NoEncounterRoller", "", [](ClassInfo&) {

    });

}  // namespace ddd
