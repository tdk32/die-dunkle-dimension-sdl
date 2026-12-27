// Uebersetzt aus tests/test_city_tablets.gd
#include "tests/suite.h"

#include "game/cities/city_controller.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/cities/city_tablet_catalog.h"
#include "game/core/game_state.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Die Tontafeln der Hauptquest (ddd.twn[d-i].prg Z. 3200-3206, Analyse in
// docs/tablet_quest_analysis.md).
//
// Schwerpunkte: die sechs Fundstellen, das Loesungswort TROFNIH und der
// Negativbefund Mubrak. Die Buchstaben selbst sind Grafik aus dem
// jeweiligen Ortszeichensatz -- geprueft wird deshalb das Bild, nicht ein
// Text.
class TestCityTablets : public McpTestSuite {
    DDD_CLASS(TestCityTablets, McpTestSuite)
public:
    // Aus Z. 3202 des jeweiligen Ortstreibers.
    static const Dictionary& EXPECTED();
    // --- Aufbau ---

    inline static const String CITY_SCENE_PATH = "res://scenes/cities/trisdic.tscn"_s;
    // Trisdics Tafel liegt auf (17|14), siehe EXPECTED.
    static constexpr Vector2i TABLET_FIELD = Vector2i(17, 14);

    Ref<GameStateData> _created_game_state;
    Ref<Node> _created_scene;

    String suite_name() override;
    void test_six_tablets_exist();
    void test_each_tablet_matches_its_source_line();
    void test_letters_spell_the_solution_word();
    void test_find_at_only_matches_the_exact_field();
    void test_find_positions_are_walkable();
    void test_every_tablet_has_a_texture();
    void test_tablet_images_differ_per_city();
    void test_indent_matches_the_original();
    void test_waiting_scrolls_the_tablet_up_by_one_line();
    void test_a_step_scrolls_the_tablet_instead_of_erasing_it();
    void test_the_tablet_comes_to_rest_in_message_line_eight();
    void test_the_tablet_finally_leaves_the_window();
    void test_a_second_search_does_not_erase_the_first_block();
    void teardown() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    void _press(Ref<Node> scene, Int keycode);
    Ref<Node> _city_with_tablet_shown();
    void _step_in_any_direction(Ref<Node> scene);
    void test_the_tablet_uses_the_measured_orange_of_its_control_byte();
    void test_other_control_bytes_keep_their_own_colours();
    void test_the_city_search_hangs_on_the_cursor_line();
};

String TestCityTablets::suite_name() {
    return "city_tablets"_s;
}

const Dictionary& TestCityTablets::EXPECTED() {
    static const Dictionary value = dict(
        {{"gaht"_s, dict({{"glyph"_s, "T"_s}, {"position"_s, 1}, {"find"_s, Vector2i(32, 2)}})},
         {"worthal"_s, dict({{"glyph"_s, "O"_s}, {"position"_s, 3}, {"find"_s, Vector2i(26, 35)}})},
         {"trisdic"_s, dict({{"glyph"_s, "F"_s}, {"position"_s, 4}, {"find"_s, Vector2i(17, 14)}})},
         {"ackbah"_s, dict({{"glyph"_s, "N"_s}, {"position"_s, 5}, {"find"_s, Vector2i(29, 20)}})},
         {"damraskan"_s, dict({{"glyph"_s, "I"_s}, {"position"_s, 6}, {"find"_s, Vector2i(28, 26)}})},
         {"muspel"_s, dict({{"glyph"_s, "H"_s}, {"position"_s, 7}, {"find"_s, Vector2i(31, 30)}})}});
    return value;
}

// --- Katalog ---

void TestCityTablets::test_six_tablets_exist() {
    // Sieben Tafeln, aber nur sechs ueber SUCHEN -- Mubrak geht einen
    // Sonderweg (Z. 3201 ohne 3202/3204).
    assert_eq(CityTabletCatalog::build().size(), 6);
    assert_true(CityTabletCatalog::get_for_city("mubrak"_s).is_empty(), "Mubrak darf keine SUCHEN-Fundstelle haben"_s);
    assert_true(CityTabletCatalog::get_for_city("castle"_s).is_empty());
}

void TestCityTablets::test_each_tablet_matches_its_source_line() {
    for (String city : each<String>(EXPECTED().keys())) {
        Dictionary entry = CityTabletCatalog::get_for_city(city);
        assert_false(entry.is_empty(), "Tafel fehlt: %s"_s % city);
        Dictionary want = EXPECTED()[city].to<Dictionary>();
        assert_eq(to_string(entry.get("glyph"_s, ""_s)), to_string(want["glyph"_s]), "Buchstabe %s"_s % city);
        assert_eq(to_int(entry.get("position_in_word"_s, -1)), to_int(want["position"_s]), "Position %s"_s % city);
        Dictionary find = entry.get("find_position"_s, Dictionary()).to<Dictionary>();
        assert_eq(
            Vector2i(to_int(find.get("x"_s, -1)), to_int(find.get("y"_s, -1))), want["find"_s].to<Vector2i>(), "Fundstelle %s"_s % city);
    }
}

void TestCityTablets::test_letters_spell_the_solution_word() {
    // twnl Z. 2833-2837: sieben Teile, je ein Buchstabe des Namens.
    String word = CityTabletCatalog::solution_word();
    assert_eq(word, "TROFNIH"_s);
    assert_eq(word.length(), 7);
    // Die sechs auffindbaren Buchstaben muessen an ihrer Stelle stehen;
    // Position 2 (Mubrak, R) fehlt bewusst.
    for (Dictionary entry : CityTabletCatalog::build()) {
        Int index = to_int(entry.get("position_in_word"_s, 0)) - 1;
        assert_eq(word.substr(index, 1), to_string(entry.get("glyph"_s, ""_s)), "Position %d im Wort"_s % (index + 1));
    }
    TypedArray<Int> missing;
    for (Int i = 0, i_end = word.length(); i < i_end; ++i) {
        bool found = false;
        for (Dictionary entry : CityTabletCatalog::build()) {
            if (to_int(entry.get("position_in_word"_s, 0)) == i + 1) {
                found = true;
            }
        }
        if (!found) {
            missing.append(i + 1);
        }
    }
    assert_eq(missing, array_of<Int>({2}), "nur Mubrak (Position 2) fehlt"_s);
}

void TestCityTablets::test_find_at_only_matches_the_exact_field() {
    // Z. 3202 vergleicht X und Y einzeln -- ein Feld daneben findet nichts.
    assert_false(CityTabletCatalog::find_at("trisdic"_s, Vector2i(17, 14)).is_empty());
    assert_true(CityTabletCatalog::find_at("trisdic"_s, Vector2i(17, 15)).is_empty());
    assert_true(CityTabletCatalog::find_at("trisdic"_s, Vector2i(16, 14)).is_empty());
    // Die Fundstelle einer anderen Stadt gilt hier nicht.
    assert_true(CityTabletCatalog::find_at("trisdic"_s, Vector2i(26, 35)).is_empty());
}

// --- Die Fundstellen sind erreichbar ---

void TestCityTablets::test_find_positions_are_walkable() {
    // Der eigentliche Grund fuer die Begehbarkeitskorrektur: vier der sechs
    // Felder waren im Port gesperrt (siehe docs/tablet_quest_analysis.md 8).
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    for (String city : each<String>(EXPECTED().keys())) {
        Ref<CityMapData> data = loader->load_city(city);
        assert_true(data != nullptr, "Karte fehlt: %s"_s % city);
        Vector2i find = EXPECTED()[city].to<Dictionary>()["find"_s].to<Vector2i>();
        assert_eq(data->get_collision(find), "walkable"_s, "Fundstelle %s %s muss begehbar sein"_s % array({city, find}));
    }
}

// --- Die Bilder ---

void TestCityTablets::test_every_tablet_has_a_texture() {
    for (Dictionary entry : CityTabletCatalog::build()) {
        Ref<Texture2D> texture = CityTabletCatalog::texture_for(entry);
        assert_true(texture != nullptr, "Bild fehlt: %s"_s % to_string(entry.get("city_id"_s, ""_s)));
        // Vier Zeichen breit, zwei hoch (Z. 3204/3206), je 8x8 Pixel.
        assert_eq(texture->get_width(), 4 * IngameScreen::CHAR_SIZE.x);
        assert_eq(texture->get_height(), 2 * IngameScreen::CHAR_SIZE.y);
    }
}

void TestCityTablets::test_tablet_images_differ_per_city() {
    // Zwei Staedte teilen sich zwar die untere Haelfte (Gaht und Damraskan
    // beide {AE}{AF}), die vollstaendigen Bilder sind aber verschieden.
    TypedArray<String> seen;
    for (Dictionary entry : CityTabletCatalog::build()) {
        Ref<Image> image = CityTabletCatalog::texture_for(entry)->get_image();
        String digest = image->get_data().hex_encode();
        assert_false(seen.has(digest), "doppeltes Tafelbild: %s"_s % to_string(entry.get("city_id"_s, ""_s)));
        seen.append(digest);
    }
}

void TestCityTablets::test_indent_matches_the_original() {
    // Z. 3204/3206: sechs {1D} vor dem RVS ON.
    for (Dictionary entry : CityTabletCatalog::build()) {
        assert_eq(to_int(entry.get("text_indent"_s, -1)), 6);
    }
}

// --- Das Bild im laufenden Ort ---
//
// Bis zum 2026-08-22 wurde die Tafel nur ueber den Quelltext geprueft
// ("CityController traegt class_name, MCP haelt solche Szenenklassen
// zeitweise als Placeholder"). Das gilt nicht mehr: mit
// `CACHE_MODE_IGNORE_DEEP` laesst sich der Ort regulaer instanziieren,
// und damit ist das Verhalten selbst messbar statt nur die Schreibweise.

// Im Original ist die Tafel gewoehnlicher Fensterinhalt: jeder `SYS5681`
// schiebt sie eine Zeile nach oben, aus dem Bild faellt sie erst an der
// Fensteroberkante.
//
// Bis zum 2026-08-22 entfernte der Port sie stattdessen **sofort und ganz**,
// sobald irgendetwas eine Zeile erzeugte -- und ein Test hielt genau das
// fest, indem er in vier Methoden ein `_clear_tablet_picture()` einforderte.
// Er bestaetigte damit die Abweichung, statt die Regel zu pruefen.
void TestCityTablets::test_waiting_scrolls_the_tablet_up_by_one_line() {
    Ref<Node> scene = _city_with_tablet_shown();
    if (scene == nullptr) {
        return;
    }
    Ref<Sprite2D> sprite = invoke(scene, "get_tablet_sprite"_s).to<Sprite2D>();
    assert_true(sprite != nullptr, "nach dem Suchen muss die Tafel stehen"_s);
    if (sprite == nullptr) {
        return;
    }
    double before = sprite->position.y;
    // Z. 122: die Leertaste haengt "WARTEN..." an die Cursorzeile an und
    // zieht einen Zug; die eine neue Zeile entsteht erst mit dem Cursor der
    // naechsten Runde. Genau dieser Fall hat den alten Fehler sichtbar
    // gemacht -- der Leerlaufzaehler schob "WARTEN..." nach, das Bild
    // klebte darueber.
    _press(scene, KEY_SPACE);
    Ref<Sprite2D> after = invoke(scene, "get_tablet_sprite"_s).to<Sprite2D>();
    assert_true(after != nullptr, "eine neue Zeile darf die Tafel nicht loeschen"_s);
    if (after == nullptr) {
        return;
    }
    assert_eq(
        after->position.y, before - double(IngameScreen::CHAR_SIZE.y), "eine neue Zeile schiebt die Tafel genau eine Zeichenzeile hoch"_s);
}

// Ein Schritt loescht die Tafel nicht mehr, sondern schiebt sie hoch.
//
// KORRIGIERT 2026-08-23, am selben Tag wie geschrieben: hier stand
// "Ein Schritt erzeugt in der Stadt keine Meldungszeile ... die Tafel bleibt
// deshalb stehen, wo sie ist". Das galt genau so lange, bis der
// Richtungsname gebaut war (Abweichung Nr. 165) -- seither haengt ein
// Schritt "NORDEN" an die Cursorzeile und die Runde setzt danach einen
// frischen Cursor, also **eine** neue Zeile.
//
// Der Test hatte damit eine Luecke des Ports als Regel festgeschrieben, und
// zwar in demselben Lauf, der die Luecke schloss.
void TestCityTablets::test_a_step_scrolls_the_tablet_instead_of_erasing_it() {
    Ref<Node> scene = _city_with_tablet_shown();
    if (scene == nullptr) {
        return;
    }
    Ref<Sprite2D> sprite = invoke(scene, "get_tablet_sprite"_s).to<Sprite2D>();
    assert_true(sprite != nullptr);
    if (sprite == nullptr) {
        return;
    }
    double before = sprite->position.y;
    _step_in_any_direction(scene);
    Ref<Sprite2D> after = invoke(scene, "get_tablet_sprite"_s).to<Sprite2D>();
    assert_true(after != nullptr, "ein Schritt darf die Tafel nicht loeschen"_s);
    if (after == nullptr) {
        return;
    }
    assert_eq(
        after->position.y, before - double(IngameScreen::CHAR_SIZE.y), "der Richtungsname und der neue Cursor sind zusammen eine Zeile"_s);
}

// Wo sie nach dem Suchvorgang zur Ruhe kommt. Aus Z. 3200-3206 abgezaehlt,
// beginnend bei der Cursorzeile (Zeile 12 des zwoelfzeiligen Fensters):
//
//   Z. 3206  PRINT untere Haelfte   -> Tafel in Zeile 11/12
//            SYS5681 / SYS5681      -> Tafel in Zeile 9/10
//   Z. 100   SYS5681, dann Cursor   -> Tafel in Zeile 8/9
//
// Die beiden `SYS5681` am Ende von Z. 3206 stehen VOR dem `GOTO100` und
// gehoeren damit noch zur Tafelausgabe; der Port hatte sie nicht.
// Meldungszeile 8 liegt im Meldungsbereich bei y = 8 * 8 = 64 (eine
// Zeichenzeile Versatz fuer das PromptLabel, siehe GamblingTableView.LOG_TOP_ROW).
void TestCityTablets::test_the_tablet_comes_to_rest_in_message_line_eight() {
    Ref<Node> scene = _city_with_tablet_shown();
    if (scene == nullptr) {
        return;
    }
    Ref<Sprite2D> sprite = invoke(scene, "get_tablet_sprite"_s).to<Sprite2D>();
    assert_true(sprite != nullptr);
    if (sprite == nullptr) {
        return;
    }
    assert_eq(sprite->position.y, 64.0, "obere Tafelhaelfte in Meldungszeile 8"_s);
    // Bewegliches Pruefmass daneben: waagerecht steht sie unveraendert auf
    // dem Original-Einzug von sechs Zeichen (Z. 3204/3206, sechs `{1D}`).
    assert_eq(sprite->position.x, 48.0, "sechs Zeichen Einzug"_s);
}

// Und sie faellt heraus: nach genug neuen Zeilen ist nichts mehr davon da.
void TestCityTablets::test_the_tablet_finally_leaves_the_window() {
    Ref<Node> scene = _city_with_tablet_shown();
    if (scene == nullptr) {
        return;
    }
    assert_true(invoke(scene, "get_tablet_sprite"_s) != nullptr);
    Ref<IngameScreen> screen = invoke(scene, "get_ingame_screen"_s).to<IngameScreen>();
    for (Int _row = 0, row_end = IngameScreen::MESSAGE_LOG_LINE_COUNT + 2; _row < row_end; ++_row) {
        screen->push_blank_line();
    }
    assert_true(
        invoke(scene, "get_tablet_sprite"_s) == nullptr, "was oben aus dem Fenster gescrollt ist, gibt es im Original nicht mehr"_s);
    assert_true(invoke(invoke(scene, "get_tablet_sprites"_s), "is_empty"_s).to<bool>());
}

// Zwei Suchen auf demselben Feld: das Original schiebt den alten Block nur
// weiter nach oben, es loescht ihn nicht. Deshalb fuehrt der Port die
// Bilder als Liste.
void TestCityTablets::test_a_second_search_does_not_erase_the_first_block() {
    Ref<Node> scene = _city_with_tablet_shown();
    if (scene == nullptr) {
        return;
    }
    Ref<Sprite2D> first = invoke(scene, "get_tablet_sprite"_s).to<Sprite2D>();
    assert_true(first != nullptr);
    if (first == nullptr) {
        return;
    }
    double first_top = first->position.y;
    _press(scene, KEY_S);
    Array sprites = invoke(scene, "get_tablet_sprites"_s).to<Array>();
    assert_eq(sprites.size(), 2, "beide Bloecke stehen im Fenster"_s);
    assert_true(first->position.y < first_top, "der erste Block ist hochgewandert"_s);
}

void TestCityTablets::teardown() {
    if (_created_scene != nullptr) {
        _created_scene->queue_free();
        _created_scene = nullptr;
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<SceneTree> TestCityTablets::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestCityTablets::_game_state() {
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

void TestCityTablets::_press(Ref<Node> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    scene->_unhandled_input(event);
}

// Trisdic, Spieler auf dem Tafelfeld, `S` gedrueckt -- danach steht das Bild.
//
// `CACHE_MODE_IGNORE_DEEP` statt `load()`: der Editor haelt das Skript einer
// instanzierten Szene sonst ueber die ganze Sitzung fest, und die Suite misst
// die Vorgaengerfassung (siehe Kopf von test_city_unknown_key.gd).
// `search_dot_delay_seconds = 0.0` laesst die fuenf Punkte synchron
// durchlaufen -- sonst haengt die Ausgabe hinter einem `await`.
Ref<Node> TestCityTablets::_city_with_tablet_shown() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(CITY_SCENE_PATH, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "trisdic.tscn konnte nicht geladen werden"_s);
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
    set_prop(scene, "search_dot_delay_seconds"_s, 0.0);
    set_prop(invoke(scene, "get_player"_s), "map_position"_s, TABLET_FIELD);
    _press(scene, KEY_S);
    return scene;
}

// Ein Schritt in die erste begehbare Richtung.
void TestCityTablets::_step_in_any_direction(Ref<Node> scene) {
    Vector2i before = prop(invoke(scene, "get_player"_s), "map_position"_s).to<Vector2i>();
    for (Int keycode : array_of<Int>({KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT})) {
        _press(scene, keycode);
        if (prop(invoke(scene, "get_player"_s), "map_position"_s) != before) {
            return;
        }
    }
    assert_true(false, "keine Richtung war vom Tafelfeld aus begehbar"_s);
}

// Das Steuerbyte `{81}` (C64-Farbindex 8, Orange) leitet in `twnd`-`twni`
// Z. 3204 den Tafelblock ein -- **dasselbe** Byte wie die
// Konzentrationsmeldung des Zaubermenues (`twna` Z. 299 und funf weitere
// Stellen, alle `PRINT"{81}DU KONZENTRIERST"`).
//
// Bis zum 2026-08-22 trug die Tafel ein eigenes Literal
// `Color8(221, 136, 85)` mit dem Zusatz, es sei „NICHT wie die uebrigen
// Textfensterfarben per VICE-Pixelabtastung gemessen" (Abweichung
// Nr. 162). Gemessen ist die Farbe sehr wohl -- nur an der anderen Stelle.
// Dasselbe Byte darf im selben Fenster nicht zweierlei aussehen.
void TestCityTablets::test_the_tablet_uses_the_measured_orange_of_its_control_byte() {
    assert_eq(CityController::TABLET_COLOR(), IngameScreen::ORANGE_MESSAGE_COLOR(), "{81} ist eine Farbe, nicht zwei"_s);
    // Seit dem 2026-08-23 liefert C64Palette den RGB-Wert (Entscheidung
    // "eine Farbfamilie"); die Live-Abtastung vom 2026-08-12 hat den INDEX
    // belegt, nicht das RGB.
    assert_eq(CityController::TABLET_COLOR(), C64Palette::color(8), "{81} ist Farbindex 8 im dschwen-Profil"_s);
    assert_ne(CityController::TABLET_COLOR(), Color8(221, 136, 85), "das ungemessene Literal darf nicht zurueckkommen"_s);
}

// Bewegliches Pruefmass daneben: die Zusammenlegung gilt fuer **dieses**
// Steuerbyte, nicht fuer Farben ueberhaupt. Ein anderer Byte-Wert muss
// weiterhin eine andere Farbe ergeben -- sonst waere der Test oben auch
// dann gruen, wenn jemand alle Textfensterfarben gleichsetzte.
void TestCityTablets::test_other_control_bytes_keep_their_own_colours() {
    for (Color other_color : array_of<Color>(
             {IngameScreen::LIGHT_GREEN_MESSAGE_COLOR(), IngameScreen::CYAN_MESSAGE_COLOR(), IngameScreen::FLEE_PENALTY_COLOR()})) {
        assert_ne(CityController::TABLET_COLOR(), other_color, "Orange darf nicht mit einer anderen gemessenen Farbe zusammenfallen"_s);
    }
}

// Nr. 308e: vor `twnd`-`twnj` Z. 3200 steht kein `SYS5681` -- "SUCHEN"
// haengt an der Cursorzeile aus Z. 105, wie auf der Weltkarte (dort am
// Original gemessen, Nr. 308a): `▶SUCHEN.....`, dann `DU FINDEST`.
void TestCityTablets::test_the_city_search_hangs_on_the_cursor_line() {
    Ref<Node> scene = _city_with_tablet_shown();
    if (scene == nullptr) {
        return;
    }
    TypedArray<String> lines = prop(invoke(scene, "get_ingame_screen"_s), "_message_lines"_s).to<TypedArray<String>>();
    Int at = lines.find(IngameScreen::MOVEMENT_CURSOR + "SUCHEN....."_s);
    assert_true(at >= 0, "▶SUCHEN..... erwartet, war: %s"_s % array({lines}));
    if (at >= 0) {
        assert_eq(lines[at + 1], "DU FINDEST"_s, "war: %s"_s % array({lines}));
    }
}

static const ClassBinder<TestCityTablets> binder_TestCityTablets("TestCityTablets", "res://tests/test_city_tablets.gd", [](ClassInfo& c) {
    c.test("test_six_tablets_exist", &TestCityTablets::test_six_tablets_exist);
    c.test("test_each_tablet_matches_its_source_line", &TestCityTablets::test_each_tablet_matches_its_source_line);
    c.test("test_letters_spell_the_solution_word", &TestCityTablets::test_letters_spell_the_solution_word);
    c.test("test_find_at_only_matches_the_exact_field", &TestCityTablets::test_find_at_only_matches_the_exact_field);
    c.test("test_find_positions_are_walkable", &TestCityTablets::test_find_positions_are_walkable);
    c.test("test_every_tablet_has_a_texture", &TestCityTablets::test_every_tablet_has_a_texture);
    c.test("test_tablet_images_differ_per_city", &TestCityTablets::test_tablet_images_differ_per_city);
    c.test("test_indent_matches_the_original", &TestCityTablets::test_indent_matches_the_original);
    c.test("test_waiting_scrolls_the_tablet_up_by_one_line", &TestCityTablets::test_waiting_scrolls_the_tablet_up_by_one_line);
    c.test("test_a_step_scrolls_the_tablet_instead_of_erasing_it", &TestCityTablets::test_a_step_scrolls_the_tablet_instead_of_erasing_it);
    c.test("test_the_tablet_comes_to_rest_in_message_line_eight", &TestCityTablets::test_the_tablet_comes_to_rest_in_message_line_eight);
    c.test("test_the_tablet_finally_leaves_the_window", &TestCityTablets::test_the_tablet_finally_leaves_the_window);
    c.test("test_a_second_search_does_not_erase_the_first_block", &TestCityTablets::test_a_second_search_does_not_erase_the_first_block);
    c.test(
        "test_the_tablet_uses_the_measured_orange_of_its_control_byte",
        &TestCityTablets::test_the_tablet_uses_the_measured_orange_of_its_control_byte);
    c.test("test_other_control_bytes_keep_their_own_colours", &TestCityTablets::test_other_control_bytes_keep_their_own_colours);
    c.test("test_the_city_search_hangs_on_the_cursor_line", &TestCityTablets::test_the_city_search_hangs_on_the_cursor_line);
});

}  // namespace ddd
