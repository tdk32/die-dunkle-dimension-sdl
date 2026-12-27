#include "game/combat/combat_map_loader.h"

#include "game/combat/combat_actor_catalog.h"
#include "game/combat/combat_enemy_stats.h"
#include "game/combat/combat_map_data.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_enemy_catalog.h"
#include "game/world/world_enemy_data.h"

namespace ddd {

const TypedArray<Int>& CombatMapLoader::BRIDGE_ENEMY_ZONE_X() {
    static const TypedArray<Int> value = array_of<Int>({8, 9, 10});
    return value;
}

const TypedArray<Int>& CombatMapLoader::WATER_PIRATE_MAST_ROWS() {
    static const TypedArray<Int> value = array_of<Int>({4, 5});
    return value;
}

const TypedArray<Int>& CombatMapLoader::WATER_PIRATE_MAST_COLS() {
    static const TypedArray<Int> value = array_of<Int>({4, 8});
    return value;
}

const TypedArray<Int>& CombatMapLoader::BRIDGE_WATER_ROWS() {
    static const TypedArray<Int> value = array_of<Int>({0, 1, 2, 8, 9, 10});
    return value;
}

const TypedArray<Int>& CombatMapLoader::SHIP_SUPERSTRUCTURE_COLS() {
    static const TypedArray<Int> value = array_of<Int>({4, 8});
    return value;
}

const TypedArray<Int>& CombatMapLoader::SEA_COAST_SAND_ROWS() {
    static const TypedArray<Int> value = array_of<Int>({4, 5});
    return value;
}

const TypedArray<Int>& CombatMapLoader::SEA_OPEN_ENEMY_ROWS_TOP() {
    static const TypedArray<Int> value = array_of<Int>({0, 1, 2});
    return value;
}

const TypedArray<Int>& CombatMapLoader::SEA_OPEN_ENEMY_ROWS_BOTTOM() {
    static const TypedArray<Int> value = array_of<Int>({8, 9, 10});
    return value;
}

const TypedArray<Int>& CombatMapLoader::SEA_PIRATE_ENEMY_ROWS() {
    static const TypedArray<Int> value = array_of<Int>({2, 3});
    return value;
}

const TypedArray<TypedArray<Int>>& CombatMapLoader::_DEFAULT_STEPS() {
    static const TypedArray<TypedArray<Int>> value =
        array_of<TypedArray<Int>>({array_of<Int>({WorldTileTypes::Id::TERRAIN_BUSHLAND, 2}), array_of<Int>({TILE_DECOR_A, 3})});
    return value;
}

const TypedArray<TypedArray<Int>>& CombatMapLoader::_BUSH_STEPS() {
    static const TypedArray<TypedArray<Int>> value = array_of<TypedArray<Int>>(
        {array_of<Int>({WorldTileTypes::Id::TERRAIN_BUSHLAND, 90}), array_of<Int>({TILE_DECOR_TREE, 1}), array_of<Int>({TILE_DECOR_A, 3}),
         array_of<Int>({TILE_DECOR_B, 2})});
    return value;
}

const TypedArray<TypedArray<Int>>& CombatMapLoader::_FOREST_STEPS() {
    static const TypedArray<TypedArray<Int>> value = array_of<TypedArray<Int>>(
        {array_of<Int>({TILE_DECOR_TREE, 20}), array_of<Int>({WorldTileTypes::Id::TERRAIN_GRASSLAND, 8}), array_of<Int>({TILE_DECOR_A, 3}),
         array_of<Int>({TILE_DECOR_B, 2})});
    return value;
}

const TypedArray<TypedArray<Int>>& CombatMapLoader::_SWAMP_STEPS() {
    static const TypedArray<TypedArray<Int>> value = array_of<TypedArray<Int>>(
        {array_of<Int>({WorldTileTypes::Id::TERRAIN_SWAMP, 88}), array_of<Int>({TILE_DECOR_TREE, 1}),
         array_of<Int>({WorldTileTypes::Id::TERRAIN_WATER_SHOAL, 20}), array_of<Int>({WorldTileTypes::Id::TERRAIN_BUSHLAND, 4}),
         array_of<Int>({TILE_DECOR_A, 2})});
    return value;
}

const TypedArray<TypedArray<Int>>& CombatMapLoader::_DESERT_STEPS() {
    static const TypedArray<TypedArray<Int>> value = array_of<TypedArray<Int>>(
        {array_of<Int>({WorldTileTypes::Id::TERRAIN_GRASSLAND, 3}), array_of<Int>({TILE_DECOR_A, 3}), array_of<Int>({TILE_DECOR_B, 2})});
    return value;
}

const TypedArray<TypedArray<Int>>& CombatMapLoader::_HILLS_STEPS() {
    static const TypedArray<TypedArray<Int>> value = array_of<TypedArray<Int>>(
        {array_of<Int>({WorldTileTypes::Id::TERRAIN_BUSHLAND, 6}), array_of<Int>({TILE_DECOR_TREE, 2}), array_of<Int>({TILE_DECOR_A, 12}),
         array_of<Int>({TILE_DECOR_B, 6}), array_of<Int>({WorldTileTypes::Id::TERRAIN_DESERT, 4})});
    return value;
}

Ref<CombatMapData> CombatMapLoader::build_for_encounter(
    Ref<WorldEncounterData> encounter, Int travel_mode, Ref<RandomNumberGenerator> rng) {
    last_error = ""_s;
    if (encounter == nullptr) {
        last_error = "WorldEncounterData fehlt -- kein Kampffeld erzeugbar."_s;
        return nullptr;
    }
    // Z. 65 `IFPEEK(49157)=4GOTO494`: wer auf dem Schiff sitzt, kaempft auf
    // einem eigenen Feld -- unabhaengig vom Terrain unter ihm.
    if (travel_mode == WorldTileTypes::TravelMode::SHIP) {
        return _build_sea_template(encounter, rng);
    }
    String variant = resolve_template_variant(encounter);
    if (variant == "bridge"_s) {
        return _build_bridge_template(encounter, rng);
    } else if (variant == "water"_s) {
        return _build_water_template(encounter, rng);
    }
    Array recipe = _ground_recipe(encounter->terrain_id);
    return _build_procedural_template(encounter, rng, variant, to_int(recipe[0]), recipe[1].to<Array>());
}

const Dictionary& CombatMapLoader::_PROCEDURAL_TERRAIN_VARIANTS() {
    static const Dictionary value = dict(
        {{WorldTileTypes::Id::TERRAIN_BUSHLAND, "bush"_s},
         {WorldTileTypes::Id::TERRAIN_FOREST, "forest"_s},
         {WorldTileTypes::Id::TERRAIN_SWAMP, "swamp"_s},
         {WorldTileTypes::Id::TERRAIN_DESERT, "desert"_s},
         {WorldTileTypes::Id::TERRAIN_HILLS, "hills"_s}});
    return value;
}

// Zentrale, testbare Kampfkartenvorlagen-Auswahl (siehe
// docs/original_combat_terrain_selection_analysis.md Abschnitt 2/4).
// Nur die Bruecke (Z. 64 `IFL=11GOTO483`) steht vor dem Wasserzweig. Die
// uebrigen Gelaendezweige (Z. 476-481) fuellen das Feld und springen mit
// `GOTO64` zurueck; Z. 66 `IFK<5GOTO482` zeichnet das Wasser DARUEBER
// (Nr. 398). Bis dahin verdraengte das Gelaende hier das Wasser: ein
// Wassermann stand auf Buschland im Trockenen. Terrains OHNE eigenen
// L-Zweig (z.B. Grasland, Gebirge, Lava) fallen auf "default" zurueck.
String CombatMapLoader::resolve_template_variant(Ref<WorldEncounterData> encounter) {
    // Z. 605 `IFK=2THENL=3:GOTO63`: das Piratenschiff verlaesst den
    // Brueckenzweig wieder und kaempft auf der Wasservorlage (Nr. 405).
    bool is_pirate = _sea_enemy_index(encounter) == SEA_PIRATE_ENEMY_INDEX;
    if (encounter->terrain_id == WorldTileTypes::Id::TERRAIN_BRIDGE && !is_pirate) {
        return "bridge"_s;
    }
    if (_is_water_creature(encounter)) {
        return "water"_s;
    }
    return _PROCEDURAL_TERRAIN_VARIANTS().get(encounter->terrain_id, "default"_s).to<String>();
}

// Grundflaeche und Streufolge des Gelaendes unter dem Spieler (Z. 63 und
// Z. 476-481) als [Fuellkachel, Schritte].
Array CombatMapLoader::_ground_recipe(Int terrain_id) {
    switch (terrain_id) {
        case WorldTileTypes::Id::TERRAIN_FOREST: {
            return array({_FOREST_FILL, _FOREST_STEPS()});
        }
        case WorldTileTypes::Id::TERRAIN_BUSHLAND: {
            return array({_BUSH_FILL, _BUSH_STEPS()});
        }
        case WorldTileTypes::Id::TERRAIN_SWAMP: {
            return array({_SWAMP_FILL, _SWAMP_STEPS()});
        }
        case WorldTileTypes::Id::TERRAIN_DESERT: {
            return array({_DESERT_FILL, _DESERT_STEPS()});
        }
        case WorldTileTypes::Id::TERRAIN_HILLS: {
            return array({_HILLS_FILL, _HILLS_STEPS()});
        }
    }
    return array({_DEFAULT_FILL, _DEFAULT_STEPS()});
}

// Wasserkreaturen loesen unabhaengig vom Spielerterrain die
// Wasser-Kampfvorlage aus (Analyse Abschnitt 5: "K<5", der Original-
// Monstertabellenindex des ANGREIFENDEN GEGNERS, nicht das Terrain unter
// ihm -- das Original kennt auf Kampfbildschirmebene keine eigene
// "Gegnerterrain"-Variable). Zwei stabile, ID-basierte Quellen (keine
// Namenssuche im Sinne einer String-Heuristik auf enemy_name, nur exakter
// Schluesselvergleich):
// 1. Aussenwelt-Roamer mit eigenem WorldEnemyData-Eintrag (die
//    Wasserbegegnung, Leittyp PIRATENSCHIFF = Index 2): deren
//    movement_type stammt aus world_enemies.json und bleibt korrekt, auch
//    wenn die Kampfgrafik/-werte (project_encounter_mapping) eine andere
//    Monstertabellenzeile "ausleihen" (die Begegnung "Piratenschiff" nutzt
//    RAEUBER-Grafik/Werte, Index 34, movement_type=Land -- Pruefung
//    ausschliesslich ueber Katalog 1 wuerde das faelschlich als Landgegner
//    einstufen).
//    (Etikett korrigiert 2026-08-15: hier stand "Piratenschiff/
//    Seeschlange". Einen Katalogeintrag "Seeschlange" gibt es nicht --
//    Index 36 ist der ZAUBERER, die echte SEESCHLANGE ist Index 3 und
//    kommt in diesem Zweig nicht vor. Siehe Nr. 57/63.)
// 2. Gegner ohne WorldEnemyData-Eintrag (z.B. WASSERMANN), deren
//    project_encounter_mapping.monster_index auf ihre EIGENE (nicht
//    geliehene) combat_enemy_stats.json-Zeile zeigt.
// 3. **Der Gegnertabellenindex der Begegnung selbst** (Abweichung Nr. 287,
//    2026-09-08). Das ist die Quelle, die dem Original am naechsten steht:
//    Z. 66 prueft woertlich den Index.
//
//      66 IFK<5GOTO482
//
//    `K` ist der Monstertabellenindex, und die Indizes 0-4 SIND die fuenf
//    Wassergegner (SEEPFERDCHEN, WASSERMANN, PIRATENSCHIFF, SEESCHLANGE,
//    RIESENKRAKE) -- `K<5` und `movement_type == SWIM` sind in
//    `combat_enemy_stats.json` deckungsgleich, byteweise nachgezaehlt.
//
//    Die beiden Quellen darueber sind Umwege fuer Sonderfaelle und decken
//    den Normalfall NICHT ab: ein erwanderter Weltkartengegner traegt
//    `world_monster_index = enemy_original_id = <Tabellenindex>` (siehe
//    `WorldMapView._build_monster_encounter()`), steht aber weder in
//    `world_enemies.json` (dort nur sechs Sonderbegegnungen) noch mit einem
//    `monster_index` im `project_encounter_mapping`. Am 2026-09-08 gemessen:
//    von den fuenf Wassergegnern kamen nur WASSERMANN und PIRATENSCHIFF
//    durch -- **SEEPFERDCHEN, SEESCHLANGE und RIESENKRAKE fielen durch**,
//    und die Seeschlange ist der vorbelegte Startsee-Gegner.
bool CombatMapLoader::_is_water_creature(Ref<WorldEncounterData> encounter) {
    Ref<WorldEnemyData> world_enemy = WorldEnemyCatalog::find_by_original_id(encounter->enemy_original_id);
    if (world_enemy != nullptr && world_enemy->movement_type == WorldEnemyData::MovementType::SWIM) {
        return true;
    }
    if (_resolved_own_movement_type(encounter) == WorldEnemyData::MovementType::SWIM) {
        return true;
    }
    return _own_table_movement_type(encounter) == WorldEnemyData::MovementType::SWIM;
}

// Bewegungsart ueber den Gegnertabellenindex der Begegnung (Z. 66 `K`).
// `_sea_enemy_index()` liefert `world_monster_index`, sonst
// `enemy_original_id` -- beides ist bei einem erwanderten Gegner derselbe
// Tabellenindex. Liefert WALK, wenn kein Index oder keine Statzeile da ist.
Int CombatMapLoader::_own_table_movement_type(Ref<WorldEncounterData> encounter) {
    Int index = _sea_enemy_index(encounter);
    if (index < 0) {
        return WorldEnemyData::MovementType::WALK;
    }
    Dictionary stats = CombatEnemyStats::get_stats_by_index(index);
    if (stats.is_empty()) {
        return WorldEnemyData::MovementType::WALK;
    }
    return to_int(stats.get("movement_type"_s, WorldEnemyData::MovementType::WALK));
}

// Bewegungsart der Begegnung ueber ihre EIGENE (nicht geliehene)
// Kampfwerttabellenzeile, aufgeloest ueber
// combat_actors.json/project_encounter_mapping.monster_index (siehe
// Klassendoku _is_water_creature()). Liefert WALK, wenn kein Mapping,
// kein monster_index oder keine Statzeile existiert -- konservativer
// Default, kein stiller Wasser-Fallback.
Int CombatMapLoader::_resolved_own_movement_type(Ref<WorldEncounterData> encounter) {
    Dictionary mapping = CombatActorCatalog::get_project_encounter_mapping(encounter->enemy_name);
    Variant monster_index = mapping.get("monster_index"_s);
    if (monster_index == nullptr) {
        return WorldEnemyData::MovementType::WALK;
    }
    Dictionary stats = CombatEnemyStats::get_stats_by_index(to_int(monster_index));
    if (stats.is_empty()) {
        return WorldEnemyData::MovementType::WALK;
    }
    return to_int(stats.get("movement_type"_s, WorldEnemyData::MovementType::WALK));
}

// Wasser-Vorlage (DDD-Quellcode.bas Z. 482): das Gelaende unter dem Spieler
// (Z. 63 bzw. 476-481, Nr. 398) als Basis, danach obere 5 Zeilen Wasser + Zeile 5
// Untiefen-Hindernisse darueber gePOKEt. Randzellen (Zeile 5 Rest, Zeilen
// 6-10) zeigen NICHT mehr den Weltkarten-Ausschnitt (siehe Klassendoku,
// live per VICE-MCP widerlegt), sondern dieselbe Standardgrundflaeche wie
// Bruecke/Terrains ohne L-Zweig.
Ref<CombatMapData> CombatMapLoader::_build_water_template(Ref<WorldEncounterData> encounter, Ref<RandomNumberGenerator> rng) {
    Ref<CombatMapData> map_data = make<CombatMapData>();
    map_data->terrain_id = encounter->terrain_id;
    map_data->map_variant_id = "water"_s;
    map_data->source_type = "procedural_fill"_s;
    Array recipe = _ground_recipe(encounter->terrain_id);
    map_data->tiles = _filled_grid(to_int(recipe[0]));
    for (Variant step : each<Variant>(recipe[1])) {
        _apply_random_obstacles(map_data, rng, to_int(step[0]), to_int(step[1]));
    }
    for (Int y = 0; y < WATER_ROWS_FILLED; ++y) {
        for (Int x = 0; x < CombatMapData::WIDTH; ++x) {
            map_data->tiles[y].set(x, WorldTileTypes::Id::TERRAIN_WATER_SHALLOW);
        }
    }
    // Reihenfolge und Wiederholung wie im Original: drei getrennte
    // POKE-Schleifen, jede mit eigenem Wurf, spaetere duerfen fruehere
    // ueberschreiben. Frueher stand hier _pick_unique_random_ints() -- das
    // garantierte sechs VERSCHIEDENE Untiefen, die das Original nicht
    // zusichert.
    _scatter_in_rows(map_data, rng, array({WATER_OBSTACLE_ROW}), WorldTileTypes::Id::TERRAIN_WATER_SHOAL, WATER_OBSTACLE_COUNT);
    _scatter_in_rows(map_data, rng, array({WATER_UPPER_OBSTACLE_ROW}), WorldTileTypes::Id::TERRAIN_WATER_SHOAL, WATER_UPPER_OBSTACLE_COUNT);
    _scatter_in_rows(map_data, rng, array({WATER_DECOR_ROW}), TILE_DECOR_A, 1);
    // Z. 64 `POKE936,3` -- siehe _clear_standard_player_cell(). Die
    // Wasserflaeche reicht nur bis Zeile 5, die Spielerzelle (5,9) bleibt
    // also Grasland.
    _clear_standard_player_cell(map_data);
    // Z. 67: das Piratenschiff bringt sein eigenes Deck mit.
    bool is_pirate = _sea_enemy_index(encounter) == SEA_PIRATE_ENEMY_INDEX;
    if (is_pirate) {
        _draw_ship(map_data, WATER_PIRATE_SHIP_ROW);
        for (Int row : WATER_PIRATE_MAST_ROWS()) {
            for (Int col : WATER_PIRATE_MAST_COLS()) {
                map_data->tiles[row].set(col, SHIP_TILE_DECK);
            }
        }
        map_data->map_variant_id = "water_pirate"_s;
    }
    map_data->player_spawn_candidates = array_of<Vector2i>({STANDARD_PLAYER_SPAWN});
    map_data->enemy_spawn_candidates = is_pirate ? _sea_pirate_enemy_zone(map_data) : _default_enemy_zone(STANDARD_PLAYER_SPAWN);
    map_data->metadata = dict(
        {{"source_reference"_s, "DDD-Quellcode.bas Z. 63 (Textfile 65) + Z. 482 (Textfile 484)"_s},
         {"confidence"_s, "confirmed_structure_probable_obstacle_distribution"_s},
         {"note"_s, "Grundstruktur (obere 5 Zeilen Wasser, Zeile 5 Untiefen-Hindernisse) direkt aus der "_s
                        + "POKE-Sequenz rekonstruiert. Die exakte Original-RNG-Verteilung innerhalb Zeile 5 ist "_s
                        + "nicht bitgenau nachgebildet -- injizierbarer RNG liefert eine deterministische, aber "_s
                        + "eigene Zufallsverteilung. Randzellen (Zeile 5 Rest, Zeilen 6-10) zeigen die "_s
                        + "Standardgrundflaeche aus Z. 63 (siehe docs/combat_generic_terrain_pattern_analysis.md), "_s
                        + "NICHT den Weltkarten-Ausschnitt (frueherer Stand dieser Klasse, live widerlegt)."_s}});
    return map_data;
}

// Bruecken-Vorlage (Analyse Abschnitt 5, Z. 483): Standardgrundflaeche
// (Z. 63, siehe Klassendoku) als Basis, danach Wasserstreifen Zeilen 0-2/
// 8-10 Spalten 3-7 (Tile 2) und Bruecken-Fahrbahn Zeilen 3-7 Spalten 2-8
// (Tile 11) darueber gePOKEt. Live per VICE-MCP an einem echten Bruecken-
// Zufallskampf exakt bestaetigt (Randzellen: Grasland + genau 2x Buschland(4) +
// genau 3x Dekor-A(24), siehe docs/combat_generic_terrain_pattern_analysis.md
// Abschnitt 3) -- frueherer Stand dieser Klasse nahm faelschlich eine
// Uebernahme des Weltkarten-Ausschnitts an.
Ref<CombatMapData> CombatMapLoader::_build_bridge_template(Ref<WorldEncounterData> encounter, Ref<RandomNumberGenerator> rng) {
    Ref<CombatMapData> map_data = make<CombatMapData>();
    map_data->terrain_id = encounter->terrain_id;
    map_data->map_variant_id = "bridge"_s;
    map_data->source_type = "procedural_fill"_s;
    map_data->tiles = _filled_grid(_DEFAULT_FILL);
    for (TypedArray<Int> step : _DEFAULT_STEPS()) {
        _apply_random_obstacles(map_data, rng, step[0], step[1]);
    }
    // Z. 64 laeuft VOR dem Abzweig nach Z. 483, die Wasserstreifen
    // ueberschreiben (5,9) also gleich wieder -- der Reihenfolge halber
    // trotzdem hier, wie im Original.
    _clear_standard_player_cell(map_data);
    for (Int row : BRIDGE_WATER_ROWS()) {
        for (Int col = BRIDGE_WATER_COL_MIN, col_end = BRIDGE_WATER_COL_MAX + 1; col < col_end; ++col) {
            map_data->tiles[row].set(col, WorldTileTypes::Id::TERRAIN_WATER_SHOAL);
        }
    }
    for (Int row = BRIDGE_DECK_ROW_MIN, row_end = BRIDGE_DECK_ROW_MAX + 1; row < row_end; ++row) {
        for (Int col = BRIDGE_DECK_COL_MIN, col_end = BRIDGE_DECK_COL_MAX + 1; col < col_end; ++col) {
            map_data->tiles[row].set(col, WorldTileTypes::Id::TERRAIN_BRIDGE);
        }
    }
    // Z. 483 `POKE888,3`: dieselbe Freiraeumung fuer den Brueckenspawn
    // (1,5) -- er liegt neben der Fahrbahn, also auf der
    // Standardgrundflaeche, wo ein Hindernis liegen koennte.
    map_data->tiles[BRIDGE_PLAYER_SPAWN.y].set(BRIDGE_PLAYER_SPAWN.x, WorldTileTypes::Id::TERRAIN_GRASSLAND);
    if (_is_water_creature(encounter)) {
        map_data->player_spawn_candidates = array_of<Vector2i>({BRIDGE_WATER_PLAYER_SPAWN});
        map_data->enemy_spawn_candidates = _sea_open_enemy_zone(map_data);
    } else {
        map_data->player_spawn_candidates = array_of<Vector2i>({BRIDGE_PLAYER_SPAWN});
        map_data->enemy_spawn_candidates = _bridge_enemy_zone(BRIDGE_PLAYER_SPAWN);
    }
    map_data->metadata = dict(
        {{"source_reference"_s, "DDD-Quellcode.bas Z. 63 (Textfile 65) + Z. 483-489 (Textfile 485-491)"_s},
         {"confidence"_s, "confirmed"_s},
         {"note"_s, "Randzellen ausserhalb der beiden POKE-Sequenzen (nicht Wasserstreifen, nicht Fahrbahn) "_s
                        + "zeigen die Standardgrundflaeche aus Z. 63 (siehe "_s
                        + "docs/combat_generic_terrain_pattern_analysis.md), NICHT den Weltkarten-Ausschnitt "_s
                        + "(frueherer Stand dieser Klasse, live per VICE-MCP widerlegt). Gegnerzone auf X:8-10/"_s
                        + "Y:1-9 begrenzt (Z. 486-489 GOSUB504-Landkreatur-Platzierung), NICHT mehr die gesamte "_s
                        + "Fahrbahn -- siehe BRIDGE_ENEMY_ZONE_*-Klassendoku (Nutzerfund 2026-08-05: Gegner stand "_s
                        + "direkt vor dem Spieler, da die alte Zone die volle Fahrbahn abzueglich nur des exakten "_s
                        + "Spielerspawns war)."_s}});
    return map_data;
}

// Generische Vorlage: sowohl fuer die fuenf eigenen L-Zweige
// (Buschland/Wald/Sumpf/Sand/Huegel, DDD-Quellcode.bas Z. 476-481, siehe
// docs/combat_generic_terrain_pattern_analysis.md) als auch fuer die
// Standardgrundflaeche (Z. 63, variant_id="default") verwendet. fill_value
// ist die SYS5782-Grundflaeche, steps ist die Sequenz aus (Wert, Anzahl)-
// Paaren der nachfolgenden POKE2,x:SYS5856-Zufallsplatzierungen, in
// Originalreihenfolge angewendet (spaetere Schritte duerfen fruehere
// ueberschreiben).
Ref<CombatMapData> CombatMapLoader::_build_procedural_template(
    Ref<WorldEncounterData> encounter, Ref<RandomNumberGenerator> rng, String variant_id, Int fill_value, Array steps) {
    Ref<CombatMapData> map_data = make<CombatMapData>();
    map_data->terrain_id = encounter->terrain_id;
    map_data->map_variant_id = variant_id;
    map_data->source_type = "procedural_fill"_s;
    map_data->tiles = _filled_grid(fill_value);
    for (Variant step : steps) {
        _apply_random_obstacles(map_data, rng, to_int(step[0]), to_int(step[1]));
    }
    // Z. 64 `POKE936,3`, direkt hinter der Hindernissequenz.
    _clear_standard_player_cell(map_data);
    map_data->player_spawn_candidates = array_of<Vector2i>({STANDARD_PLAYER_SPAWN});
    map_data->enemy_spawn_candidates = _default_enemy_zone(STANDARD_PLAYER_SPAWN);
    map_data->metadata = dict(
        {{"source_reference"_s, variant_id == "default"_s ? "DDD-Quellcode.bas Z. 63 (Standardgrundflaeche)"_s
                                                          : "DDD-Quellcode.bas Z. 476-481 (L-Zweig-Fuellalgorithmus)"_s},
         {"confidence"_s, "confirmed_algorithm_raster_index_confirmed"_s},
         {"note"_s, "Grundflaeche und Hindernis-Wert/Anzahl-Sequenz direkt aus der POKE2,x:SYS5782/"_s
                        + "SYS5856-Folge rekonstruiert und live per VICE-MCP im $0340-Kampfpuffer echter "_s
                        + "Zufallskaempfe (Sumpf, Bruecke) exakt bestaetigt "_s
                        + "(docs/combat_generic_terrain_pattern_analysis.md). SYS5856 ist seit 2026-08-20 "_s
                        + "disassembliert: der Index ist die Rasterzeile ($D012 AND $7F), kein RND -- "_s
                        + "Indexraum 0..127 bei nur 121 Feldzellen (7/128 der Pokes verpuffen in "_s
                        + "$03B9-$03BF) und Indizes 0-55 dreifach statt doppelt gewichtet. Nachgebildet, "_s
                        + "indem die Rasterzeile gewuerfelt wird; die timingbedingte Clusterung der "_s
                        + "Originalfolge ist gemessen, aber nicht nachgebildet (Abschnitt 5 des "_s + "Analysedokuments). Gegnerzone "_s
                        + "X:1-9/Y:0-2 (Z. 515-519 GOSUB515) -- vormals faelschlich die bruecken-spezifische "_s
                        + "Zone X:8-10/Y:1-9 verwendet, siehe DEFAULT_ENEMY_ZONE_*-Klassendoku."_s}});
    return map_data;
}

// Seekampf, Einstiegspunkt (Z. 494): `X=6:IFK<10GOTO496`. Der Gegnerindex
// entscheidet ueber die Variante, nicht das Terrain unter dem Schiff.
// Der Gegnerindex `K`, an dem Z. 67/494-498 ihre Varianten unterscheiden.
Int CombatMapLoader::_sea_enemy_index(Ref<WorldEncounterData> encounter) {
    return encounter->world_monster_index >= 0 ? encounter->world_monster_index : encounter->enemy_original_id;
}

Ref<CombatMapData> CombatMapLoader::_build_sea_template(Ref<WorldEncounterData> encounter, Ref<RandomNumberGenerator> rng) {
    Int enemy_index = _sea_enemy_index(encounter);
    if (enemy_index >= SEA_CREATURE_MAX_INDEX) {
        return _build_sea_coast_template(encounter, rng);
    }
    if (enemy_index == SEA_PIRATE_ENEMY_INDEX) {
        return _build_sea_pirate_template(encounter, rng);
    }
    return _build_sea_open_template(encounter, rng);
}

// Z. 495: ein LANDgegner greift das Schiff nahe der Kueste an. Die oberen
// Zeilen behalten die Landgrundflaeche (Z. 58-63), unten liegt Wasser, in
// der Mitte ein Sand-/Untiefenstreifen.
Ref<CombatMapData> CombatMapLoader::_build_sea_coast_template(Ref<WorldEncounterData> encounter, Ref<RandomNumberGenerator> rng) {
    Ref<CombatMapData> map_data = make<CombatMapData>();
    map_data->terrain_id = encounter->terrain_id;
    map_data->map_variant_id = "sea_coast"_s;
    map_data->source_type = "procedural_fill"_s;
    // Landgrundflaeche wie im normalen Kampf -- Z. 495 ueberschreibt sie
    // nur ab Zeile 4 abwaerts.
    map_data->tiles = _filled_grid(_DEFAULT_FILL);
    for (TypedArray<Int> step : _DEFAULT_STEPS()) {
        _apply_random_obstacles(map_data, rng, step[0], step[1]);
    }
    for (Int y = SEA_COAST_WATER_ROW_MIN; y < CombatMapData::HEIGHT; ++y) {
        for (Int x = 0; x < CombatMapData::WIDTH; ++x) {
            map_data->tiles[y].set(x, WorldTileTypes::Id::TERRAIN_WATER_SHALLOW);
        }
    }
    _scatter_in_rows(map_data, rng, array({SEA_COAST_SHOAL_ROW}), WorldTileTypes::Id::TERRAIN_WATER_SHOAL, SEA_COAST_SHOAL_COUNT);
    _scatter_in_rows(map_data, rng, SEA_COAST_SAND_ROWS(), WorldTileTypes::Id::TERRAIN_DESERT, SEA_COAST_SAND_COUNT);
    _scatter_in_rows(
        map_data, rng, array({SEA_COAST_LOWER_SHOAL_ROW}), WorldTileTypes::Id::TERRAIN_WATER_SHOAL, SEA_COAST_LOWER_SHOAL_COUNT);
    // Z. 495 `POKE887+11*RND(TI),24`: ein einzelnes Dekorzeichen.
    _scatter_in_rows(map_data, rng, array({SEA_COAST_SHOAL_ROW}), TILE_DECOR_A, 1);
    _draw_ship(map_data, SEA_COAST_SHIP_ROW);
    map_data->player_spawn_candidates = array_of<Vector2i>({Vector2i(SEA_PLAYER_COLUMN, SEA_COAST_SHIP_ROW)});
    // Z. 515 mit L=5: Gegner in den oberen drei Zeilen, an Land.
    map_data->enemy_spawn_candidates = _default_enemy_zone(Vector2i(SEA_PLAYER_COLUMN, SEA_COAST_SHIP_ROW));
    map_data->metadata = _sea_metadata(
        "DDD-Quellcode.bas Z. 495 + 499 + 515"_s,
        "Landgegner greift das Schiff an der Kueste an: Zeilen 0-3 behalten die Landgrundflaeche, "_s
            + "Zeilen 6-10 sind Wasser, dazwischen Sand und Untiefen. Die exakte Zufallsverteilung der "_s
            + "Streuwerte ist wie bei allen anderen Vorlagen nicht bitgenau nachgebildet."_s);
    return map_data;
}

// Z. 496 `POKE2,L:SYS5782`: das Feld bekommt das Wasser unter dem Schiff,
// auf hoher See also tiefes (Nr. 494).
Int CombatMapLoader::_sea_fill(Int terrain_id) {
    if (terrain_id == WorldTileTypes::Id::TERRAIN_WATER_DEEP) {
        return terrain_id;
    }
    return WorldTileTypes::Id::TERRAIN_WATER_SHALLOW;
}

// Z. 496-497: offene See -- das ganze Feld ist Wasser, das Schiff liegt
// mittig, die Gegner kommen von oben ODER unten (Z. 520).
Ref<CombatMapData> CombatMapLoader::_build_sea_open_template(Ref<WorldEncounterData> encounter, Ref<RandomNumberGenerator> rng) {
    Ref<CombatMapData> map_data = make<CombatMapData>();
    map_data->terrain_id = encounter->terrain_id;
    map_data->map_variant_id = "sea_open"_s;
    map_data->source_type = "procedural_fill"_s;
    map_data->tiles = _filled_grid(_sea_fill(encounter->terrain_id));
    _draw_ship(map_data, SEA_OPEN_SHIP_ROW);
    map_data->player_spawn_candidates = array_of<Vector2i>({Vector2i(SEA_PLAYER_COLUMN, SEA_OPEN_SHIP_ROW)});
    map_data->enemy_spawn_candidates = _sea_open_enemy_zone(map_data);
    map_data->metadata = _sea_metadata(
        "DDD-Quellcode.bas Z. 496-497 + 499 + 520-523"_s,
        "Offene See: `POKE2,L:SYS5782` fuellt das Feld mit dem Weltkartenterrain (auf See Wasser). "_s
            + "Die Gegnerzone umfasst die Zeilen 0-2 UND 8-10 (Z. 521 `IFRND(TI)<.5THENY(I)=10-Y(I)`)."_s);
    return map_data;
}

// Z. 498: Piratenschiff -- zwei Schiffe im Feld. Der Spieler steht auf dem
// unteren (Z. 69 nimmt das zuletzt gesetzte `Y`), die Piraten ausschliess-
// lich auf dem Deck des oberen (Z. 524-526).
Ref<CombatMapData> CombatMapLoader::_build_sea_pirate_template(Ref<WorldEncounterData> encounter, Ref<RandomNumberGenerator> rng) {
    Ref<CombatMapData> map_data = make<CombatMapData>();
    map_data->terrain_id = encounter->terrain_id;
    map_data->map_variant_id = "sea_pirate"_s;
    map_data->source_type = "procedural_fill"_s;
    map_data->tiles = _filled_grid(_sea_fill(encounter->terrain_id));
    _draw_ship(map_data, SEA_PIRATE_ENEMY_SHIP_ROW);
    _draw_ship(map_data, SEA_PIRATE_PLAYER_SHIP_ROW);
    map_data->player_spawn_candidates = array_of<Vector2i>({Vector2i(SEA_PLAYER_COLUMN, SEA_PIRATE_PLAYER_SHIP_ROW)});
    map_data->enemy_spawn_candidates = _sea_pirate_enemy_zone(map_data);
    map_data->metadata = _sea_metadata(
        "DDD-Quellcode.bas Z. 498 + 499 + 524-526"_s,
        "Piratenschiff: zwei Rumpfbloecke, das obere Schiff traegt die Piraten (Z. 525 verlangt "_s
            + "ausdruecklich eine Deckzelle), das untere den Spieler."_s);
    return map_data;
}

// Z. 499: ein Schiffsrumpf mit `row` als Mittelzeile. Die mittlere Zeile
// reicht eine Spalte weiter nach links (`2+(I=1)` ist in C64-BASIC
// `2+(-1)=1`), die Aufbauten sitzen auf Spalte 4 und 8.
void CombatMapLoader::_draw_ship(Ref<CombatMapData> map_data, Int row) {
    for (Int offset_value : array_of<Int>({-1, 0, 1})) {
        Int offset = offset_value;
        Int y = row + offset;
        if (y < 0 || y >= CombatMapData::HEIGHT) {
            continue;
        }
        Int col_min = offset == 0 ? SHIP_HULL_MIDDLE_COL_MIN : SHIP_HULL_COL_MIN;
        for (Int x = col_min, x_end = SHIP_HULL_COL_MAX + 1; x < x_end; ++x) {
            map_data->tiles[y].set(x, SHIP_TILE_DECK);
        }
    }
    for (Int x : SHIP_SUPERSTRUCTURE_COLS()) {
        map_data->tiles[row].set(x, SHIP_TILE_SUPERSTRUCTURE);
    }
    // Z. 499 letzter Teil: nur beim tief liegenden Schiff der Kuestenvariante.
    if (row > SEA_OPEN_SHIP_ROW) {
        for (Int offset_value : array_of<Int>({2, 3})) {
            Int y = row - offset_value;
            if (y < 0) {
                continue;
            }
            map_data->tiles[y].set(4, SHIP_TILE_DECK);
            map_data->tiles[y].set(7, SHIP_TILE_DECK);
        }
    }
}

// Z. 520-523: Wasserzellen der oberen ODER unteren drei Zeilen.
TypedArray<Vector2i> CombatMapLoader::_sea_open_enemy_zone(Ref<CombatMapData> map_data) {
    TypedArray<Vector2i> candidates;
    Array rows = SEA_OPEN_ENEMY_ROWS_TOP() + SEA_OPEN_ENEMY_ROWS_BOTTOM();
    for (Variant row_value : rows) {
        Int y = to_int(row_value);
        for (Int x = DEFAULT_ENEMY_ZONE_X_MIN, x_end = DEFAULT_ENEMY_ZONE_X_MAX + 1; x < x_end; ++x) {
            if (map_data->tiles[y][x] <= WorldTileTypes::Id::TERRAIN_WATER_SHOAL) {
                candidates.append(Vector2i(x, y));
            }
        }
    }
    return candidates;
}

// Z. 524-526: ausschliesslich Deckzellen des oberen Schiffs.
TypedArray<Vector2i> CombatMapLoader::_sea_pirate_enemy_zone(Ref<CombatMapData> map_data) {
    TypedArray<Vector2i> candidates;
    for (Int row_value : SEA_PIRATE_ENEMY_ROWS()) {
        Int y = row_value;
        for (Int x = SEA_PIRATE_ENEMY_COL_MIN, x_end = SEA_PIRATE_ENEMY_COL_MAX + 1; x < x_end; ++x) {
            if (map_data->tiles[y][x] == SHIP_TILE_DECK) {
                candidates.append(Vector2i(x, y));
            }
        }
    }
    return candidates;
}

// Streut `count` Werte zufaellig ueber die genannten Zeilen (Original:
// `POKE<Zeilenanfang>+11*RND(TI),<Wert>`).
// Z. 64: `X=5:Y=9:POKE936,3`. `936` ist `$0340`+104, also genau die Zelle
// (5,9), auf der der Spieler gleich steht -- das Original setzt sie
// unbedingt auf **Grasland**, nachdem die Hindernisse gestreut wurden. Das
// gilt fuer jedes Terrain: auch in der Wueste (Z. 480 fuellt mit Sand) und
// im Wald (Z. 478 fuellt mit Buschland) steht der Spieler auf einem
// Grasfleck. Ohne diesen Schritt kann er auf einem Baum oder einer
// Dekorkachel landen -- im Port bis 2026-08-20 moeglich.
void CombatMapLoader::_clear_standard_player_cell(Ref<CombatMapData> map_data) {
    map_data->tiles[STANDARD_PLAYER_SPAWN.y].set(STANDARD_PLAYER_SPAWN.x, WorldTileTypes::Id::TERRAIN_GRASSLAND);
}

void CombatMapLoader::_scatter_in_rows(Ref<CombatMapData> map_data, Ref<RandomNumberGenerator> rng, Array rows, Int value, Int count) {
    if (rows.is_empty()) {
        return;
    }
    for (Int i = 0, i_end = count; i < i_end; ++i) {
        Int y = rows[rng->randi_range(0, rows.size() - 1)].to<Int>();
        Int x = rng->randi_range(0, CombatMapData::WIDTH - 1);
        map_data->tiles[y].set(x, value);
    }
}

Dictionary CombatMapLoader::_sea_metadata(String source_reference, String note) {
    return dict(
        {{"source_reference"_s, source_reference},
         {"confidence"_s, "confirmed_structure_probable_random_distribution"_s},
         {"note"_s, note}});
}

TypedArray<PackedInt32Array> CombatMapLoader::_filled_grid(Int value) {
    TypedArray<PackedInt32Array> grid;
    for (Int y = 0; y < CombatMapData::HEIGHT; ++y) {
        PackedInt32Array row;
        row.resize(CombatMapData::WIDTH);
        row.fill(value);
        grid.append(row);
    }
    return grid;
}

void CombatMapLoader::_apply_random_obstacles(Ref<CombatMapData> map_data, Ref<RandomNumberGenerator> rng, Int value, Int count) {
    Int cell_count = CombatMapData::WIDTH * CombatMapData::HEIGHT;
    for (Int i = 0, i_end = count; i < i_end; ++i) {
        Int index = rng->randi_range(0, RASTER_LINES - 1) & RASTER_INDEX_MASK;
        if (index >= cell_count) {
            // $03B9-$03BF: ausserhalb des Feldes, der Poke verpufft.
            continue;
        }
        Int y = idiv(index, CombatMapData::WIDTH);
        Int x = imod(index, CombatMapData::WIDTH);
        map_data->tiles[y].set(x, value);
    }
}

TypedArray<Vector2i> CombatMapLoader::_bridge_enemy_zone(Vector2i player_spawn) {
    TypedArray<Vector2i> candidates;
    for (Int x : BRIDGE_ENEMY_ZONE_X()) {
        for (Int y = BRIDGE_ENEMY_ZONE_Y_MIN, y_end = BRIDGE_ENEMY_ZONE_Y_MAX + 1; y < y_end; ++y) {
            Vector2i pos = Vector2i(x, y);
            if (pos != player_spawn) {
                candidates.append(pos);
            }
        }
    }
    return candidates;
}

TypedArray<Vector2i> CombatMapLoader::_default_enemy_zone(Vector2i player_spawn) {
    TypedArray<Vector2i> candidates;
    for (Int x = DEFAULT_ENEMY_ZONE_X_MIN, x_end = DEFAULT_ENEMY_ZONE_X_MAX + 1; x < x_end; ++x) {
        for (Int y = DEFAULT_ENEMY_ZONE_Y_MIN, y_end = DEFAULT_ENEMY_ZONE_Y_MAX + 1; y < y_end; ++y) {
            Vector2i pos = Vector2i(x, y);
            if (pos != player_spawn) {
                candidates.append(pos);
            }
        }
    }
    return candidates;
}

TypedArray<Int> CombatMapLoader::_pick_unique_random_ints(Ref<RandomNumberGenerator> rng, Int count, Int upper_exclusive) {
    TypedArray<Int> pool;
    for (Int value = 0, value_end = upper_exclusive; value < value_end; ++value) {
        pool.append(value);
    }
    for (Int i = pool.size() - 1; i > 0; --i) {
        Int j = rng->randi_range(0, i);
        Int tmp = pool[i];
        pool.set(i, pool[j]);
        pool.set(j, tmp);
    }
    TypedArray<Int> result;
    for (Int i = 0, i_end = mini(count, pool.size()); i < i_end; ++i) {
        result.append(pool[i]);
    }
    return result;
}

static const ClassBinder<CombatMapLoader> binder_CombatMapLoader(
    "CombatMapLoader", "res://scripts/combat/combat_map_loader.gd", [](ClassInfo& c) {
        c.constant("_PROCEDURAL_TERRAIN_VARIANTS", [] { return Variant(CombatMapLoader::_PROCEDURAL_TERRAIN_VARIANTS()); });
    });

}  // namespace ddd
