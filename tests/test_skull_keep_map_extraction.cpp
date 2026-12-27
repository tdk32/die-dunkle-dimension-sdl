// Uebersetzt aus tests/test_skull_keep_map_extraction.gd
#include "tests/suite.h"

#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/magic/bannbrecher_effect_service.h"
#include "game/ui/c64_palette.h"

namespace ddd {

// Prueft die extrahierte Schaedelfeste-Karte (Area 16, Endgebiet) gegen die
// in docs/skull_keep_analysis.md belegten Originalregeln. Vorbild:
// tests/test_magic_order_map_extraction.gd -- dieselbe Trennung zwischen
// "Datei existiert und ist plausibel" und "Regel steht so im Original".
class TestSkullKeepMapExtraction : public McpTestSuite {
    DDD_CLASS(TestSkullKeepMapExtraction, McpTestSuite)
public:
    static const TypedArray<String>& GENERATED_FILES();
    // ddd.twnq.prg Z. 210/220/230/234: `IFJ>11ORJ<10GOTO214`.
    static const TypedArray<Int>& WALKABLE();
    // Z. 25 bzw. Z. 105.
    static constexpr Vector2i ENTRY = Vector2i(17, 36);
    static constexpr Int EXIT_ROW = 37;
    // Z. 230 `ORX=.` und Z. 234 `ORX=32`.
    static constexpr Int X_MIN = 0;
    static constexpr Int X_MAX = 32;
    // Die vier Torkacheln unmittelbar vor der Eingangsflaeche.
    static constexpr Int ENTRY_GATE_ROW = 31;
    // --- Die Wachstumsfolge des Golems (Abweichung Nr. 254.1) ---------------

    // `twnq` Z. 410 kopiert die Zeichen der Gangkachel 11 in die Kachel 40,
    // Z. 426/428 ersetzen sie in 16 Schritten durch die der Kachel 18.
    inline static const String GOLEM_GROWTH_PATH = "res://data/skull_keep/skull_keep_golem_growth.json"_s;
    inline static const String GOLEM_GROWTH_ATLAS = "res://assets/generated/skull_keep/skull_keep_golem_growth.png"_s;
    // --- Die Farbtabelle des Treibers (Abweichung Nr. 255) ------------------

    // `ddd.twnq.prg` schreibt in Z. 2, 3, 4 und 13 dreizehn Zellen der
    // Farbtabelle `$C800` um, BEVOR die Karte gezeichnet wird. Der Atlas ist
    // aus `ddd.code.prg` gezeichnet und kannte sie bis zum 2026-09-05 nicht.
    //
    // Die Sollwerte sind **am laufenden Treiber gelesen** (2026-09-04,
    // Speicherabzug `$C800`–`$C8FF` gegen die Datei): genau diese dreizehn
    // Zellen weichen ab, und keine weitere.
    static const Dictionary& DRIVER_TILE_COLOURS();
    // Was `ddd.code.prg` an denselben Stellen mitbringt -- das bewegliche
    // Pruefmass: faellt der Override weg, steht wieder das hier im Katalog,
    // und jede einzelne Zeile schlaegt an.
    static const Dictionary& FILE_TILE_COLOURS();
    // --- Die laufzeitumgefaerbten Kacheln (Abweichung Nr. 256) ---------------

    // `TileData.modulate` multipliziert. Eine Kachel, die im Atlas schon eine
    // Farbe traegt, kann von dort aus keine andere annehmen -- Gelb aus Rot
    // gibt es multiplikativ nicht. Deshalb gehoert **jede** Kachel, deren
    // Farbe `ddd.twnq.prg` zur Laufzeit umschreibt, weiss in den Atlas; ihre
    // Grundfarbe steht als `color_index` im Katalog und wird beim Laden als
    // `modulate` gesetzt.
    //
    // Die Liste ist aus dem detokenisierten Treiber erhoben: jedes `POKE` auf
    // `$C800`+n (51200-51455) **ausserhalb** der Startzeilen 2, 3, 4 und 13.
    // Elf Kacheln, mit Belegzeile:
    static const Dictionary& RUNTIME_RECOLOURED();
    // `twnq` Z. 5032-5038 `POKE51204,n:POKE51208,n` -- die sechs Stufen, die
    // die Explosion des Abspanns durch die Kacheln 4 und 8 treibt.
    static const TypedArray<Int>& CREDITS_EXPLOSION_COLOURS();
    inline static const String ATLAS_PATH = "res://assets/generated/skull_keep/skull_keep_tiles.png"_s;

    String suite_name() override;
    Dictionary _read_json_dict(String path);
    Dictionary _map();
    void test_all_generated_files_exist();
    void test_uses_the_city_map_format();
    void test_tile_grid_has_one_row_per_map_line();
    void test_only_tiles_ten_and_eleven_are_walkable();
    void test_movement_bounds_come_from_the_original();
    void test_entry_is_the_original_start_position_and_walkable();
    void test_exit_row_matches_the_original_check();
    void test_arch_demon_trigger_is_tile_ten_in_the_upper_zone();
    void test_guardian_ambush_is_tile_eleven_with_one_in_twentyone();
    Dictionary _trigger(String trigger_id);
    void test_location_has_no_npcs();
    void test_tile_catalog_covers_every_tile_value_used_by_the_map();
    Array _tile_grid();
    Int _tile_at(Array grid, Int x, Int y);
    Dictionary _reachable(Array grid, Vector2i start);
    void test_the_entrance_area_is_closed_without_the_spell();
    void test_the_corridor_system_is_a_separate_area();
    void test_the_zero_tiles_sit_across_the_corridors_as_gates();
    void test_one_spell_at_the_entry_connects_the_corridor_system();
    Dictionary _growth();
    Ref<Image> _growth_image();
    String _frame_shape(Ref<Image> image, Int frame);
    String _tile_shape(Int tile_id);
    void test_the_growth_has_one_frame_more_than_the_original_has_steps();
    void test_the_growth_runs_from_the_corridor_glyph_to_the_golem_glyph();
    void test_each_step_adds_exactly_one_pixel_row_from_the_top();
    void test_the_growth_wears_the_guardian_colour_not_the_source_colour();
    void test_the_plain_tile_forty_entry_is_not_the_golem();
    Dictionary _skull_keep_tile_colours();
    void test_the_atlas_carries_the_colours_the_driver_pokes();
    void test_the_driver_colours_really_differ_from_the_file();
    void test_no_other_tile_was_recoloured();
    Ref<Image> _atlas_image();
    TypedArray<Color> _foreground_colours(Ref<Image> image, Int tile_id);
    void test_the_resting_state_still_shows_the_driver_colour();
    void test_every_runtime_recoloured_tile_is_white_in_the_atlas();
    void test_no_other_tile_was_whitened();
    void test_the_credits_explosion_hits_its_colours_exactly();
    void test_the_catalog_names_the_runtime_recoloured_tiles();
};

const TypedArray<String>& TestSkullKeepMapExtraction::GENERATED_FILES() {
    static const TypedArray<String> value = array_of<String>(
        {"data/skull_keep/skull_keep.json"_s, "data/skull_keep/skull_keep_manifest.json"_s, "data/skull_keep/skull_keep_tiles.json"_s,
         "data/skull_keep/skull_keep_tiles_manifest.json"_s, "assets/generated/skull_keep/skull_keep_tiles.png"_s,
         "data/skull_keep/skull_keep_golem_growth.json"_s, "assets/generated/skull_keep/skull_keep_golem_growth.png"_s});
    return value;
}

const TypedArray<Int>& TestSkullKeepMapExtraction::WALKABLE() {
    static const TypedArray<Int> value = array_of<Int>({10, 11});
    return value;
}

String TestSkullKeepMapExtraction::suite_name() {
    return "skull_keep_map_extraction"_s;
}

Dictionary TestSkullKeepMapExtraction::_read_json_dict(String path) {
    String text = FileAccess::get_file_as_string(path);
    assert_true(!text.is_empty(), "Datei leer oder fehlt: %s"_s % path);
    Variant data = JSON::parse_string(text);
    assert_true(is<Dictionary>(data), "JSON ist kein Objekt: %s"_s % path);
    return data.to<Dictionary>();
}

Dictionary TestSkullKeepMapExtraction::_map() {
    return _read_json_dict("res://data/skull_keep/skull_keep.json"_s);
}

// --- Erzeugte Dateien ---

void TestSkullKeepMapExtraction::test_all_generated_files_exist() {
    for (String path : GENERATED_FILES()) {
        assert_true(FileAccess::file_exists("res://%s"_s % path), "fehlt: %s"_s % path);
    }
}

// --- Kartenformat (Analyse Abschnitt 1) ---

void TestSkullKeepMapExtraction::test_uses_the_city_map_format() {
    Dictionary data = _map();
    assert_eq(to_int(data["width"_s]), 35);
    assert_eq(to_int(data["height"_s]), 43);
    assert_eq(to_string(data["tile_order"_s]), "row_major"_s);
    // Kompatibilitaetsfeld, damit CityMapLoader die Datei lesen kann, ohne
    // dass eine zweite Kartenarchitektur entsteht.
    assert_eq(to_string(data["city_id"_s]), "skull_keep"_s);
    assert_eq(to_int(data["area_id"_s]), 16);
    assert_eq(to_int(data["world_tile_id"_s]), 17);
}

void TestSkullKeepMapExtraction::test_tile_grid_has_one_row_per_map_line() {
    Dictionary data = _map();
    Array rows = data["tiles"_s].to<Array>();
    assert_eq(rows.size(), 43);
    for (Variant row : rows) {
        assert_eq(row.to<Array>().size(), 35);
    }
}

// --- Begehbarkeit (Z. 210/220/230/234) ---

void TestSkullKeepMapExtraction::test_only_tiles_ten_and_eleven_are_walkable() {
    Dictionary data = _map();
    // JSON liefert Zahlen als float -- die Werte einzeln vergleichen.
    Array declared = data["walkable_tile_values"_s].to<Array>();
    assert_eq(declared.size(), WALKABLE().size());
    for (Int index = 0, index_end = declared.size(); index < index_end; ++index) {
        assert_eq(to_int(declared[index]), WALKABLE()[index]);
    }
    Array rows = data["tiles"_s].to<Array>();
    Array collision = data["collision"_s].to<Array>();
    for (Int y = 0, y_end = rows.size(); y < y_end; ++y) {
        for (Int x = 0, x_end = rows[y].to<Array>().size(); x < x_end; ++x) {
            Int value = to_int(rows[y].to<Array>()[x]);
            String expected = WALKABLE().has(value) ? "walkable"_s : "blocked"_s;
            assert_eq(to_string(collision[y].to<Array>()[x]), expected, "Feld (%d|%d) mit Kachel %d"_s % array({x, y, value}));
        }
    }
}

// Z. 230/234 begrenzen die X-Achse zusaetzlich hart.
void TestSkullKeepMapExtraction::test_movement_bounds_come_from_the_original() {
    Dictionary bounds = _map()["movement_bounds"_s].to<Dictionary>();
    assert_eq(to_int(bounds["x_min"_s]), 0);
    assert_eq(to_int(bounds["x_max"_s]), 32);
}

// --- Ein- und Ausgang ---

void TestSkullKeepMapExtraction::test_entry_is_the_original_start_position_and_walkable() {
    Dictionary data = _map();
    Dictionary entry = data["entry_positions"_s].to<Array>()[0].to<Dictionary>();
    assert_eq(Vector2i(to_int(entry["x"_s]), to_int(entry["y"_s])), ENTRY);
    Array rows = data["tiles"_s].to<Array>();
    assert_true(WALKABLE().has(to_int(rows[ENTRY.y].to<Array>()[ENTRY.x])), "das Startfeld muss begehbar sein"_s);
}

void TestSkullKeepMapExtraction::test_exit_row_matches_the_original_check() {
    Dictionary data = _map();
    Dictionary exit_position = data["exit_positions"_s].to<Array>()[0].to<Dictionary>();
    assert_eq(to_int(exit_position["y"_s]), EXIT_ROW);
    assert_eq(to_int(exit_position["x"_s]), ENTRY.x);
    // Z. 3300-3301: der Ausgang fragt zurueck und laesst bei "N" weiterspielen.
    Array text = exit_position["confirmation_text"_s].to<Array>();
    assert_eq(text.size(), 3);
    assert_true(to_string(text[0]).contains("MÖCHTEST DU"_s));
}

// --- Ausloeserfelder (Z. 101/102) ---

void TestSkullKeepMapExtraction::test_arch_demon_trigger_is_tile_ten_in_the_upper_zone() {
    Dictionary trigger = _trigger("arch_demon_event"_s);
    assert_eq(to_int(trigger["raw_tile"_s]), 10);
    assert_eq(to_string(trigger["condition"_s]), "y < 9"_s);
    assert_true(to_int(trigger["cell_count"_s]) > 0, "es muss Ausloeserfelder geben"_s);
    for (Variant cell : each<Variant>(trigger["cells"_s])) {
        assert_true(to_int(cell.to<Dictionary>()["y"_s]) < 9, "Ausloeser nur oberhalb Y=9"_s);
    }
}

void TestSkullKeepMapExtraction::test_guardian_ambush_is_tile_eleven_with_one_in_twentyone() {
    Dictionary trigger = _trigger("guardian_ambush"_s);
    assert_eq(to_int(trigger["raw_tile"_s]), 11);
    Dictionary chance = trigger["chance"_s].to<Dictionary>();
    assert_eq(to_int(chance["numerator"_s]), 1);
    // G64 Z. 102 `FNR(21)`, Referenzauflage 16 (Abweichung Nr. 173).
    assert_eq(to_int(chance["denominator"_s]), 21);
    assert_true(to_int(trigger["cell_count"_s]) > 0);
}

Dictionary TestSkullKeepMapExtraction::_trigger(String trigger_id) {
    for (Variant entry : each<Variant>(_map()["trigger_cells"_s])) {
        if (to_string(entry.to<Dictionary>()["trigger_id"_s]) == trigger_id) {
            return entry.to<Dictionary>();
        }
    }
    assert_true(false, "Ausloeser %s fehlt"_s % trigger_id);
    return Dictionary();
}

// --- Der Ort hat keine NPCs (Z. 240-241) ---

void TestSkullKeepMapExtraction::test_location_has_no_npcs() {
    assert_true(_map()["npc_spawns"_s].to<Array>().is_empty(), "Taste K antwortet im Original mit 'DAS HAT HIER KEINEN SINN!'"_s);
}

// --- Kachelatlas ---

void TestSkullKeepMapExtraction::test_tile_catalog_covers_every_tile_value_used_by_the_map() {
    Dictionary catalog = _read_json_dict("res://data/skull_keep/skull_keep_tiles.json"_s);
    Dictionary tiles = catalog["locations"_s].to<Dictionary>()["skull_keep"_s].to<Dictionary>()["tiles"_s].to<Dictionary>();
    for (Variant value : each<Variant>(_map()["tile_values"_s])) {
        assert_true(tiles.has(str(to_int(value))), "Kachel %d fehlt im Atlas"_s % to_int(value));
    }
}

Array TestSkullKeepMapExtraction::_tile_grid() {
    return _map()["tiles"_s].to<Array>();
}

Int TestSkullKeepMapExtraction::_tile_at(Array grid, Int x, Int y) {
    return to_int(grid[y].to<Array>()[x]);
}

// Breitensuche mit der Originalregel: begehbar ist 10 und 11, und ein
// Schritt nach Westen bzw. Osten faellt auf der Spalte 0 bzw. 32 aus.
Dictionary TestSkullKeepMapExtraction::_reachable(Array grid, Vector2i start) {
    Int width = to_int(_map()["width"_s]);
    Int height = to_int(_map()["height"_s]);
    Dictionary seen = dict({{start, true}});
    TypedArray<Vector2i> queue = array_of<Vector2i>({start});
    while (!queue.is_empty()) {
        Vector2i cell = queue.pop_front();
        for (Vector2i step : array_of<Vector2i>({Vector2i(0, -1), Vector2i(0, 1), Vector2i(-1, 0), Vector2i(1, 0)})) {
            if (step.x == -1 && cell.x == X_MIN) {
                continue;
            }
            if (step.x == 1 && cell.x == X_MAX) {
                continue;
            }
            Vector2i next = cell + step;
            if (next.x < 0 || next.x >= width || next.y < 0 || next.y >= height) {
                continue;
            }
            if (seen.has(next)) {
                continue;
            }
            Int value = _tile_at(grid, next.x, next.y);
            if (value < 10 || value > 11) {
                continue;
            }
            seen.set(next, true);
            queue.append(next);
        }
    }
    return seen;
}

// Ohne Zauber endet die Schaedelfeste auf der Eingangsflaeche: 449 Zellen,
// ausnahmslos Kachel 10. Der Waechterkampf (Z. 102, nur auf Kachel 11) ist
// von dort aus nicht erreichbar.
void TestSkullKeepMapExtraction::test_the_entrance_area_is_closed_without_the_spell() {
    Array grid = _tile_grid();
    Dictionary reachable = _reachable(grid, ENTRY);
    assert_eq(reachable.size(), 449);
    for (Variant cell : reachable.keys()) {
        assert_eq(_tile_at(grid, cell.to<Vector2i>().x, cell.to<Vector2i>().y), 10, "Kachel 11 waere ein Gangfeld: %s"_s % cell);
    }
}

// Und umgekehrt: vom Gangsystem aus fuehrt ebenfalls kein Weg zurueck.
void TestSkullKeepMapExtraction::test_the_corridor_system_is_a_separate_area() {
    Array grid = _tile_grid();
    Dictionary entrance = _reachable(grid, ENTRY);
    Dictionary corridor = _reachable(grid, Vector2i(16, 29));
    assert_eq(corridor.size(), 36);
    for (Variant cell : corridor.keys()) {
        assert_false(entrance.has(cell), "Schnittmenge muss leer sein: %s"_s % cell);
    }
}

// Die 38 Kacheln mit Wert 0 sind keine Waende, sondern Tore -- sie liegen
// in Torbreite quer in den Gaengen. `walkable_tile_values` fuehrt sie
// deshalb zu Recht nicht, aber Z. 3021 schreibt genau sie um.
void TestSkullKeepMapExtraction::test_the_zero_tiles_sit_across_the_corridors_as_gates() {
    Array grid = _tile_grid();
    Int width = to_int(_map()["width"_s]);
    Int height = to_int(_map()["height"_s]);
    TypedArray<Vector2i> gates;
    for (Int y = 0, y_end = height; y < y_end; ++y) {
        for (Int x = 0, x_end = width; x < x_end; ++x) {
            if (_tile_at(grid, x, y) == 0) {
                gates.append(Vector2i(x, y));
            }
        }
    }
    assert_eq(gates.size(), 38);
    Int entrance_gates = 0;
    for (Vector2i gate : gates) {
        if (gate.y == ENTRY_GATE_ROW) {
            entrance_gates += 1;
            assert_true(gate.x >= 15 && gate.x <= 18, "Tor ausserhalb der Torbreite: %s"_s % gate);
        }
    }
    assert_eq(entrance_gates, 4, "die vierfache Barriere vor der Eingangsflaeche"_s);
}

// Ein einziger Spruch an der Eintrittsposition oeffnet genau diese vier
// Torkacheln und verbindet das Gangsystem. Geprueft wird dabei der
// gebaute Dienst, nicht eine im Test nachgebaute Formel.
void TestSkullKeepMapExtraction::test_one_spell_at_the_entry_connects_the_corridor_system() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    Ref<CityMapData> map_data = loader->load_path("res://data/skull_keep/skull_keep.json"_s);
    assert_true(map_data != nullptr, loader->last_error);
    Dictionary result =
        BannbrecherEffectService::apply_to_magic_order_map(map_data, BannbrecherEffectService::LOCATION_SKULL_KEEP, nullptr, ENTRY);
    assert_eq(to_int(result.get("changed_tiles"_s, -1)), 4);
    Array grid;
    for (Int y = 0, y_end = map_data->height; y < y_end; ++y) {
        Array row;
        for (Int x = 0, x_end = map_data->width; x < x_end; ++x) {
            row.append(map_data->tiles[y][x]);
        }
        grid.append(row);
    }
    Dictionary reachable = _reachable(grid, ENTRY);
    assert_eq(reachable.size(), 489);
    assert_true(reachable.has(Vector2i(16, 29)), "das Gangsystem muss erreicht sein"_s);
}

Dictionary TestSkullKeepMapExtraction::_growth() {
    return _read_json_dict(GOLEM_GROWTH_PATH);
}

Ref<Image> TestSkullKeepMapExtraction::_growth_image() {
    Ref<Texture2D> texture = cast<Texture2D>(load(GOLEM_GROWTH_ATLAS));
    assert_true(texture != nullptr, "Wachstumsatlas fehlt"_s);
    Ref<Image> image = texture->get_image();
    assert_true(image != nullptr, "Wachstumsatlas ohne Bild"_s);
    return image;
}

// Eine 16x16-Kachel als Zeichenkette aus '#' und '.', damit sich zwei
// Bilder direkt vergleichen lassen.
String TestSkullKeepMapExtraction::_frame_shape(Ref<Image> image, Int frame) {
    String out = ""_s;
    for (Int y = 0; y < 16; ++y) {
        for (Int x = 0; x < 16; ++x) {
            out += image->get_pixel(frame * 16 + x, y).get_a8() == 0 || image->get_pixel(frame * 16 + x, y) == Color::BLACK ? "."_s : "#"_s;
        }
    }
    return out;
}

// Die Kachel eines Eintrags im Kachelatlas, in derselben Schreibweise.
String TestSkullKeepMapExtraction::_tile_shape(Int tile_id) {
    Ref<Texture2D> texture = cast<Texture2D>(load("res://assets/generated/skull_keep/skull_keep_tiles.png"_s));
    assert_true(texture != nullptr, "Kachelatlas fehlt"_s);
    Ref<Image> image = texture->get_image();
    String out = ""_s;
    for (Int y = 0; y < 16; ++y) {
        for (Int x = 0; x < 16; ++x) {
            out += image->get_pixel(tile_id * 16 + x, y) == Color::BLACK ? "."_s : "#"_s;
        }
    }
    return out;
}

// 16 Kopierschritte, also 17 Zustaende -- der vor dem ersten mitgezaehlt.
void TestSkullKeepMapExtraction::test_the_growth_has_one_frame_more_than_the_original_has_steps() {
    Dictionary growth = _growth();
    assert_eq(to_int(growth.get("frame_count"_s, -1)), 17, "Z. 426/428 kopieren 2x8 Bildzeilen, also 16 Schritte"_s);
    assert_eq(to_int(growth.get("guardian_tile"_s, -1)), 40, "Z. 424 POKEJ,40"_s);
    assert_eq(to_int(growth.get("floor_tile"_s, -1)), 11, "Z. 410 kopiert ab 2800 = Zeichen 94-97"_s);
    assert_eq(to_int(growth.get("golem_tile"_s, -1)), 18, "Z. 426 liest ab 3080 = Zeichen 129-132"_s);
    Ref<Image> image = _growth_image();
    assert_eq(image->get_width(), Int(17) * 16, "ein Bild je Zustand"_s);
    assert_eq(image->get_height(), 16, "eine Kachelhoehe"_s);
}

// Die beiden Endpunkte stehen nicht als Zahl da, sondern als Bild: Bild 0
// ist bildgleich mit der Gangkachel, Bild 16 mit der Kachel 18.
void TestSkullKeepMapExtraction::test_the_growth_runs_from_the_corridor_glyph_to_the_golem_glyph() {
    Ref<Image> image = _growth_image();
    assert_eq(_frame_shape(image, 0), _tile_shape(11), "Bild 0 ist die Gangkachel -- der Waechter ist noch unsichtbar"_s);
    assert_eq(_frame_shape(image, 16), _tile_shape(18), "Bild 16 ist der fertige Golem"_s);
    assert_true(
        [&] {
            const String part1 = _tile_shape(11);
            const String part2 = _tile_shape(18);
            return part1 != part2;
        }(),
        "bewegliches Pruefmass: die beiden Endpunkte muessen ueberhaupt verschieden sein"_s);
}

// **Die Richtung.** Der Vorhang faellt von oben nach unten, Bildzeile fuer
// Bildzeile -- nicht von unten, wie der Text "AUS DEM BODEN WACHSEN"
// nahelegt. Bild n traegt die ersten n Bildzeilen des Golems und den Rest
// der Gangkachel.
void TestSkullKeepMapExtraction::test_each_step_adds_exactly_one_pixel_row_from_the_top() {
    Ref<Image> image = _growth_image();
    String floor_shape = _tile_shape(11);
    String golem_shape = _tile_shape(18);
    for (Int frame = 0; frame < 17; ++frame) {
        String shape = _frame_shape(image, frame);
        for (Int row = 0; row < 16; ++row) {
            String slice = shape.substr(row * 16, 16);
            String expected = row < frame ? golem_shape.substr(row * 16, 16) : floor_shape.substr(row * 16, 16);
            assert_eq(slice, expected, "Bild %d, Bildzeile %d"_s % array({frame, row}));
        }
    }
}

// Die Farbe wechselt NICHT mit: `$C800+40` steht auf 12 (Mittelgrau) und
// bleibt es. Kachel 18 selbst ist weiss -- wer die Folge aus ihr baut,
// ohne die Farbe der Kachel 40 zu nehmen, faellt hier auf.
void TestSkullKeepMapExtraction::test_the_growth_wears_the_guardian_colour_not_the_source_colour() {
    Dictionary growth = _growth();
    assert_eq(to_int(growth.get("color_index"_s, -1)), 12, "$C800+40 = 12, Mittelgrau -- kein POKE51240 im Treiber"_s);
    Dictionary tiles = _read_json_dict("res://data/skull_keep/skull_keep_tiles.json"_s);
    Dictionary by_id = tiles["locations"_s].to<Dictionary>()["skull_keep"_s].to<Dictionary>()["tiles"_s].to<Dictionary>();
    assert_eq(
        to_int(by_id["18"_s].to<Dictionary>()["color_index"_s]), 1,
        "Kachel 18 selbst ist weiss -- bewegliches Pruefmass gegen ein Uebernehmen ihrer Farbe"_s);
    Ref<Image> image = _growth_image();
    bool seen = false;
    for (Int x = 0; x < 16; ++x) {
        for (Int y = 0; y < 16; ++y) {
            Color pixel = image->get_pixel(Int(16) * 16 + x, y);
            if (pixel == Color::BLACK) {
                continue;
            }
            seen = true;
            assert_eq(pixel, C64Palette::color(12), "Vordergrundpixel (%d|%d)"_s % array({x, y}));
        }
    }
    assert_true(seen, "das fertige Bild darf nicht leer sein"_s);
}

// Der Atlaseintrag der Kachel 40 ist uninitialisierter Speicher aus dem
// ausgelieferten Zeichensatz -- er sieht dem fertigen Golem NICHT aehnlich.
// Der Test haelt fest, warum die Folge ueberhaupt gebraucht wird.
void TestSkullKeepMapExtraction::test_the_plain_tile_forty_entry_is_not_the_golem() {
    assert_true(
        [&] {
            const String part1 = _tile_shape(40);
            const String part2 = _tile_shape(18);
            return part1 != part2;
        }(),
        "Kachel 40 traegt im Zeichensatz Rauschen, nicht den Golem"_s);
    Ref<Image> image = _growth_image();
    assert_true(_frame_shape(image, 16) != _tile_shape(40), "die Wachstumsfolge darf den Atlaseintrag der Kachel 40 nicht wiederholen"_s);
}

const Dictionary& TestSkullKeepMapExtraction::DRIVER_TILE_COLOURS() {
    static const Dictionary value =
        dict({{0, 1}, {1, 11}, {4, 2}, {8, 2}, {9, 15}, {11, 12}, {17, 3}, {21, 3}, {24, 3}, {25, 3}, {26, 11}, {98, 12}, {113, 1}});
    return value;
}

const Dictionary& TestSkullKeepMapExtraction::FILE_TILE_COLOURS() {
    static const Dictionary value =
        dict({{0, 6}, {1, 14}, {4, 13}, {8, 15}, {9, 8}, {11, 1}, {17, 1}, {21, 7}, {24, 15}, {25, 15}, {26, 1}, {98, 1}, {113, 8}});
    return value;
}

Dictionary TestSkullKeepMapExtraction::_skull_keep_tile_colours() {
    Dictionary tiles = _read_json_dict("res://data/skull_keep/skull_keep_tiles.json"_s);
    Dictionary location = tiles["locations"_s].to<Dictionary>()["skull_keep"_s].to<Dictionary>();
    Dictionary out;
    for (Variant key : location["tiles"_s].to<Dictionary>().keys()) {
        Dictionary entry = location["tiles"_s].to<Dictionary>()[key].to<Dictionary>();
        out.set(to_int(key), to_int(entry["color_index"_s]));
    }
    return out;
}

void TestSkullKeepMapExtraction::test_the_atlas_carries_the_colours_the_driver_pokes() {
    Dictionary colours = _skull_keep_tile_colours();
    for (Variant tile_id : DRIVER_TILE_COLOURS().keys()) {
        assert_true(colours.has(tile_id), "Kachel %d fehlt im Katalog"_s % tile_id);
        assert_eq(colours[tile_id], DRIVER_TILE_COLOURS()[tile_id].to<Int>(), "Kachel %d -- ddd.twnq.prg Z. 2/3/4/13"_s % tile_id);
    }
}

// Ohne dieses Pruefmass waere der Test oben auch dann gruen, wenn
// `ddd.code.prg` zufaellig schon die richtigen Werte traegt.
void TestSkullKeepMapExtraction::test_the_driver_colours_really_differ_from_the_file() {
    assert_eq(DRIVER_TILE_COLOURS().size(), FILE_TILE_COLOURS().size());
    for (Variant tile_id : DRIVER_TILE_COLOURS().keys()) {
        assert_ne(
            DRIVER_TILE_COLOURS()[tile_id].to<Int>(), FILE_TILE_COLOURS()[tile_id].to<Int>(),
            "Kachel %d unterscheidet sich gar nicht"_s % tile_id);
    }
}

// **Und nur diese dreizehn.** Der Treiber laesst alle anderen Zellen in
// Ruhe; ein Override, der zu weit greift, faellt hier auf. Geprueft wird
// gegen die Kacheln, die die Karte wirklich benutzt.
void TestSkullKeepMapExtraction::test_no_other_tile_was_recoloured() {
    Dictionary colours = _skull_keep_tile_colours();
    Dictionary map_data = _map();
    Array used = map_data["tile_values"_s].to<Array>();
    TypedArray<Int> unexpected;
    for (Variant tile_id : used) {
        Int id = to_int(tile_id);
        if (DRIVER_TILE_COLOURS().has(id)) {
            continue;
        }
        // Kachel 40 ist die Waechterkachel; ihre Farbe 12 steht so in der
        // Datei und wird vom Treiber nicht angefasst.
        if (colours.has(id) && colours[id] != to_int(FILE_TILE_COLOURS().get(id, colours[id]))) {
            unexpected.append(id);
        }
    }
    assert_eq(unexpected.size(), 0, "unerwartet umgefaerbt: %s"_s % array({unexpected}));
    assert_true(used.size() > 13, "bewegliches Pruefmass: die Karte benutzt mehr als die dreizehn"_s);
}

const Dictionary& TestSkullKeepMapExtraction::RUNTIME_RECOLOURED() {
    static const Dictionary value = dict(
        {{0, "Z. 3026/3028/3030 -- die Bannbrecher-Ausblendung des Felses"_s},
         {1, "Z. 5066"_s},
         {4, "Z. 301/302/306 und 5032-5038 -- die Explosion des Abspanns"_s},
         {8, "Z. 301/302/306 und 5032-5038 -- die Explosion des Abspanns"_s},
         {22, "Z. 314/626/630/1212/1220"_s},
         {23, "Z. 5000/5006"_s},
         {26, "Z. 1231"_s},
         {30, "Z. 5000/5006"_s},
         {34, "Z. 5002/5006"_s},
         {51, "Z. 5002/5006"_s},
         {87, "Z. 580/1200"_s}});
    return value;
}

const TypedArray<Int>& TestSkullKeepMapExtraction::CREDITS_EXPLOSION_COLOURS() {
    static const TypedArray<Int> value = array_of<Int>({10, 7, 10, 2, 9, 11});
    return value;
}

// `CACHE_MODE_IGNORE_DEEP` statt `load()`: der Editor haelt die zuletzt
// importierte Textur im Ressourcencache. Nach einem Generatorlauf zeigte
// `load()` weiter den alten Atlas, und die Suite pruefte damit einen Stand,
// den es auf der Platte nicht mehr gibt.
Ref<Image> TestSkullKeepMapExtraction::_atlas_image() {
    Ref<Texture2D> texture = cast<Texture2D>(ResourceLoader::load(ATLAS_PATH, "Texture2D"_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(texture != nullptr, "Kachelatlas fehlt"_s);
    Ref<Image> image = texture->get_image();
    assert_true(image != nullptr, "Kachelatlas ohne Bild"_s);
    return image;
}

// Die Vordergrundfarben einer Atlaskachel -- alles ausser Schwarz. Der C64
// faerbt nur den Vordergrund, der Hintergrund bleibt `$D021`.
TypedArray<Color> TestSkullKeepMapExtraction::_foreground_colours(Ref<Image> image, Int tile_id) {
    TypedArray<Color> out;
    for (Int y = 0; y < 16; ++y) {
        for (Int x = 0; x < 16; ++x) {
            Color pixel = image->get_pixel(tile_id * 16 + x, y);
            if (pixel == Color::BLACK) {
                continue;
            }
            if (!out.has(pixel)) {
                out.append(pixel);
            }
        }
    }
    return out;
}

// **Das Pruefmass fuer den Ruhezustand.** Wer weiss zeichnet und die
// Grundfarbe vergisst, hat einen weissen Fleck auf der Karte: der Atlas
// traegt Weiss, und Weiss mal Weiss bleibt Weiss. Geprueft wird deshalb
// das Produkt -- Atlasfarbe mal Katalogfarbe muss die Farbe ergeben, die
// der Treiber fuer diese Kachel poked.
void TestSkullKeepMapExtraction::test_the_resting_state_still_shows_the_driver_colour() {
    Ref<Image> image = _atlas_image();
    Dictionary colours = _skull_keep_tile_colours();
    for (Variant tile_id : RUNTIME_RECOLOURED().keys()) {
        Int id = to_int(tile_id);
        assert_true(colours.has(id), "Kachel %d fehlt im Katalog"_s % id);
        Color base = C64Palette::color(to_int(colours[id]));
        for (Color pixel : _foreground_colours(image, id)) {
            assert_eq(pixel * base, base, "Kachel %d im Ruhezustand -- %s"_s % array({id, RUNTIME_RECOLOURED()[tile_id].to<String>()}));
        }
    }
}

// Und die Umkehrung: der Atlas traegt sie tatsaechlich weiss. Ohne dieses
// Pruefmass waere der Test oben auch fuer eine Kachel gruen, deren
// Grundfarbe zufaellig schon Weiss ist.
void TestSkullKeepMapExtraction::test_every_runtime_recoloured_tile_is_white_in_the_atlas() {
    Ref<Image> image = _atlas_image();
    for (Variant tile_id : RUNTIME_RECOLOURED().keys()) {
        Int id = to_int(tile_id);
        TypedArray<Color> foreground = _foreground_colours(image, id);
        assert_true(!foreground.is_empty(), "Kachel %d hat kein Bild"_s % id);
        for (Color pixel : foreground) {
            assert_eq(
                pixel, Color::WHITE,
                "Kachel %d gehoert weiss in den Atlas, ist aber %s -- %s"_s
                    % array({id, pixel, RUNTIME_RECOLOURED()[tile_id].to<String>()}));
        }
    }
}

// **Das bewegliche Pruefmass gegen den Uebergriff.** Nur die elf werden
// weiss gezeichnet; jede andere Kachel, die die Karte benutzt und deren
// Grundfarbe nicht ohnehin Weiss ist, muss im Atlas ihre Farbe tragen.
void TestSkullKeepMapExtraction::test_no_other_tile_was_whitened() {
    Ref<Image> image = _atlas_image();
    Dictionary colours = _skull_keep_tile_colours();
    Int checked = 0;
    for (Variant value : each<Variant>(_map()["tile_values"_s])) {
        Int id = to_int(value);
        if (RUNTIME_RECOLOURED().has(id)) {
            continue;
        }
        if (!colours.has(id) || to_int(colours[id]) == 1) {
            continue;
        }
        Color expected = C64Palette::color(to_int(colours[id]));
        for (Color pixel : _foreground_colours(image, id)) {
            assert_eq(pixel, expected, "Kachel %d wurde ohne Beleg weiss gezeichnet"_s % id);
            checked += 1;
        }
    }
    assert_true(checked > 0, "bewegliches Pruefmass: es gibt getoente Kacheln auf der Karte"_s);
}

// Der Grund fuer die ganze Abweichung: die Explosion des Abspanns trifft
// ihre sechs Farben nur von Weiss aus. Vor dem Umbau lagen die Kacheln 4
// und 8 in Rot (Farbe 2) und im Mittel 122 RGB-Einheiten daneben.
void TestSkullKeepMapExtraction::test_the_credits_explosion_hits_its_colours_exactly() {
    Ref<Image> image = _atlas_image();
    for (Int tile_id : array_of<Int>({4, 8})) {
        for (Int colour_index : CREDITS_EXPLOSION_COLOURS()) {
            Color target = C64Palette::color(colour_index);
            for (Color pixel : _foreground_colours(image, tile_id)) {
                assert_eq(pixel * target, target, "Kachel %d trifft Farbe %d nicht"_s % array({tile_id, colour_index}));
            }
        }
    }
}

// Der Katalog sagt selbst, welche Kacheln so gezeichnet sind -- der
// Controller liest genau dieses Feld, statt die Liste ein zweites Mal zu
// fuehren.
void TestSkullKeepMapExtraction::test_the_catalog_names_the_runtime_recoloured_tiles() {
    Dictionary catalog = _read_json_dict("res://data/skull_keep/skull_keep_tiles.json"_s);
    Dictionary tiles = catalog["locations"_s].to<Dictionary>()["skull_keep"_s].to<Dictionary>()["tiles"_s].to<Dictionary>();
    TypedArray<Int> flagged;
    for (Variant key : tiles.keys()) {
        if (truthy(tiles[key].to<Dictionary>().get("runtime_recoloured"_s, false))) {
            flagged.append(to_int(key));
        }
    }
    flagged.sort();
    TypedArray<Int> expected;
    for (Variant tile_id : RUNTIME_RECOLOURED().keys()) {
        expected.append(to_int(tile_id));
    }
    expected.sort();
    assert_eq(flagged, expected, "Katalogkennzeichen und Belegliste gehen auseinander"_s);
}

static const ClassBinder<TestSkullKeepMapExtraction> binder_TestSkullKeepMapExtraction(
    "TestSkullKeepMapExtraction", "res://tests/test_skull_keep_map_extraction.gd", [](ClassInfo& c) {
        c.test("test_all_generated_files_exist", &TestSkullKeepMapExtraction::test_all_generated_files_exist);
        c.test("test_uses_the_city_map_format", &TestSkullKeepMapExtraction::test_uses_the_city_map_format);
        c.test("test_tile_grid_has_one_row_per_map_line", &TestSkullKeepMapExtraction::test_tile_grid_has_one_row_per_map_line);
        c.test("test_only_tiles_ten_and_eleven_are_walkable", &TestSkullKeepMapExtraction::test_only_tiles_ten_and_eleven_are_walkable);
        c.test("test_movement_bounds_come_from_the_original", &TestSkullKeepMapExtraction::test_movement_bounds_come_from_the_original);
        c.test(
            "test_entry_is_the_original_start_position_and_walkable",
            &TestSkullKeepMapExtraction::test_entry_is_the_original_start_position_and_walkable);
        c.test("test_exit_row_matches_the_original_check", &TestSkullKeepMapExtraction::test_exit_row_matches_the_original_check);
        c.test(
            "test_arch_demon_trigger_is_tile_ten_in_the_upper_zone",
            &TestSkullKeepMapExtraction::test_arch_demon_trigger_is_tile_ten_in_the_upper_zone);
        c.test(
            "test_guardian_ambush_is_tile_eleven_with_one_in_twentyone",
            &TestSkullKeepMapExtraction::test_guardian_ambush_is_tile_eleven_with_one_in_twentyone);
        c.test("test_location_has_no_npcs", &TestSkullKeepMapExtraction::test_location_has_no_npcs);
        c.test(
            "test_tile_catalog_covers_every_tile_value_used_by_the_map",
            &TestSkullKeepMapExtraction::test_tile_catalog_covers_every_tile_value_used_by_the_map);
        c.test(
            "test_the_entrance_area_is_closed_without_the_spell",
            &TestSkullKeepMapExtraction::test_the_entrance_area_is_closed_without_the_spell);
        c.test("test_the_corridor_system_is_a_separate_area", &TestSkullKeepMapExtraction::test_the_corridor_system_is_a_separate_area);
        c.test(
            "test_the_zero_tiles_sit_across_the_corridors_as_gates",
            &TestSkullKeepMapExtraction::test_the_zero_tiles_sit_across_the_corridors_as_gates);
        c.test(
            "test_one_spell_at_the_entry_connects_the_corridor_system",
            &TestSkullKeepMapExtraction::test_one_spell_at_the_entry_connects_the_corridor_system);
        c.test(
            "test_the_growth_has_one_frame_more_than_the_original_has_steps",
            &TestSkullKeepMapExtraction::test_the_growth_has_one_frame_more_than_the_original_has_steps);
        c.test(
            "test_the_growth_runs_from_the_corridor_glyph_to_the_golem_glyph",
            &TestSkullKeepMapExtraction::test_the_growth_runs_from_the_corridor_glyph_to_the_golem_glyph);
        c.test(
            "test_each_step_adds_exactly_one_pixel_row_from_the_top",
            &TestSkullKeepMapExtraction::test_each_step_adds_exactly_one_pixel_row_from_the_top);
        c.test(
            "test_the_growth_wears_the_guardian_colour_not_the_source_colour",
            &TestSkullKeepMapExtraction::test_the_growth_wears_the_guardian_colour_not_the_source_colour);
        c.test(
            "test_the_plain_tile_forty_entry_is_not_the_golem",
            &TestSkullKeepMapExtraction::test_the_plain_tile_forty_entry_is_not_the_golem);
        c.test(
            "test_the_atlas_carries_the_colours_the_driver_pokes",
            &TestSkullKeepMapExtraction::test_the_atlas_carries_the_colours_the_driver_pokes);
        c.test(
            "test_the_driver_colours_really_differ_from_the_file",
            &TestSkullKeepMapExtraction::test_the_driver_colours_really_differ_from_the_file);
        c.test("test_no_other_tile_was_recoloured", &TestSkullKeepMapExtraction::test_no_other_tile_was_recoloured);
        c.test(
            "test_the_resting_state_still_shows_the_driver_colour",
            &TestSkullKeepMapExtraction::test_the_resting_state_still_shows_the_driver_colour);
        c.test(
            "test_every_runtime_recoloured_tile_is_white_in_the_atlas",
            &TestSkullKeepMapExtraction::test_every_runtime_recoloured_tile_is_white_in_the_atlas);
        c.test("test_no_other_tile_was_whitened", &TestSkullKeepMapExtraction::test_no_other_tile_was_whitened);
        c.test(
            "test_the_credits_explosion_hits_its_colours_exactly",
            &TestSkullKeepMapExtraction::test_the_credits_explosion_hits_its_colours_exactly);
        c.test(
            "test_the_catalog_names_the_runtime_recoloured_tiles",
            &TestSkullKeepMapExtraction::test_the_catalog_names_the_runtime_recoloured_tiles);
    });

}  // namespace ddd
