// Uebersetzt aus tests/test_line_of_sight.gd
#include "tests/suite.h"

#include "game/vision/viewport_shadow_table.h"
#include "game/vision/viewport_visibility.h"
#include "game/vision/viewport_visibility_service.h"

namespace ddd {

// Prueft die Sichtregel des Originals (`SYS4482` / `$1182`), siehe
// docs/line_of_sight_analysis.md.
//
// Der harte Nachweis ist test_matches_live_original_buffer_in_mubrak(): der
// dort hinterlegte Erwartungswert ist der Byte-fuer-Byte aus dem laufenden
// Original ausgelesene Sichtpuffer ($0340-$03B8, VICE, Mubrak, Spieler auf
// (32|5) vor der geoeffneten Peep-Show-Luke). Stimmt unsere Berechnung damit
// ueberein, ist die Regel exakt nachgebildet.
class TestLineOfSight : public McpTestSuite {
    DDD_CLASS(TestLineOfSight, McpTestSuite)
public:
    // Kartenausschnitt aus Mubrak, wie ihn `SYS6052` in den Puffer legt:
    // 11x11 ab (27|0), also Spieler auf (32|5) in der Mitte. Die drei Felder
    // der Peep-Show-Luke stehen bereits auf 11 (begehbar) -- genau das tut
    // ddd.twnj.prg Z. 1112-1113 fuer die Dauer eines Bildaufbaus.
    static const TypedArray<Int>& MUBRAK_RAW_CELLS();
    // Derselbe Ausschnitt nach `SYS4482`, live aus $0340 gelesen. Das Feld in
    // der Mitte traegt im Original die Spielfigur (27) -- hier steht der
    // Kartenwert, weil der Dienst die Figur nicht einsetzt.
    static const TypedArray<Int>& MUBRAK_SHADOWED_CELLS();

    String suite_name() override;
    PackedInt32Array _to_packed(TypedArray<Int> values);
    void setup() override;
    void test_table_has_112_pairs();
    void test_blocking_values_are_the_three_original_comparisons();
    void test_table_never_touches_the_player_cell();
    void test_table_covers_every_cell_outside_the_innermost_ring();
    void test_open_field_stays_fully_visible();
    void test_single_wall_casts_a_shadow_behind_itself();
    void test_adjacent_cells_are_never_shadowed();
    void test_forest_blocks_but_bushland_does_not();
    void test_input_array_is_not_modified();
    void test_wrong_cell_count_is_reported();
    void test_matches_live_original_buffer_in_mubrak();
    void test_peep_show_hatch_is_dark_while_closed();
    void test_compute_reports_positions_in_map_coordinates();
    void test_cells_outside_the_map_are_never_visible();
    void test_player_cell_is_visible_even_when_standing_on_a_blocking_tile();
    void test_parked_vehicles_and_monsters_both_respect_the_shadowing();
    String _function_body(String source, String signature);
};

String TestLineOfSight::suite_name() {
    return "viewport_line_of_sight"_s;
}

const TypedArray<Int>& TestLineOfSight::MUBRAK_RAW_CELLS() {
    static const TypedArray<Int> value = array_of<Int>(
        {9, 9, 9, 9, 9,  9,  9,  9,   9,  11, 11, 11,  11, 31, 11, 11, 11, 43, 9,  9,   103, 104, 11,  11,  11,  11,  11, 11, 11, 9,  9,
         9, 9, 9, 9, 9,  9,  11, 11,  11, 9,  9,  11,  11, 9,  9,  32, 9,  9,  32, 9,   9,   9,   103, 104, 11,  11,  11, 11, 11, 11, 11,
         9, 9, 9, 9, 11, 11, 11, 16,  11, 11, 11, 9,   9,  11, 11, 91, 98, 88, 96, 100, 107, 90,  9,   9,   103, 104, 9,  9,  9,  9,  9,
         9, 9, 9, 9, 9,  9,  9,  115, 95, 87, 89, 116, 95, 9,  9,  96, 98, 9,  11, 11,  11,  11,  11,  11,  9,   9,   11, 11});
    return value;
}

const TypedArray<Int>& TestLineOfSight::MUBRAK_SHADOWED_CELLS() {
    static const TypedArray<Int> value = array_of<Int>(
        {20, 9,  9,  9,  9,  9,  9,  9,  20, 20, 20, 20, 20, 31, 11, 11, 11, 43, 9,  20,  20,  20, 20, 20, 20, 11, 11, 11, 11, 9,  20,
         20, 20, 20, 9,  20, 20, 11, 11, 11, 20, 20, 20, 20, 9,  9,  32, 9,  9,  32, 9,   9,   20, 20, 20, 11, 11, 11, 11, 11, 11, 11,
         9,  20, 20, 20, 11, 11, 11, 16, 11, 11, 11, 9,  20, 20, 20, 91, 98, 88, 96, 100, 107, 90, 9,  20, 20, 20, 9,  9,  9,  9,  9,
         9,  9,  9,  20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20,  20,  20, 20, 20, 20, 20, 20, 20});
    return value;
}

PackedInt32Array TestLineOfSight::_to_packed(TypedArray<Int> values) {
    PackedInt32Array packed;
    for (Int value : values) {
        packed.append(value);
    }
    return packed;
}

void TestLineOfSight::setup() {
    ViewportVisibilityService::reset_cache();
}

// --- Tabelle -------------------------------------------------------------

void TestLineOfSight::test_table_has_112_pairs() {
    PackedInt32Array pairs = ViewportShadowTable::build_pairs();
    assert_eq(pairs.size(), 224, "112 (Quelle -> Ziel)-Paare, `cpx #$70` in $11A8"_s);
}

void TestLineOfSight::test_blocking_values_are_the_three_original_comparisons() {
    // $1182 vergleicht gegen $14/$05/$09/$14 -- der vierte Vergleich
    // wiederholt den ersten, fachlich bleiben drei Werte.
    assert_eq(ViewportVisibilityService::get_blocking_tile_values(), array_of<Int>({20, 5, 9}));
}

void TestLineOfSight::test_table_never_touches_the_player_cell() {
    PackedInt32Array pairs = ViewportShadowTable::build_pairs();
    Int index = 0;
    while (index < pairs.size()) {
        assert_true(pairs[index] != 60, "Spielerfeld ist nie Quelle"_s);
        assert_true(pairs[index + 1] != 60, "Spielerfeld wird nie geschwaerzt"_s);
        index += 2;
    }
}

void TestLineOfSight::test_table_covers_every_cell_outside_the_innermost_ring() {
    PackedInt32Array pairs = ViewportShadowTable::build_pairs();
    Dictionary targets;
    Int index = 1;
    while (index < pairs.size()) {
        targets.set(pairs[index], true);
        index += 2;
    }
    // Ringe 2 bis 5 = 16 + 24 + 32 + 40 Felder. Die acht direkten
    // Nachbarfelder des Spielers (Ring 1) sind immer sichtbar.
    assert_eq(targets.size(), 112);
    for (Int cell_index = 0; cell_index < 121; ++cell_index) {
        Int ring = maxi(absi(cell_index % 11 - 5), absi(cell_index / 11 - 5));
        if (ring >= 2) {
            assert_true(targets.has(cell_index), "Ring-%d-Feld %d fehlt"_s % array({ring, cell_index}));
        }
    }
}

// --- Regel ---------------------------------------------------------------

void TestLineOfSight::test_open_field_stays_fully_visible() {
    PackedInt32Array cells;
    for (Int _index = 0; _index < 121; ++_index) {
        cells.append(3);  // Grasland, nicht sichtbehindernd
    }
    PackedInt32Array shadowed = ViewportVisibilityService::shadow_cells(cells);
    for (Int index = 0; index < 121; ++index) {
        assert_eq(shadowed[index], 3, "Feld %d duerfte nicht geschwaerzt sein"_s % index);
    }
}

void TestLineOfSight::test_single_wall_casts_a_shadow_behind_itself() {
    PackedInt32Array cells;
    for (Int _index = 0; _index < 121; ++_index) {
        cells.append(3);
    }
    // Berg (9) direkt ueber dem Spieler auf (5|4).
    cells.set(Int(4) * 11 + 5, 9);
    PackedInt32Array shadowed = ViewportVisibilityService::shadow_cells(cells);
    assert_eq(shadowed[Int(4) * 11 + 5], 9, "Die Wand selbst bleibt sichtbar"_s);
    assert_eq(shadowed[Int(3) * 11 + 5], 20, "Das Feld dahinter ist verdeckt"_s);
    assert_eq(shadowed[Int(2) * 11 + 5], 20, "Der Schatten reicht kaskadierend weiter"_s);
    assert_eq(shadowed[Int(0) * 11 + 5], 20, "... bis an den Rand des Sichtfensters"_s);
    assert_eq(shadowed[Int(5) * 11 + 5], 3, "Das Spielerfeld bleibt unberuehrt"_s);
    assert_eq(shadowed[Int(6) * 11 + 5], 3, "Hinter dem Spieler bleibt alles sichtbar"_s);
}

void TestLineOfSight::test_adjacent_cells_are_never_shadowed() {
    PackedInt32Array cells;
    for (Int _index = 0; _index < 121; ++_index) {
        cells.append(9);  // alles Berg -- schlimmstmoeglicher Fall
    }
    PackedInt32Array shadowed = ViewportVisibilityService::shadow_cells(cells);
    for (Int offset_y : array_of<Int>({-1, 0, 1})) {
        for (Int offset_x : array_of<Int>({-1, 0, 1})) {
            Int index = (5 + offset_y) * 11 + (5 + offset_x);
            assert_eq(shadowed[index], 9, "Nachbarfeld %d muss sichtbar bleiben"_s % index);
        }
    }
    assert_eq(shadowed[Int(3) * 11 + 5], 20, "Zwei Felder entfernt greift der Schatten"_s);
}

void TestLineOfSight::test_forest_blocks_but_bushland_does_not() {
    // Weltkarte: 5 = Wald blockiert, 4 = Buschland nicht (nur 20/5/9
    // stehen als `cmp` in $1182).
    //
    // KORREKTUR 2026-08-22: der Test hiess
    // test_bushland_blocks_but_forest_does_not, der Kommentar trug
    // "5 = Buschland, 4 = Wald". Kachel 4 ist Buschland, Kachel 5 ist
    // Wald (belegt 2026-08-14, siehe world_tile_types.gd Klassendoku und
    // docs/world_tile_catalog.md Abschnitt 2.1). Geprueft wurden immer
    // schon die richtigen Kachel-IDs -- nur Name und Kommentar trugen das
    // alte Etikett weiter, genau wie in test_combat_line_of_sight.gd.
    for (Int tile_id : array_of<Int>({5, 9})) {
        PackedInt32Array blocking;
        for (Int _index = 0; _index < 121; ++_index) {
            blocking.append(3);
        }
        blocking.set(Int(4) * 11 + 5, tile_id);
        assert_eq(ViewportVisibilityService::shadow_cells(blocking)[Int(3) * 11 + 5], 20, "Tile %d muss die Sicht nehmen"_s % tile_id);
    }
    for (Int tile_id : array_of<Int>({0, 4, 8, 10, 11})) {
        PackedInt32Array open_cells;
        for (Int _index = 0; _index < 121; ++_index) {
            open_cells.append(3);
        }
        open_cells.set(Int(4) * 11 + 5, tile_id);
        assert_eq(
            ViewportVisibilityService::shadow_cells(open_cells)[Int(3) * 11 + 5], 3, "Tile %d darf die Sicht nicht nehmen"_s % tile_id);
    }
}

void TestLineOfSight::test_input_array_is_not_modified() {
    PackedInt32Array cells;
    for (Int _index = 0; _index < 121; ++_index) {
        cells.append(9);
    }
    PackedInt32Array before = cells.duplicate();
    ViewportVisibilityService::shadow_cells(cells);
    assert_eq(cells, before, "shadow_cells() arbeitet auf einer Kopie"_s);
}

void TestLineOfSight::test_wrong_cell_count_is_reported() {
    PackedInt32Array cells;
    cells.append(3);
    PackedInt32Array result = ViewportVisibilityService::shadow_cells(cells);
    assert_eq(result.size(), 1, "Fehlerhafte Eingabe wird unveraendert zurueckgegeben"_s);
}

// --- Nachweis gegen das laufende Original --------------------------------

void TestLineOfSight::test_matches_live_original_buffer_in_mubrak() {
    PackedInt32Array shadowed = ViewportVisibilityService::shadow_cells(_to_packed(MUBRAK_RAW_CELLS()));
    PackedInt32Array expected = _to_packed(MUBRAK_SHADOWED_CELLS());
    for (Int index = 0; index < 121; ++index) {
        assert_eq(shadowed[index], expected[index], "Feld (%d|%d) weicht vom Originalpuffer ab"_s % array({index % 11, index / 11}));
    }
}

void TestLineOfSight::test_peep_show_hatch_is_dark_while_closed() {
    // Dieselbe Stelle mit geschlossener Luke: die drei Felder tragen dann
    // den Mauerwert 9 -- und der Blick in die Kabine ist zu.
    PackedInt32Array closed = _to_packed(MUBRAK_RAW_CELLS());
    for (Int index : array_of<Int>({Int(3) * 11 + 4, Int(3) * 11 + 5, Int(3) * 11 + 6})) {
        closed.set(index, 9);
    }
    PackedInt32Array shadowed = ViewportVisibilityService::shadow_cells(closed);
    for (Int index : array_of<Int>({Int(2) * 11 + 4, Int(2) * 11 + 5, Int(2) * 11 + 6, Int(1) * 11 + 4, Int(1) * 11 + 5})) {
        assert_eq(shadowed[index], 20, "Feld (%d|%d) muss hinter der geschlossenen Luke dunkel sein"_s % array({index % 11, index / 11}));
    }
}

// --- Kartenkoordinaten ---------------------------------------------------

void TestLineOfSight::test_compute_reports_positions_in_map_coordinates() {
    Dictionary walls = dict({{Vector2i(20, 19), 9}});
    Ref<ViewportVisibility> visibility = ViewportVisibilityService::compute(
        Vector2i(20, 20), lambda(this, [=, this](Vector2i position) mutable -> Int { return to_int(walls.get(position, 3)); }),
        lambda(this, [=, this](Vector2i _position) mutable -> bool { return true; }));
    assert_true(visibility->is_visible(Vector2i(20, 20)), "Standort ist immer sichtbar"_s);
    assert_true(visibility->is_visible(Vector2i(20, 19)), "Die Wand selbst ist sichtbar"_s);
    assert_true(!visibility->is_visible(Vector2i(20, 18)), "Dahinter ist es dunkel"_s);
    assert_true(visibility->is_visible(Vector2i(18, 20)), "Seitlich bleibt frei"_s);
}

void TestLineOfSight::test_cells_outside_the_map_are_never_visible() {
    Ref<ViewportVisibility> visibility = ViewportVisibilityService::compute(
        Vector2i(2, 2), lambda(this, [=, this](Vector2i _position) mutable -> Int { return 3; }),
        lambda(this, [=, this](Vector2i position) mutable -> bool { return position.x >= 0 && position.y >= 0; }));
    assert_true(visibility->is_visible(Vector2i(2, 2)));
    assert_true(!visibility->is_visible(Vector2i(-1, 2)), "Ausserhalb der Karte"_s);
    assert_true(!visibility->is_visible(Vector2i(2, -1)), "Ausserhalb der Karte"_s);
}

void TestLineOfSight::test_player_cell_is_visible_even_when_standing_on_a_blocking_tile() {
    Ref<ViewportVisibility> visibility = ViewportVisibilityService::compute(
        Vector2i(10, 10), lambda(this, [=, this](Vector2i _position) mutable -> Int { return 9; }),
        lambda(this, [=, this](Vector2i _position) mutable -> bool { return true; }));
    assert_true(visibility->is_visible(Vector2i(10, 10)));
    assert_eq(visibility->visible_count(), 9, "Nur das Spielerfeld und seine acht Nachbarn"_s);
}

// --- Wer die Verschattung durchlaeuft und wer nicht ---

// Die Reihenfolge in `$174E` entscheidet, was verschattet wird -- live
// disassembliert (docs/line_of_sight_analysis.md Abschnitt 3.2):
//
//     1756: JSR $16EC   ; abgestellte Fahrzeuge einsetzen
//     1765: JSR $1182   ; ***** Verschattung *****
//     1768: JSR $13F3   ; wandernde Gegner einsetzen
//
// Fahrzeuge stehen VOR der Verschattung im Puffer. Die Gegner kommen
// DANACH hinein, aber `$13F3` endet auf `jmp $161F`, und dort ueberspringt
// `cmp #$14 : beq` jedes schwarze Feld. Verdeckt sind also beide.
//
// Bis zum 2026-12-25 hielt dieser Test das Gegenteil fest (Abweichung
// Nr. 371, berichtigt Nr. 49).
void TestLineOfSight::test_parked_vehicles_and_monsters_both_respect_the_shadowing() {
    Ref<FileAccess> file = FileAccess::open("res://scripts/map/world_map_view.gd"_s, FileAccess::READ);
    assert_true(file != nullptr);
    if (file == nullptr) {
        return;
    }
    String source = file->get_as_text();
    file->close();
    String vehicles = _function_body(source, "func _draw_parked_vehicles("_s);
    assert_true(
        vehicles.contains("_is_viewport_cell_in_sight("_s), "Fahrzeuge stehen vor $1182 im Puffer und muessen verschattet werden"_s);
    String monsters = _function_body(source, "func _draw_world_monsters("_s);
    assert_false(monsters.is_empty(), "_draw_world_monsters() fehlt"_s);
    assert_true(monsters.contains("_is_viewport_cell_in_sight("_s), "$161F: auf einem schwarzen Feld wird kein Gegner gezeichnet"_s);
}

String TestLineOfSight::_function_body(String source, String signature) {
    Int start = source.find(signature);
    if (start < 0) {
        return ""_s;
    }
    Int next = source.find("\nfunc "_s, start + 1);
    return source.substr(start, next > start ? next - start : -1);
}

static const ClassBinder<TestLineOfSight> binder_TestLineOfSight("TestLineOfSight", "res://tests/test_line_of_sight.gd", [](ClassInfo& c) {
    c.test("test_table_has_112_pairs", &TestLineOfSight::test_table_has_112_pairs);
    c.test(
        "test_blocking_values_are_the_three_original_comparisons",
        &TestLineOfSight::test_blocking_values_are_the_three_original_comparisons);
    c.test("test_table_never_touches_the_player_cell", &TestLineOfSight::test_table_never_touches_the_player_cell);
    c.test(
        "test_table_covers_every_cell_outside_the_innermost_ring",
        &TestLineOfSight::test_table_covers_every_cell_outside_the_innermost_ring);
    c.test("test_open_field_stays_fully_visible", &TestLineOfSight::test_open_field_stays_fully_visible);
    c.test("test_single_wall_casts_a_shadow_behind_itself", &TestLineOfSight::test_single_wall_casts_a_shadow_behind_itself);
    c.test("test_adjacent_cells_are_never_shadowed", &TestLineOfSight::test_adjacent_cells_are_never_shadowed);
    c.test("test_forest_blocks_but_bushland_does_not", &TestLineOfSight::test_forest_blocks_but_bushland_does_not);
    c.test("test_input_array_is_not_modified", &TestLineOfSight::test_input_array_is_not_modified);
    c.test("test_wrong_cell_count_is_reported", &TestLineOfSight::test_wrong_cell_count_is_reported);
    c.test("test_matches_live_original_buffer_in_mubrak", &TestLineOfSight::test_matches_live_original_buffer_in_mubrak);
    c.test("test_peep_show_hatch_is_dark_while_closed", &TestLineOfSight::test_peep_show_hatch_is_dark_while_closed);
    c.test("test_compute_reports_positions_in_map_coordinates", &TestLineOfSight::test_compute_reports_positions_in_map_coordinates);
    c.test("test_cells_outside_the_map_are_never_visible", &TestLineOfSight::test_cells_outside_the_map_are_never_visible);
    c.test(
        "test_player_cell_is_visible_even_when_standing_on_a_blocking_tile",
        &TestLineOfSight::test_player_cell_is_visible_even_when_standing_on_a_blocking_tile);
    c.test(
        "test_parked_vehicles_and_monsters_both_respect_the_shadowing",
        &TestLineOfSight::test_parked_vehicles_and_monsters_both_respect_the_shadowing);
});

}  // namespace ddd
