// Uebersetzt aus tests/test_combat_generic_terrain_patterns.gd
#include "tests/suite.h"

#include "game/combat/combat_map_data.h"
#include "game/combat/combat_map_loader.h"
#include "game/combat/combat_movement_rules.h"
#include "game/combat/combat_tileset_builder.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft die fuenf generischen L-Zweig-Kampfvorlagen (Buschland/Wald/Sumpf/
// Sand/Huegel, DDD-Quellcode.bas Z. 476-481, siehe
// docs/combat_generic_terrain_pattern_analysis.md).
//
// Live-Fund (2026-08-04): ein echter, per Tastatureingabe ausgeloester
// Sumpf-Zufallskampf (Moorleichen) in VICE zeigte NICHT den Weltkarten-
// ausschnitt (frueheres Godot-Verhalten), sondern eine eigene, abstrahierte
// Kampfarena. Direktes Auslesen des $0340-Kampfpuffers waehrend dieses
// Kampfes ergab exakt die aus DDD-Quellcode.bas Z. 479 rekonstruierte
// Wert-/Haeufigkeitsverteilung (nach Abzug der 3 Akteur-Overlay-Zellen
// 27/51/60 -- Spieler/Gegnermarker, die Godot bereits als eigene
// Akteur-Ebene fuehrt, nicht als Terrain): 3=51x, 6=43x, 2=17x, 4=4x,
// 24=2x, 70=1x -- exakt konsistent mit der hier nachgebildeten
// Fuellreihenfolge (Grasland-Basis, 88x Sumpf, 1x Baum(70), 20x
// Untiefe(2), 4x Buschland(4), 2x Dekor(24), abzueglich Kollisionen durch
// Ersetzung wie im Original).
class TestCombatGenericTerrainPatterns : public McpTestSuite {
    DDD_CLASS(TestCombatGenericTerrainPatterns, McpTestSuite)
public:
    static const TypedArray<Int>& _SWAMP_ALLOWED_VALUES();
    static const TypedArray<Int>& _BUSH_ALLOWED_VALUES();
    static const TypedArray<Int>& _FOREST_ALLOWED_VALUES();
    static const TypedArray<Int>& _DESERT_ALLOWED_VALUES();
    static const TypedArray<Int>& _HILLS_ALLOWED_VALUES();
    // **Die Streuung innerhalb EINES Kampfes — am Original gemessen 2026-09-14.**
    //
    // Bis dahin stand hier eine Luecke: `SYS5856` liest die Rasterzeile, und die
    // wandert zwischen zwei Aufrufen um einen festen Betrag Δ weiter, weil die
    // BASIC-Schleife immer gleich lang braucht. Daraus war geschlossen worden,
    // die Treffer laegen in Clustern (41 verschiedene Zellen bei 90 Aufrufen),
    // waehrend dieses Modell rund 61 liefert.
    //
    // **Gemessen im laufenden Original** (`ddd.asmb` von Hand geladen,
    // CIA-2-Timer im Kaskadenmodus, die Schleife aus `twna` Z. 476
    // `FORI=1TO90:SYS5856:NEXT` unveraendert als Messstrecke):
    //
    //     je Durchlauf   6 323 Zyklen  ->  Δ = 100,4 Rasterzeilen (63 je Zeile)
    //     Durchgang 1    64 verschiedene Zellen, groesste Luecke 6
    //     Durchgang 2    65 verschiedene Zellen, groesste Luecke 6
    //     Durchgang 3    69 verschiedene Zellen, groesste Luecke 5
    //
    // Δ liegt weit von einem ganzzahligen Wert entfernt; die Folge ist
    // gleichverteilt. Die 41 von 2026-08-20 waren ein Artefakt des Werkzeugs
    // (`POKE2,I` IM Schleifenkoerper, rund 50 Rasterzeilen teuer) -- mit
    // derselben Zeile nachgestellt kamen wieder 45 Zellen in sechs Bloecken.
    //
    // Dieser Test haelt fest, dass der Port in demselben Band liegt. Er ist
    // bewusst grosszuegig: gemessen wurden drei Durchgaenge des Originals, und
    // die Streuung des Modells darf zwischen ihnen liegen, nicht darunter.
    static constexpr Int MEASURED_ORIGINAL_CALLS = 90;
    static constexpr Int MEASURED_ORIGINAL_DISTINCT_MIN = 55;
    static constexpr Int MEASURED_ORIGINAL_DISTINCT_MAX = 75;

    String suite_name() override;
    Ref<WorldEncounterData> _encounter(Int terrain_id, String enemy_name);
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    void _assert_all_tiles_in(Ref<CombatMapData> map_data, Array allowed, String label);
    void test_bushland_resolves_to_bush_variant();
    void test_forest_resolves_to_forest_variant();
    void test_swamp_resolves_to_swamp_variant();
    void test_desert_resolves_to_desert_variant();
    void test_hills_resolves_to_hills_variant();
    void test_swamp_source_type_is_procedural_not_world_viewport_reuse();
    void test_bushland_tiles_stay_within_expected_value_set();
    void test_forest_tiles_stay_within_expected_value_set();
    void test_swamp_tiles_stay_within_expected_value_set();
    void test_desert_tiles_stay_within_expected_value_set();
    void test_hills_tiles_stay_within_expected_value_set();
    void test_swamp_base_fill_survives_in_some_cells();
    void test_swamp_has_exactly_one_tree_decoration_tile();
    void test_all_five_generic_terrains_use_standard_player_spawn();
    void test_swamp_template_is_deterministic_for_same_seed();
    void test_decoration_tiles_are_resolvable_in_combat_tileset();
    Ref<CombatMapData> _fresh_map(Int fill_value);
    void test_raster_index_weights_the_front_of_the_field_one_and_a_half_times();
    void test_seven_of_the_hundred_twentyeight_indices_miss_the_field();
    void test_no_obstacle_ever_lands_outside_the_field();
    void test_player_cell_is_always_grassland_whatever_the_terrain();
    void test_the_freed_player_cell_satisfies_the_original_movement_rule();
    void test_ninety_pokes_scatter_as_widely_as_the_original();
    void test_the_hits_leave_no_block_gaps();
};

const TypedArray<Int>& TestCombatGenericTerrainPatterns::_SWAMP_ALLOWED_VALUES() {
    static const TypedArray<Int> value = array_of<Int>(
        {WorldTileTypes::Id::TERRAIN_GRASSLAND, WorldTileTypes::Id::TERRAIN_SWAMP, WorldTileTypes::Id::TERRAIN_WATER_SHOAL,
         WorldTileTypes::Id::TERRAIN_BUSHLAND, 24, 70});
    return value;
}

const TypedArray<Int>& TestCombatGenericTerrainPatterns::_BUSH_ALLOWED_VALUES() {
    static const TypedArray<Int> value =
        array_of<Int>({WorldTileTypes::Id::TERRAIN_GRASSLAND, WorldTileTypes::Id::TERRAIN_BUSHLAND, 70, 24, 25});
    return value;
}

const TypedArray<Int>& TestCombatGenericTerrainPatterns::_FOREST_ALLOWED_VALUES() {
    static const TypedArray<Int> value =
        array_of<Int>({WorldTileTypes::Id::TERRAIN_BUSHLAND, 70, WorldTileTypes::Id::TERRAIN_GRASSLAND, 24, 25});
    return value;
}

const TypedArray<Int>& TestCombatGenericTerrainPatterns::_DESERT_ALLOWED_VALUES() {
    static const TypedArray<Int> value = array_of<Int>({WorldTileTypes::Id::TERRAIN_DESERT, WorldTileTypes::Id::TERRAIN_GRASSLAND, 24, 25});
    return value;
}

const TypedArray<Int>& TestCombatGenericTerrainPatterns::_HILLS_ALLOWED_VALUES() {
    static const TypedArray<Int> value = array_of<Int>(
        {WorldTileTypes::Id::TERRAIN_GRASSLAND, WorldTileTypes::Id::TERRAIN_BUSHLAND, 70, 24, 25, WorldTileTypes::Id::TERRAIN_DESERT});
    return value;
}

String TestCombatGenericTerrainPatterns::suite_name() {
    return "combat_generic_terrain_patterns"_s;
}

Ref<WorldEncounterData> TestCombatGenericTerrainPatterns::_encounter(Int terrain_id, String enemy_name) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("generic_terrain_pattern_test"_s);
    encounter->enemy_name = enemy_name;
    encounter->enemy_count = 1;
    encounter->terrain_id = terrain_id;
    encounter->world_position = Vector2i(58, 84);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

Ref<RandomNumberGenerator> TestCombatGenericTerrainPatterns::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

void TestCombatGenericTerrainPatterns::_assert_all_tiles_in(Ref<CombatMapData> map_data, Array allowed, String label) {
    for (Int y = 0, y_end = map_data->height; y < y_end; ++y) {
        for (Int x = 0, x_end = map_data->width; x < x_end; ++x) {
            Int value = map_data->tiles[y][x];
            assert_true(allowed.has(value), "%s: unerwarteter Kachelwert %d bei (%d,%d)"_s % array({label, value, x, y}));
        }
    }
}

// --- resolve_template_variant() liefert je Terrain die eigene Vorlage ---

void TestCombatGenericTerrainPatterns::test_bushland_resolves_to_bush_variant() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    assert_eq(loader->resolve_template_variant(_encounter(WorldTileTypes::Id::TERRAIN_BUSHLAND, "Waldschrate"_s)), "bush"_s);
}

void TestCombatGenericTerrainPatterns::test_forest_resolves_to_forest_variant() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    assert_eq(loader->resolve_template_variant(_encounter(WorldTileTypes::Id::TERRAIN_FOREST, "Waldschrate"_s)), "forest"_s);
}

void TestCombatGenericTerrainPatterns::test_swamp_resolves_to_swamp_variant() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    assert_eq(loader->resolve_template_variant(_encounter(WorldTileTypes::Id::TERRAIN_SWAMP, "Moorleichen"_s)), "swamp"_s);
}

void TestCombatGenericTerrainPatterns::test_desert_resolves_to_desert_variant() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    assert_eq(loader->resolve_template_variant(_encounter(WorldTileTypes::Id::TERRAIN_DESERT, "Waldschrate"_s)), "desert"_s);
}

void TestCombatGenericTerrainPatterns::test_hills_resolves_to_hills_variant() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    assert_eq(loader->resolve_template_variant(_encounter(WorldTileTypes::Id::TERRAIN_HILLS, "Waldschrate"_s)), "hills"_s);
}

// --- build_for_encounter() baut kein world_viewport_reuse mehr ---

void TestCombatGenericTerrainPatterns::test_swamp_source_type_is_procedural_not_world_viewport_reuse() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter(WorldTileTypes::Id::TERRAIN_SWAMP, "Moorleichen"_s);
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = _rng(1);
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_true(map_data != nullptr);
    assert_eq(map_data->map_variant_id, "swamp"_s);
    assert_eq(map_data->source_type, "procedural_fill"_s);
}

// --- Wertebereich je Terrain (Regressionsschutz: keine fremden/ungueltigen Kacheln) ---

void TestCombatGenericTerrainPatterns::test_bushland_tiles_stay_within_expected_value_set() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter(WorldTileTypes::Id::TERRAIN_BUSHLAND, "Waldschrate"_s);
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = _rng(11);
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_true(map_data != nullptr);
    _assert_all_tiles_in(map_data, _BUSH_ALLOWED_VALUES(), "Buschland"_s);
}

void TestCombatGenericTerrainPatterns::test_forest_tiles_stay_within_expected_value_set() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter(WorldTileTypes::Id::TERRAIN_FOREST, "Waldschrate"_s);
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = _rng(12);
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_true(map_data != nullptr);
    _assert_all_tiles_in(map_data, _FOREST_ALLOWED_VALUES(), "Wald"_s);
}

void TestCombatGenericTerrainPatterns::test_swamp_tiles_stay_within_expected_value_set() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter(WorldTileTypes::Id::TERRAIN_SWAMP, "Moorleichen"_s);
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = _rng(13);
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_true(map_data != nullptr);
    _assert_all_tiles_in(map_data, _SWAMP_ALLOWED_VALUES(), "Sumpf"_s);
}

void TestCombatGenericTerrainPatterns::test_desert_tiles_stay_within_expected_value_set() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter(WorldTileTypes::Id::TERRAIN_DESERT, "Waldschrate"_s);
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = _rng(14);
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_true(map_data != nullptr);
    _assert_all_tiles_in(map_data, _DESERT_ALLOWED_VALUES(), "Sand"_s);
}

void TestCombatGenericTerrainPatterns::test_hills_tiles_stay_within_expected_value_set() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter(WorldTileTypes::Id::TERRAIN_HILLS, "Waldschrate"_s);
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = _rng(15);
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_true(map_data != nullptr);
    _assert_all_tiles_in(map_data, _HILLS_ALLOWED_VALUES(), "Huegel"_s);
}

// --- Swamp-Grundflaeche/Haeufigkeit (live per VICE-MCP verifiziert) ---

// Die Basisflaeche (Grasland) darf durch die 88 Sumpf-Pokes NICHT komplett
// verdraengt werden -- live gemessen blieben 51 von 121 Zellen Grasland
// (Kollisionen durch Ersetzung), strukturell muss also immer ein
// substanzieller Grasland-Rest sichtbar bleiben.
void TestCombatGenericTerrainPatterns::test_swamp_base_fill_survives_in_some_cells() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter(WorldTileTypes::Id::TERRAIN_SWAMP, "Moorleichen"_s);
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = _rng(99);
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_true(map_data != nullptr);
    Int grassland_count = 0;
    Int swamp_count = 0;
    for (Int y = 0, y_end = map_data->height; y < y_end; ++y) {
        for (Int x = 0, x_end = map_data->width; x < x_end; ++x) {
            Int value = map_data->tiles[y][x];
            if (value == WorldTileTypes::Id::TERRAIN_GRASSLAND) {
                grassland_count += 1;
            } else if (value == WorldTileTypes::Id::TERRAIN_SWAMP) {
                swamp_count += 1;
            }
        }
    }
    assert_true(grassland_count > 0, "Grasland-Basisflaeche darf nicht vollstaendig verdraengt werden"_s);
    assert_true(swamp_count > 0, "88 Sumpf-Pokes muessen mindestens eine sichtbare Sumpfzelle hinterlassen"_s);
}

// Genau ein Baum(70)-Dekor bei Sumpf (POKE2,70:SYS5856 wird nur EINMAL
// aufgerufen, Z. 479) -- kollisionsfrei, da nur ein einzelner Poke.
void TestCombatGenericTerrainPatterns::test_swamp_has_exactly_one_tree_decoration_tile() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter(WorldTileTypes::Id::TERRAIN_SWAMP, "Moorleichen"_s);
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = _rng(7);
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_true(map_data != nullptr);
    Int tree_count = 0;
    for (Int y = 0, y_end = map_data->height; y < y_end; ++y) {
        for (Int x = 0, x_end = map_data->width; x < x_end; ++x) {
            if (map_data->tiles[y][x] == 70) {
                tree_count += 1;
            }
        }
    }
    assert_eq(tree_count, 1);
}

// --- Spawnpositionen (Z. 64 "X=5:Y=9" gilt fuer alle fuenf L-Zweige) ---

void TestCombatGenericTerrainPatterns::test_all_five_generic_terrains_use_standard_player_spawn() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    for (Int terrain_id : array_of<Int>(
             {WorldTileTypes::Id::TERRAIN_BUSHLAND, WorldTileTypes::Id::TERRAIN_FOREST, WorldTileTypes::Id::TERRAIN_SWAMP,
              WorldTileTypes::Id::TERRAIN_DESERT, WorldTileTypes::Id::TERRAIN_HILLS})) {
        Ref<CombatMapData> map_data = [&] {
            const Ref<WorldEncounterData> part1 = _encounter(terrain_id, "Waldschrate"_s);
            const Int part2 = WorldTileTypes::TravelMode::FOOT;
            const Ref<RandomNumberGenerator> part3 = _rng(3);
            return loader->build_for_encounter(part1, part2, part3);
        }();
        assert_true(map_data != nullptr, "Terrain-ID %d"_s % terrain_id);
        assert_eq(map_data->get_player_spawn_candidates(), array({Vector2i(5, 9)}), "Terrain-ID %d"_s % terrain_id);
    }
}

// --- Determinismus (gleicher Seed -> identisches Kampffeld) ---

void TestCombatGenericTerrainPatterns::test_swamp_template_is_deterministic_for_same_seed() {
    Ref<CombatMapLoader> loader_a = make<CombatMapLoader>();
    Ref<CombatMapLoader> loader_b = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter = _encounter(WorldTileTypes::Id::TERRAIN_SWAMP, "Moorleichen"_s);
    Ref<CombatMapData> map_a = loader_a->build_for_encounter(encounter, WorldTileTypes::TravelMode::FOOT, _rng(42));
    Ref<CombatMapData> map_b = loader_b->build_for_encounter(encounter, WorldTileTypes::TravelMode::FOOT, _rng(42));
    for (Int y = 0, y_end = map_a->height; y < y_end; ++y) {
        assert_eq(map_a->tiles[y], map_b->tiles[y], "gleicher Seed muss dieselbe Kartenzeile %d liefern"_s % y);
    }
}

// --- Dekor-Kacheln sind im Kampf-Tileset auflösbar (kein Missing-Texture) ---

void TestCombatGenericTerrainPatterns::test_decoration_tiles_are_resolvable_in_combat_tileset() {
    for (Int decoration_tile_id : array_of<Int>({24, 25, 70})) {
        Int atlas_x = CombatTilesetBuilder::get_atlas_x_for_original_tile_id(decoration_tile_id);
        assert_true(atlas_x >= 0, "Dekor-Kachel-ID %d muss im Kampf-Tileset aufloesbar sein"_s % decoration_tile_id);
    }
}

// --- Die Adressberechnung von SYS5856 (disassembliert 2026-08-20) ---
//
// `$16E0: LDA $D012 : AND #$7F : TAX : LDA $02 : STA $0340,X` -- der Index
// ist die Rasterzeile, kein RND. Die drei Tests unten pruefen die drei
// Folgen davon, jeweils als Regel und nicht an einem eingefrorenen Wurf.

Ref<CombatMapData> TestCombatGenericTerrainPatterns::_fresh_map(Int fill_value) {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = make<CombatMapData>();
    map_data->tiles = loader->_filled_grid(fill_value);
    return map_data;
}

// PAL zaehlt 312 Rasterzeilen, `AND #$7F` faltet sie auf 128 Werte: die
// Indizes 0-55 werden dreifach getroffen, 56-127 doppelt. Auf dem Feld
// heisst das: die ersten fuenf Zeilen bekommen 1,5x so viele Hindernisse.
void TestCombatGenericTerrainPatterns::test_raster_index_weights_the_front_of_the_field_one_and_a_half_times() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(4711);
    PackedInt32Array counts;
    counts.resize(CombatMapData::WIDTH * CombatMapData::HEIGHT);
    Int rounds = 4000;
    for (Int _round = 0, round_end = rounds; _round < round_end; ++_round) {
        Ref<CombatMapData> map_data = _fresh_map(0);
        loader->_apply_random_obstacles(map_data, rng, 1, 1);
        for (Int index = 0, index_end = counts.size(); index < index_end; ++index) {
            if (map_data->tiles[idiv(index, CombatMapData::WIDTH)][imod(index, CombatMapData::WIDTH)] == 1) {
                counts.set(index, counts[index] + 1);
            }
        }
    }
    Int front = 0;
    for (Int index = 0; index < 56; ++index) {
        front += counts[index];
    }
    Int back = 0;
    for (Int index = 56, index_end = counts.size(); index < index_end; ++index) {
        back += counts[index];
    }
    double front_per_cell = double(front) / 56.0;
    double back_per_cell = double(back) / double(counts.size() - 56);
    double ratio = front_per_cell / back_per_cell;
    assert_true(absf(ratio - 1.5) < 0.15, "Indizes 0-55 muessen 1,5x so haeufig getroffen werden wie 56-120, waren %.3f"_s % ratio);
}

// `SYS5782` fuellt nur 121 Zellen (`LDX #$79`, `$0340`-`$03B8`), `SYS5856`
// schreibt aber bis Index 127. Die Pokes auf 121-127 landen in
// `$03B9`-`$03BF` -- Bytes, die weder Maschinencode noch BASIC je lesen.
// Erwartet sind 14 von 312 Rasterzeilen, also 4,5 % wirkungslose Pokes.
void TestCombatGenericTerrainPatterns::test_seven_of_the_hundred_twentyeight_indices_miss_the_field() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(99);
    Int rounds = 4000;
    Int without_effect = 0;
    for (Int _round = 0, round_end = rounds; _round < round_end; ++_round) {
        Ref<CombatMapData> map_data = _fresh_map(0);
        loader->_apply_random_obstacles(map_data, rng, 1, 1);
        bool touched = false;
        for (PackedInt32Array row : map_data->tiles) {
            for (Int value : row) {
                if (value == 1) {
                    touched = true;
                    break;
                }
            }
            if (touched) {
                break;
            }
        }
        if (!touched) {
            without_effect += 1;
        }
    }
    double share = double(without_effect) / double(rounds);
    assert_true(
        absf(share - 14.0 / 312.0) < 0.015,
        "14 von 312 Rasterzeilen (4,5 %%) muessen folgenlos verpuffen, waren %.2f %%"_s % (share * 100.0));
}

// Und das Gegenstueck dazu: kein Poke darf je ausserhalb des 11x11-Feldes
// landen -- im Port gibt es die sieben Bytes hinter dem Puffer nicht, ein
// Indexfehler wuerde hier als Absturz oder als Kachel an falscher Stelle
// auftauchen.
void TestCombatGenericTerrainPatterns::test_no_obstacle_ever_lands_outside_the_field() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(12345);
    for (Int _round = 0; _round < 200; ++_round) {
        Ref<CombatMapData> map_data = _fresh_map(0);
        loader->_apply_random_obstacles(map_data, rng, 1, 90);
        assert_eq(map_data->tiles.size(), CombatMapData::HEIGHT);
        for (PackedInt32Array row : map_data->tiles) {
            assert_eq(row.size(), CombatMapData::WIDTH);
        }
    }
}

// --- Z. 64 `POKE936,3`: die Spielerzelle wird freigeraeumt ---

// `936` ist $0340+104, also die Zelle (5,9). Das Original setzt sie nach der
// Hindernissequenz unbedingt auf Grasland -- in JEDEM Terrain, auch dort,
// wo die Grundflaeche eine andere ist. Ohne diesen Schritt kann der Spieler
// auf einem Baum stehen; im Port war das bis 2026-08-20 moeglich.
void TestCombatGenericTerrainPatterns::test_player_cell_is_always_grassland_whatever_the_terrain() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Dictionary cases = dict(
        {{WorldTileTypes::Id::TERRAIN_BUSHLAND, "Raeuber"_s},
         {WorldTileTypes::Id::TERRAIN_FOREST, "Waldschrate"_s},
         {WorldTileTypes::Id::TERRAIN_SWAMP, "Moorleichen"_s},
         {WorldTileTypes::Id::TERRAIN_DESERT, "Raeuber"_s},
         {WorldTileTypes::Id::TERRAIN_HILLS, "Raeuber"_s},
         {WorldTileTypes::Id::TERRAIN_GRASSLAND, "Raeuber"_s}});
    for (Variant terrain_id : cases.keys()) {
        for (Int seed_value = 0; seed_value < 12; ++seed_value) {
            Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
            rng->set_seed(seed_value);
            Ref<CombatMapData> map_data = loader->build_for_encounter(
                _encounter(terrain_id.to<Int>(), cases[terrain_id].to<String>()), WorldTileTypes::TravelMode::FOOT, rng);
            Vector2i spawn = CombatMapLoader::STANDARD_PLAYER_SPAWN;
            assert_eq(
                map_data->tiles[spawn.y][spawn.x], WorldTileTypes::Id::TERRAIN_GRASSLAND,
                "Terrain %d, Wurf %d: die Spielerzelle muss Grasland sein"_s % array({terrain_id, seed_value}));
        }
    }
}

// Und die Zelle muss begehbar sein -- das ist der eigentliche Grund fuer
// den POKE. Grasland (3) liegt im Fenster 3..11 der Original-Bewegungsregel
// (Z. 88/93/96/99: `IFJ<3ORJ>11` blockiert).
void TestCombatGenericTerrainPatterns::test_the_freed_player_cell_satisfies_the_original_movement_rule() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    for (Int seed_value = 0; seed_value < 8; ++seed_value) {
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(seed_value);
        Ref<CombatMapData> map_data = loader->build_for_encounter(
            _encounter(WorldTileTypes::Id::TERRAIN_FOREST, "Waldschrate"_s), WorldTileTypes::TravelMode::FOOT, rng);
        Int tile = map_data->tiles[CombatMapLoader::STANDARD_PLAYER_SPAWN.y][CombatMapLoader::STANDARD_PLAYER_SPAWN.x];
        assert_true(
            tile >= CombatMovementRules::WALK_TERRAIN_MIN && tile <= CombatMovementRules::WALK_TERRAIN_MAX,
            "Wurf %d: Kachel %d liegt ausserhalb des begehbaren Fensters"_s % array({seed_value, tile}));
    }
}

void TestCombatGenericTerrainPatterns::test_ninety_pokes_scatter_as_widely_as_the_original() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260914);
    Int rounds = 200;
    Int total = 0;
    for (Int _round = 0, round_end = rounds; _round < round_end; ++_round) {
        Ref<CombatMapData> map_data = _fresh_map(0);
        loader->_apply_random_obstacles(map_data, rng, 1, MEASURED_ORIGINAL_CALLS);
        Int distinct = 0;
        for (PackedInt32Array row : map_data->tiles) {
            for (Int value : row) {
                if (value == 1) {
                    distinct += 1;
                }
            }
        }
        total += distinct;
    }
    double average = double(total) / double(rounds);
    assert_true(
        average >= double(MEASURED_ORIGINAL_DISTINCT_MIN) && average <= double(MEASURED_ORIGINAL_DISTINCT_MAX),
        "%d Aufrufe muessen wie im Original %d-%d verschiedene Zellen treffen, waren %.1f"_s
            % array({MEASURED_ORIGINAL_CALLS, MEASURED_ORIGINAL_DISTINCT_MIN, MEASURED_ORIGINAL_DISTINCT_MAX, average}));
}

// Und die Gegenprobe zur widerlegten Clusterthese: es darf KEINE
// Blockstruktur geben. Im Original war die groesste Luecke zwischen zwei
// benachbarten getroffenen Indizes 5 bis 6 -- die Clustermessung hatte
// Luecken von 13 bis 17.
void TestCombatGenericTerrainPatterns::test_the_hits_leave_no_block_gaps() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(4712);
    Ref<CombatMapData> map_data = _fresh_map(0);
    loader->_apply_random_obstacles(map_data, rng, 1, MEASURED_ORIGINAL_CALLS);
    Int last_hit = -1;
    Int largest_gap = 0;
    for (Int index = 0, index_end = CombatMapData::WIDTH * CombatMapData::HEIGHT; index < index_end; ++index) {
        if (map_data->tiles[idiv(index, CombatMapData::WIDTH)][imod(index, CombatMapData::WIDTH)] != 1) {
            continue;
        }
        if (last_hit >= 0) {
            largest_gap = maxi(largest_gap, index - last_hit);
        }
        last_hit = index;
    }
    assert_true(
        largest_gap > 0 && largest_gap <= 12,
        "keine Blockstruktur: die groesste Luecke war %d (Original 5-6, Clusterartefakt 13-17)"_s % largest_gap);
}

static const ClassBinder<TestCombatGenericTerrainPatterns> binder_TestCombatGenericTerrainPatterns(
    "TestCombatGenericTerrainPatterns", "res://tests/test_combat_generic_terrain_patterns.gd", [](ClassInfo& c) {
        c.test("test_bushland_resolves_to_bush_variant", &TestCombatGenericTerrainPatterns::test_bushland_resolves_to_bush_variant);
        c.test("test_forest_resolves_to_forest_variant", &TestCombatGenericTerrainPatterns::test_forest_resolves_to_forest_variant);
        c.test("test_swamp_resolves_to_swamp_variant", &TestCombatGenericTerrainPatterns::test_swamp_resolves_to_swamp_variant);
        c.test("test_desert_resolves_to_desert_variant", &TestCombatGenericTerrainPatterns::test_desert_resolves_to_desert_variant);
        c.test("test_hills_resolves_to_hills_variant", &TestCombatGenericTerrainPatterns::test_hills_resolves_to_hills_variant);
        c.test(
            "test_swamp_source_type_is_procedural_not_world_viewport_reuse",
            &TestCombatGenericTerrainPatterns::test_swamp_source_type_is_procedural_not_world_viewport_reuse);
        c.test(
            "test_bushland_tiles_stay_within_expected_value_set",
            &TestCombatGenericTerrainPatterns::test_bushland_tiles_stay_within_expected_value_set);
        c.test(
            "test_forest_tiles_stay_within_expected_value_set",
            &TestCombatGenericTerrainPatterns::test_forest_tiles_stay_within_expected_value_set);
        c.test(
            "test_swamp_tiles_stay_within_expected_value_set",
            &TestCombatGenericTerrainPatterns::test_swamp_tiles_stay_within_expected_value_set);
        c.test(
            "test_desert_tiles_stay_within_expected_value_set",
            &TestCombatGenericTerrainPatterns::test_desert_tiles_stay_within_expected_value_set);
        c.test(
            "test_hills_tiles_stay_within_expected_value_set",
            &TestCombatGenericTerrainPatterns::test_hills_tiles_stay_within_expected_value_set);
        c.test(
            "test_swamp_base_fill_survives_in_some_cells", &TestCombatGenericTerrainPatterns::test_swamp_base_fill_survives_in_some_cells);
        c.test(
            "test_swamp_has_exactly_one_tree_decoration_tile",
            &TestCombatGenericTerrainPatterns::test_swamp_has_exactly_one_tree_decoration_tile);
        c.test(
            "test_all_five_generic_terrains_use_standard_player_spawn",
            &TestCombatGenericTerrainPatterns::test_all_five_generic_terrains_use_standard_player_spawn);
        c.test(
            "test_swamp_template_is_deterministic_for_same_seed",
            &TestCombatGenericTerrainPatterns::test_swamp_template_is_deterministic_for_same_seed);
        c.test(
            "test_decoration_tiles_are_resolvable_in_combat_tileset",
            &TestCombatGenericTerrainPatterns::test_decoration_tiles_are_resolvable_in_combat_tileset);
        c.test(
            "test_raster_index_weights_the_front_of_the_field_one_and_a_half_times",
            &TestCombatGenericTerrainPatterns::test_raster_index_weights_the_front_of_the_field_one_and_a_half_times);
        c.test(
            "test_seven_of_the_hundred_twentyeight_indices_miss_the_field",
            &TestCombatGenericTerrainPatterns::test_seven_of_the_hundred_twentyeight_indices_miss_the_field);
        c.test(
            "test_no_obstacle_ever_lands_outside_the_field",
            &TestCombatGenericTerrainPatterns::test_no_obstacle_ever_lands_outside_the_field);
        c.test(
            "test_player_cell_is_always_grassland_whatever_the_terrain",
            &TestCombatGenericTerrainPatterns::test_player_cell_is_always_grassland_whatever_the_terrain);
        c.test(
            "test_the_freed_player_cell_satisfies_the_original_movement_rule",
            &TestCombatGenericTerrainPatterns::test_the_freed_player_cell_satisfies_the_original_movement_rule);
        c.test(
            "test_ninety_pokes_scatter_as_widely_as_the_original",
            &TestCombatGenericTerrainPatterns::test_ninety_pokes_scatter_as_widely_as_the_original);
        c.test("test_the_hits_leave_no_block_gaps", &TestCombatGenericTerrainPatterns::test_the_hits_leave_no_block_gaps);
    });

}  // namespace ddd
