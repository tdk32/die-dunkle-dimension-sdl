// Uebersetzt aus tests/test_healer_npc_integration.gd
#include "tests/suite.h"

#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/healing/healer_catalog.h"
#include "game/healing/healer_data.h"

namespace ddd {

// Prueft, dass alle acht belegten Heiler korrekt mit ihren Original-NPC-
// Eintraegen in den echten Stadt-/Schloss-JSONs verknuepft sind (siehe
// docs/healing_system_analysis.md, Stufe 4). Ergaenzt test_healer_catalog.gd
// (das nur die Heilerdaten selbst prueft) um die Verbindung zu
// tools/extract_city_maps.py-generierten NPC-Daten.
class TestHealerNpcIntegration : public McpTestSuite {
    DDD_CLASS(TestHealerNpcIntegration, McpTestSuite)
public:
    String suite_name() override;
    void test_all_eight_healers_resolve_to_their_city_npc();
    void test_healer_npc_positions_match_map_data();
    void test_healer_npc_dict_carries_healer_id_field();
};

String TestHealerNpcIntegration::suite_name() {
    return "healer_npc_integration"_s;
}

void TestHealerNpcIntegration::test_all_eight_healers_resolve_to_their_city_npc() {
    Dictionary expectations = dict(
        {{"hypochondrius"_s, dict({{"city_id"_s, "castle"_s}, {"npc_id"_s, "castle_healer_01"_s}, {"x"_s, 24}, {"y"_s, 30}})},
         {"simulantus"_s, dict({{"city_id"_s, "trisdic"_s}, {"npc_id"_s, "trisdic_healer_01"_s}, {"x"_s, 30}, {"y"_s, 36}})},
         {"appendicus"_s, dict({{"city_id"_s, "worthal"_s}, {"npc_id"_s, "worthal_healer_01"_s}, {"x"_s, 29}, {"y"_s, 32}})},
         {"apothekus"_s, dict({{"city_id"_s, "gaht"_s}, {"npc_id"_s, "gaht_healer_01"_s}, {"x"_s, 4}, {"y"_s, 18}})},
         {"infarktus"_s, dict({{"city_id"_s, "ackbah"_s}, {"npc_id"_s, "ackbah_healer_01"_s}, {"x"_s, 8}, {"y"_s, 24}})},
         {"exitus"_s, dict({{"city_id"_s, "damraskan"_s}, {"npc_id"_s, "damraskan_healer_01"_s}, {"x"_s, 3}, {"y"_s, 28}})},
         {"virus"_s, dict({{"city_id"_s, "muspel"_s}, {"npc_id"_s, "muspel_healer_01"_s}, {"x"_s, 28}, {"y"_s, 24}})},
         {"krummfus"_s, dict({{"city_id"_s, "mubrak"_s}, {"npc_id"_s, "mubrak_healer_01"_s}, {"x"_s, 32}, {"y"_s, 18}})}});
    for (Variant healer_id : expectations.keys()) {
        Dictionary expected = expectations[healer_id].to<Dictionary>();
        Ref<HealerData> healer = HealerCatalog::get_healer_for_npc(to_string(expected["city_id"_s]), to_string(expected["npc_id"_s]));
        assert_true(healer != nullptr, "Heiler nicht aufloesbar: %s"_s % healer_id);
        assert_eq(healer->id, healer_id);
    }
}

void TestHealerNpcIntegration::test_healer_npc_positions_match_map_data() {
    Dictionary expectations = dict(
        {{"castle"_s, dict({{"npc_id"_s, "castle_healer_01"_s}, {"x"_s, 24}, {"y"_s, 30}})},
         {"trisdic"_s, dict({{"npc_id"_s, "trisdic_healer_01"_s}, {"x"_s, 30}, {"y"_s, 36}})},
         {"worthal"_s, dict({{"npc_id"_s, "worthal_healer_01"_s}, {"x"_s, 29}, {"y"_s, 32}})},
         {"gaht"_s, dict({{"npc_id"_s, "gaht_healer_01"_s}, {"x"_s, 4}, {"y"_s, 18}})},
         {"ackbah"_s, dict({{"npc_id"_s, "ackbah_healer_01"_s}, {"x"_s, 8}, {"y"_s, 24}})},
         {"damraskan"_s, dict({{"npc_id"_s, "damraskan_healer_01"_s}, {"x"_s, 3}, {"y"_s, 28}})},
         {"muspel"_s, dict({{"npc_id"_s, "muspel_healer_01"_s}, {"x"_s, 28}, {"y"_s, 24}})},
         {"mubrak"_s, dict({{"npc_id"_s, "mubrak_healer_01"_s}, {"x"_s, 32}, {"y"_s, 18}})}});
    for (Variant city_id : expectations.keys()) {
        Dictionary expected = expectations[city_id].to<Dictionary>();
        Ref<CityMapLoader> loader = make<CityMapLoader>();
        Ref<CityMapData> map_data = loader->load_city(city_id.to<String>());
        assert_true(map_data != nullptr, "Stadt sollte ladbar sein: %s"_s % city_id);
        bool found = false;
        for (Dictionary npc : map_data->get_npc_spawns()) {
            if (to_string(npc.get("npc_id"_s, ""_s)) == to_string(expected["npc_id"_s])) {
                found = true;
                Dictionary position = npc.get("local_position"_s, Dictionary()).to<Dictionary>();
                assert_eq(to_int(position.get("x"_s, -1)), to_int(expected["x"_s]), "%s x-Position"_s % city_id);
                assert_eq(to_int(position.get("y"_s, -1)), to_int(expected["y"_s]), "%s y-Position"_s % city_id);
                assert_true(
                    truthy(npc.get("interaction_supported"_s, false)), "%s Heiler sollte interaction_supported=true haben"_s % city_id);
            }
        }
        assert_true(found, "NPC nicht gefunden: %s in %s"_s % array({expected["npc_id"_s], city_id}));
    }
}

void TestHealerNpcIntegration::test_healer_npc_dict_carries_healer_id_field() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    Ref<CityMapData> map_data = loader->load_city("trisdic"_s);
    bool found = false;
    for (Dictionary npc : map_data->get_npc_spawns()) {
        if (to_string(npc.get("npc_id"_s, ""_s)) == "trisdic_healer_01"_s) {
            found = true;
            assert_eq(to_string(npc.get("healer_id"_s, ""_s)), "simulantus"_s);
        }
    }
    assert_true(found);
}

static const ClassBinder<TestHealerNpcIntegration> binder_TestHealerNpcIntegration(
    "TestHealerNpcIntegration", "res://tests/test_healer_npc_integration.gd", [](ClassInfo& c) {
        c.test(
            "test_all_eight_healers_resolve_to_their_city_npc",
            &TestHealerNpcIntegration::test_all_eight_healers_resolve_to_their_city_npc);
        c.test("test_healer_npc_positions_match_map_data", &TestHealerNpcIntegration::test_healer_npc_positions_match_map_data);
        c.test("test_healer_npc_dict_carries_healer_id_field", &TestHealerNpcIntegration::test_healer_npc_dict_carries_healer_id_field);
    });

}  // namespace ddd
