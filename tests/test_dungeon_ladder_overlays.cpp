// Uebersetzt aus tests/test_dungeon_ladder_overlays.gd
#include "tests/suite.h"

#include "game/dungeon3d/dungeon_catalog.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_stamp_renderer.h"
#include "game/ui/c64_palette.h"

namespace ddd {

// Abweichung Nr. 234: die Leiter-Ringe 3, 4 und 5 zeichneten fuer
// LADDER_DOWN dieselbe Grafik wie fuer LADDER_UP.
//
// Das Original haelt fuer JEDE der sechs Entfernungen zwei eigene
// Programmzeilen bereit (ddd.twnm.prg; `J` ist der Tilecode, `I` die
// Entfernung; J=3 ist LADDER_UP, J=4 ist LADDER_DOWN):
//
//   I=0  Z. 380-382 (J=4)   gegen  Z. 385-387 (J=3)
//   I=1  Z. 370-372         gegen  Z. 374-375
//   I=2  Z. 366             gegen  Z. 368
//   I=3  Z. 362             gegen  Z. 364
//   I=4  Z. 352             gegen  Z. 354
//   I=5  Z. 342             gegen  Z. 344
//
// Fuer I=3/4/5 war im Port nur die J=3-Zeile gebaut. Die acht Glyphen der
// J=4-Zeilen ($5F/$60, $63/$64, $65-$68) fehlten ausserdem im
// Glyphenatlas -- und DAS ist der gefaehrlichere Teil: _draw_char()
// kehrt bei unbekanntem Zeichencode wortlos zurueck, nachdem es die Zelle
// bereits schwarz gefuellt und den Code ins Zeichenraster geschrieben hat.
// Eine Leiter ohne Atlas-Glyph malt also nicht nur nichts, sie LOESCHT
// sogar, was darunter lag -- und ein Test, der bloss "das Bild hat sich
// geaendert" prueft, ist dabei gruen. Genau so verhielt sich Ring 5 im
// ersten Anlauf dieser Suite (36 Keilpixel vorher, 0 nachher).
//
// Geprueft wird deshalb ueber das ZEICHENRASTER (get_last_char_grid()),
// nicht ueber Pixel: das Raster haelt die Zeichenentscheidung fest und
// ist unabhaengig davon, ob der statische Glyphen-Cache des Editors
// gerade aktuell ist. Der Atlas kommt nur in
// test_every_ladder_glyph_exists_in_the_atlas() vor, und dort frisch aus
// der Manifestdatei.
class TestDungeonLadderOverlays : public McpTestSuite {
    DDD_CLASS(TestDungeonLadderOverlays, McpTestSuite)
public:
    inline static const String MANIFEST_PATH = "res://assets/dungeon3d/wall_glyphs.json"_s;
    inline static const String ATLAS_PATH = "res://assets/dungeon3d/wall_glyphs.png"_s;
    static constexpr Int GLYPH_SIZE = 8;
    // Bildschirmzeile, ab der das RUNTER-Symbol liegen darf. Die HOCH-Leitern
    // laufen im Original nach oben zur Fluchtlinie hin (Zeilen 8, 9, 10 fuer
    // Ring 3, 4, 5), die RUNTER-Leitern nach unten (13, 12, 11).
    static constexpr Int VANISHING_ROW = 11;
    // HOCH-Glyph -> RUNTER-Glyph. Ring5: Z. 344 gegen Z. 342, Ring4: Z. 354
    // gegen Z. 352, Ring3: Z. 364 gegen Z. 362. Bei Ring 3 tauscht die
    // Spiegelung Spitzen und Sprossen, deshalb paart sich die OBERE
    // HOCH-Zeile ($6F/$6C) mit der UNTEREN RUNTER-Zeile.
    static const TypedArray<TypedArray<Int>>& MIRROR_PAIRS();
    // ----- Der Kristallsplitter der Schatzhoehle (Abweichung Nr. 241) -----

    // `twnm` Z. 5524 und Z. 5542 zeichnen zwei 2x2-Kristalle. Beide stehen im
    // INVERTIERTEN Bereich, weil das Original sie hinter `{12}` (RVS ON)
    // druckt -- Bildschirmcode + 0x80. Vor Nr. 241 fehlten alle acht im Atlas,
    // und ein fehlender Code loescht seinen Untergrund, statt zu malen (siehe
    // test_every_ladder_glyph_exists_in_the_atlas).
    static const TypedArray<Int>& SHARD_FALLING_CODES();
    static const TypedArray<Int>& SHARD_REVEAL_CODES();

    String suite_name() override;
    Array _grid(Int ring, Int tile_code);
    Array _grid_without_ladder();
    Array _codes_added_by_ladder(Int ring, Int tile_code);
    Dictionary _glyph_columns();
    Array _glyph_rows(Ref<Image> atlas, Int column);
    void test_every_ring_overlays_something_for_both_ladder_types();
    void test_up_and_down_differ_at_every_ring();
    void test_every_ladder_glyph_exists_in_the_atlas();
    void test_each_down_glyph_mirrors_its_up_partner();
    void test_far_ladders_sit_on_the_correct_side_of_the_vanishing_line();
    void test_the_castle_start_cell_is_a_down_ladder_like_the_original();
    void test_the_treasure_cave_start_cell_is_an_up_ladder();
    void test_the_two_castle_ladder_graphics_are_not_interchangeable();
    void test_every_crystal_shard_glyph_exists_in_the_atlas();
    void test_the_crystal_shard_glyphs_are_not_blank();
    void test_the_two_crystal_pictures_differ();
    void test_the_crystal_shard_colours_come_from_the_print_text();
    Dictionary _glyph_colours();
};

const TypedArray<TypedArray<Int>>& TestDungeonLadderOverlays::MIRROR_PAIRS() {
    static const TypedArray<TypedArray<Int>> value = array_of<TypedArray<Int>>(
        {array_of<Int>({0x5D, 0x5F}), array_of<Int>({0x5E, 0x60}), array_of<Int>({0x61, 0x63}), array_of<Int>({0x62, 0x64}),
         array_of<Int>({0x6F, 0x65}), array_of<Int>({0x6C, 0x66}), array_of<Int>({0x69, 0x67}), array_of<Int>({0x6A, 0x68})});
    return value;
}

String TestDungeonLadderOverlays::suite_name() {
    return "dungeon_ladder_overlays"_s;
}

// Zeichenraster fuer ein Sichtfenster mit einer Leiter vom Typ
// `tile_code` an Entfernung `ring`. Leere Maske = freie Sicht bis Ring 5,
// damit kein naeherer Ring die Leiter verdeckt.
Array TestDungeonLadderOverlays::_grid(Int ring, Int tile_code) {
    Dictionary tiles = tile_code < 0 ? Dictionary() : dict({{ring, tile_code}});
    Ref<ImageTexture> texture = DungeonStampRenderer::render_viewport(Dictionary(), true, tiles);
    assert_true(texture != nullptr, "Renderer lieferte keine Textur (Ring %d)"_s % ring);
    return DungeonStampRenderer::get_last_char_grid().duplicate(true);
}

Array TestDungeonLadderOverlays::_grid_without_ladder() {
    return _grid(0, -1);
}

// Alle Zeichencodes, die eine Leiter gegenueber dem leiterlosen Fenster
// neu setzt -- also genau die Glyphen der Ueberlagerung.
Array TestDungeonLadderOverlays::_codes_added_by_ladder(Int ring, Int tile_code) {
    Array base = _grid_without_ladder();
    Array with_ladder = _grid(ring, tile_code);
    Array codes;
    for (Int row = 0, row_end = with_ladder.size(); row < row_end; ++row) {
        for (Int col = 0, col_end = with_ladder[row].to<Array>().size(); col < col_end; ++col) {
            Int code = to_int(with_ladder[row].to<Array>()[col]);
            if (code != to_int(base[row].to<Array>()[col]) && code != 0 && code != 0x20) {
                if (!codes.has(code)) {
                    codes.append(code);
                }
            }
        }
    }
    return codes;
}

Dictionary TestDungeonLadderOverlays::_glyph_columns() {
    Ref<FileAccess> file = FileAccess::open(MANIFEST_PATH, FileAccess::READ);
    assert_true(file != nullptr, "Glyphenmanifest nicht lesbar"_s);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    Dictionary columns;
    for (Variant entry : each<Variant>(parsed.to<Dictionary>().get("glyphs"_s, Array()))) {
        columns.set(to_int(entry["char_code"_s]), to_int(entry["atlas_column"_s]));
    }
    return columns;
}

// Zeilenmuster eines Atlas-Glyphen, leere Zeilen entfernt. Die
// Ring4-Spitzen sind nur 7 Pixel hoch, die Ring3-Glyphen 6 -- verglichen
// wird deshalb das belegte Band, nicht die volle 8x8-Kachel.
Array TestDungeonLadderOverlays::_glyph_rows(Ref<Image> atlas, Int column) {
    Array rows;
    for (Int y = 0; y < GLYPH_SIZE; ++y) {
        String row = ""_s;
        for (Int x = 0; x < GLYPH_SIZE; ++x) {
            row += atlas->get_pixel(column * GLYPH_SIZE + x, y).a > 0.5 ? "#"_s : "."_s;
        }
        if (row.replace("."_s, ""_s) != ""_s) {
            rows.append(row);
        }
    }
    return rows;
}

// An jeder der sechs Entfernungen muss jede der beiden Leiterarten
// ueberhaupt etwas ueberlagern.
void TestDungeonLadderOverlays::test_every_ring_overlays_something_for_both_ladder_types() {
    for (Int ring = 0; ring < 6; ++ring) {
        assert_false(_codes_added_by_ladder(ring, DungeonCellData::LADDER_UP).is_empty(), "Ring %d HOCH ueberlagert nichts"_s % ring);
        assert_false(_codes_added_by_ladder(ring, DungeonCellData::LADDER_DOWN).is_empty(), "Ring %d RUNTER ueberlagert nichts"_s % ring);
    }
}

// Das bewegliche Pruefmass. Genau dieser Test war vor Nr. 234 fuer die
// Ringe 3, 4 und 5 rot -- dort lief LADDER_DOWN in dieselbe Routine wie
// LADDER_UP.
void TestDungeonLadderOverlays::test_up_and_down_differ_at_every_ring() {
    for (Int ring = 0; ring < 6; ++ring) {
        assert_false(
            [&] {
                const Array part1 = _grid(ring, DungeonCellData::LADDER_UP);
                const Array part2 = _grid(ring, DungeonCellData::LADDER_DOWN);
                return part1 == part2;
            }(),
            "Ring %d zeigt fuer HOCH und RUNTER dasselbe Bild (Original: zwei eigene Zeilen)"_s % ring);
    }
}

// Der stille Fehlschlag: ein Zeichencode, den keine Atlasspalte kennt,
// wird trotzdem ins Raster geschrieben, malt aber nichts und loescht
// dabei den Untergrund. Dieser Test faellt schon, bevor man am Bild
// ueberhaupt etwas sehen koennte.
void TestDungeonLadderOverlays::test_every_ladder_glyph_exists_in_the_atlas() {
    Dictionary columns = _glyph_columns();
    for (Int ring = 0; ring < 6; ++ring) {
        for (Int tile_code : array_of<Int>({DungeonCellData::LADDER_UP, DungeonCellData::LADDER_DOWN})) {
            for (Variant code : _codes_added_by_ladder(ring, tile_code)) {
                assert_true(
                    columns.has(code), "Ring %d %s benutzt $%02X -- der Glyph fehlt im Atlas, die Zelle bliebe schwarz"_s
                                           % array({ring, tile_code == DungeonCellData::LADDER_UP ? "HOCH"_s : "RUNTER"_s, code}));
            }
        }
    }
}

// Beleg aus dem Zeichensatz statt aus der eigenen Zellentabelle: das
// Original hat die acht RUNTER-Zeichen als exakte vertikale Spiegelung
// der HOCH-Zeichen in `ddd.chrm.prg` abgelegt. Bricht diese Beziehung,
// ist ein falscher Zeichencode uebernommen worden oder der Extraktor
// greift auf den falschen Zeichensatz-Offset zu.
void TestDungeonLadderOverlays::test_each_down_glyph_mirrors_its_up_partner() {
    Ref<Texture2D> texture = cast<Texture2D>(load(ATLAS_PATH));
    assert_true(texture != nullptr, "Glyphenatlas nicht ladbar"_s);
    Ref<Image> atlas = texture->get_image();
    Dictionary columns = _glyph_columns();
    for (TypedArray<Int> pair : MIRROR_PAIRS()) {
        Int up_code = pair[0];
        Int down_code = pair[1];
        assert_true(columns.has(up_code), "HOCH-Glyph $%02X fehlt im Manifest"_s % up_code);
        assert_true(columns.has(down_code), "RUNTER-Glyph $%02X fehlt im Manifest"_s % down_code);
        Array up_rows = _glyph_rows(atlas, columns[up_code].to<Int>());
        Array down_rows = _glyph_rows(atlas, columns[down_code].to<Int>());
        assert_false(up_rows.is_empty(), "HOCH-Glyph $%02X ist leer"_s % up_code);
        up_rows.reverse();
        assert_eq(up_rows, down_rows, "$%02X ist nicht die vertikale Spiegelung von $%02X"_s % array({down_code, up_code}));
    }
}

// Die Richtung, ohne die Zellen abzuschreiben: eine RUNTER-Leiter der
// Ringe 3-5 liegt im Original unterhalb der Fluchtlinie, eine HOCH-Leiter
// darueber. Wer die beiden Routinen vertauscht, wird hier rot -- auch
// wenn beide Grafiken fuer sich richtig sind.
void TestDungeonLadderOverlays::test_far_ladders_sit_on_the_correct_side_of_the_vanishing_line() {
    Array base = _grid_without_ladder();
    for (Int ring : array_of<Int>({3, 4, 5})) {
        for (Int tile_code : array_of<Int>({DungeonCellData::LADDER_UP, DungeonCellData::LADDER_DOWN})) {
            Array grid = _grid(ring, tile_code);
            bool is_up = tile_code == DungeonCellData::LADDER_UP;
            for (Int row = 0, row_end = grid.size(); row < row_end; ++row) {
                for (Int col = 0, col_end = grid[row].to<Array>().size(); col < col_end; ++col) {
                    if (grid[row].to<Array>()[col] == base[row].to<Array>()[col]) {
                        continue;
                    }
                    bool on_correct_side = is_up ? row < VANISHING_ROW : row >= VANISHING_ROW;
                    assert_true(
                        on_correct_side, "Ring %d %s malt in Zeile %d -- falsche Seite der Fluchtlinie"_s
                                             % array({ring, is_up ? "HOCH"_s : "RUNTER"_s, row}));
                }
            }
        }
    }
}

// Abweichung Nr. 235: die Leitergrafik haengt am KACHELTYP, und der muss
// deshalb der Originalwert sein.
//
// `extract_kroloc_castle_maps.py` vertauschte die Rohwerte 3<->4, damit
// `LADDER_UP` portweit "Richtung Ausgang" bedeutet. Nr. 204 hat den daraus
// folgenden Textfehler behoben -- die Grafik blieb unbemerkt vertauscht,
// weil dieselbe Normalisierung hier ein zweites Mal durchschlaegt.
//
// Belegt am Original: das Rohbyte der Kroloc-Startzelle (`ddd.mapp.prg`,
// Adresse 6551) ist **4**, und der Live-Screenshot von 2026-08-01
// (`kroloc_state_01_entrance_vault1.png`) zeigt dort die Leiterfarbe $0F in
// den Fensterzeilen 12-21 -- also die RUNTER-Grafik, nicht die HOCH-Grafik
// der Zeilen 0-8.
void TestDungeonLadderOverlays::test_the_castle_start_cell_is_a_down_ladder_like_the_original() {
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_by_id("kroloc_castle"_s);
    assert_true(map_data != nullptr, catalog->last_error);
    Ref<DungeonLevelData> level = map_data->get_level(map_data->start_level_index);
    assert_true(level != nullptr, "Startebene nicht ladbar"_s);
    assert_eq(
        level->get_tile_code(map_data->start_row, map_data->start_col), DungeonCellData::LADDER_DOWN,
        "Rohbyte 6551 in ddd.mapp.prg ist 4 -- die Startzelle muss die RUNTER-Grafik zeigen"_s);
}

// Gegenprobe in die andere Richtung: die Schatzhoehle war nie normalisiert,
// ihre Startzelle traegt den Rohwert 3. Bliebe dieser Test allein, koennte
// ein erneuter Tausch beide Dungeons gleichzeitig verdrehen, ohne dass es
// auffaellt.
void TestDungeonLadderOverlays::test_the_treasure_cave_start_cell_is_an_up_ladder() {
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_by_id("schatzhoehle"_s);
    assert_true(map_data != nullptr, catalog->last_error);
    Ref<DungeonLevelData> level = map_data->get_level(map_data->start_level_index);
    assert_true(level != nullptr, "Startebene nicht ladbar"_s);
    assert_eq(
        level->get_tile_code(map_data->start_row, map_data->start_col), DungeonCellData::LADDER_UP,
        "Die Schatzhoehle traegt an ihrer Startzelle den Rohwert 3"_s);
}

// Und die Grafik selbst: dieselbe Startzelle darf im Sichtfenster nicht
// dasselbe Bild ergeben wie eine HOCH-Leiter. Ohne diesen Test waeren die
// beiden Tests darueber reine Datenaussagen -- sie belegen nicht, dass der
// Renderer den Kacheltyp ueberhaupt benutzt.
void TestDungeonLadderOverlays::test_the_two_castle_ladder_graphics_are_not_interchangeable() {
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_by_id("kroloc_castle"_s);
    assert_true(map_data != nullptr, catalog->last_error);
    Ref<DungeonLevelData> level = map_data->get_level(map_data->start_level_index);
    Int tile = level->get_tile_code(map_data->start_row, map_data->start_col);
    Int other = tile == DungeonCellData::LADDER_DOWN ? DungeonCellData::LADDER_UP : DungeonCellData::LADDER_DOWN;
    assert_false(
        [&] {
            const Array part1 = _grid(0, tile);
            const Array part2 = _grid(0, other);
            return part1 == part2;
        }(),
        "Der Renderer unterscheidet die beiden Leiterarten an Ring 0 nicht"_s);
}

const TypedArray<Int>& TestDungeonLadderOverlays::SHARD_FALLING_CODES() {
    static const TypedArray<Int> value = array_of<Int>({0xA6, 0xA7, 0xA8, 0xA9});
    return value;
}

const TypedArray<Int>& TestDungeonLadderOverlays::SHARD_REVEAL_CODES() {
    static const TypedArray<Int> value = array_of<Int>({0xAA, 0xAB, 0xAC, 0xAD});
    return value;
}

void TestDungeonLadderOverlays::test_every_crystal_shard_glyph_exists_in_the_atlas() {
    Dictionary columns = _glyph_columns();
    for (Int code : SHARD_FALLING_CODES() + SHARD_REVEAL_CODES()) {
        assert_true(columns.has(code), "Bildschirmcode 0x%02X fehlt im Atlas -- er wuerde seinen Untergrund loeschen"_s % code);
    }
}

// Bewegliches Pruefmass: die acht Glyphen muessen ETWAS zeigen. Ein leerer
// Atlaseintrag waere so schaedlich wie ein fehlender, faellt aber durch die
// reine Existenzpruefung nicht auf.
void TestDungeonLadderOverlays::test_the_crystal_shard_glyphs_are_not_blank() {
    Ref<Image> atlas = cast<Texture2D>(load(ATLAS_PATH))->get_image();
    Dictionary columns = _glyph_columns();
    for (Int code : SHARD_FALLING_CODES() + SHARD_REVEAL_CODES()) {
        Array rows = _glyph_rows(atlas, to_int(columns[code]));
        assert_false(rows.is_empty(), "0x%02X ist im Atlas leer"_s % code);
    }
}

// Die beiden Kristalle sind NICHT dasselbe Bild: Z. 5524 zeigt ihn
// massiver als Z. 5542. Wer beide auf dieselben Codes zoege, saehe den
// Unterschied nicht mehr.
void TestDungeonLadderOverlays::test_the_two_crystal_pictures_differ() {
    Ref<Image> atlas = cast<Texture2D>(load(ATLAS_PATH))->get_image();
    Dictionary columns = _glyph_columns();
    assert_false(
        [&] {
            const Array part1 = _glyph_rows(atlas, to_int(columns[SHARD_FALLING_CODES()[0]]));
            const Array part2 = _glyph_rows(atlas, to_int(columns[SHARD_REVEAL_CODES()[0]]));
            return part1 == part2;
        }(),
        "Erscheinen und Fall zeigen dasselbe Glyph"_s);
}

// Die Farben stehen im PRINT-Text des Originals: Z. 5542 druckt hinter
// `{9F}` (CYAN), Z. 5524 hinter `{05}` (WHITE). Sie duerfen nicht auf der
// grauen Wandfarbe des Extraktor-Rueckfalls stehenbleiben.
void TestDungeonLadderOverlays::test_the_crystal_shard_colours_come_from_the_print_text() {
    Dictionary colours = _glyph_colours();
    for (Int code : SHARD_FALLING_CODES()) {
        assert_eq(colours.get(code), C64Palette::color(3), "0x%02X muss cyan sein"_s % code);
    }
    for (Int code : SHARD_REVEAL_CODES()) {
        assert_eq(colours.get(code), C64Palette::color(1), "0x%02X muss weiss sein"_s % code);
    }
}

Dictionary TestDungeonLadderOverlays::_glyph_colours() {
    Ref<FileAccess> file = FileAccess::open(MANIFEST_PATH, FileAccess::READ);
    assert_true(file != nullptr, "Glyphenmanifest nicht lesbar"_s);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    Dictionary colours;
    for (Variant entry : each<Variant>(parsed.to<Dictionary>().get("glyphs"_s, Array()))) {
        Array rgb = entry["color_rgb"_s].to<Array>();
        colours.set(to_int(entry["char_code"_s]), Color8(to_int(rgb[0]), to_int(rgb[1]), to_int(rgb[2])));
    }
    return colours;
}

static const ClassBinder<TestDungeonLadderOverlays> binder_TestDungeonLadderOverlays(
    "TestDungeonLadderOverlays", "res://tests/test_dungeon_ladder_overlays.gd", [](ClassInfo& c) {
        c.test(
            "test_every_ring_overlays_something_for_both_ladder_types",
            &TestDungeonLadderOverlays::test_every_ring_overlays_something_for_both_ladder_types);
        c.test("test_up_and_down_differ_at_every_ring", &TestDungeonLadderOverlays::test_up_and_down_differ_at_every_ring);
        c.test("test_every_ladder_glyph_exists_in_the_atlas", &TestDungeonLadderOverlays::test_every_ladder_glyph_exists_in_the_atlas);
        c.test("test_each_down_glyph_mirrors_its_up_partner", &TestDungeonLadderOverlays::test_each_down_glyph_mirrors_its_up_partner);
        c.test(
            "test_far_ladders_sit_on_the_correct_side_of_the_vanishing_line",
            &TestDungeonLadderOverlays::test_far_ladders_sit_on_the_correct_side_of_the_vanishing_line);
        c.test(
            "test_the_castle_start_cell_is_a_down_ladder_like_the_original",
            &TestDungeonLadderOverlays::test_the_castle_start_cell_is_a_down_ladder_like_the_original);
        c.test(
            "test_the_treasure_cave_start_cell_is_an_up_ladder",
            &TestDungeonLadderOverlays::test_the_treasure_cave_start_cell_is_an_up_ladder);
        c.test(
            "test_the_two_castle_ladder_graphics_are_not_interchangeable",
            &TestDungeonLadderOverlays::test_the_two_castle_ladder_graphics_are_not_interchangeable);
        c.test(
            "test_every_crystal_shard_glyph_exists_in_the_atlas",
            &TestDungeonLadderOverlays::test_every_crystal_shard_glyph_exists_in_the_atlas);
        c.test("test_the_crystal_shard_glyphs_are_not_blank", &TestDungeonLadderOverlays::test_the_crystal_shard_glyphs_are_not_blank);
        c.test("test_the_two_crystal_pictures_differ", &TestDungeonLadderOverlays::test_the_two_crystal_pictures_differ);
        c.test(
            "test_the_crystal_shard_colours_come_from_the_print_text",
            &TestDungeonLadderOverlays::test_the_crystal_shard_colours_come_from_the_print_text);
    });

}  // namespace ddd
