// Uebersetzt aus tests/test_innkeeper_city_integration.gd
#include "tests/suite.h"

#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/innkeepers/innkeeper_catalog.h"
#include "game/innkeepers/innkeeper_data.h"
#include "game/innkeepers/innkeeper_rule_data.h"

namespace ddd {

class TestInnkeeperCityIntegration : public McpTestSuite {
    DDD_CLASS(TestInnkeeperCityIntegration, McpTestSuite)
public:
    String suite_name() override;
    Dictionary _npc(String city_id, Vector2i position);
    void _assert_innkeeper(String city_id, Vector2i position, String npc_id, String innkeeper_id, String role = "innkeeper"_s);
    void test_trisdic_quorus_is_bound_to_original_position();
    void test_worthal_dolph_is_bound_to_original_position();
    void test_gaht_elrond_is_bound_to_original_position();
    void test_ackbah_ali_is_bound_to_original_position();
    void test_damraskan_has_exactly_one_innkeeper_and_a_drunkard();
    void test_castle_corollus_is_bound_to_original_position();
    void test_worthal_kulinarus_is_bound_to_original_position();
    void test_damraskan_talenc_is_bound_to_original_position();
    void test_muspel_osmond_is_bound_to_original_position();
    void test_mubrak_raskell_is_bound_to_original_position();
    void test_every_location_has_exactly_one_food_selling_innkeeper();
};

String TestInnkeeperCityIntegration::suite_name() {
    return "innkeeper_city_integration"_s;
}

Dictionary TestInnkeeperCityIntegration::_npc(String city_id, Vector2i position) {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city(city_id);
    assert_true(data != nullptr, "%s konnte nicht geladen werden"_s % city_id);
    return data->get_npc_at(position);
}

void TestInnkeeperCityIntegration::_assert_innkeeper(String city_id, Vector2i position, String npc_id, String innkeeper_id, String role) {
    Dictionary npc = _npc(city_id, position);
    assert_eq(to_string(npc.get("npc_id"_s, ""_s)), npc_id);
    assert_eq(to_string(npc.get("innkeeper_id"_s, ""_s)), innkeeper_id);
    assert_eq(to_string(npc.get("role"_s, ""_s)), role);
    assert_eq(to_string(npc.get("movement_type"_s, ""_s)), "static"_s);
    assert_true(truthy(npc.get("interaction_supported"_s, false)));
}

void TestInnkeeperCityIntegration::test_trisdic_quorus_is_bound_to_original_position() {
    _assert_innkeeper("trisdic"_s, Vector2i(26, 2), "trisdic_cook_01"_s, "trisdic_quorus"_s, "cook"_s);
}

void TestInnkeeperCityIntegration::test_worthal_dolph_is_bound_to_original_position() {
    _assert_innkeeper("worthal"_s, Vector2i(4, 17), "worthal_innkeeper_01"_s, "worthal_dolph"_s);
}

void TestInnkeeperCityIntegration::test_gaht_elrond_is_bound_to_original_position() {
    _assert_innkeeper("gaht"_s, Vector2i(31, 19), "gaht_innkeeper_01"_s, "gaht_elrond"_s);
}

void TestInnkeeperCityIntegration::test_ackbah_ali_is_bound_to_original_position() {
    _assert_innkeeper("ackbah"_s, Vector2i(13, 15), "ackbah_innkeeper_01"_s, "ackbah_ali"_s);
}

// Damraskan hat GENAU EINEN H=7-Gastwirt. Z. 265 (`Y>17ANDY<21`) trifft zwar
// auch die zweite Kachel 16 auf (23|19), aber Z. 267 steht dahinter und macht
// daraus den Saeufer EDIPON (H=8) -- siehe docs/damraskan_drunkard_analysis.md.
void TestInnkeeperCityIntegration::test_damraskan_has_exactly_one_innkeeper_and_a_drunkard() {
    _assert_innkeeper("damraskan"_s, Vector2i(14, 19), "damraskan_innkeeper_01"_s, "damraskan_selver"_s);
    Dictionary drunkard = _npc("damraskan"_s, Vector2i(23, 19));
    assert_eq(to_string(drunkard.get("npc_id"_s, ""_s)), "damraskan_drunkard_01"_s);
    assert_eq(to_string(drunkard.get("role"_s, ""_s)), "drunkard"_s);
    assert_eq(to_string(drunkard.get("innkeeper_id"_s, ""_s)), ""_s);
    assert_true(InnkeeperCatalog::get_innkeeper("damraskan_selver_02"_s) == nullptr);
}

void TestInnkeeperCityIntegration::test_castle_corollus_is_bound_to_original_position() {
    // ddd.twnc.prg Z. 263 (J=111 -> H=5), Z. 824 (COROLLUS), Z. 1040-1045 (ESSE).
    _assert_innkeeper("castle"_s, Vector2i(25, 5), "castle_cook_01"_s, "castle_corollus"_s, "cook"_s);
}

void TestInnkeeperCityIntegration::test_worthal_kulinarus_is_bound_to_original_position() {
    _assert_innkeeper("worthal"_s, Vector2i(5, 32), "worthal_cook_01"_s, "worthal_kulinarus"_s, "cook"_s);
}

void TestInnkeeperCityIntegration::test_damraskan_talenc_is_bound_to_original_position() {
    _assert_innkeeper("damraskan"_s, Vector2i(8, 17), "damraskan_cook_01"_s, "damraskan_talenc"_s, "cook"_s);
}

void TestInnkeeperCityIntegration::test_muspel_osmond_is_bound_to_original_position() {
    _assert_innkeeper("muspel"_s, Vector2i(5, 24), "muspel_cook_01"_s, "muspel_osmond"_s, "cook"_s);
}

void TestInnkeeperCityIntegration::test_mubrak_raskell_is_bound_to_original_position() {
    _assert_innkeeper("mubrak"_s, Vector2i(5, 19), "mubrak_cook_01"_s, "mubrak_raskell"_s, "cook"_s);
}

void TestInnkeeperCityIntegration::test_every_location_has_exactly_one_food_selling_innkeeper() {
    // H=5 (Tile 111) ist in allen acht Orten belegt; H=7 ist ortsabhaengig und nur
    // in Worthal und Damraskan ueberhaupt ein Gastwirt.
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    for (String city_id :
         array_of<String>({"castle"_s, "trisdic"_s, "worthal"_s, "gaht"_s, "ackbah"_s, "damraskan"_s, "muspel"_s, "mubrak"_s})) {
        Ref<CityMapData> data = loader->load_city(city_id);
        assert_true(data != nullptr, "%s konnte nicht geladen werden"_s % city_id);
        Int food_sellers = 0;
        for (Dictionary npc : data->get_npc_spawns()) {
            String innkeeper_id = to_string(npc.get("innkeeper_id"_s, ""_s));
            if (innkeeper_id.is_empty()) {
                continue;
            }
            Ref<InnkeeperData> innkeeper = InnkeeperCatalog::get_innkeeper(innkeeper_id);
            assert_true(innkeeper != nullptr, "Unbekannter Wirt %s in %s"_s % array({innkeeper_id, city_id}));
            for (String rule_id : innkeeper->innkeeper_rule_ids) {
                if (InnkeeperCatalog::get_rule(rule_id)->service_type == "food"_s) {
                    food_sellers += 1;
                }
            }
        }
        assert_eq(food_sellers, 1, "%s hat %d Essensverkaeufer statt 1"_s % array({city_id, food_sellers}));
    }
}

static const ClassBinder<TestInnkeeperCityIntegration> binder_TestInnkeeperCityIntegration(
    "TestInnkeeperCityIntegration", "res://tests/test_innkeeper_city_integration.gd", [](ClassInfo& c) {
        c.test(
            "test_trisdic_quorus_is_bound_to_original_position",
            &TestInnkeeperCityIntegration::test_trisdic_quorus_is_bound_to_original_position);
        c.test(
            "test_worthal_dolph_is_bound_to_original_position",
            &TestInnkeeperCityIntegration::test_worthal_dolph_is_bound_to_original_position);
        c.test(
            "test_gaht_elrond_is_bound_to_original_position",
            &TestInnkeeperCityIntegration::test_gaht_elrond_is_bound_to_original_position);
        c.test(
            "test_ackbah_ali_is_bound_to_original_position", &TestInnkeeperCityIntegration::test_ackbah_ali_is_bound_to_original_position);
        c.test(
            "test_damraskan_has_exactly_one_innkeeper_and_a_drunkard",
            &TestInnkeeperCityIntegration::test_damraskan_has_exactly_one_innkeeper_and_a_drunkard);
        c.test(
            "test_castle_corollus_is_bound_to_original_position",
            &TestInnkeeperCityIntegration::test_castle_corollus_is_bound_to_original_position);
        c.test(
            "test_worthal_kulinarus_is_bound_to_original_position",
            &TestInnkeeperCityIntegration::test_worthal_kulinarus_is_bound_to_original_position);
        c.test(
            "test_damraskan_talenc_is_bound_to_original_position",
            &TestInnkeeperCityIntegration::test_damraskan_talenc_is_bound_to_original_position);
        c.test(
            "test_muspel_osmond_is_bound_to_original_position",
            &TestInnkeeperCityIntegration::test_muspel_osmond_is_bound_to_original_position);
        c.test(
            "test_mubrak_raskell_is_bound_to_original_position",
            &TestInnkeeperCityIntegration::test_mubrak_raskell_is_bound_to_original_position);
        c.test(
            "test_every_location_has_exactly_one_food_selling_innkeeper",
            &TestInnkeeperCityIntegration::test_every_location_has_exactly_one_food_selling_innkeeper);
    });

}  // namespace ddd
