// Uebersetzt aus tests/test_ddd_border.gd
#include "tests/suite.h"

#include "game/ui/c64_palette.h"
#include "game/ui/ddd_map_name_banner.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Prueft den extrahierten Ingame-Rahmen (siehe
// docs/ingame_border_analysis.md, tools/extract_ingame_border.py).
// Der Atlas enthaelt zwei nebeneinanderliegende 3x3-Nine-Patch-Bloecke
// ("map" und "status"), da beide Boxen an ihrer Beruehrungsstelle oben
// ein T-Verbindungsstueck statt einer einfachen Ecke brauchen.
class TestDddBorder : public McpTestSuite {
    DDD_CLASS(TestDddBorder, McpTestSuite)
public:
    inline static const String ATLAS_PATH = "res://assets/ui/border/ddd_border_tiles.png"_s;
    inline static const String JSON_PATH = "res://assets/ui/border/ddd_border_tiles.json"_s;
    inline static const String MANIFEST_PATH = "res://assets/ui/border/ddd_border_manifest.json"_s;

    String suite_name() override;
    Dictionary _load_json();
    Dictionary _tile_names(Dictionary block);
    Vector2i _tile_position(Dictionary block, String name);
    void test_border_atlas_exists();
    void test_manifest_exists();
    void test_tile_size_is_8x8();
    void test_map_and_status_blocks_present_with_all_nine_patch_tiles();
    void test_atlas_texture_size_matches_two_nine_patch_blocks();
    void test_border_color_is_the_measured_palette_index();
    void test_the_banner_draws_in_the_same_colour_as_the_border();
    Ref<Image> _load_atlas_image();
    void test_horizontal_edge_matches_native_charset_pattern();
    void test_map_top_left_corner_opens_downward_and_rightward();
    void test_map_top_right_and_status_top_left_use_native_t_junction();
    void test_status_bottom_left_is_native_taper_corner();
    void test_the_taper_corner_is_not_shown_through_by_the_map_edge();
    void test_the_status_corner_mask_covers_exactly_that_cell();
    Ref<SceneTree> _scene_tree();
};

String TestDddBorder::suite_name() {
    return "ddd_border"_s;
}

Dictionary TestDddBorder::_load_json() {
    Ref<FileAccess> file = FileAccess::open(JSON_PATH, FileAccess::READ);
    assert_true(file != nullptr, "ddd_border_tiles.json konnte nicht geoeffnet werden"_s);
    Ref<JSON> json = make<JSON>();
    Int parse_result = json->parse(file->get_as_text());
    file->close();
    assert_eq(parse_result, OK);
    return json->get_data().to<Dictionary>();
}

Dictionary TestDddBorder::_tile_names(Dictionary block) {
    Dictionary names;
    for (Variant tile : each<Variant>(block.get("tiles"_s, Array()))) {
        names.set(to_string(invoke(tile, "get"_s, "name"_s, ""_s)), true);
    }
    return names;
}

Vector2i TestDddBorder::_tile_position(Dictionary block, String name) {
    for (Variant tile : each<Variant>(block.get("tiles"_s, Array()))) {
        if (to_string(invoke(tile, "get"_s, "name"_s, ""_s)) == name) {
            Dictionary position = invoke(tile, "get"_s, "atlas_position"_s, Dictionary()).to<Dictionary>();
            return Vector2i(to_int(position.get("x"_s, 0)), to_int(position.get("y"_s, 0)));
        }
    }
    return Vector2i(-1, -1);
}

void TestDddBorder::test_border_atlas_exists() {
    assert_true(ResourceLoader::exists(ATLAS_PATH), "Rahmenatlas fehlt: %s"_s % ATLAS_PATH);
}

void TestDddBorder::test_manifest_exists() {
    assert_true(FileAccess::file_exists(MANIFEST_PATH), "Manifest fehlt: %s"_s % MANIFEST_PATH);
}

void TestDddBorder::test_tile_size_is_8x8() {
    Dictionary data = _load_json();
    Dictionary tile_size = data.get("tile_size"_s, Dictionary()).to<Dictionary>();
    assert_eq(to_int(tile_size.get("width"_s, 0)), 8);
    assert_eq(to_int(tile_size.get("height"_s, 0)), 8);
}

void TestDddBorder::test_map_and_status_blocks_present_with_all_nine_patch_tiles() {
    Dictionary data = _load_json();
    Dictionary blocks = data.get("blocks"_s, Dictionary()).to<Dictionary>();
    assert_true(blocks.has("map"_s), "Block 'map' fehlt"_s);
    assert_true(blocks.has("status"_s), "Block 'status' fehlt"_s);
    for (String block_name : array_of<String>({"map"_s, "status"_s})) {
        Dictionary names = _tile_names(blocks[block_name].to<Dictionary>());
        for (String expected_name : array_of<String>(
                 {"corner_top_left"_s, "corner_top_right"_s, "corner_bottom_left"_s, "corner_bottom_right"_s, "edge_top"_s, "edge_bottom"_s,
                  "edge_left"_s, "edge_right"_s, "center"_s})) {
            assert_true(names.has(expected_name), "Block %s: Rahmenkachel fehlt: %s"_s % array({block_name, expected_name}));
        }
        assert_eq(invoke(invoke(blocks[block_name], "get"_s, "tiles"_s, Array()), "size"_s), 9);
    }
}

void TestDddBorder::test_atlas_texture_size_matches_two_nine_patch_blocks() {
    Dictionary data = _load_json();
    Dictionary atlas_size = data.get("atlas_size"_s, Dictionary()).to<Dictionary>();
    Ref<Texture2D> texture = cast<Texture2D>(load(ATLAS_PATH));
    assert_eq(texture->get_width(), to_int(atlas_size.get("width"_s, 0)));
    assert_eq(texture->get_height(), to_int(atlas_size.get("height"_s, 0)));
    // Zwei 24x24-Bloecke nebeneinander plus 2 freistehende 8x8-Endkappen-
    // Tiles fuer das Dungeon-Namensbanner (siehe Modul-Docstring in
    // tools/extract_ingame_border.py, Abschnitt 0.3-Korrektur).
    assert_eq(to_int(atlas_size.get("width"_s, 0)), 64);
    assert_eq(to_int(atlas_size.get("height"_s, 0)), 24);
}

// Abweichung Nr. 203.2. Hier stand bis zum 2026-08-26 `162/144/249` -- ein
// aus einem JPEG-Screenshot gemittelter Wert, den der Test als richtig
// festschrieb. Am laufenden Original gemessen ist die Farbe dagegen exakt:
// das Farb-RAM ($D800 ff.) fuehrt fuer ALLE 134 Rahmenzellen und beide
// Bannerendkappen den Code $0E = 14.
//
// Der Test rechnet jetzt gegen `C64Palette` statt gegen Literale -- wer die
// Palette austauscht, sieht es hier sofort.
void TestDddBorder::test_border_color_is_the_measured_palette_index() {
    Dictionary data = _load_json();
    Dictionary color = data.get("border_color"_s, Dictionary()).to<Dictionary>();
    Color expected = C64Palette::COLORS()[DddMapNameBanner::BORDER_COLOR_INDEX];
    assert_eq(to_int(color.get("r"_s, 0)), Int(roundf(expected.r * 255.0)));
    assert_eq(to_int(color.get("g"_s, 0)), Int(roundf(expected.g * 255.0)));
    assert_eq(to_int(color.get("b"_s, 0)), Int(roundf(expected.b * 255.0)));
    // Und die alte Naeherung darf nicht zurueckkommen.
    assert_false(
        to_int(color.get("r"_s, 0)) == 162 && to_int(color.get("g"_s, 0)) == 144,
        "162/144/249 war die JPEG-Naeherung, nicht die gemessene Farbe"_s);
}

// Dieselbe Farbe muss auch das Namensbanner zeichnen -- es hatte die
// Naeherung als eigenen Vorgabewert und malte seine Endkappen deshalb
// sichtbar heller als den Rahmen daneben (Nr. 203.2).
void TestDddBorder::test_the_banner_draws_in_the_same_colour_as_the_border() {
    Ref<DddMapNameBanner> banner = make<DddMapNameBanner>();
    assert_eq(banner->border_color, IngameScreen::BORDER_COLOR(), "Endkappen und Rahmen tragen im Original denselben Farbcode $0E"_s);
    assert_eq(banner->border_color, C64Palette::COLORS()[14]);
    banner->free();
}

Ref<Image> TestDddBorder::_load_atlas_image() {
    Ref<Texture2D> texture = cast<Texture2D>(load(ATLAS_PATH));
    return texture->get_image();
}

// Kantenstuecke stammen aus dem nativen 8x8-Zeichensatz ddd.chra.prg
// (Zeichen 64 horizontal, exakter Bit-Treffer, siehe
// docs/ingame_border_analysis.md Abschnitt 0.1), nicht mehr aus dem
// herunterskalierten border.bmp -- diese Pruefung stellt sicher, dass die
// Kante scharf/pixelgenau bleibt und nicht versehentlich wieder auf eine
// verlustbehaftete Quelle zurueckfaellt.
void TestDddBorder::test_horizontal_edge_matches_native_charset_pattern() {
    Ref<Image> image = _load_atlas_image();
    Dictionary data = _load_json();
    Vector2i edge_position =
        _tile_position(invoke(data.get("blocks"_s, Dictionary()), "get"_s, "map"_s, Dictionary()).to<Dictionary>(), "edge_top"_s);
    // Erwartetes Bitmuster von Zeichen 64 in ddd.chra.prg: Zeilen 1-2 und
    // 5-6 komplett gefuellt, Rest leer (siehe tools/extract_ingame_border.py).
    Array expected_filled_rows = array({1, 2, 5, 6});
    for (Int y = 0; y < 8; ++y) {
        bool should_be_filled = expected_filled_rows.has(y);
        for (Int x = 0; x < 8; ++x) {
            Color pixel = image->get_pixel(edge_position.x + x, edge_position.y + y);
            assert_eq(pixel.a > 0.0, should_be_filled, "Kantenpixel (%d,%d) falsch"_s % array({x, y}));
        }
    }
}

// Regressionstest fuer den korrigierten Eckenbug (siehe
// docs/ingame_border_analysis.md Abschnitt 0.2): border.bmp Tile 2 ist die
// BOTTOM-LEFT-Ecke, nicht TOP-LEFT -- die Ecken oben und unten waren
// zuvor vertauscht. Diese Pruefung stellt sicher, dass die TOP-LEFT-Ecke
// der Kartenbox Tinte an ihrer UNTEREN und RECHTEN Kante traegt (also nach
// unten und rechts "oeffnet", wie es fuer eine echte obere linke Ecke
// noetig ist), nicht an der oberen/linken Kante.
void TestDddBorder::test_map_top_left_corner_opens_downward_and_rightward() {
    Ref<Image> image = _load_atlas_image();
    Dictionary data = _load_json();
    Vector2i position =
        _tile_position(invoke(data.get("blocks"_s, Dictionary()), "get"_s, "map"_s, Dictionary()).to<Dictionary>(), "corner_top_left"_s);
    bool top_row_ink = false;
    bool left_col_ink = false;
    bool bottom_row_ink = false;
    bool right_col_ink = false;
    for (Int i = 0; i < 8; ++i) {
        if (image->get_pixel(position.x + i, position.y).a > 0.0) {
            top_row_ink = true;
        }
        if (image->get_pixel(position.x, position.y + i).a > 0.0) {
            left_col_ink = true;
        }
        if (image->get_pixel(position.x + i, position.y + 7).a > 0.0) {
            bottom_row_ink = true;
        }
        if (image->get_pixel(position.x + 7, position.y + i).a > 0.0) {
            right_col_ink = true;
        }
    }
    assert_false(top_row_ink, "TOP-LEFT-Ecke sollte keine Tinte an der oberen Kante haben"_s);
    assert_false(left_col_ink, "TOP-LEFT-Ecke sollte keine Tinte an der linken Kante haben"_s);
    assert_true(bottom_row_ink, "TOP-LEFT-Ecke sollte Tinte an der unteren Kante haben (Uebergang zur linken Kantenkachel darunter)"_s);
    assert_true(right_col_ink, "TOP-LEFT-Ecke sollte Tinte an der rechten Kante haben (Uebergang zur oberen Kantenkachel rechts)"_s);
}

// Auf Hinweis des Nutzers ergaenzt: an der Beruehrungsstelle von Kartenbox
// und Statusbox oben braucht es ein echtes T-Verbindungsstueck (Zeichen
// 114 in ddd.chra.prg), keine einfache 90-Grad-Ecke -- sonst wuerden sich
// dort zwei falsch orientierte Kurven ueberlappen.
void TestDddBorder::test_map_top_right_and_status_top_left_use_native_t_junction() {
    Ref<Image> image = _load_atlas_image();
    Dictionary data = _load_json();
    Dictionary blocks = data.get("blocks"_s, Dictionary()).to<Dictionary>();
    Vector2i map_position = _tile_position(blocks.get("map"_s, Dictionary()).to<Dictionary>(), "corner_top_right"_s);
    Vector2i status_position = _tile_position(blocks.get("status"_s, Dictionary()).to<Dictionary>(), "corner_top_left"_s);
    // Erwartetes Bitmuster von Zeichen 114: Zeilen 1-2 komplett gefuellt
    // (wie die horizontale Kante), danach Verjuengung zur vertikalen
    // Kantenbreite (siehe tools/extract_ingame_border.py).
    for (Vector2i position : array_of<Vector2i>({map_position, status_position})) {
        bool row1_full = true;
        bool row2_full = true;
        for (Int x = 0; x < 8; ++x) {
            row1_full = row1_full && image->get_pixel(position.x + x, position.y + 1).a > 0.0;
            row2_full = row2_full && image->get_pixel(position.x + x, position.y + 2).a > 0.0;
        }
        assert_true(row1_full, "T-Stueck: Zeile 1 sollte komplett gefuellt sein"_s);
        assert_true(row2_full, "T-Stueck: Zeile 2 sollte komplett gefuellt sein"_s);
        bool bottom_row_partial = false;
        bool bottom_row_not_full = false;
        for (Int x = 0; x < 8; ++x) {
            if (image->get_pixel(position.x + x, position.y + 7).a > 0.0) {
                bottom_row_partial = true;
            } else {
                bottom_row_not_full = true;
            }
        }
        assert_true(bottom_row_partial, "T-Stueck: unterste Zeile sollte den vertikalen Stamm zeigen"_s);
        assert_true(bottom_row_not_full, "T-Stueck: unterste Zeile sollte schmaler als die volle Breite sein"_s);
    }
}

// Auf Hinweis des Nutzers ergaenzt: an der Statusbox-unten-links-Position
// laeuft die Kartentrennlinie ohne weitere Verzweigung gerade weiter --
// dort darf keine gerundete Ecke erscheinen, sondern nur die schlichte
// vertikale Kante (Zeichen 35).
// Korrektur (Live-VICE-Befund, siehe docs/ingame_border_analysis.md
// Abschnitt 0.3): die Statusbox hat unten links KEINE schlichte
// Vertikalkante, sondern eine eigene fuenfte Eckform (natives Zeichen
// $6B, ein "Verjuengungs"-Muster). Fruehere Testannahme war falsch und
// wurde entsprechend ersetzt.
void TestDddBorder::test_status_bottom_left_is_native_taper_corner() {
    Ref<Image> image = _load_atlas_image();
    Dictionary data = _load_json();
    Vector2i position = _tile_position(
        invoke(data.get("blocks"_s, Dictionary()), "get"_s, "status"_s, Dictionary()).to<Dictionary>(), "corner_bottom_left"_s);
    // Erwartetes Muster von Zeichen $6B (live per VICE-Speicherauslesung
    // verifiziert, Bytes 66 67 63 60 60 63 67 66).
    Array expected_rows = array(
        {array({false, true, true, false, false, true, true, false}), array({false, true, true, false, false, true, true, true}),
         array({false, true, true, false, false, false, true, true}), array({false, true, true, false, false, false, false, false}),
         array({false, true, true, false, false, false, false, false}), array({false, true, true, false, false, false, true, true}),
         array({false, true, true, false, false, true, true, true}), array({false, true, true, false, false, true, true, false})});
    for (Int y = 0; y < 8; ++y) {
        Array row_pattern;
        for (Int x = 0; x < 8; ++x) {
            row_pattern.append(image->get_pixel(position.x + x, position.y + y).a > 0.0);
        }
        assert_eq(row_pattern, expected_rows[y], "Zeile %d weicht vom erwarteten $6B-Muster ab"_s % y);
    }
}

// --- Nr. 203.1: die Sonderecke darf nicht durchschienen werden ---------------

// Kartenkasten und Statuskasten teilen sich Bildschirmspalte 23. In elf der
// zwoelf gemeinsamen Zellen zeichnen beide DASSELBE Zeichen -- $72 in
// Zeile 0, $23 in den Zeilen 1-10. Nur in Zeile 11 nicht: dort setzt der
// Kartenkasten seine durchgehende Kante $23, der Statuskasten seine
// Sonderecke $6B darueber.
//
// $6B ist an genau den Stellen TRANSPARENT, an denen die rechte der beiden
// Vertikallinien enden soll. Ohne Maske scheint die Kante durch und die
// Verjuengung verschwindet -- sechs Pixel.
void TestDddBorder::test_the_taper_corner_is_not_shown_through_by_the_map_edge() {
    Ref<Image> image = _load_atlas_image();
    Dictionary data = _load_json();
    Vector2i taper = _tile_position(
        invoke(data.get("blocks"_s, Dictionary()), "get"_s, "status"_s, Dictionary()).to<Dictionary>(), "corner_bottom_left"_s);
    Vector2i edge =
        _tile_position(invoke(data.get("blocks"_s, Dictionary()), "get"_s, "map"_s, Dictionary()).to<Dictionary>(), "edge_right"_s);
    // Es muss Pixel geben, die die Kante traegt und die Sonderecke NICHT --
    // sonst gaebe es das Problem gar nicht, und der Test pruefte nichts.
    Int shown_through = 0;
    for (Int y = 0; y < 8; ++y) {
        for (Int x = 0; x < 8; ++x) {
            bool edge_ink = image->get_pixel(edge.x + x, edge.y + y).a > 0.0;
            bool taper_ink = image->get_pixel(taper.x + x, taper.y + y).a > 0.0;
            if (edge_ink && !taper_ink) {
                shown_through += 1;
            }
        }
    }
    assert_eq(shown_through, 6, "genau sechs Pixel der Kante liegen dort, wo $6B sich verjuengt"_s);
}

// Und deshalb braucht es die deckende Maske zwischen den beiden Rahmen.
void TestDddBorder::test_the_status_corner_mask_covers_exactly_that_cell() {
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/ui/ingame_screen.tscn"_s));
    assert_true(packed != nullptr);
    Ref<IngameScreen> screen = cast<IngameScreen>(packed->instantiate());
    _scene_tree()->root->add_child(screen);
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
    Ref<ColorRect> mask = cast<ColorRect>(screen->get_node_or_null("BorderLayer/StatusCornerMask"_s));
    assert_true(mask != nullptr, "die Maske fehlt"_s);
    assert_eq(mask->position, Vector2(double(IngameScreen::STATUS_AREA_ORIGIN.x), 88.0), "Spalte 23, Zeile 11"_s);
    assert_eq(mask->get_size(), Vector2(IngameScreen::CHAR_SIZE), "genau eine Zelle"_s);
    assert_eq(mask->color, Color::BLACK, "deckend, sonst scheint die Kante weiter durch"_s);
    // Die Reihenfolge entscheidet: nach dem Kartenrahmen, vor dem Statusrahmen.
    Ref<Node> layer = screen->get_node("BorderLayer"_s);
    Int map_index = layer->get_node("MapBorder"_s)->get_index();
    Int mask_index = mask->get_index();
    Int status_index = layer->get_node("StatusBorder"_s)->get_index();
    assert_true(
        map_index < mask_index && mask_index < status_index,
        "die Maske muss ZWISCHEN den beiden Rahmen liegen (%d < %d < %d)"_s % array({map_index, mask_index, status_index}));
    screen->queue_free();
}

Ref<SceneTree> TestDddBorder::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

static const ClassBinder<TestDddBorder> binder_TestDddBorder("TestDddBorder", "res://tests/test_ddd_border.gd", [](ClassInfo& c) {
    c.test("test_border_atlas_exists", &TestDddBorder::test_border_atlas_exists);
    c.test("test_manifest_exists", &TestDddBorder::test_manifest_exists);
    c.test("test_tile_size_is_8x8", &TestDddBorder::test_tile_size_is_8x8);
    c.test(
        "test_map_and_status_blocks_present_with_all_nine_patch_tiles",
        &TestDddBorder::test_map_and_status_blocks_present_with_all_nine_patch_tiles);
    c.test("test_atlas_texture_size_matches_two_nine_patch_blocks", &TestDddBorder::test_atlas_texture_size_matches_two_nine_patch_blocks);
    c.test("test_border_color_is_the_measured_palette_index", &TestDddBorder::test_border_color_is_the_measured_palette_index);
    c.test(
        "test_the_banner_draws_in_the_same_colour_as_the_border", &TestDddBorder::test_the_banner_draws_in_the_same_colour_as_the_border);
    c.test("test_horizontal_edge_matches_native_charset_pattern", &TestDddBorder::test_horizontal_edge_matches_native_charset_pattern);
    c.test("test_map_top_left_corner_opens_downward_and_rightward", &TestDddBorder::test_map_top_left_corner_opens_downward_and_rightward);
    c.test(
        "test_map_top_right_and_status_top_left_use_native_t_junction",
        &TestDddBorder::test_map_top_right_and_status_top_left_use_native_t_junction);
    c.test("test_status_bottom_left_is_native_taper_corner", &TestDddBorder::test_status_bottom_left_is_native_taper_corner);
    c.test(
        "test_the_taper_corner_is_not_shown_through_by_the_map_edge",
        &TestDddBorder::test_the_taper_corner_is_not_shown_through_by_the_map_edge);
    c.test("test_the_status_corner_mask_covers_exactly_that_cell", &TestDddBorder::test_the_status_corner_mask_covers_exactly_that_cell);
});

}  // namespace ddd
