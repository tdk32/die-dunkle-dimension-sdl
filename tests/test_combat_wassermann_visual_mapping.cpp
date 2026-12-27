// Uebersetzt aus tests/test_combat_wassermann_visual_mapping.gd
#include "tests/suite.h"

#include "game/combat/combat_actor_catalog.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_state.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft die WASSERMANN-Grafikaufloesung im Kampf (Stufe 9, siehe
// docs/combat_visual_five_issue_reproduction.md Punkt D/E): vor der
// Korrektur fehlte der project_encounter_mapping-Eintrag, wodurch
// CombatActorCatalog auf den absichtlich als Magenta/Schwarz-Schachbrett
// gestalteten Debug-Platzhalter zurueckfiel -- das war der eigentliche,
// in der Vorsitzung als "TERRAIN_WATER_SHOAL fehlende Textur" fehlgedeutete
// Befund.
class TestCombatWassermannVisualMapping : public McpTestSuite {
    DDD_CLASS(TestCombatWassermannVisualMapping, McpTestSuite)
public:
    String suite_name() override;
    void test_wassermann_resolves_to_real_graphic();
    void test_wassermann_graphic_matches_existing_actor_entry();
    void test_combat_state_builds_wassermann_enemy_with_real_graphic();
};

String TestCombatWassermannVisualMapping::suite_name() {
    return "combat_wassermann_visual_mapping"_s;
}

// CombatActorCatalog.get_actor_for_project_encounter("Wassermann") liefert
// jetzt die echte WASSERMANN-Grafik (original_graphic_id=33), nicht den
// Platzhalter.
void TestCombatWassermannVisualMapping::test_wassermann_resolves_to_real_graphic() {
    Dictionary actor = CombatActorCatalog::get_actor_for_project_encounter("Wassermann"_s);
    assert_false(actor.is_empty(), "Wassermann muss eine Kampfgrafik aufloesen"_s);
    assert_eq(to_int(actor["original_graphic_id"_s]), 33);
    assert_eq(to_string(actor["original_name"_s]), "WASSERMANN"_s);
    assert_eq(to_string(actor["confidence"_s]), "confirmed"_s);
    assert_false(truthy(actor.get("is_debug_placeholder"_s, false)));
}

// Der Atlas-Eintrag fuer die WASSERMANN-Grafik ist derselbe wie der
// bereits vorhandene, unabhaengig extrahierte Eintrag (monster_01,
// original_enemy_id=1) -- Katalogergaenzung nutzt vorhandene Daten,
// erfindet keine neue Grafik.
void TestCombatWassermannVisualMapping::test_wassermann_graphic_matches_existing_actor_entry() {
    Dictionary actor = CombatActorCatalog::get_actor_by_graphic_id(33);
    assert_false(actor.is_empty());
    assert_eq(to_string(actor["actor_id"_s]), "monster_01"_s);
    assert_eq(to_int(actor["original_enemy_id"_s]), 1);
    Dictionary resolved = CombatActorCatalog::get_actor_for_project_encounter("Wassermann"_s);
    assert_eq(to_string(resolved["actor_id"_s]), to_string(actor["actor_id"_s]));
}

// End-zu-End ueber CombatState._build_enemy_actors(): ein Wassermann-
// Kampf erzeugt einen Gegner-Akteur mit der echten Grafik-ID, nicht dem
// Platzhalter-Sentinelwert -1.
void TestCombatWassermannVisualMapping::test_combat_state_builds_wassermann_enemy_with_real_graphic() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("wassermann_visual_test"_s);
    encounter->enemy_name = "Wassermann"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_GRASSLAND;
    encounter->world_position = Vector2i(58, 84);
    encounter->player_level = 1;
    Ref<CombatState> combat = make<CombatState>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(3);
    combat->initialize_from_encounter(encounter, rng);
    assert_true(combat->is_ready());
    assert_eq(combat->enemy_actors.size(), 1);
    Ref<CombatActorState> enemy = combat->enemy_actors[0];
    assert_eq(enemy->graphic_id, 33);
    assert_false(truthy(enemy->metadata.get("is_debug_placeholder"_s, false)));
    assert_eq(combat->map_data->map_variant_id, "water"_s);
}

static const ClassBinder<TestCombatWassermannVisualMapping> binder_TestCombatWassermannVisualMapping(
    "TestCombatWassermannVisualMapping", "res://tests/test_combat_wassermann_visual_mapping.gd", [](ClassInfo& c) {
        c.test("test_wassermann_resolves_to_real_graphic", &TestCombatWassermannVisualMapping::test_wassermann_resolves_to_real_graphic);
        c.test(
            "test_wassermann_graphic_matches_existing_actor_entry",
            &TestCombatWassermannVisualMapping::test_wassermann_graphic_matches_existing_actor_entry);
        c.test(
            "test_combat_state_builds_wassermann_enemy_with_real_graphic",
            &TestCombatWassermannVisualMapping::test_combat_state_builds_wassermann_enemy_with_real_graphic);
    });

}  // namespace ddd
