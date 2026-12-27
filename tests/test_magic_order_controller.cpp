// Uebersetzt aus tests/test_magic_order_controller.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/cities/city_map_renderer.h"
#include "game/cities/city_tile_catalog.h"
#include "game/core/game_state.h"
#include "game/locations/skull_keep_controller.h"
#include "game/locations/tile_atlas_catalog.h"
#include "game/magic_orders/magic_order_catalog.h"
#include "game/magic_orders/magic_order_controller.h"
#include "game/magic_orders/magic_order_tile_catalog.h"
#include "game/quests/npc_keyword_conversation.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/world/turn_counter_state.h"

namespace ddd {

// Regressionstests fuer die Magierorden-Kartenladung ohne editorseitige
// Szeneninstanzierung -- gleiches Muster wie test_trisdic_controller.gd
// (siehe dort fuer die Begruendung). Live-Szenen werden separat ueber
// project_run validiert.
class TestMagicOrderController : public McpTestSuite {
    DDD_CLASS(TestMagicOrderController, McpTestSuite)
public:
    // --- Tasten der Ortsschleife (`twnk`/`twnl` Z. 122-190) ------------------
    //
    // Die beiden Magierorden teilen Z. 122-131, 190 und 191 wortgleich mit dem
    // Schloss und den sieben Staedten -- nur Z. 132 unterscheidet sich
    // (`IFU$="Z"GOTO3000` statt `"S"GOTO3200`). Ihr eigener Controller kannte
    // bis 2026-08-16 nur `K` und `Z`; Leertaste, `W`/`R`/`I` und die
    // Sammelantwort fehlten.
    //
    // Die Szene wird mit CACHE_MODE_IGNORE_DEEP geladen -- ohne das misst der
    // Test die im Editor gecachte Vorgaengerfassung des Skripts (siehe
    // docs/original_key_inventory.md, Abschnitt "Editor-Cache"). Genau deshalb
    // stand im Kopf dieser Suite bislang "ohne editorseitige
    // Szeneninstanzierung".

    inline static const String TEMPLE_SCENE_PATH = "res://scenes/magic_orders/white_circle_temple.tscn"_s;
    // --- Die Bannbrecher-Ausblendung (Abweichung Nr. 257) -------------------
    //
    // `twnk`/`twnl` Z. 3026-3028 blenden die Mauer nach dem gelungenen
    // BANNBRECHER in vier Stufen aus. Der Port baute bis zum 2026-09-05 nur
    // die Kartenwirkung aus Z. 3020.

    // Weiss -> hellgrau -> mittelgrau -> dunkelgrau -> schwarz.
    static const TypedArray<Int>& FADE_STEPS();

    Ref<Node> _created_scene;
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<CityMapData> _map_data(String location_id);
    void test_white_circle_and_black_tower_load_via_generic_city_map_loader();
    void test_player_starts_at_original_entry();
    void test_exit_position_is_walkable_south_of_entry_and_within_bounds();
    void test_exit_prompt_is_three_screen_lines_not_one_string();
    void test_the_two_orders_name_different_places();
    void test_garthim_is_recognized_spell_master_without_spell_teacher_id();
    void test_ralph_is_recognized_spell_teacher_for_mag_licht();
    void test_ortwin_is_recognized_spell_teacher_for_donnerkeil();
    void test_magic_order_tile_catalog_resolves_atlas_coords_for_both_locations();
    void test_tile_atlas_catalog_is_shared_base_type_for_renderer_reuse();
    void test_renderer_builds_tileset_from_magic_order_atlas();
    void test_all_npc_spawns_are_static_movement();
    Ref<SceneTree> _tree();
    Ref<GameStateData> _state();
    Ref<Node> _temple(String path = TEMPLE_SCENE_PATH);
    void teardown() override;
    void _press(Ref<Node> scene, Int keycode);
    String _screen_text(Ref<Node> scene);
    void test_space_waits();
    void test_w_r_and_i_are_refused_with_the_city_answer();
    void test_an_unknown_key_answers_wie_bitte();
    void test_k_and_z_still_work();
    void test_the_fade_follows_the_four_original_colours();
    void test_the_orders_have_no_reset_step_unlike_the_skull_keep();
    void test_the_step_duration_is_the_measured_one();
    void test_every_fade_step_hits_its_colour_from_the_white_wall_tile();
    void test_the_controller_plays_the_fade_on_the_loaded_scene();
    void test_the_bannbrecher_holds_its_breath_before_the_flash();
    void test_a_successful_bannbrecher_runs_the_wall_fade();
    void test_no_answer_ends_with_the_cursor_and_costs_a_turn();
    void test_nein_hangs_on_the_direction_prompt();
    void test_the_typed_keyword_replaces_the_input_line();
    void test_the_refusal_is_yellow();
    void test_no_answer_is_yellow_in_the_black_tower();
    void test_every_bannbrecher_outcome_costs_a_turn();
};

String TestMagicOrderController::suite_name() {
    return "magic_order_controller"_s;
}

Ref<CityMapData> TestMagicOrderController::_map_data(String location_id) {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    Ref<CityMapData> map_data = loader->load_path("%s/%s.json"_s % array({MagicOrderCatalog::LOCATION_ROOT, location_id}));
    assert_true(map_data != nullptr, loader->last_error);
    return map_data;
}

void TestMagicOrderController::test_white_circle_and_black_tower_load_via_generic_city_map_loader() {
    Ref<CityMapData> white = _map_data("white_circle"_s);
    Ref<CityMapData> black = _map_data("black_tower"_s);
    assert_eq(white->area_id, 10);
    assert_eq(black->area_id, 11);
    assert_eq(white->width, 35);
    assert_eq(white->height, 43);
    assert_eq(black->width, 35);
    assert_eq(black->height, 43);
}

void TestMagicOrderController::test_player_starts_at_original_entry() {
    for (String location_id : array_of<String>({"white_circle"_s, "black_tower"_s})) {
        Ref<CityMapData> map_data = _map_data(location_id);
        assert_eq(map_data->get_entry_position(), Vector2i(17, 36));
    }
}

void TestMagicOrderController::test_exit_position_is_walkable_south_of_entry_and_within_bounds() {
    for (String location_id : array_of<String>({"white_circle"_s, "black_tower"_s})) {
        Ref<CityMapData> map_data = _map_data(location_id);
        Vector2i entry = map_data->get_entry_position();
        assert_true(map_data->is_exit(Vector2i(entry.x, entry.y + 1)));
        assert_true(map_data->get_exit_prompt(Vector2i(entry.x, entry.y + 1)).contains("VERLASSEN"_s));
    }
}

// Abweichung Nr. 134. `twnk`/`twnl` Z. 3300/3301 drucken die Ausgangsfrage
// als DREI Bildschirmzeilen -- `MÖCHTEST DU` / `DEN TEMPEL` bzw. `DEN TURM` /
// `VERLASSEN?`; das `{13}` nach den ersten beiden schliesst die Zeile, das
// fehlende nach `VERLASSEN?` laesst sie fuer die J/N-Abfrage offen.
//
// Bis zum 2026-08-21 lag der Text in beiden Ordensdateien als EIN String mit
// `|` als Trennzeichen (`MOECHTEST DU|DEN TURM|VERLASSEN?`). Niemand im Port
// teilt an `|` -- der Spieler sah die Striche, und das Textfenster schnitt
// den 32-Zeichen-Satz zeichenweise entzwei. Der alte Test hier fragte nur,
// ob `VERLASSEN` vorkommt, und sah an beidem vorbei.
void TestMagicOrderController::test_exit_prompt_is_three_screen_lines_not_one_string() {
    Dictionary expected = dict(
        {{"white_circle"_s, array({"MÖCHTEST DU"_s, "DEN TEMPEL"_s, "VERLASSEN?"_s})},
         {"black_tower"_s, array({"MÖCHTEST DU"_s, "DEN TURM"_s, "VERLASSEN?"_s})}});
    for (Variant location_id : expected.keys()) {
        Ref<CityMapData> map_data = _map_data(location_id.to<String>());
        Vector2i entry = map_data->get_entry_position();
        TypedArray<String> lines = map_data->get_exit_prompt_lines(Vector2i(entry.x, entry.y + 1));
        assert_eq(Array(lines), expected[location_id], "%s: Zeilen der Ausgangsfrage"_s % location_id);
        for (String line : lines) {
            assert_true(
                line.length() <= IngameScreen::MESSAGE_LOG_LINE_WIDTH,
                "%s: '%s' ist %d Zeichen breit"_s % array({location_id, line, line.length()}));
            assert_false(line.contains("|"_s), "%s: Trennzeichen im Anzeigetext"_s % location_id);
        }
        assert_false(
            map_data->get_exit_prompt(Vector2i(entry.x, entry.y + 1)).contains("MOECHTEST"_s),
            "%s: kein ASCII-Ersatz fuer Ö (Nr. 106/131)"_s % location_id);
    }
}

// Das bewegliche Pruefmass: die Ausgangsfrage nennt den Ort, und beide Orte
// nennen einen ANDEREN. Ein Test, der nur "MÖCHTEST DU" und "VERLASSEN?"
// prueft, bliebe auch dann gruen, wenn beide Orden denselben Text truegen.
void TestMagicOrderController::test_the_two_orders_name_different_places() {
    Dictionary lines;
    for (String location_id : array_of<String>({"white_circle"_s, "black_tower"_s})) {
        Ref<CityMapData> map_data = _map_data(location_id);
        Vector2i entry = map_data->get_entry_position();
        lines.set(location_id, map_data->get_exit_prompt_lines(Vector2i(entry.x, entry.y + 1))[1]);
    }
    assert_ne(lines["white_circle"_s], lines["black_tower"_s], "%s"_s % array({lines}));
}

void TestMagicOrderController::test_garthim_is_recognized_spell_master_without_spell_teacher_id() {
    Dictionary npc = _map_data("white_circle"_s)->get_npc_at(Vector2i(17, 3));
    assert_eq(to_string(npc.get("npc_id"_s, ""_s)), "white_circle_garthim"_s);
    assert_eq(to_string(npc.get("spell_master_id"_s, ""_s)), "white_circle_garthim"_s);
    assert_eq(to_string(npc.get("spell_teacher_id"_s, ""_s)), ""_s);
}

void TestMagicOrderController::test_ralph_is_recognized_spell_teacher_for_mag_licht() {
    Dictionary npc = _map_data("white_circle"_s)->get_npc_at(Vector2i(22, 28));
    assert_eq(to_string(npc.get("npc_id"_s, ""_s)), "white_circle_ralph"_s);
    assert_eq(to_string(npc.get("spell_teacher_id"_s, ""_s)), "white_circle_ralph"_s);
    assert_eq(to_int(npc.get("spell_id"_s, -1)), 1);
    assert_eq(to_string(npc.get("keyword"_s, ""_s)), "LICH"_s);
}

void TestMagicOrderController::test_ortwin_is_recognized_spell_teacher_for_donnerkeil() {
    Dictionary npc = _map_data("black_tower"_s)->get_npc_at(Vector2i(6, 21));
    assert_eq(to_string(npc.get("npc_id"_s, ""_s)), "black_tower_ortwin"_s);
    assert_eq(to_string(npc.get("spell_teacher_id"_s, ""_s)), "black_tower_ortwin"_s);
    assert_eq(to_int(npc.get("spell_id"_s, -1)), 9);
}

void TestMagicOrderController::test_magic_order_tile_catalog_resolves_atlas_coords_for_both_locations() {
    Ref<MagicOrderTileCatalog> catalog = make<MagicOrderTileCatalog>();
    assert_true(catalog->load_default(), catalog->last_error);
    assert_true(catalog->has_location("white_circle"_s));
    assert_true(catalog->has_location("black_tower"_s));
    Vector2i white_coords = catalog->get_atlas_coords("white_circle"_s, 21);
    Vector2i black_coords = catalog->get_atlas_coords("black_tower"_s, 18);
    assert_true(white_coords.y >= 0);
    assert_true(black_coords.y >= 0);
    assert_true(white_coords.y != black_coords.y, "White Circle und Black Tower muessen unterschiedliche Atlas-Zeilen haben."_s);
}

void TestMagicOrderController::test_tile_atlas_catalog_is_shared_base_type_for_renderer_reuse() {
    Ref<CityTileCatalog> city_catalog = make<CityTileCatalog>();
    Ref<MagicOrderTileCatalog> magic_order_catalog = make<MagicOrderTileCatalog>();
    assert_true(is<TileAtlasCatalog>(city_catalog));
    assert_true(is<TileAtlasCatalog>(magic_order_catalog));
}

void TestMagicOrderController::test_renderer_builds_tileset_from_magic_order_atlas() {
    Ref<CityMapRenderer> renderer = make<CityMapRenderer>();
    Ref<TileSet> tile_set = renderer->build_tileset(16, MagicOrderTileCatalog::ATLAS_PATH, MagicOrderTileCatalog::TILE_COUNT);
    assert_true(tile_set != nullptr, renderer->last_error);
}

void TestMagicOrderController::test_all_npc_spawns_are_static_movement() {
    for (String location_id : array_of<String>({"white_circle"_s, "black_tower"_s})) {
        for (Dictionary npc : _map_data(location_id)->get_npc_spawns()) {
            assert_eq(to_string(npc.get("movement_type"_s, ""_s)), "static"_s);
        }
    }
}

Ref<SceneTree> TestMagicOrderController::_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestMagicOrderController::_state() {
    Ref<GameStateData> existing = cast<GameStateData>(_tree()->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        existing->reset_for_tests();
        existing->begin_new_game();
        return existing;
    }
    _created_game_state = make<GameStateData>();
    _created_game_state->name = "GameState"_s;
    _tree()->root->add_child(_created_game_state);
    _created_game_state->begin_new_game();
    return _created_game_state;
}

Ref<Node> TestMagicOrderController::_temple(String path) {
    Ref<PackedScene> packed = cast<PackedScene>(ResourceLoader::load(path, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "white_circle_temple.tscn konnte nicht geladen werden"_s);
    Ref<Node> scene = packed->instantiate();
    _tree()->root->add_child(scene);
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

void TestMagicOrderController::teardown() {
    if (_created_scene != nullptr) {
        _created_scene->queue_free();
        _created_scene = nullptr;
    }
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

void TestMagicOrderController::_press(Ref<Node> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    scene->_unhandled_input(event);
}

String TestMagicOrderController::_screen_text(Ref<Node> scene) {
    Ref<IngameScreen> screen = invoke(scene, "get_ingame_screen"_s).to<IngameScreen>();
    assert_true(screen != nullptr, "IngameScreen fehlt"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_true(label != nullptr, "MessageLabel fehlt"_s);
    return label->text.replace("\n"_s, ""_s);
}

void TestMagicOrderController::test_space_waits() {
    _state();
    Ref<Node> scene = _temple();
    _press(scene, KEY_SPACE);
    assert_true(_screen_text(scene).contains("WARTEN..."_s));
}

void TestMagicOrderController::test_w_r_and_i_are_refused_with_the_city_answer() {
    _state();
    Ref<Node> scene = _temple();
    for (Array entry : array_of<Array>({array({KEY_W, "WAFFE"_s}), array({KEY_R, "RÜSTUNG"_s}), array({KEY_I, "INVENTUR"_s})})) {
        _press(scene, to_int(entry[0]));
        String text = _screen_text(scene);
        assert_true(text.contains(to_string(entry[1])), "Z. 129-131 benennen die Aktion zuerst"_s);
        assert_true(text.contains("MACH DAS"_s), "Z. 191"_s);
    }
}

void TestMagicOrderController::test_an_unknown_key_answers_wie_bitte() {
    _state();
    Ref<Node> scene = _temple();
    _press(scene, KEY_X);
    assert_true(_screen_text(scene).contains("WIE BITTE..?"_s));
}

// Die beiden belegten Tasten duerfen dabei nicht verloren gehen.
void TestMagicOrderController::test_k_and_z_still_work() {
    _state();
    Ref<Node> scene = _temple();
    _press(scene, KEY_K);
    assert_eq(invoke(scene, "get_input_mode"_s), MagicOrderController::InputMode::AWAITING_TALK_DIRECTION);
    // Richtung ins Leere beendet die Abfrage wieder.
    _press(scene, KEY_UP);
    assert_eq(invoke(scene, "get_input_mode"_s), MagicOrderController::InputMode::MOVEMENT);
    _press(scene, KEY_Z);
    assert_eq(invoke(scene, "get_input_mode"_s), MagicOrderController::InputMode::NON_COMBAT_MAGIC);
}

const TypedArray<Int>& TestMagicOrderController::FADE_STEPS() {
    static const TypedArray<Int> value = array_of<Int>({15, 12, 11, 0});
    return value;
}

void TestMagicOrderController::test_the_fade_follows_the_four_original_colours() {
    assert_eq(MagicOrderController::BANNBRECHER_FADE_COLOR_INDICES(), FADE_STEPS(), "twnk/twnl Z. 3026-3028"_s);
}

// **Der Unterschied zur Schaedelfeste, und der Grund fuer diesen Test.**
// `twnq` haengt Z. 3030 `POKE51200,1` an und stellt den Fels auf Weiss
// zurueck. `twnk` und `twnl` haben diese Zeile NICHT -- ihr `GOTO100` steht
// am Ende der Z. 3028. Wer die Schaedelfeste-Fassung uebertraegt, baut eine
// Rueckstellung ein, die es hier nicht gibt.
void TestMagicOrderController::test_the_orders_have_no_reset_step_unlike_the_skull_keep() {
    TypedArray<Int> order = MagicOrderController::BANNBRECHER_FADE_COLOR_INDICES();
    assert_eq(order[order.size() - 1], 0, "die Ordensausblendung endet auf Schwarz und bleibt dort"_s);
    TypedArray<Int> keep = SkullKeepController::BANNBRECHER_FADE_COLOR_INDICES();
    assert_eq(order, keep, "die vier Stufen selbst sind in beiden gleich"_s);
    // Und die Schaedelfeste stellt danach zurueck -- auf eine Farbe, die
    // in der Folge selbst nicht vorkommt.
    assert_eq(SkullKeepController::ROCK_COLOR_INDEX, 1, "twnq Z. 3030"_s);
    assert_false(order.has(SkullKeepController::ROCK_COLOR_INDEX), "bewegliches Pruefmass: die Rueckstellfarbe ist keine Stufe"_s);
}

// Die Schrittdauer ist am 2026-09-05 in **beiden** Ordenstreibern gemessen
// worden (34,05 bzw. 34,10 Jiffies), nicht aus der Schaedelfeste
// uebernommen. Bei 60 Jiffies je Sekunde sind das 0,5675 / 0,5683 s.
void TestMagicOrderController::test_the_step_duration_is_the_measured_one() {
    double built = MagicOrderController::BANNBRECHER_FADE_STEP_SECONDS;
    assert_true(absf(built - 0.568) < 0.001, "gebaut: %f"_s % built);
    // Beide Messungen liegen innerhalb einer Millisekunde um den gebauten
    // Wert -- ohne diese Zeile waere der Test auch fuer einen geratenen
    // Wert gruen.
    for (double jiffies : array_of<double>({34.05, 34.10})) {
        assert_true(absf(jiffies / 60.0 - built) < 0.001, "%f Jiffies ergeben %f s"_s % array({jiffies, jiffies / 60.0}));
    }
    // Und die Gegenprobe zur Methode: eine Schrittdauer OHNE den
    // Bildneuaufbau (32,2 Jiffies) waere um 6 % zu kurz und faellt hier auf.
    assert_true(absf(32.20 / 60.0 - built) > 0.001, "der Neuaufbau `SYS4361` gehoert in den Schritt"_s);
}

// Und die Ebene, auf der es zaehlt: die Mauerkachel liegt weiss im Atlas
// (Nr. 256), also trifft jede der vier Stufen ihre Farbe exakt.
void TestMagicOrderController::test_every_fade_step_hits_its_colour_from_the_white_wall_tile() {
    Ref<MagicOrderTileCatalog> catalog = make<MagicOrderTileCatalog>();
    assert_true(catalog->load_default(), catalog->last_error);
    for (String location_id : array_of<String>({"white_circle"_s, "black_tower"_s})) {
        Dictionary base_colors = catalog->get_base_color_indices(location_id);
        assert_true(
            base_colors.has(MagicOrderController::WALL_TILE_ID),
            "%s -- die Mauerkachel muss als laufzeitumgefaerbt gefuehrt sein"_s % location_id);
        Color atlas_colour = C64Palette::color(to_int(base_colors[MagicOrderController::WALL_TILE_ID]));
        for (Int colour_index : MagicOrderController::BANNBRECHER_FADE_COLOR_INDICES()) {
            Color target = C64Palette::color(colour_index);
            assert_eq(atlas_colour * target, target, "%s -- Stufe %d"_s % array({location_id, colour_index}));
        }
    }
}

// Der Aufruf haengt im Erfolgspfad des Zaubers, nicht am Fehlschlag.
void TestMagicOrderController::test_the_controller_plays_the_fade_on_the_loaded_scene() {
    _state();
    Ref<Node> scene = _temple();
    set_prop(scene, "bannbrecher_fade_step_seconds"_s, 0.0);
    set_prop(prop(scene, "_ingame_screen"_s), "spell_concentration_seconds"_s, 0.0);
    Ref<TileData> tile_data = invoke(scene, "_wall_tile_data"_s).to<TileData>();
    assert_true(tile_data != nullptr, "die Mauerkachel muss im TileSet stehen"_s);
    // Ruhezustand: Weiss aus Z. 2 `POKE51200,1` (Abweichung Nr. 255).
    assert_eq(tile_data->modulate, C64Palette::color(1));
    invoke(scene, "_play_bannbrecher_wall_fade"_s);
    // Ohne Pausen laeuft die Folge in einem Rutsch durch und endet auf
    // Schwarz -- Z. 3028, ohne Rueckstellung.
    assert_eq(
        prop(invoke(scene, "_wall_tile_data"_s), "modulate"_s), C64Palette::color(0),
        "twnk/twnl Z. 3028 endet auf Schwarz und stellt nicht zurueck"_s);
}

// Nr. 558: nach `DU KONZENTRIERST DICH...` steht die Mauer noch eine halbe
// Sekunde, und die Tasten warten.
void TestMagicOrderController::test_the_bannbrecher_holds_its_breath_before_the_flash() {
    Ref<GameStateData> state = _state();
    Ref<Node> scene = _temple();
    state->character->known_spell_ids = array_of<Int>({5});
    state->character->astral_energy = 100;
    state->character->charisma = 21;
    for (Int ingredient_id : array_of<Int>({3, 5, 7})) {
        state->character->set_ingredient_quantity(ingredient_id, 2);
    }
    set_prop(scene, "bannbrecher_fade_step_seconds"_s, 0.0);
    _press(scene, KEY_Z);
    set_prop(prop(prop(scene, "_non_combat_spell_conversation"_s), "rng"_s), "seed"_s, 1);
    Color before = prop(invoke(scene, "_wall_tile_data"_s), "modulate"_s).to<Color>();
    _press(scene, KEY_J);
    assert_true(prop(prop(prop(prop(scene, "_non_combat_spell_conversation"_s), "state"_s), "last_result"_s), "success"_s).to<bool>());
    assert_true(prop(scene, "_is_transitioning"_s).to<bool>());
    assert_eq(prop(invoke(scene, "_wall_tile_data"_s), "modulate"_s), before);
}

// **Die Ebene, auf der es zaehlt.** Die Pruefmasse oben sehen die
// Konstanten und einen von Hand gerufenen Ablauf; ob der Controller die
// Ausblendung im Erfolgspfad des Zaubers ueberhaupt anstoesst, sehen sie
// nicht. Bis zum 2026-09-05 tat er es nicht.
void TestMagicOrderController::test_a_successful_bannbrecher_runs_the_wall_fade() {
    Ref<GameStateData> state = _state();
    Ref<Node> scene = _temple();
    state->character->known_spell_ids = array_of<Int>({5});
    state->character->astral_energy = 100;
    state->character->astral_energy_max = 100;
    state->character->charisma = 21;
    // BLUTFLECHTE (3), TOTENBLUME (5), ALRAUNE (7) -- die G64-Maske des
    // BANNBRECHERs, siehe Abweichung Nr. 168.
    for (Int ingredient_id : array_of<Int>({3, 5, 7})) {
        state->character->set_ingredient_quantity(ingredient_id, 2);
    }
    set_prop(scene, "bannbrecher_fade_step_seconds"_s, 0.0);
    set_prop(prop(scene, "_ingame_screen"_s), "spell_concentration_seconds"_s, 0.0);
    _press(scene, KEY_Z);
    assert_eq(invoke(scene, "get_input_mode"_s), MagicOrderController::InputMode::NON_COMBAT_MAGIC);
    Variant conversation = prop(scene, "_non_combat_spell_conversation"_s);
    assert_true(conversation != nullptr, "der Ort bietet nur diesen einen Spruch an"_s);
    set_prop(prop(conversation, "rng"_s), "seed"_s, 1);
    Ref<TileData> tile_data = invoke(scene, "_wall_tile_data"_s).to<TileData>();
    assert_true(tile_data != nullptr);
    // Fremdfarbe davor, sonst waere der Test auch ohne jede Wirkung gruen.
    tile_data->modulate = Color::RED;
    _press(scene, KEY_J);
    assert_true(
        prop(prop(conversation, "state"_s), "last_result"_s) != nullptr
            && truthy(prop(prop(prop(conversation, "state"_s), "last_result"_s), "success"_s)),
        "der Spruch muss gelingen, sonst prueft der Test den falschen Zweig"_s);
    assert_eq(
        prop(invoke(scene, "_wall_tile_data"_s), "modulate"_s), C64Palette::color(0),
        "Z. 3026-3028 laufen und lassen die Mauer schwarz -- ohne Rueckstellung"_s);
}

// Nr. 310: `twnk` Z. 279 `IFH=.THENPRINT"{96}KEINE ANTWORT!":SYS5681:GOTO100`
// -- dieselbe Zeile wie in den Staedten (dort am G64-Original gemessen):
// `KEINE ANTWORT!` / leer / `▶`, und `GOTO100` zieht einen Zug.
void TestMagicOrderController::test_no_answer_ends_with_the_cursor_and_costs_a_turn() {
    Ref<GameStateData> state = _state();
    Ref<Node> scene = _temple();
    Dictionary keys = dict({{KEY_UP, Vector2i::UP}, {KEY_DOWN, Vector2i::DOWN}, {KEY_LEFT, Vector2i::LEFT}, {KEY_RIGHT, Vector2i::RIGHT}});
    Int empty_key = -1;
    for (Variant key : keys.keys()) {
        if (truthy(invoke(
                invoke(prop(scene, "_map_data"_s), "get_npc_at"_s, prop(invoke(scene, "get_player"_s), "map_position"_s) + keys[key]),
                "is_empty"_s))) {
            empty_key = key.to<Int>();
            break;
        }
    }
    assert_true(empty_key >= 0, "keine leere Nachbarzelle am Start"_s);
    if (empty_key < 0) {
        return;
    }
    _press(scene, KEY_K);
    Int turns_before = state->turn_counter_state->turns;
    _press(scene, empty_key);
    TypedArray<String> lines = prop(invoke(scene, "get_ingame_screen"_s), "_message_lines"_s).to<TypedArray<String>>();
    Int n = lines.size();
    assert_eq(
        lines.slice(n - 3), array_of<String>({"KEINE ANTWORT!"_s, ""_s, IngameScreen::MOVEMENT_CURSOR}), "war: %s"_s % array({lines}));
    assert_eq(state->turn_counter_state->turns, turns_before + 1, "GOTO100 ist ein Zug"_s);
}

// Nr. 316: `twnk` Z. 258 wie in den Staedten -- `NEIN` an der Abfragezeile,
// Leerzeile, Cursor.
void TestMagicOrderController::test_nein_hangs_on_the_direction_prompt() {
    _state();
    Ref<Node> scene = _temple();
    _press(scene, KEY_K);
    _press(scene, KEY_X);
    TypedArray<String> lines = prop(invoke(scene, "get_ingame_screen"_s), "_message_lines"_s).to<TypedArray<String>>();
    Int n = lines.size();
    assert_true(lines[n - 3].ends_with("NEIN"_s) && lines[n - 3].contains("RICHT.?"_s), "war: %s"_s % array({lines}));
    assert_eq(lines.slice(n - 2), array_of<String>({""_s, IngameScreen::MOVEMENT_CURSOR}), "war: %s"_s % array({lines}));
}

// Nr. 368: Z. 930 `PRINTU$` setzt EINEN Buchstaben hinter das Dreieck. Der
// Port haengte mit jeder Taste den ganzen Puffer an ("BBEBERBERUF?").
void TestMagicOrderController::test_the_typed_keyword_replaces_the_input_line() {
    Ref<GameStateData> state = _state();
    Ref<Node> scene = _temple();
    set_prop(
        scene, "_npc_keyword_conversation"_s,
        make<NpcKeywordConversation>("white_circle_ralph"_s, "white_circle"_s, "RALPH"_s, state->character, state));
    invoke(invoke(scene, "get_ingame_screen"_s), "show_idle_cursor"_s);
    for (String typed : array_of<String>({"B"_s, "BE"_s, "BER"_s})) {
        set_prop(prop(scene, "_npc_keyword_conversation"_s), "input_buffer"_s, typed);
        invoke(scene, "_redraw_npc_keyword_input"_s);
    }
    TypedArray<String> lines = prop(invoke(scene, "get_ingame_screen"_s), "_message_lines"_s).to<TypedArray<String>>();
    assert_eq(lines[lines.size() - 1], IngameScreen::MOVEMENT_CURSOR + "BER"_s, "war: %s"_s % array({lines}));
}

// Nr. 447: Z. 191 `{9E}MACH DAS` -- gelb.
void TestMagicOrderController::test_the_refusal_is_yellow() {
    _state();
    Ref<Node> scene = _temple();
    _press(scene, KEY_I);
    Int seen = 0;
    for (Dictionary entry : each<Dictionary>(cast<IngameScreen>(invoke(scene, "get_ingame_screen"_s))->snapshot_message_lines())) {
        if (one_of(to_string(entry["text"_s]), {"MACH DAS"_s, "DRAUSSEN!"_s})) {
            seen += 1;
            assert_eq(entry["color"_s], IngameScreen::PROMPT_COLOR(), to_string(entry["text"_s]));
        }
    }
    assert_eq(seen, 2);
}

// Nr. 448: `twnk` Z. 279 `{96}` hellrot, `twnl` Z. 260 `{9E}` gelb.
void TestMagicOrderController::test_no_answer_is_yellow_in_the_black_tower() {
    _state();
    for (bool black : array_of<bool>({false, true})) {
        Ref<Node> scene = _temple(black ? "res://scenes/magic_orders/black_circle_tower.tscn"_s : TEMPLE_SCENE_PATH);
        Int free = KEY_NONE;
        Dictionary keys =
            dict({{KEY_UP, Vector2i::UP}, {KEY_DOWN, Vector2i::DOWN}, {KEY_LEFT, Vector2i::LEFT}, {KEY_RIGHT, Vector2i::RIGHT}});
        for (Int key : each<Int>(keys.keys())) {
            if (truthy(invoke(
                    invoke(prop(scene, "_map_data"_s), "get_npc_at"_s, prop(invoke(scene, "get_player"_s), "map_position"_s) + keys[key]),
                    "is_empty"_s))) {
                free = key;
            }
        }
        _press(scene, KEY_K);
        _press(scene, free);
        Int seen = 0;
        for (Dictionary entry : each<Dictionary>(cast<IngameScreen>(invoke(scene, "get_ingame_screen"_s))->snapshot_message_lines())) {
            if (to_string(entry["text"_s]) == "KEINE ANTWORT!"_s) {
                seen += 1;
                assert_eq(entry["color"_s], black ? IngameScreen::PROMPT_COLOR() : IngameScreen::BLOCKED_MESSAGE_COLOR());
            }
        }
        assert_eq(seen, 1);
    }
}

// Abweichung Nr. 479 (`twnk` Z. 3004-3028): `N`, die Absagen und das Gelingen
// enden alle auf `GOTO100` -- das kostet je einen Zug.
void TestMagicOrderController::test_every_bannbrecher_outcome_costs_a_turn() {
    for (Array case_ : array_of<Array>({array({KEY_N, array_of<Int>({5})}), array({KEY_J, Array()}), array({KEY_J, array_of<Int>({5})})})) {
        Ref<GameStateData> state = _state();
        Ref<Node> scene = _temple();
        state->character->known_spell_ids.assign(case_[1].to<Array>());
        state->character->astral_energy = 100;
        state->character->charisma = 21;
        for (Int ingredient_id : array_of<Int>({3, 5, 7})) {
            state->character->set_ingredient_quantity(ingredient_id, 2);
        }
        set_prop(scene, "bannbrecher_fade_step_seconds"_s, 0.0);
        set_prop(prop(scene, "_ingame_screen"_s), "spell_concentration_seconds"_s, 0.0);
        Int turns_before = state->turn_counter_state->turns;
        _press(scene, KEY_Z);
        _press(scene, case_[0].to<Int>());
        assert_eq(state->turn_counter_state->turns, turns_before + 1, str(case_));
    }
}

static const ClassBinder<TestMagicOrderController> binder_TestMagicOrderController(
    "TestMagicOrderController", "res://tests/test_magic_order_controller.gd", [](ClassInfo& c) {
        c.test(
            "test_white_circle_and_black_tower_load_via_generic_city_map_loader",
            &TestMagicOrderController::test_white_circle_and_black_tower_load_via_generic_city_map_loader);
        c.test("test_player_starts_at_original_entry", &TestMagicOrderController::test_player_starts_at_original_entry);
        c.test(
            "test_exit_position_is_walkable_south_of_entry_and_within_bounds",
            &TestMagicOrderController::test_exit_position_is_walkable_south_of_entry_and_within_bounds);
        c.test(
            "test_exit_prompt_is_three_screen_lines_not_one_string",
            &TestMagicOrderController::test_exit_prompt_is_three_screen_lines_not_one_string);
        c.test("test_the_two_orders_name_different_places", &TestMagicOrderController::test_the_two_orders_name_different_places);
        c.test(
            "test_garthim_is_recognized_spell_master_without_spell_teacher_id",
            &TestMagicOrderController::test_garthim_is_recognized_spell_master_without_spell_teacher_id);
        c.test(
            "test_ralph_is_recognized_spell_teacher_for_mag_licht",
            &TestMagicOrderController::test_ralph_is_recognized_spell_teacher_for_mag_licht);
        c.test(
            "test_ortwin_is_recognized_spell_teacher_for_donnerkeil",
            &TestMagicOrderController::test_ortwin_is_recognized_spell_teacher_for_donnerkeil);
        c.test(
            "test_magic_order_tile_catalog_resolves_atlas_coords_for_both_locations",
            &TestMagicOrderController::test_magic_order_tile_catalog_resolves_atlas_coords_for_both_locations);
        c.test(
            "test_tile_atlas_catalog_is_shared_base_type_for_renderer_reuse",
            &TestMagicOrderController::test_tile_atlas_catalog_is_shared_base_type_for_renderer_reuse);
        c.test(
            "test_renderer_builds_tileset_from_magic_order_atlas",
            &TestMagicOrderController::test_renderer_builds_tileset_from_magic_order_atlas);
        c.test("test_all_npc_spawns_are_static_movement", &TestMagicOrderController::test_all_npc_spawns_are_static_movement);
        c.test("test_space_waits", &TestMagicOrderController::test_space_waits);
        c.test(
            "test_w_r_and_i_are_refused_with_the_city_answer", &TestMagicOrderController::test_w_r_and_i_are_refused_with_the_city_answer);
        c.test("test_an_unknown_key_answers_wie_bitte", &TestMagicOrderController::test_an_unknown_key_answers_wie_bitte);
        c.test("test_k_and_z_still_work", &TestMagicOrderController::test_k_and_z_still_work);
        c.test(
            "test_the_fade_follows_the_four_original_colours", &TestMagicOrderController::test_the_fade_follows_the_four_original_colours);
        c.test(
            "test_the_orders_have_no_reset_step_unlike_the_skull_keep",
            &TestMagicOrderController::test_the_orders_have_no_reset_step_unlike_the_skull_keep);
        c.test("test_the_step_duration_is_the_measured_one", &TestMagicOrderController::test_the_step_duration_is_the_measured_one);
        c.test(
            "test_every_fade_step_hits_its_colour_from_the_white_wall_tile",
            &TestMagicOrderController::test_every_fade_step_hits_its_colour_from_the_white_wall_tile);
        c.test(
            "test_the_controller_plays_the_fade_on_the_loaded_scene",
            &TestMagicOrderController::test_the_controller_plays_the_fade_on_the_loaded_scene);
        c.test(
            "test_the_bannbrecher_holds_its_breath_before_the_flash",
            &TestMagicOrderController::test_the_bannbrecher_holds_its_breath_before_the_flash);
        c.test(
            "test_a_successful_bannbrecher_runs_the_wall_fade",
            &TestMagicOrderController::test_a_successful_bannbrecher_runs_the_wall_fade);
        c.test(
            "test_no_answer_ends_with_the_cursor_and_costs_a_turn",
            &TestMagicOrderController::test_no_answer_ends_with_the_cursor_and_costs_a_turn);
        c.test("test_nein_hangs_on_the_direction_prompt", &TestMagicOrderController::test_nein_hangs_on_the_direction_prompt);
        c.test("test_the_typed_keyword_replaces_the_input_line", &TestMagicOrderController::test_the_typed_keyword_replaces_the_input_line);
        c.test("test_the_refusal_is_yellow", &TestMagicOrderController::test_the_refusal_is_yellow);
        c.test("test_no_answer_is_yellow_in_the_black_tower", &TestMagicOrderController::test_no_answer_is_yellow_in_the_black_tower);
        c.test("test_every_bannbrecher_outcome_costs_a_turn", &TestMagicOrderController::test_every_bannbrecher_outcome_costs_a_turn);
    });

}  // namespace ddd
