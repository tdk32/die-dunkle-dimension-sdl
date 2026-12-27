// Uebersetzt aus tests/test_kroloc_castle_death_flow.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/death/death_cause_data.h"
#include "game/death/death_request.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_turn_processor.h"
#include "game/dungeon3d/dungeon_turn_result.h"
#include "game/dungeon3d/kroloc_crypt_combat_service.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/world_flag_catalog.h"

namespace ddd {

// DeathFlow-Anbindung fuer Burg Kroloc: Fallentod, Gift-/Hungertod (ueber
// den bereits zentral getesteten WorldTurnProcessor/DungeonTurnProcessor-
// Pfad, siehe test_dungeon_3d_turn_processor.gd) UND der neue Grafentod
// (Original K=9, Zeile 13029: "GRAF KROLOC HAT DICH GETOETET.").
class TestKrolocCastleDeathFlow : public McpTestSuite {
    DDD_CLASS(TestKrolocCastleDeathFlow, McpTestSuite)
public:
    String suite_name() override;
    void test_death_cause_monster_with_kroloc_name_matches_original_text();
    void test_crypt_death_request_uses_monster_cause_and_kroloc_source_id();
    void test_kroloc_trap_death_uses_same_cause_as_schatzhoehle();
};

String TestKrolocCastleDeathFlow::suite_name() {
    return "kroloc_castle_death_flow"_s;
}

void TestKrolocCastleDeathFlow::test_death_cause_monster_with_kroloc_name_matches_original_text() {
    String text = DeathCauseData::get_display_text(DeathCauseData::Cause::MONSTER, KrolocCryptCombatService::DISPLAY_NAME);
    assert_contains(text, "GRAF KROLOC"_s);
    assert_contains(text, "GETÖTET"_s);
}

void TestKrolocCastleDeathFlow::test_crypt_death_request_uses_monster_cause_and_kroloc_source_id() {
    // DeathRequest.source_id wird 1:1 als Anzeigename verwendet (siehe
    // scripts/death/death_service.gd/death_scene_controller.gd) --
    // belegt, dass process_crypt_attack() die richtigen Werte liefert,
    // die dungeon_3d_controller.gd an GameStateData.request_death()
    // weiterreicht.
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    Ref<WorldFlagCatalog> catalog = make<WorldFlagCatalog>();
    catalog->load_default();
    Ref<GameFlagState> flag_state = make<GameFlagState>();
    flag_state->configure(catalog);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    Ref<DungeonTurnResult> result;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        rng->set_seed(seed_value);
        Ref<CharacterData> character = make<CharacterData>();
        character->vitality = 1;
        character->attack = 0;
        character->defense = 0;
        Ref<DungeonTurnResult> attempt = processor->process_crypt_attack(state, character, flag_state, rng);
        if (attempt->is_dead) {
            result = attempt;
            break;
        }
    }
    assert_true(result != nullptr, "Setup-Fehler: kein toedlicher Grafenangriff in 200 Versuchen gefunden"_s);
    assert_eq(result->death_cause, DeathCauseData::Cause::MONSTER);
    Ref<DeathRequest> request =
        make<DeathRequest>(make<CharacterData>(), result->death_cause, KrolocCryptCombatService::DISPLAY_NAME, "dungeon_special_battle"_s);
    assert_eq(request->source_id, "GRAF KROLOC"_s);
}

// Fallentod in Burg Kroloc nutzt dieselbe zentrale Todesursache wie in der
// Schatzhoehle -- beide 3D-Dungeons teilen sich `twnm`/`twnp` Z. 5225
// (`K=4`) und Z. 13028.
//
// KORRIGIERT 2026-08-21 (Abweichung Nr. 139): hier stand
// `Cause.BURNED` mit der Begruendung "(K=4/BURNED)". Die Nummer war
// richtig, das Label nicht -- `K=4` heisst nur in `twna` "VERBRANNT", im
// Dungeon "IN EINE FALLE / GELAUFEN". Geprueft wird jetzt die REGEL
// ("beide Dungeons, eine Ursache") statt eines eingefrorenen Enumwerts.
void TestKrolocCastleDeathFlow::test_kroloc_trap_death_uses_same_cause_as_schatzhoehle() {
    assert_eq(DungeonTurnProcessor::TRAP_DEATH_CAUSE, DeathCauseData::Cause::TRAP);
    assert_eq(
        DeathCauseData::get_display_text(DungeonTurnProcessor::TRAP_DEATH_CAUSE), "IN EINE FALLE\nGELAUFEN"_s, "twnm/twnp Z. 13028"_s);
    // Und das bewegliche Pruefmass: die Lava der Weltkarte ist eine ANDERE
    // Ursache, obwohl sie im Original dieselbe Nummer traegt.
    assert_ne(DungeonTurnProcessor::TRAP_DEATH_CAUSE, DeathCauseData::Cause::BURNED, "twna Z. 533 sagt VERBRANNT, twnm Z. 13028 nicht"_s);
}

static const ClassBinder<TestKrolocCastleDeathFlow> binder_TestKrolocCastleDeathFlow(
    "TestKrolocCastleDeathFlow", "res://tests/test_kroloc_castle_death_flow.gd", [](ClassInfo& c) {
        c.test(
            "test_death_cause_monster_with_kroloc_name_matches_original_text",
            &TestKrolocCastleDeathFlow::test_death_cause_monster_with_kroloc_name_matches_original_text);
        c.test(
            "test_crypt_death_request_uses_monster_cause_and_kroloc_source_id",
            &TestKrolocCastleDeathFlow::test_crypt_death_request_uses_monster_cause_and_kroloc_source_id);
        c.test(
            "test_kroloc_trap_death_uses_same_cause_as_schatzhoehle",
            &TestKrolocCastleDeathFlow::test_kroloc_trap_death_uses_same_cause_as_schatzhoehle);
    });

}  // namespace ddd
