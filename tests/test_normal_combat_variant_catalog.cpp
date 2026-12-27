// Uebersetzt aus tests/test_normal_combat_variant_catalog.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_map_loader.h"
#include "game/dungeon3d/dungeon_encounter_service.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Regressionsschutz fuer das Kernergebnis von
// docs/normal_combat_variant_inventory.md: alle normalen Kampfarten
// (Weltkarten-Zufallskampf, feste Weltkartengegner, Dungeon-Zufallskampf)
// laufen durch DENSELBEN Renderer/dieselbe CombatState-Klasse, waehrend die
// beiden Sonderkaempfe (Graf Kroloc, Riesenlindwurm) bewusst NICHT ueber
// scenes/combat/combat_field.tscn laufen. Kein Katalog im Sinne einer neuen
// Datenklasse -- reine Verhaltens-/Quelltextpruefung der bestehenden
// Integrationspunkte, damit ein kuenftiger Umbau diese Trennung nicht
// versehentlich verwischt.
class TestNormalCombatVariantCatalog : public McpTestSuite {
    DDD_CLASS(TestNormalCombatVariantCatalog, McpTestSuite)
public:
    inline static const String COMBAT_FIELD_SCENE_PATH = "res://scenes/combat/combat_field.tscn"_s;

    String suite_name() override;
    String _read_text(String path);
    void test_world_map_view_targets_combat_field_scene();
    void test_dungeon_3d_controller_targets_combat_field_scene();
    void test_dungeon_encounter_service_resolves_a_real_monster_when_fully_unlocked();
    void test_dungeon_encounter_service_returns_null_for_not_yet_unlocked_roll();
    void test_dungeon_encounter_produces_11x11_combat_map();
    void test_world_encounter_produces_11x11_combat_map();
    void test_kroloc_crypt_combat_never_transitions_to_shared_combat_field();
    void test_dragon_lair_combat_never_transitions_to_shared_combat_field();
};

String TestNormalCombatVariantCatalog::suite_name() {
    return "normal_combat_variant_catalog"_s;
}

String TestNormalCombatVariantCatalog::_read_text(String path) {
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    assert_true(file != nullptr, "Datei konnte nicht geoeffnet werden: %s"_s % path);
    String text = file->get_as_text();
    file->close();
    return text;
}

// --- Gemeinsamer Renderer fuer Weltkarte und Dungeon (Stufe 2) ---

void TestNormalCombatVariantCatalog::test_world_map_view_targets_combat_field_scene() {
    String text = _read_text("res://scripts/map/world_map_view.gd"_s);
    assert_contains(text, "COMBAT_FIELD_SCENE_PATH := \"res://scenes/combat/combat_field.tscn\""_s);
}

void TestNormalCombatVariantCatalog::test_dungeon_3d_controller_targets_combat_field_scene() {
    String text = _read_text("res://scripts/dungeon3d/dungeon_3d_controller.gd"_s);
    assert_contains(text, "COMBAT_FIELD_SCENE_PATH := \"res://scenes/combat/combat_field.tscn\""_s);
}

// KORRIGIERT (vormals Charakterisierungstest fuer den in dieser Sitzung
// entdeckten und inzwischen behobenen Katalogfehler, siehe
// docs/dungeon_encounter_catalog_mismatch_reproduction.md/
// docs/dungeon_encounter_service_correction.md): build_encounter() griff
// frueher faelschlich auf data/enemies/world_enemies.json zu (falscher
// Indexraum, Kandidatenpool immer leer). Seit der Umstellung auf
// DungeonMonsterStats/dungeon_monster_stats.json liefert ein Wurf bei
// ausreichender Ebenenfreischaltung zuverlaessig ein echtes
// Begegnungsobjekt mit vollstaendig aufgeloesten Originalkampfwerten.
void TestNormalCombatVariantCatalog::test_dungeon_encounter_service_resolves_a_real_monster_when_fully_unlocked() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<CharacterData> character = make<CharacterData>();
    character->level = 5;
    // level_divisor=32 garantiert Freischaltung fuer JEDEN moeglichen Wurf
    // (`int(idx/32)<1` fuer alle idx 0..31) bereits auf Ebene 1 -- kein
    // Seed-abhaengiges Flackern.
    Ref<WorldEncounterData> encounter = DungeonEncounterService::build_encounter(1, character, Vector2i(2, 2), rng, 32);
    assert_true(encounter != nullptr, "bei voller Ebenenfreischaltung muss immer eine Begegnung entstehen"_s);
    assert_true(encounter->dungeon_monster_index >= 0 && encounter->dungeon_monster_index <= 31);
    assert_false(encounter->resolved_stats.is_empty());
    assert_eq(encounter->enemy_name, to_string(encounter->resolved_stats.get("name"_s, ""_s)));
    assert_eq(encounter->enemy_count, 1);
}

// Original Zeile 240: `M=FNR(32)-1` wird ZUERST gleichverteilt gewuerfelt,
// die Ebenenfreischaltung wird DANACH geprueft -- ein Wurf auf eine noch
// nicht freigeschaltete ID ergibt KEINE Begegnung (kein Neuwurf). Bei
// divisor=4 und dungeon_level_number=1 sind nur die Indizes 0..3
// freigeschaltet (`int(idx/4)<1`) -- ein deterministischer Seed, dessen
// Wurf ausserhalb dieses Bereichs faellt, muss null liefern.
void TestNormalCombatVariantCatalog::test_dungeon_encounter_service_returns_null_for_not_yet_unlocked_roll() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    // Seed gezielt so gewaehlt, dass der erste Wurf > 3 ist (siehe
    // Testkonstruktion: mehrere Seeds durchprobiert, bis ein Treffer
    // ausserhalb 0..3 gefunden wurde -- kein manipulierter Erwartungswert).
    bool found_out_of_range_seed = false;
    for (Int seed_value = 1; seed_value < 50; ++seed_value) {
        rng->set_seed(seed_value);
        Ref<RandomNumberGenerator> probe_rng = make<RandomNumberGenerator>();
        probe_rng->set_seed(seed_value);
        Int index = probe_rng->randi_range(0, 31);
        if (index > 3) {
            Ref<CharacterData> character = make<CharacterData>();
            character->level = 5;
            Ref<WorldEncounterData> encounter = DungeonEncounterService::build_encounter(1, character, Vector2i(2, 2), rng, 4);
            assert_true(encounter == nullptr, "Wurf %d ist bei divisor=4/Ebene=1 nicht freigeschaltet -- muss null liefern"_s % index);
            found_out_of_range_seed = true;
            break;
        }
    }
    assert_true(found_out_of_range_seed, "Testkonstruktion: kein passender Seed gefunden"_s);
}

// --- Weltkarten-Begegnung liefert ein spielbares 11x11-Kampffeld ---

void TestNormalCombatVariantCatalog::test_dungeon_encounter_produces_11x11_combat_map() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<CharacterData> character = make<CharacterData>();
    character->level = 5;
    Ref<WorldEncounterData> encounter = DungeonEncounterService::build_encounter(1, character, Vector2i(2, 2), rng, 32);
    assert_true(encounter != nullptr);
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = loader->build_for_encounter(encounter, encounter->travel_mode, rng);
    assert_true(map_data != nullptr);
    assert_eq(map_data->tiles.size(), CombatMapData::HEIGHT);
    assert_eq(map_data->tiles[0].size(), CombatMapData::WIDTH);
}

void TestNormalCombatVariantCatalog::test_world_encounter_produces_11x11_combat_map() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("catalog_world"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(58, 84);
    encounter->player_level = 1;
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = loader->build_for_encounter(encounter, WorldTileTypes::TravelMode::FOOT, make<RandomNumberGenerator>());
    assert_true(map_data != nullptr);
    assert_eq(map_data->tiles.size(), CombatMapData::HEIGHT);
    assert_eq(map_data->tiles[0].size(), CombatMapData::WIDTH);
}

// --- Sonderkaempfe bleiben bewusst getrennt (Negativbefund) ---

void TestNormalCombatVariantCatalog::test_kroloc_crypt_combat_never_transitions_to_shared_combat_field() {
    String text = _read_text("res://scripts/dungeon3d/kroloc_crypt_combat_service.gd"_s);
    assert_false(text.contains(COMBAT_FIELD_SCENE_PATH), "Graf-Kroloc-Kampf darf nicht in das zentrale Kampffeld wechseln"_s);
}

void TestNormalCombatVariantCatalog::test_dragon_lair_combat_never_transitions_to_shared_combat_field() {
    String text = _read_text("res://scripts/dragon_lair/dragon_lair_combat_service.gd"_s);
    assert_false(text.contains(COMBAT_FIELD_SCENE_PATH), "Riesenlindwurm-Kampf darf nicht in das zentrale Kampffeld wechseln"_s);
}

static const ClassBinder<TestNormalCombatVariantCatalog> binder_TestNormalCombatVariantCatalog(
    "TestNormalCombatVariantCatalog", "res://tests/test_normal_combat_variant_catalog.gd", [](ClassInfo& c) {
        c.test(
            "test_world_map_view_targets_combat_field_scene",
            &TestNormalCombatVariantCatalog::test_world_map_view_targets_combat_field_scene);
        c.test(
            "test_dungeon_3d_controller_targets_combat_field_scene",
            &TestNormalCombatVariantCatalog::test_dungeon_3d_controller_targets_combat_field_scene);
        c.test(
            "test_dungeon_encounter_service_resolves_a_real_monster_when_fully_unlocked",
            &TestNormalCombatVariantCatalog::test_dungeon_encounter_service_resolves_a_real_monster_when_fully_unlocked);
        c.test(
            "test_dungeon_encounter_service_returns_null_for_not_yet_unlocked_roll",
            &TestNormalCombatVariantCatalog::test_dungeon_encounter_service_returns_null_for_not_yet_unlocked_roll);
        c.test(
            "test_dungeon_encounter_produces_11x11_combat_map",
            &TestNormalCombatVariantCatalog::test_dungeon_encounter_produces_11x11_combat_map);
        c.test(
            "test_world_encounter_produces_11x11_combat_map",
            &TestNormalCombatVariantCatalog::test_world_encounter_produces_11x11_combat_map);
        c.test(
            "test_kroloc_crypt_combat_never_transitions_to_shared_combat_field",
            &TestNormalCombatVariantCatalog::test_kroloc_crypt_combat_never_transitions_to_shared_combat_field);
        c.test(
            "test_dragon_lair_combat_never_transitions_to_shared_combat_field",
            &TestNormalCombatVariantCatalog::test_dragon_lair_combat_never_transitions_to_shared_combat_field);
    });

}  // namespace ddd
