// Uebersetzt aus tests/test_trainer_npc_integration.gd
#include "tests/suite.h"

#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/training/trainer_catalog.h"
#include "game/training/trainer_data.h"

namespace ddd {

// Prueft, dass alle fuenf belegten Trainer korrekt mit ihren Original-
// NPC-Eintraegen in den echten Stadt-/Schloss-JSONs verknuepft sind
// (siehe docs/training_system_analysis.md, Stufe 4). Ergaenzt
// test_trainer_catalog.gd (das nur die Trainingsdaten selbst prueft) um
// die Verbindung zu tools/extract_city_maps.py-generierten NPC-Daten.
class TestTrainerNpcIntegration : public McpTestSuite {
    DDD_CLASS(TestTrainerNpcIntegration, McpTestSuite)
public:
    String suite_name() override;
    void test_ator_resolves_to_castle_fighter();
    void test_arnold_resolves_to_worthal_strongman();
    void test_questor_resolves_to_gaht_young_elf();
    void test_ueselguer_resolves_to_ackbah_wise_man();
    void test_jiovan_resolves_to_muspel_old_man();
    void test_trisdic_damraskan_mubrak_have_no_trainer_npc();
    void test_trainer_npc_positions_match_map_data();
};

String TestTrainerNpcIntegration::suite_name() {
    return "trainer_npc_integration"_s;
}

void TestTrainerNpcIntegration::test_ator_resolves_to_castle_fighter() {
    Ref<TrainerData> trainer = TrainerCatalog::get_trainer_for_npc("castle"_s, "castle_fighter_01"_s);
    assert_true(trainer != nullptr);
    assert_eq(trainer->id, "ator"_s);
}

void TestTrainerNpcIntegration::test_arnold_resolves_to_worthal_strongman() {
    Ref<TrainerData> trainer = TrainerCatalog::get_trainer_for_npc("worthal"_s, "worthal_strongman_01"_s);
    assert_true(trainer != nullptr);
    assert_eq(trainer->id, "arnold"_s);
}

void TestTrainerNpcIntegration::test_questor_resolves_to_gaht_young_elf() {
    Ref<TrainerData> trainer = TrainerCatalog::get_trainer_for_npc("gaht"_s, "gaht_young_elf_01"_s);
    assert_true(trainer != nullptr);
    assert_eq(trainer->id, "questor"_s);
}

void TestTrainerNpcIntegration::test_ueselguer_resolves_to_ackbah_wise_man() {
    Ref<TrainerData> trainer = TrainerCatalog::get_trainer_for_npc("ackbah"_s, "ackbah_wise_man_01"_s);
    assert_true(trainer != nullptr);
    assert_eq(trainer->id, "ueselguer"_s);
}

void TestTrainerNpcIntegration::test_jiovan_resolves_to_muspel_old_man() {
    Ref<TrainerData> trainer = TrainerCatalog::get_trainer_for_npc("muspel"_s, "muspel_old_man_01"_s);
    assert_true(trainer != nullptr);
    assert_eq(trainer->id, "jiovan"_s);
}

void TestTrainerNpcIntegration::test_trisdic_damraskan_mubrak_have_no_trainer_npc() {
    for (String city_id : array_of<String>({"trisdic"_s, "damraskan"_s, "mubrak"_s})) {
        Ref<CityMapLoader> loader = make<CityMapLoader>();
        Ref<CityMapData> map_data = loader->load_city(city_id);
        assert_true(map_data != nullptr, "Stadt sollte ladbar sein: %s"_s % city_id);
        for (Dictionary npc : map_data->get_npc_spawns()) {
            assert_true(
                to_string(npc.get("trainer_id"_s, ""_s)).is_empty(),
                "%s sollte keinen Trainer-NPC haben, gefunden: %s"_s % array({city_id, npc.get("npc_id"_s, ""_s)}));
        }
    }
}

void TestTrainerNpcIntegration::test_trainer_npc_positions_match_map_data() {
    Dictionary expectations = dict(
        {{"castle"_s, dict({{"npc_id"_s, "castle_fighter_01"_s}, {"x"_s, 31}, {"y"_s, 3}})},
         {"worthal"_s, dict({{"npc_id"_s, "worthal_strongman_01"_s}, {"x"_s, 9}, {"y"_s, 25}})},
         {"gaht"_s, dict({{"npc_id"_s, "gaht_young_elf_01"_s}, {"x"_s, 26}, {"y"_s, 31}})},
         {"ackbah"_s, dict({{"npc_id"_s, "ackbah_wise_man_01"_s}, {"x"_s, 13}, {"y"_s, 27}})},
         {"muspel"_s, dict({{"npc_id"_s, "muspel_old_man_01"_s}, {"x"_s, 8}, {"y"_s, 32}})}});
    for (Variant city_id : expectations.keys()) {
        Dictionary expected = expectations[city_id].to<Dictionary>();
        Ref<CityMapLoader> loader = make<CityMapLoader>();
        Ref<CityMapData> map_data = loader->load_city(city_id.to<String>());
        bool found = false;
        for (Dictionary npc : map_data->get_npc_spawns()) {
            if (to_string(npc.get("npc_id"_s, ""_s)) == to_string(expected["npc_id"_s])) {
                found = true;
                Dictionary position = npc.get("local_position"_s, Dictionary()).to<Dictionary>();
                assert_eq(to_int(position.get("x"_s, -1)), to_int(expected["x"_s]), "%s x-Position"_s % city_id);
                assert_eq(to_int(position.get("y"_s, -1)), to_int(expected["y"_s]), "%s y-Position"_s % city_id);
            }
        }
        assert_true(found, "NPC nicht gefunden: %s in %s"_s % array({expected["npc_id"_s], city_id}));
    }
}

static const ClassBinder<TestTrainerNpcIntegration> binder_TestTrainerNpcIntegration(
    "TestTrainerNpcIntegration", "res://tests/test_trainer_npc_integration.gd", [](ClassInfo& c) {
        c.test("test_ator_resolves_to_castle_fighter", &TestTrainerNpcIntegration::test_ator_resolves_to_castle_fighter);
        c.test("test_arnold_resolves_to_worthal_strongman", &TestTrainerNpcIntegration::test_arnold_resolves_to_worthal_strongman);
        c.test("test_questor_resolves_to_gaht_young_elf", &TestTrainerNpcIntegration::test_questor_resolves_to_gaht_young_elf);
        c.test("test_ueselguer_resolves_to_ackbah_wise_man", &TestTrainerNpcIntegration::test_ueselguer_resolves_to_ackbah_wise_man);
        c.test("test_jiovan_resolves_to_muspel_old_man", &TestTrainerNpcIntegration::test_jiovan_resolves_to_muspel_old_man);
        c.test(
            "test_trisdic_damraskan_mubrak_have_no_trainer_npc",
            &TestTrainerNpcIntegration::test_trisdic_damraskan_mubrak_have_no_trainer_npc);
        c.test("test_trainer_npc_positions_match_map_data", &TestTrainerNpcIntegration::test_trainer_npc_positions_match_map_data);
    });

}  // namespace ddd
