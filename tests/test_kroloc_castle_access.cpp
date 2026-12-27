// Uebersetzt aus tests/test_kroloc_castle_access.gd
#include "tests/suite.h"

#include "game/core/game_state.h"
#include "game/locations/location_registry.h"

namespace ddd {

// Zugangstests fuer Burg Kroloc (siehe
// docs/kroloc_castle_original_inventory.md Abschnitt 2/6):
// keine Zugangsvoraussetzung im Original, jederzeit betretbar sobald die
// Weltkarten-Kachel (85,116) erreicht ist.
class TestKrolocCastleAccess : public McpTestSuite {
    DDD_CLASS(TestKrolocCastleAccess, McpTestSuite)
public:
    String suite_name() override;
    void test_kroloc_castle_tile_is_implemented_at_correct_world_position();
    void test_fulgar_castle_tile_leads_to_its_own_scene();
    void test_other_y_coordinate_on_castle_tile_does_not_match_kroloc();
    void test_lookup_signature_has_no_item_or_flag_gate();
};

String TestKrolocCastleAccess::suite_name() {
    return "kroloc_castle_access"_s;
}

void TestKrolocCastleAccess::test_kroloc_castle_tile_is_implemented_at_correct_world_position() {
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(18, Vector2i(85, 116));
    assert_true(result->is_location_tile);
    assert_true(result->is_implemented);
    assert_eq(result->area_id, GameStateData::AREA_KROLOC_CASTLE);
    assert_eq(result->scene_path, "res://scenes/dungeon3d/kroloc_castle.tscn"_s);
    assert_eq(result->display_name, "Burg"_s);
}

void TestKrolocCastleAccess::test_fulgar_castle_tile_leads_to_its_own_scene() {
    // Burg Fulgar (Area 14, Weltkoordinate 108,14) war zur Zeit der
    // Kroloc-Umsetzung noch nicht implementiert; seit
    // docs/fire_castle_analysis.md Schritt 6 fuehrt die Kachel in eine
    // eigene Szene. Der Test bleibt hier stehen, weil er die Abgrenzung
    // zwischen den beiden Kachel-18-Vorkommen absichert.
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(18, Vector2i(108, 14));
    assert_true(result->is_location_tile);
    assert_true(result->is_implemented);
    assert_eq(result->area_id, GameStateData::AREA_FIRE_CASTLE);
    assert_eq(result->scene_path, "res://scenes/locations/fire_castle.tscn"_s);
}

void TestKrolocCastleAccess::test_other_y_coordinate_on_castle_tile_does_not_match_kroloc() {
    // Nur die exakte Weltkoordinate Y=116 identifiziert Burg Kroloc (siehe
    // ddd.twna.prg Zeile 407: `POKE2,14-(PEEK(49155)=116)` -- in BASIC ist
    // ein wahrer Vergleich -1, also 15 bei Y=116 und sonst 14). Jede andere
    // Kachel 18 fuehrt nach Burg Fulgar (Area 14), seit dessen Umsetzung
    // ebenfalls implementiert.
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(18, Vector2i(85, 50));
    assert_eq(result->area_id, GameStateData::AREA_FIRE_CASTLE);
    assert_ne(result->scene_path, "res://scenes/dungeon3d/kroloc_castle.tscn"_s);
}

// Original-Befund (Inventaranalyse Abschnitt 6): keine Item-/Flag-Pruefung
// im Treiber selbst -- LookupResult haengt ausschliesslich von Tile-ID und
// Weltkoordinate ab, nie von Charakterzustand. Test dokumentiert diesen
// Negativbefund explizit (kein zusaetzlicher Parameter existiert, den man
// "vergessen" koennte).
void TestKrolocCastleAccess::test_lookup_signature_has_no_item_or_flag_gate() {
    Ref<LocationRegistry::LookupResult> result_a = LocationRegistry::lookup(18, Vector2i(85, 116));
    Ref<LocationRegistry::LookupResult> result_b = LocationRegistry::lookup(18, Vector2i(85, 116));
    assert_eq(result_a->is_implemented, result_b->is_implemented);
    assert_eq(result_a->scene_path, result_b->scene_path);
}

static const ClassBinder<TestKrolocCastleAccess> binder_TestKrolocCastleAccess(
    "TestKrolocCastleAccess", "res://tests/test_kroloc_castle_access.gd", [](ClassInfo& c) {
        c.test(
            "test_kroloc_castle_tile_is_implemented_at_correct_world_position",
            &TestKrolocCastleAccess::test_kroloc_castle_tile_is_implemented_at_correct_world_position);
        c.test("test_fulgar_castle_tile_leads_to_its_own_scene", &TestKrolocCastleAccess::test_fulgar_castle_tile_leads_to_its_own_scene);
        c.test(
            "test_other_y_coordinate_on_castle_tile_does_not_match_kroloc",
            &TestKrolocCastleAccess::test_other_y_coordinate_on_castle_tile_does_not_match_kroloc);
        c.test("test_lookup_signature_has_no_item_or_flag_gate", &TestKrolocCastleAccess::test_lookup_signature_has_no_item_or_flag_gate);
    });

}  // namespace ddd
