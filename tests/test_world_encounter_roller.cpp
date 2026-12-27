// Uebersetzt aus tests/test_world_encounter_roller.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/enemy_group_composition_service.h"
#include "game/core/game_state.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_encounter_roller.h"
#include "game/world/world_enemy_catalog.h"
#include "game/world/world_enemy_data.h"

namespace ddd {

// Prueft WorldEncounterRoller/WorldEnemyData/WorldEnemyCatalog gegen die in
// docs/turn_and_encounter_system_analysis.md Abschnitt 2 belegten Regeln.
// Alle Zufallsentscheidungen werden ueber einen mit festem seed
// vorbelegten RandomNumberGenerator deterministisch gemacht.
class TestWorldEncounterRoller : public McpTestSuite {
    DDD_CLASS(TestWorldEncounterRoller, McpTestSuite)
public:
    static constexpr Int SWAMP = WorldTileTypes::Id::TERRAIN_SWAMP;
    static constexpr Int BRIDGE = WorldTileTypes::Id::TERRAIN_BRIDGE;
    static constexpr Int FOREST = WorldTileTypes::Id::TERRAIN_FOREST;
    static constexpr Int GRASSLAND = WorldTileTypes::Id::TERRAIN_GRASSLAND;

    String suite_name() override;
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    Ref<CharacterData> _character(Int level = 1);
    void test_deterministic_encounter_with_seed();
    void test_no_encounter_on_grassland();
    void test_swamp_triggers_moor_corpses_with_low_roll();
    void test_bridge_triggers_bridge_trolls();
    void test_forest_triggers_forest_sprites();
    Int _reachable_group_maximum(Int level);
    void test_group_size_stays_within_the_formula_limit_for_the_level();
    void test_both_ends_of_the_group_size_span_actually_occur();
    void test_the_group_size_limit_grows_with_the_player_level();
    void test_travel_mode_filter_on_enemy_data();
    void test_movement_type_values_match_manual_table();
    void test_animal_and_monster_classification();
    void test_water_encounter_uses_pirate_ship_as_lead_type();
    void test_no_terrain_encounter_at_start_position();
    void test_invalid_terrain_id_is_reported_safely();
    void test_missing_character_is_reported_safely();
    void test_empty_candidate_list_returns_null_without_error();
    void test_catalog_loads_six_enemies_from_json_data_file();
    void test_catalog_build_reports_missing_data_file_safely();
    void test_find_by_original_id_returns_known_enemy();
    void test_find_by_original_id_returns_null_for_unknown_id();
    void test_build_water_encounter_returns_encounter_data();
};

String TestWorldEncounterRoller::suite_name() {
    return "world_encounter_roller"_s;
}

Ref<RandomNumberGenerator> TestWorldEncounterRoller::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<CharacterData> TestWorldEncounterRoller::_character(Int level) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = level;
    character->vitality = 99;
    character->vitality_max = 99;
    return character;
}

void TestWorldEncounterRoller::test_deterministic_encounter_with_seed() {
    Ref<WorldEncounterRoller> roller_a = make<WorldEncounterRoller>(_rng(7));
    Ref<WorldEncounterRoller> roller_b = make<WorldEncounterRoller>(_rng(7));
    Ref<CharacterData> character = _character();
    Ref<WorldEncounterData> result_a = roller_a->roll(Vector2i(10, 10), SWAMP, character, WorldTileTypes::TravelMode::FOOT);
    Ref<WorldEncounterData> result_b = roller_b->roll(Vector2i(10, 10), SWAMP, character, WorldTileTypes::TravelMode::FOOT);
    assert_eq(result_a == nullptr, result_b == nullptr, "gleicher Seed muss gleiches Ausloese-Ergebnis liefern"_s);
    if (result_a != nullptr) {
        assert_eq(result_a->enemy_name, result_b->enemy_name);
        assert_eq(result_a->enemy_count, result_b->enemy_count);
    }
}

void TestWorldEncounterRoller::test_no_encounter_on_grassland() {
    Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>(_rng(1));
    Ref<CharacterData> character = _character();
    // Grasland hat keinen terraingebundenen Sondergegner (Analyse 2.1) --
    // unabhaengig vom Zufallswert darf niemals eine Begegnung entstehen.
    for (Int seed_value = 0; seed_value < 20; ++seed_value) {
        roller->rng->set_seed(seed_value);
        Ref<WorldEncounterData> result = roller->roll(Vector2i(5, 5), GRASSLAND, character, WorldTileTypes::TravelMode::FOOT);
        assert_true(result == nullptr, "Grasland darf keine terraingebundene Sonderbegegnung ausloesen"_s);
    }
}

// ENTFERNT 2026-08-20 (Abweichung Nr. 93). Hier stand
// `test_encounter_only_checked_on_actual_move()`: der Test rief roll() mit
// RESULT_BLOCKED/RESULT_UNKNOWN/RESULT_OUT_OF_BOUNDS auf und verlangte
// jedes Mal `null`. Damit schrieb er den Portfehler fest -- im Original
// stehen Z. 10-12 im Rundenkopf hinter Z. 4, und jedes `GOTO4` laeuft dort
// hindurch. "BLOCKIERT!" (Z. 39) und "WIE BITTE..?" (Z. 33) enden beide auf
// `GOTO4`, wuerfeln also ganz normal mit. roll() kennt den Bewegungsausgang
// seither gar nicht mehr; die Regel selbst prueft
// `tests/test_world_turn_encounter_roll.gd` am laufenden Bildschirm.

void TestWorldEncounterRoller::test_swamp_triggers_moor_corpses_with_low_roll() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    // Ersten Rueckgabewert < 0.1 (Original-Wahrscheinlichkeit 10 %, Z. 10/493)
    // ermitteln, indem wir einen Seed suchen, der das garantiert.
    Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>(rng);
    Ref<CharacterData> character = _character();
    bool found = false;
    for (Int seed_value = 0; seed_value < 500; ++seed_value) {
        roller->rng->set_seed(seed_value);
        Ref<WorldEncounterData> result = roller->roll(Vector2i(1, 1), SWAMP, character, WorldTileTypes::TravelMode::FOOT);
        if (result != nullptr) {
            assert_eq(result->special_encounter_type, "MOORLEICHEN"_s);
            assert_true(result->is_special_encounter);
            assert_eq(result->terrain_id, SWAMP);
            found = true;
            break;
        }
    }
    assert_true(found, "bei 10%% Wahrscheinlichkeit muss innerhalb von 500 Seeds mindestens einmal ausgeloest werden"_s);
}

void TestWorldEncounterRoller::test_bridge_triggers_bridge_trolls() {
    Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>(_rng(0));
    Ref<CharacterData> character = _character();
    bool found = false;
    for (Int seed_value = 0; seed_value < 500; ++seed_value) {
        roller->rng->set_seed(seed_value);
        Ref<WorldEncounterData> result = roller->roll(Vector2i(2, 2), BRIDGE, character, WorldTileTypes::TravelMode::FOOT);
        if (result != nullptr) {
            assert_eq(result->special_encounter_type, "BRÜCKENTROLLE"_s);
            found = true;
            break;
        }
    }
    assert_true(found, "Bruecke muss bei 20%% Wahrscheinlichkeit innerhalb von 500 Seeds ausloesen"_s);
}

void TestWorldEncounterRoller::test_forest_triggers_forest_sprites() {
    Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>(_rng(0));
    Ref<CharacterData> character = _character();
    bool found = false;
    for (Int seed_value = 0; seed_value < 500; ++seed_value) {
        roller->rng->set_seed(seed_value);
        Ref<WorldEncounterData> result = roller->roll(Vector2i(3, 3), FOREST, character, WorldTileTypes::TravelMode::FOOT);
        if (result != nullptr) {
            assert_eq(result->special_encounter_type, "WALDSCHRATE"_s);
            found = true;
            break;
        }
    }
    assert_true(found, "Wald muss bei 5%% Wahrscheinlichkeit innerhalb von 500 Seeds ausloesen"_s);
}

// Die Formelgrenze aus `twna` Z. 504 `MZ=INT(SQR(SU)*1.74*RND(TI))`:
// `RND(TI)` bleibt unter 1, also ist der groesste erreichbare `MZ` gleich
// `INT(SQR(SU)*1.74)`, die groesste Gruppe damit einer mehr.
Int TestWorldEncounterRoller::_reachable_group_maximum(Int level) {
    return Int(sqrtf(double(level)) * EnemyGroupCompositionService::GROUP_SIZE_FACTOR) + 1;
}

// Bis zum 2026-08-22 stand hier `>= 1` und `<= 10` (Abweichung Nr. 157).
// Beide Grenzen waren tot: die untere ist per Konstruktion wahr, und die
// obere ist **unerreichbar** -- `test_enemy_group_composition` belegt mit
// 2000 Seeds, dass auf Stufe 21 hoechstens 8 herauskommen. Der Test hat
// also nichts gemessen. Jetzt haengt die Schranke an der Originalformel
// und wandert mit der Stufe mit.
void TestWorldEncounterRoller::test_group_size_stays_within_the_formula_limit_for_the_level() {
    Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>(_rng(0));
    Int level = 20;
    Ref<CharacterData> character = _character(level);
    Int limit = _reachable_group_maximum(level);
    assert_eq(limit, 8, "INT(SQR(20)*1.74)+1"_s);
    Int seen = 0;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        roller->rng->set_seed(seed_value);
        Ref<WorldEncounterData> result = roller->roll(Vector2i(1, 1), SWAMP, character, WorldTileTypes::TravelMode::FOOT);
        if (result != nullptr) {
            seen += 1;
            assert_true(result->enemy_count >= 1, "Gruppengroesse darf nie 0 sein (siehe Analyse 2.1)"_s);
            assert_true(
                result->enemy_count <= limit, "Stufe %d erlaubt hoechstens %d, war %d"_s % array({level, limit, result->enemy_count}));
        }
    }
    assert_true(seen > 0, "in 200 Seeds muss ueberhaupt eine Begegnung fallen"_s);
}

// Bewegliches Pruefmass daneben, direkt an der Formel: **beide** Grenzen
// muessen tatsaechlich vorkommen. Ein Test, der nur eine Schranke prueft,
// bliebe auch dann gruen, wenn die Gruppe immer aus einem Gegner bestuende.
void TestWorldEncounterRoller::test_both_ends_of_the_group_size_span_actually_occur() {
    for (Int level : array_of<Int>({4, 12, 20})) {
        Int limit = _reachable_group_maximum(level);
        Int lowest = 99;
        Int highest = 0;
        for (Int seed_value = 0; seed_value < 4000; ++seed_value) {
            Int size = EnemyGroupCompositionService::roll_group_size(level, _rng(seed_value));
            lowest = mini(lowest, size);
            highest = maxi(highest, size);
        }
        assert_eq(lowest, 1, "Stufe %d muss auch Einzelgegner erzeugen"_s % level);
        assert_eq(highest, limit, "Stufe %d muss die Formelgrenze %d erreichen"_s % array({level, limit}));
    }
}

// Und der zweite Gegenfall: die Grenze muss sich mit der Stufe BEWEGEN.
// Ohne ihn waere eine feste Obergrenze von 8 an jeder Stelle gruen.
void TestWorldEncounterRoller::test_the_group_size_limit_grows_with_the_player_level() {
    assert_eq(_reachable_group_maximum(4), 4, "INT(SQR(4)*1.74)+1"_s);
    assert_eq(_reachable_group_maximum(12), 7, "INT(SQR(12)*1.74)+1"_s);
    assert_true(_reachable_group_maximum(4) < _reachable_group_maximum(12), "eine hoehere Stufe erlaubt groessere Gruppen"_s);
    assert_true(_reachable_group_maximum(12) < _reachable_group_maximum(20));
}

void TestWorldEncounterRoller::test_travel_mode_filter_on_enemy_data() {
    Ref<WorldEnemyData> enemy = make<WorldEnemyData>(-1, "Testgegner"_s);
    enemy->allowed_travel_modes = array_of<Int>({WorldTileTypes::TravelMode::SHIP});
    assert_true(enemy->allows_travel_mode(WorldTileTypes::TravelMode::SHIP));
    assert_false(enemy->allows_travel_mode(WorldTileTypes::TravelMode::FOOT));
    Ref<WorldEnemyData> unrestricted = make<WorldEnemyData>(-1, "Unbeschraenkt"_s);
    assert_true(unrestricted->allows_travel_mode(WorldTileTypes::TravelMode::FOOT));
    assert_true(unrestricted->allows_travel_mode(WorldTileTypes::TravelMode::SHIP));
}

void TestWorldEncounterRoller::test_movement_type_values_match_manual_table() {
    // Handbuch-Gegnertabelle (Analyse 2.4): B-Spalte L/S/F.
    TypedArray<Ref<WorldEnemyData>> enemies = WorldEnemyCatalog::build();
    Dictionary by_name;
    for (Ref<WorldEnemyData> enemy : enemies) {
        by_name.set(enemy->name, enemy);
    }
    assert_eq(prop(by_name["Moorleichen"_s], "movement_type"_s), WorldEnemyData::MovementType::WALK);
    assert_eq(prop(by_name["Brueckentrolle"_s], "movement_type"_s), WorldEnemyData::MovementType::WALK);
    assert_eq(prop(by_name["Waldschrate"_s], "movement_type"_s), WorldEnemyData::MovementType::WALK);
    // Tabelle 50938: nur der Leittyp der Wasserbegegnung (Index 2) schwimmt; die
    // Gruppenmitglieder RAEUBER (34) und ZAUBERER (36) sind Landgegner, die im
    // Original auf das Schiffsdeck gestellt werden (Z. 524-526).
    assert_eq(prop(by_name["Piratenschiff"_s], "movement_type"_s), WorldEnemyData::MovementType::SWIM);
    assert_eq(prop(by_name["Raeuber"_s], "movement_type"_s), WorldEnemyData::MovementType::WALK);
    assert_eq(prop(by_name["Zauberer"_s], "movement_type"_s), WorldEnemyData::MovementType::WALK);
}

void TestWorldEncounterRoller::test_animal_and_monster_classification() {
    Ref<WorldEnemyData> monster = make<WorldEnemyData>(-1, "Testmonster"_s, WorldEnemyData::Category::MONSTER);
    Ref<WorldEnemyData> animal = make<WorldEnemyData>(-1, "Testtier"_s, WorldEnemyData::Category::ANIMAL);
    assert_true(monster->is_monster());
    assert_false(monster->is_animal());
    assert_true(animal->is_animal());
    assert_false(animal->is_monster());
    // Alle aktuell im Katalog gefuehrten Gegner sind laut Gegnertabelle (Vk/A-
    // Spalte) als Monster (M) belegt, siehe Analyse 2.4/2.5.
    for (Ref<WorldEnemyData> enemy : WorldEnemyCatalog::build()) {
        assert_true(enemy->is_monster(), "%s sollte laut Analyse als Monster gefuehrt werden"_s % enemy->name);
    }
}

void TestWorldEncounterRoller::test_water_encounter_uses_pirate_ship_as_lead_type() {
    // Z. 505 `IFK<>2GOTO508`: die Wasserbegegnung wird ueber den Leittyp K=2
    // (PIRATENSCHIFF) erkannt. Die Mitgliederwuerfe (RAEUBER/ZAUBERER, Z. 506)
    // gehoeren nicht mehr hierher, sondern in EnemyGroupCompositionService --
    // das frueher hier getestete select_water_enemy() traf faelschlich EINE
    // Artentscheidung fuer die ganze Gruppe.
    Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>(_rng(0));
    Ref<CharacterData> character = _character(20);
    Ref<WorldEncounterData> encounter = roller->build_water_encounter(
        Vector2i(61, 89), WorldTileTypes::Id::TERRAIN_WATER_SHALLOW, character, WorldTileTypes::TravelMode::SHIP);
    assert_true(encounter != nullptr);
    assert_eq(encounter->enemy_original_id, WorldEnemyCatalog::ORIGINAL_ID_PIRATE_SHIP);
    assert_eq(encounter->enemy_name, "Piratenschiff"_s);
    assert_false(encounter->is_special_encounter, "die Wasserbegegnung ist keine terraingebundene Sonderbegegnung"_s);
}

void TestWorldEncounterRoller::test_no_terrain_encounter_at_start_position() {
    // Der Spielstart liegt auf flachem Wasser (siehe
    // docs/new_game_start_analysis.md) -- roll() wertet aber nur die drei
    // terraingebundenen Sonderbegegnungen aus (Sumpf/Bruecke/Wald), und
    // fuer Wasser gibt es keine. Die Seeschlange am Startsee kommt nicht von
    // hier, sondern ist ein fest vorbelegter Gegnerslot
    // (WorldMonsterState.for_new_game()).
    Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>(_rng(0));
    Ref<CharacterData> character = _character(20);
    for (Int seed_value = 0; seed_value < 100; ++seed_value) {
        roller->rng->set_seed(seed_value);
        Ref<WorldEncounterData> result = roller->roll(
            GameStateData::NEW_GAME_START_POSITION, WorldTileTypes::Id::TERRAIN_WATER_SHALLOW, character, WorldTileTypes::TravelMode::FOOT);
        assert_true(result == nullptr, "am Startsee darf kein Terrainwurf ausloesen"_s);
    }
}

void TestWorldEncounterRoller::test_invalid_terrain_id_is_reported_safely() {
    Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>(_rng(0));
    Ref<CharacterData> character = _character();
    Ref<WorldEncounterData> result = roller->roll(Vector2i(1, 1), 999, character, WorldTileTypes::TravelMode::FOOT);
    assert_true(result == nullptr);
    assert_contains(roller->last_warning, "Unbekannte Terrain-ID"_s);
}

void TestWorldEncounterRoller::test_missing_character_is_reported_safely() {
    Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>(_rng(0));
    Ref<WorldEncounterData> result = roller->roll(Vector2i(1, 1), SWAMP, nullptr, WorldTileTypes::TravelMode::FOOT);
    assert_true(result == nullptr);
    assert_contains(roller->last_warning, "CharacterData fehlt"_s);
}

void TestWorldEncounterRoller::test_empty_candidate_list_returns_null_without_error() {
    Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>(_rng(0));
    Ref<CharacterData> character = _character();
    // Grasland hat keine Kandidaten in WorldEnemyCatalog -- roll() muss dies
    // ohne Absturz/Exception als "keine Begegnung" behandeln.
    Ref<WorldEncounterData> result = roller->roll(Vector2i(1, 1), GRASSLAND, character, WorldTileTypes::TravelMode::FOOT);
    assert_true(result == nullptr);
}

// Umbenannt 2026-08-15 (Nr. 64): hiess `..._loads_five_enemies_...`, pruefte
// aber schon auf sechs -- der Leittyp Index 2 kam mit Nr. 62/63 dazu.
void TestWorldEncounterRoller::test_catalog_loads_six_enemies_from_json_data_file() {
    // Datengetriebene Quelle (AGENTS.md: "keine Zahlenwerte aus Tabellen fest
    // im Programmcode einbauen"), siehe data/enemies/world_enemies.json.
    TypedArray<Ref<WorldEnemyData>> enemies = WorldEnemyCatalog::build();
    assert_eq(enemies.size(), 6, "Katalog muss genau die sechs belegten Gegner aus der JSON-Datei laden"_s);
    Array names;
    for (Ref<WorldEnemyData> enemy : enemies) {
        names.append(enemy->name);
    }
    assert_true(names.has("Piratenschiff"_s));
    assert_true(names.has("Raeuber"_s));
    assert_true(names.has("Zauberer"_s));
    assert_true(names.has("Moorleichen"_s));
    assert_true(names.has("Brueckentrolle"_s));
    assert_true(names.has("Waldschrate"_s));
}

void TestWorldEncounterRoller::test_catalog_build_reports_missing_data_file_safely() {
    TypedArray<Ref<WorldEnemyData>> enemies = WorldEnemyCatalog::build("res://data/enemies/does_not_exist.json"_s);
    assert_true(enemies.is_empty(), "fehlende Datendatei darf nicht abstuerzen, nur eine leere Liste liefern"_s);
}

void TestWorldEncounterRoller::test_find_by_original_id_returns_known_enemy() {
    // Namen aus der DATA-Zeile Z. 592/593, nicht aus dem Handbuch geraten
    // (siehe docs/mixed_enemy_groups_analysis.md Abschnitt 3.2).
    Ref<WorldEnemyData> pirate_ship = WorldEnemyCatalog::find_by_original_id(WorldEnemyCatalog::ORIGINAL_ID_PIRATE_SHIP);
    assert_true(pirate_ship != nullptr);
    assert_eq(pirate_ship->name, "Piratenschiff"_s);
    Ref<WorldEnemyData> robber = WorldEnemyCatalog::find_by_original_id(WorldEnemyCatalog::ORIGINAL_ID_ROBBER);
    assert_true(robber != nullptr);
    assert_eq(robber->name, "Raeuber"_s);
    Ref<WorldEnemyData> wizard = WorldEnemyCatalog::find_by_original_id(WorldEnemyCatalog::ORIGINAL_ID_WIZARD);
    assert_true(wizard != nullptr);
    assert_eq(wizard->name, "Zauberer"_s);
}

void TestWorldEncounterRoller::test_find_by_original_id_returns_null_for_unknown_id() {
    // Ungueltige/unbekannte Gegner-ID (z.B. aus der nicht rekonstruierten
    // 38-Eintraege-Originaltabelle, Analyse 2.2) darf niemals abstuerzen.
    Ref<WorldEnemyData> unknown = WorldEnemyCatalog::find_by_original_id(9999);
    assert_true(unknown == nullptr);
    Ref<WorldEnemyData> negative = WorldEnemyCatalog::find_by_original_id(-1);
    assert_true(negative == nullptr, "-1 bedeutet 'kein Tabellenindex belegt', darf keinen Treffer liefern"_s);
}

void TestWorldEncounterRoller::test_build_water_encounter_returns_encounter_data() {
    Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>(_rng(3));
    Ref<CharacterData> character = _character(20);
    Ref<WorldEncounterData> encounter = roller->build_water_encounter(
        Vector2i(61, 89), WorldTileTypes::Id::TERRAIN_WATER_SHALLOW, character, WorldTileTypes::TravelMode::SHIP);
    assert_true(encounter != nullptr);
    assert_eq(encounter->enemy_name, "Piratenschiff"_s);
    assert_eq(encounter->world_position, Vector2i(61, 89));
    assert_eq(encounter->terrain_id, WorldTileTypes::Id::TERRAIN_WATER_SHALLOW);
}

static const ClassBinder<TestWorldEncounterRoller> binder_TestWorldEncounterRoller(
    "TestWorldEncounterRoller", "res://tests/test_world_encounter_roller.gd", [](ClassInfo& c) {
        c.test("test_deterministic_encounter_with_seed", &TestWorldEncounterRoller::test_deterministic_encounter_with_seed);
        c.test("test_no_encounter_on_grassland", &TestWorldEncounterRoller::test_no_encounter_on_grassland);
        c.test("test_swamp_triggers_moor_corpses_with_low_roll", &TestWorldEncounterRoller::test_swamp_triggers_moor_corpses_with_low_roll);
        c.test("test_bridge_triggers_bridge_trolls", &TestWorldEncounterRoller::test_bridge_triggers_bridge_trolls);
        c.test("test_forest_triggers_forest_sprites", &TestWorldEncounterRoller::test_forest_triggers_forest_sprites);
        c.test(
            "test_group_size_stays_within_the_formula_limit_for_the_level",
            &TestWorldEncounterRoller::test_group_size_stays_within_the_formula_limit_for_the_level);
        c.test(
            "test_both_ends_of_the_group_size_span_actually_occur",
            &TestWorldEncounterRoller::test_both_ends_of_the_group_size_span_actually_occur);
        c.test(
            "test_the_group_size_limit_grows_with_the_player_level",
            &TestWorldEncounterRoller::test_the_group_size_limit_grows_with_the_player_level);
        c.test("test_travel_mode_filter_on_enemy_data", &TestWorldEncounterRoller::test_travel_mode_filter_on_enemy_data);
        c.test("test_movement_type_values_match_manual_table", &TestWorldEncounterRoller::test_movement_type_values_match_manual_table);
        c.test("test_animal_and_monster_classification", &TestWorldEncounterRoller::test_animal_and_monster_classification);
        c.test(
            "test_water_encounter_uses_pirate_ship_as_lead_type",
            &TestWorldEncounterRoller::test_water_encounter_uses_pirate_ship_as_lead_type);
        c.test("test_no_terrain_encounter_at_start_position", &TestWorldEncounterRoller::test_no_terrain_encounter_at_start_position);
        c.test("test_invalid_terrain_id_is_reported_safely", &TestWorldEncounterRoller::test_invalid_terrain_id_is_reported_safely);
        c.test("test_missing_character_is_reported_safely", &TestWorldEncounterRoller::test_missing_character_is_reported_safely);
        c.test(
            "test_empty_candidate_list_returns_null_without_error",
            &TestWorldEncounterRoller::test_empty_candidate_list_returns_null_without_error);
        c.test(
            "test_catalog_loads_six_enemies_from_json_data_file",
            &TestWorldEncounterRoller::test_catalog_loads_six_enemies_from_json_data_file);
        c.test(
            "test_catalog_build_reports_missing_data_file_safely",
            &TestWorldEncounterRoller::test_catalog_build_reports_missing_data_file_safely);
        c.test("test_find_by_original_id_returns_known_enemy", &TestWorldEncounterRoller::test_find_by_original_id_returns_known_enemy);
        c.test(
            "test_find_by_original_id_returns_null_for_unknown_id",
            &TestWorldEncounterRoller::test_find_by_original_id_returns_null_for_unknown_id);
        c.test(
            "test_build_water_encounter_returns_encounter_data",
            &TestWorldEncounterRoller::test_build_water_encounter_returns_encounter_data);
    });

}  // namespace ddd
