// Uebersetzt aus tests/test_water_creature_shore_field.gd
#include "tests/suite.h"

#include "game/combat/combat_enemy_stats.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_map_loader.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_enemy_data.h"

namespace ddd {

// Abweichung Nr. 287 — greift ein Wasserwesen an Land an, muss das Kampffeld
// vom Wasser ausgehen.
//
// `twna` Z. 66 prüft dafür **den Gegnertabellenindex**, nichts sonst:
//
//   58 …:SYS4229:L=PEEK(892):…:IFL=4GOTO476     Spielerterrain zuerst
//   63 POKE2,3:…                                Standardfeld
//   64 X=5:Y=9:POKE936,3:IFL=11GOTO483          Brücke
//   65 IFPEEK(49157)=4GOTO494                   zu Schiff: Seekampf
//   66 IFK<5GOTO482                             Wassergegner: UFERFELD
//  482 FORI=0TO54:POKE832+I,1:NEXT
//      FORI=1TO6:POKE887+11*RND(TI),2:NEXT      6 Untiefen in Zeile 5
//      FORI=1TO8:POKE876+11*RND(1),2:NEXT       8 Untiefen in Zeile 4
//      POKE887+11*RND(TI),24
//
// **`K<5` und `movement_type == SWIM` sind deckungsgleich**: die Indizes 0-4
// von `combat_enemy_stats.json` sind genau SEEPFERDCHEN, WASSERMANN,
// PIRATENSCHIFF, SEESCHLANGE und RIESENKRAKE, und kein weiterer Eintrag der
// Tabelle trägt `movement_type = 1`.
//
// **Der Port erkannte bis zum 2026-09-08 nur zwei von fünf.**
// `_is_water_creature()` fragte `world_enemies.json` (dort stehen nur sechs
// Sonderbegegnungen) und `project_encounter_mapping.monster_index` (dort
// steht die Seeschlange bewusst mit `null` als Testfixture). Ein erwanderter
// Weltkartengegner steht in keiner der beiden — er trägt seinen
// Tabellenindex direkt in `world_monster_index`/`enemy_original_id`.
//
// Am Gerät gemeldet und am laufenden ORIGINAL gegengelesen (VICE,
// Kampffeld ab `$0340`, Beleg in
// `docs/assets/combat/seeschlange_ufer_kampffeld_2026-09-08.png`).
class TestWaterCreatureShoreField : public McpTestSuite {
    DDD_CLASS(TestWaterCreatureShoreField, McpTestSuite)
public:
    static const TypedArray<Int>& WATER_ENEMY_INDICES();
    static constexpr Int SHALLOW = WorldTileTypes::Id::TERRAIN_WATER_SHALLOW;
    static constexpr Int SHOAL = WorldTileTypes::Id::TERRAIN_WATER_SHOAL;

    String suite_name() override;
    Ref<WorldEncounterData> _encounter(Int index);
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    void test_the_first_five_table_rows_are_exactly_the_swimmers();
    void test_every_water_enemy_gets_the_shore_field_on_land();
    void test_the_shore_field_matches_the_original_layout();
    void test_the_water_also_covers_terrain_with_its_own_branch();
};

const TypedArray<Int>& TestWaterCreatureShoreField::WATER_ENEMY_INDICES() {
    static const TypedArray<Int> value = array_of<Int>({0, 1, 2, 3, 4});
    return value;
}

String TestWaterCreatureShoreField::suite_name() {
    return "water_creature_shore_field"_s;
}

Ref<WorldEncounterData> TestWaterCreatureShoreField::_encounter(Int index) {
    // Genau die Felder, die `WorldMapView._build_monster_encounter()` setzt.
    Dictionary stats = CombatEnemyStats::get_stats_by_index(index);
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("shore_%d"_s % index);
    encounter->world_monster_index = index;
    encounter->enemy_original_id = index;
    encounter->enemy_name = to_string(stats.get("name"_s, ""_s));
    encounter->enemy_count = 1;
    // Grasland: ein Terrain OHNE eigenen `L`-Zweig, sonst käme Z. 58-64
    // zuerst zum Zug (siehe Nr. 276).
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_GRASSLAND;
    encounter->world_position = Vector2i(47, 32);
    encounter->player_level = 5;
    return encounter;
}

Ref<RandomNumberGenerator> TestWaterCreatureShoreField::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

// Die Tabellenaussage, auf der Z. 66 beruht. Bricht sie, ist `K<5` nicht mehr
// dasselbe wie `movement_type == SWIM`, und der ganze Zweig ist neu zu prüfen.
void TestWaterCreatureShoreField::test_the_first_five_table_rows_are_exactly_the_swimmers() {
    for (Int index : WATER_ENEMY_INDICES()) {
        Dictionary stats = CombatEnemyStats::get_stats_by_index(index);
        assert_false(stats.is_empty(), "Index %d fehlt in der Gegnertabelle"_s % index);
        assert_eq(
            to_int(stats.get("movement_type"_s, -1)), WorldEnemyData::MovementType::SWIM,
            "Z. 66 `IFK<5`: Index %d (%s) muss ein Schwimmer sein"_s % array({index, stats.get("name"_s, "?"_s)}));
    }
    for (Int index = 5; index < 38; ++index) {
        Dictionary stats = CombatEnemyStats::get_stats_by_index(index);
        if (stats.is_empty()) {
            continue;
        }
        assert_true(
            to_int(stats.get("movement_type"_s, -1)) != WorldEnemyData::MovementType::SWIM,
            "Z. 66 `IFK<5`: Index %d (%s) darf KEIN Schwimmer sein"_s % array({index, stats.get("name"_s, "?"_s)}));
    }
}

// **Alle fünf**, nicht nur die zwei, die zufällig in einem der beiden
// Sonderkataloge stehen.
void TestWaterCreatureShoreField::test_every_water_enemy_gets_the_shore_field_on_land() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    for (Int index : WATER_ENEMY_INDICES()) {
        Ref<WorldEncounterData> encounter = _encounter(index);
        assert_eq(
            loader->resolve_template_variant(encounter), "water"_s,
            "Z. 66: %s (Index %d) muss das Uferfeld ausloesen"_s % array({encounter->enemy_name, index}));
    }
}

// Der Feldaufbau aus Z. 482, gegen den am 2026-09-08 live gemessenen
// Originalzustand: obere fünf Zeilen Wasser, Untiefen in Zeile 4 und 5,
// Zeilen 6-10 Land.
void TestWaterCreatureShoreField::test_the_shore_field_matches_the_original_layout() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    for (Int seed_value : array_of<Int>({1, 7, 42})) {
        Ref<CombatMapData> map_data = [&] {
            const Ref<WorldEncounterData> part1 = _encounter(3);
            const Int part2 = WorldTileTypes::TravelMode::FOOT;
            const Ref<RandomNumberGenerator> part3 = _rng(seed_value);
            return loader->build_for_encounter(part1, part2, part3);
        }();
        assert_true(map_data != nullptr, loader->last_error);
        if (map_data == nullptr) {
            continue;
        }
        assert_eq(map_data->map_variant_id, "water"_s, "Seed %d"_s % seed_value);
        // Z. 482 `FORI=0TO54`: die Zellen 0-43 (Zeilen 0-3) bleiben reines
        // Wasser -- die Untiefen werden erst ab Zelle 44 gestreut.
        for (Int y = 0; y < 4; ++y) {
            for (Int x = 0; x < CombatMapData::WIDTH; ++x) {
                assert_eq(map_data->tiles[y][x], SHALLOW, "Seed %d: (%d|%d) muss flaches Wasser sein"_s % array({seed_value, x, y}));
            }
        }
        // Zeile 4 gehört noch zur Wasserfläche, trägt aber die acht
        // gestreuten Untiefen (`876+11*RND`).
        Int row4_water = 0;
        Int row4_shoal = 0;
        for (Int x = 0; x < CombatMapData::WIDTH; ++x) {
            Int tile = map_data->tiles[4][x];
            if (tile == SHALLOW) {
                row4_water += 1;
            } else if (tile == SHOAL) {
                row4_shoal += 1;
            }
        }
        assert_eq(row4_water + row4_shoal, CombatMapData::WIDTH, "Seed %d: Zeile 4 darf nur Wasser und Untiefen tragen"_s % seed_value);
        assert_true(
            row4_shoal > 0 && row4_shoal <= 8,
            "Seed %d: acht Wuerfe mit Wiederholung -> 1..8 Untiefen, gemessen %d"_s % array({seed_value, row4_shoal}));
        // Zeile 5 bleibt LAND mit gestreuten Untiefen (`887+11*RND`) -- sie
        // liegt ausserhalb der 0-54 und wird nicht geflutet.
        Int row5_shoal = 0;
        for (Int x = 0; x < CombatMapData::WIDTH; ++x) {
            if (map_data->tiles[5][x] == SHOAL) {
                row5_shoal += 1;
            }
        }
        assert_true(
            row5_shoal > 0 && row5_shoal <= 6,
            "Seed %d: sechs Wuerfe mit Wiederholung -> 1..6 Untiefen, gemessen %d"_s % array({seed_value, row5_shoal}));
        // Zeilen 6-10 sind Land: kein einziges Wasserfeld.
        for (Int y = 6; y < CombatMapData::HEIGHT; ++y) {
            for (Int x = 0; x < CombatMapData::WIDTH; ++x) {
                Int tile = map_data->tiles[y][x];
                assert_true(
                    tile != SHALLOW && tile != SHOAL,
                    "Seed %d: (%d|%d) liegt unter der Uferlinie und darf kein Wasser sein"_s % array({seed_value, x, y}));
            }
        }
    }
}

// Nr. 398 hebt die Vorrangregel aus Nr. 276 auf: die Gelaendezweige springen
// mit `GOTO64` zurueck, Z. 66 zeichnet das Wasser darueber.
void TestWaterCreatureShoreField::test_the_water_also_covers_terrain_with_its_own_branch() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter = _encounter(3);
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_FOREST;
    assert_eq(loader->resolve_template_variant(encounter), "water"_s, "Z. 66 laeuft NACH dem Waldzweig Z. 478"_s);
}

static const ClassBinder<TestWaterCreatureShoreField> binder_TestWaterCreatureShoreField(
    "TestWaterCreatureShoreField", "res://tests/test_water_creature_shore_field.gd", [](ClassInfo& c) {
        c.test(
            "test_the_first_five_table_rows_are_exactly_the_swimmers",
            &TestWaterCreatureShoreField::test_the_first_five_table_rows_are_exactly_the_swimmers);
        c.test(
            "test_every_water_enemy_gets_the_shore_field_on_land",
            &TestWaterCreatureShoreField::test_every_water_enemy_gets_the_shore_field_on_land);
        c.test(
            "test_the_shore_field_matches_the_original_layout",
            &TestWaterCreatureShoreField::test_the_shore_field_matches_the_original_layout);
        c.test(
            "test_the_water_also_covers_terrain_with_its_own_branch",
            &TestWaterCreatureShoreField::test_the_water_also_covers_terrain_with_its_own_branch);
    });

}  // namespace ddd
