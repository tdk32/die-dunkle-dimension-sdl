// Uebersetzt aus tests/test_dungeon_combat_screen.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/dungeon3d/dungeon_3d_view.h"
#include "game/dungeon3d/dungeon_combat_state.h"
#include "game/dungeon3d/dungeon_monster_graphics.h"
#include "game/dungeon3d/dungeon_monster_stats.h"

namespace ddd {

// Prueft die Bildschirmanbindung des Dungeon-Kampfes (siehe
// docs/dungeon_combat_screen_analysis.md): kein Szenenwechsel, Monster
// gross ueber dem stehenden Dungeonblick, Kampftasten statt Bewegung.
// Die reine Kampflogik prueft test_dungeon_combat_state.gd.
class TestDungeonCombatScreen : public McpTestSuite {
    DDD_CLASS(TestDungeonCombatScreen, McpTestSuite)
public:
    static constexpr Int GOBLIN = 1;

    String suite_name() override;
    Ref<CharacterData> _character();
    Ref<DungeonCombatState> _combat(Int seed_value = 1);
    void test_monster_texture_is_a_sixtyfour_pixel_atlas_region();
    void test_monster_texture_keeps_transparent_background();
    void test_occupied_cells_are_opaque_black_not_transparent();
    void test_atlas_uses_only_white_and_black_so_modulate_stays_exact();
    void test_monster_colour_comes_from_the_monster_not_the_graphic();
    void test_flash_colours_are_recorded_in_order_for_the_screen();
    void test_every_flash_colour_maps_to_a_palette_entry();
    void test_monster_sits_on_the_original_screen_cell_not_centred();
    void test_combat_finishes_and_releases_the_screen();
};

String TestDungeonCombatScreen::suite_name() {
    return "dungeon_combat_screen"_s;
}

Ref<CharacterData> TestDungeonCombatScreen::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 3;
    character->attack = 20;
    character->defense = 0;
    character->vitality = 200;
    character->vitality_max = 200;
    character->food = 40;
    return character;
}

Ref<DungeonCombatState> TestDungeonCombatScreen::_combat(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    Ref<DungeonCombatState> state = make<DungeonCombatState>();
    assert_true(state->initialize(GOBLIN, _character(), 3, rng));
    return state;
}

void TestDungeonCombatScreen::test_monster_texture_is_a_sixtyfour_pixel_atlas_region() {
    // Das Original zeigt 8x8 Zeichen = 64x64 Pixel.
    Ref<DungeonCombatState> state = _combat();
    Ref<AtlasTexture> texture = DungeonMonsterGraphics::build_texture(state->monster_graphic_id);
    assert_true(texture != nullptr);
    assert_eq(Int(texture->region.size.x), DungeonMonsterGraphics::TILE_SIZE);
    assert_eq(Int(texture->region.size.y), DungeonMonsterGraphics::TILE_SIZE);
}

void TestDungeonCombatScreen::test_monster_texture_keeps_transparent_background() {
    // Der Dungeonblick muss hinter dem Monster sichtbar bleiben -- die
    // Grafik darf keinen deckenden Hintergrund haben.
    Ref<DungeonCombatState> state = _combat();
    Ref<AtlasTexture> texture = DungeonMonsterGraphics::build_texture(state->monster_graphic_id);
    Ref<Image> image = texture->atlas->get_image();
    Rect2 region = texture->region;
    Int transparent = 0;
    for (Int x = Int(region.position.x), x_end = Int(region.position.x + region.size.x); x < x_end; x += 2) {
        for (Int y = 0, y_end = Int(region.size.y); y < y_end; y += 2) {
            if (image->get_pixel(x, y).a == 0.0) {
                transparent += 1;
            }
        }
    }
    assert_gt(transparent, 0, "die Monstergrafik braucht transparente Bereiche"_s);
}

// Nutzerkorrektur + Live-VICE-Gegenprobe 2026-08-06: transparent sind nur
// GANZE Leerzeichen-Zellen. Innerhalb einer belegten Zelle zeichnet der C64
// im Standard-Textmodus ($D016 Bit 4 = 0, live geprüft) die gelöschten Bits
// in der Hintergrundfarbe $D021 = schwarz -- die Zelle stanzt die
// Wandtextur aus, was im Original als dunkler Saum um die Figur erscheint.
// Die frühere Fassung liess diese Bits transparent (Wand schien durch).
//
// Der Test rechnet exakt: belegte Zellen * 64 Pixel müssen opak sein,
// Leerzeichen-Zellen * 64 transparent -- keine Toleranz.
void TestDungeonCombatScreen::test_occupied_cells_are_opaque_black_not_transparent() {
    Dictionary data = DungeonMonsterGraphics::load_data();
    Ref<Texture2D> atlas = cast<Texture2D>(load(DungeonMonsterGraphics::ATLAS_PATH));
    Ref<Image> image = atlas->get_image();
    Int checked = 0;
    for (Variant entry : each<Variant>(data.get("graphics"_s, Array()))) {
        Int graphic_id = to_int(invoke(entry, "get"_s, "graphic_id"_s, -1));
        Int transparent_cells = to_int(invoke(entry, "get"_s, "transparent_cells"_s, -1));
        assert_true(transparent_cells >= 0, "transparent_cells fehlt bei Grafik %d"_s % graphic_id);
        Ref<AtlasTexture> texture = DungeonMonsterGraphics::build_texture(graphic_id);
        Rect2 region = texture->region;
        Int opaque = 0;
        Int transparent = 0;
        for (Int x = 0, x_end = Int(region.size.x); x < x_end; ++x) {
            for (Int y = 0, y_end = Int(region.size.y); y < y_end; ++y) {
                Color pixel = image->get_pixel(Int(region.position.x) + x, Int(region.position.y) + y);
                if (pixel.a == 0.0) {
                    transparent += 1;
                } else {
                    opaque += 1;
                }
            }
        }
        Int cell_pixels = Int(8) * 8;
        assert_eq(
            transparent, transparent_cells * cell_pixels,
            "Grafik %d: transparent soll %d sein, ist %d (opak %d, Region %s)"_s
                % array({graphic_id, transparent_cells * cell_pixels, transparent, opaque, region}));
        assert_eq(
            opaque, (64 - transparent_cells) * cell_pixels, "Grafik %d: belegte Zellen muessen vollflaechig opak sein"_s % graphic_id);
        checked += 1;
    }
    assert_eq(checked, 26, "alle 26 Grafiken pruefen"_s);
}

// Gegenprobe zur Färbung: Schwarz überlebt das `modulate` unverändert
// (0 * Farbe = 0), die Monsterfarbe wirkt also nur auf die weissen Pixel.
void TestDungeonCombatScreen::test_atlas_uses_only_white_and_black_so_modulate_stays_exact() {
    Ref<Texture2D> atlas = cast<Texture2D>(load(DungeonMonsterGraphics::ATLAS_PATH));
    Ref<Image> image = atlas->get_image();
    for (Int x = 0, x_end = image->get_width(); x < x_end; x += 3) {
        for (Int y = 0, y_end = image->get_height(); y < y_end; y += 3) {
            Color pixel = image->get_pixel(x, y);
            if (pixel.a == 0.0) {
                continue;
            }
            bool is_white = pixel.r == 1.0 && pixel.g == 1.0 && pixel.b == 1.0;
            bool is_black = pixel.r == 0.0 && pixel.g == 0.0 && pixel.b == 0.0;
            assert_true(is_white || is_black, "unerwartete Atlasfarbe bei (%d|%d): %s"_s % array({x, y, pixel}));
        }
    }
}

void TestDungeonCombatScreen::test_monster_colour_comes_from_the_monster_not_the_graphic() {
    Ref<DungeonCombatState> state = _combat();
    Color color = DungeonMonsterGraphics::get_monster_color(state->monster_color_index);
    assert_true(color.a > 0.0);
    // Zwei Monster mit derselben Grafik koennen unterschiedliche Farben
    // haben -- deshalb darf die Farbe nicht aus der Grafik stammen.
    Dictionary graphic_to_colors;
    for (Int index = 0; index < DungeonMonsterStats::MONSTER_COUNT; ++index) {
        Dictionary stats = DungeonMonsterStats::get_stats(index);
        Int graphic_id = to_int(stats.get("graphic_id"_s, -1));
        Array colors = graphic_to_colors.get(graphic_id, Array()).to<Array>();
        Int color_index = to_int(stats.get("color_index"_s, -1));
        if (!colors.has(color_index)) {
            colors.append(color_index);
        }
        graphic_to_colors.set(graphic_id, colors);
    }
    assert_eq(graphic_to_colors.size(), 26);
}

void TestDungeonCombatScreen::test_flash_colours_are_recorded_in_order_for_the_screen() {
    // Analyse Abschnitt 4: ein Zug kann mehrere Blitze erzeugen (erst der
    // Spielertreffer, danach der Gegnertreffer) -- die Anzeige braucht die
    // Reihenfolge, nicht nur den letzten Wert.
    bool found = false;
    for (Int seed_value = 0; seed_value < 400; ++seed_value) {
        Ref<DungeonCombatState> state = _combat(seed_value);
        state->monster_vitality_max = 100;
        state->monster_vitality = 100;
        state->attack();
        if (state->last_flash_color_indices.size() < 2) {
            continue;
        }
        for (Int color_index : state->last_flash_color_indices) {
            assert_true(color_index >= 0 && color_index <= 15);
        }
        found = true;
        break;
    }
    assert_true(found, "innerhalb von 400 Seeds muss ein Zug mit zwei Blitzen auftreten"_s);
}

void TestDungeonCombatScreen::test_every_flash_colour_maps_to_a_palette_entry() {
    for (Int color_index : array_of<Int>({6, 5, 2, 1, 8})) {
        Color color = DungeonMonsterGraphics::get_monster_color(color_index);
        assert_true(color.a > 0.0, "Blitzfarbe %d muss in der Palette liegen"_s % color_index);
    }
}

// Nutzerkorrektur + Live-VICE-Gegenprobe 2026-08-06: die Figur wird NICHT
// im Sichtfenster zentriert. Die Originalroutine `SYS50976` ($C720)
// schreibt ab Bildschirm-RAM $0610 / Farb-RAM $DA10 -- Offset 528 im
// 40x25-Raster, also Zelle Spalte 8 / Zeile 13 absolut, in der bei Spalte 1
// / Zeile 1 beginnenden Kartenfläche folglich Zelle (7|12) = Pixel (56|96).
// Horizontal deckt sich das mit einer Zentrierung, vertikal steht die Figur
// 40 Pixel tiefer -- am Boden statt in der Fenstermitte.
void TestDungeonCombatScreen::test_monster_sits_on_the_original_screen_cell_not_centred() {
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/dungeon3d/schatzhoehle.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr);
    Ref<Node> scene = packed->instantiate();
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(scene);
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
    Ref<Dungeon3DView> view = cast<Dungeon3DView>(
        scene->get_node("IngameScreen/ContentRoot/GameViewportContainer/ViewportContainer/SubViewport/Dungeon3DView"_s));
    Ref<TextureRect> stamp_view = cast<TextureRect>(view->get_node("StampView"_s));
    Ref<DungeonCombatState> state = _combat();
    view->show_combat_monster(state->monster_graphic_id, state->monster_color_index);
    Ref<TextureRect> monster = cast<TextureRect>(stamp_view->get_node("MonsterView"_s));
    assert_eq(monster->position, Vector2(56.0, 96.0), "Monster muss auf der Originalzelle (7|12) sitzen"_s);
    // Gegenprobe: vertikal ausdrücklich NICHT zentriert (das war der Fehler).
    double centred_y = (stamp_view->get_size().y - DungeonMonsterGraphics::TILE_SIZE) * 0.5;
    assert_true(monster->position.y > centred_y, "die Figur steht tiefer als die Fenstermitte"_s);
    assert_eq(monster->position.y - centred_y, 40.0, "genau 5 Zeichenzeilen tiefer"_s);
    // Die Grafik muss vollständig im 176x176-Sichtfenster bleiben.
    assert_true(monster->position.y + DungeonMonsterGraphics::TILE_SIZE <= stamp_view->get_size().y);
    assert_true(monster->position.x + DungeonMonsterGraphics::TILE_SIZE <= stamp_view->get_size().x);
    scene->queue_free();
}

void TestDungeonCombatScreen::test_combat_finishes_and_releases_the_screen() {
    // Nach dem Kampfende muss der Zustand abgeschlossen sein, damit der
    // Controller das Monster wieder ausblenden und die Eingabe freigeben
    // kann.
    Ref<DungeonCombatState> state = _combat();
    state->flee();
    assert_true(state->combat_finished);
    assert_true(state->escaped);
    assert_eq(state->phase, DungeonCombatState::Phase::ESCAPED);
}

static const ClassBinder<TestDungeonCombatScreen> binder_TestDungeonCombatScreen(
    "TestDungeonCombatScreen", "res://tests/test_dungeon_combat_screen.gd", [](ClassInfo& c) {
        c.test(
            "test_monster_texture_is_a_sixtyfour_pixel_atlas_region",
            &TestDungeonCombatScreen::test_monster_texture_is_a_sixtyfour_pixel_atlas_region);
        c.test(
            "test_monster_texture_keeps_transparent_background",
            &TestDungeonCombatScreen::test_monster_texture_keeps_transparent_background);
        c.test(
            "test_occupied_cells_are_opaque_black_not_transparent",
            &TestDungeonCombatScreen::test_occupied_cells_are_opaque_black_not_transparent);
        c.test(
            "test_atlas_uses_only_white_and_black_so_modulate_stays_exact",
            &TestDungeonCombatScreen::test_atlas_uses_only_white_and_black_so_modulate_stays_exact);
        c.test(
            "test_monster_colour_comes_from_the_monster_not_the_graphic",
            &TestDungeonCombatScreen::test_monster_colour_comes_from_the_monster_not_the_graphic);
        c.test(
            "test_flash_colours_are_recorded_in_order_for_the_screen",
            &TestDungeonCombatScreen::test_flash_colours_are_recorded_in_order_for_the_screen);
        c.test(
            "test_every_flash_colour_maps_to_a_palette_entry", &TestDungeonCombatScreen::test_every_flash_colour_maps_to_a_palette_entry);
        c.test(
            "test_monster_sits_on_the_original_screen_cell_not_centred",
            &TestDungeonCombatScreen::test_monster_sits_on_the_original_screen_cell_not_centred);
        c.test("test_combat_finishes_and_releases_the_screen", &TestDungeonCombatScreen::test_combat_finishes_and_releases_the_screen);
    });

}  // namespace ddd
