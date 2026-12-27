// Uebersetzt aus tests/test_astral_maximum_single_writer.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/kings/king_catalog.h"
#include "game/kings/king_conversation.h"
#include "game/kings/king_level_up_result.h"
#include "game/progression/progression_service.h"

namespace ddd {

// Wer im Original das Astralmaximum erhoeht -- und wer nicht
// (Abweichung Nr. 121).
//
// Das Astralmaximum liegt in `49236`/`49237`. Ein Durchlauf durch alle
// achtzehn detokenisierten Treiber findet dafuer genau EINEN
// Schreibzugriff im ganzen Spiel:
//
//     ddd.twnb.prg Z. 1000  POKE49237,J/256:POKE49236,J-256*PEEK(49237)
//
// Das ist Cerfax in der Druidenhuette ("Empfaenglichkeit fuer Magie"). Alle
// anderen 20 Fundstellen sind `PEEK` -- die Statuszeile (`twna` Z. 466) und
// die Statusanzeige-Unterroutine Z. 10006, die in jedem Treiber steht.
//
// Der Koenigs-Levelaufstieg (`ddd.twnc.prg`, CASIODORUS REX) schreibt es
// NICHT. Das Handbuch (Zeilen 313-324) sagt zwar, die Maxima stiegen "mit
// jeder Stufe", aber der Code tut es nur fuer die Vitalitaet
// (`54 + 45 * level`); die Astralenergie laesst er unberuehrt -- siehe
// `docs/king_level_up_analysis.md`.
//
// Bis zum 2026-08-21 stand an fuenf Stellen im Projekt das Gegenteil: das
// Astralmaximum steige "ausschliesslich ueber den noch nicht
// implementierten Koenig-NPC". Beide Haelften des Satzes waren falsch.
class TestAstralMaximumSingleWriter : public McpTestSuite {
    DDD_CLASS(TestAstralMaximumSingleWriter, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character(Int level, Int experience);
    void test_the_king_never_touches_the_astral_maximum();
    void test_cerfax_is_the_one_place_that_does_change_it();
    void test_the_king_does_apply_the_documented_increases();
    void test_the_king_conversation_is_the_production_caller();
};

String TestAstralMaximumSingleWriter::suite_name() {
    return "astral_maximum_single_writer"_s;
}

Ref<CharacterData> TestAstralMaximumSingleWriter::_character(Int level, Int experience) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = level;
    character->experience = experience;
    character->vitality_max = 99;
    character->vitality = 40;
    character->attack = 10;
    character->defense = 10;
    character->strength = 10;
    character->dexterity = 10;
    character->intelligence = 10;
    character->charisma = 10;
    return character;
}

// Die Regel. Anders als der bestehende Test in `progression_service` faengt
// der Charakter hier mit einem Astralmaximum von 74 an (dem Wert, den
// Cerfax auf Stufe 1 setzt) und steigt DREI Stufen auf einmal. Ein
// Startwert von 0 wuerde jede multiplikative Regel unsichtbar machen, ein
// einzelner Aufstieg jede Regel, die sich erst ab der zweiten Stufe zeigt.
void TestAstralMaximumSingleWriter::test_the_king_never_touches_the_astral_maximum() {
    Ref<CharacterData> character = _character(1, 600);
    character->astral_energy_max = 74;
    character->astral_energy = 30;
    Ref<KingData> king = KingCatalog::get_king("casiodorus_rex"_s);
    Ref<KingLevelUpResult> result = ProgressionService::apply_level_up_at_king(character, king);
    assert_true(result->success, "der Aufstieg muss stattfinden, sonst misst der Test nichts"_s);
    assert_eq(result->levels_applied, 3);
    assert_eq(character->astral_energy_max, 74, "Koenig hat das Astralmaximum veraendert"_s);
    assert_eq(character->astral_energy, 30, "Koenig hat die Astralenergie veraendert"_s);
}

// Bewegliches Pruefmass zum Test darueber. Wer das Astralmaximum pauschal
// einfriert, bekaeme den Test oben ebenfalls gruen -- und Cerfax kaputt.
// `raise_magic_receptivity()` ist der Port von `twnb` Z. 1000-1006: es
// SETZT das Maximum (nicht: erhoeht es) und laedt die aktuellen Punkte in
// einem Zug voll auf (Z. 1004/1006 kopieren das neue Maximum hinein).
void TestAstralMaximumSingleWriter::test_cerfax_is_the_one_place_that_does_change_it() {
    Ref<GameStateData> state = make<GameStateData>();
    state->character = _character(1, 0);
    state->character->astral_energy_max = 0;
    state->character->astral_energy = 0;
    state->raise_magic_receptivity(74);
    assert_eq(state->character->astral_energy_max, 74);
    assert_eq(state->character->astral_energy, 74, "Z. 1004/1006 laden voll auf"_s);
}

// Der Aufstieg selbst wendet sehr wohl etwas an -- auch das stand fuenfmal
// falsch im Projekt ("existiert nur als vorbereiteter Debugweg und wendet
// NICHTS an"). Belegt in `docs/king_level_up_analysis.md`: neue
// Maximalvitalitaet `54 + 45 * level`, ein Kampf- und zwei allgemeine
// Trainingspunkte je Stufe, aktuelle Vitalitaet bleibt stehen.
void TestAstralMaximumSingleWriter::test_the_king_does_apply_the_documented_increases() {
    Ref<CharacterData> character = _character(1, 600);
    character->astral_energy_max = 74;
    Ref<KingData> king = KingCatalog::get_king("casiodorus_rex"_s);
    Ref<KingLevelUpResult> result = ProgressionService::apply_level_up_at_king(character, king);
    assert_true(result->success);
    assert_eq(character->level, 4);
    assert_eq(character->vitality_max, 54 + Int(45) * 4);
    assert_eq(character->vitality, 40, "aktuelle Vitalitaet wird nicht aufgefuellt"_s);
    assert_eq(character->pending_combat_training_points, 3);
    assert_eq(character->pending_attribute_training_points, 6);
}

// Und er ist verdrahtet, nicht "kuenftig": `KingConversation` ruft ihn im
// Gespraech. Ohne diesen Test bliebe "reiner Debugweg" eine Behauptung,
// die niemand widerlegt.
void TestAstralMaximumSingleWriter::test_the_king_conversation_is_the_production_caller() {
    Ref<KingConversation> conversation = make<KingConversation>();
    assert_true(
        conversation->has_method("handle_keyword"_s) || conversation->has_method("start"_s),
        "KingConversation hat keinen Einstiegspunkt mehr"_s);
    String source = FileAccess::get_file_as_string("res://scripts/kings/king_conversation.gd"_s);
    assert_true(
        source.contains("ProgressionService.apply_level_up_at_king("_s),
        "KingConversation ruft den Aufstieg nicht mehr -- ist er wieder ein Debugweg?"_s);
}

static const ClassBinder<TestAstralMaximumSingleWriter> binder_TestAstralMaximumSingleWriter(
    "TestAstralMaximumSingleWriter", "res://tests/test_astral_maximum_single_writer.gd", [](ClassInfo& c) {
        c.test(
            "test_the_king_never_touches_the_astral_maximum",
            &TestAstralMaximumSingleWriter::test_the_king_never_touches_the_astral_maximum);
        c.test(
            "test_cerfax_is_the_one_place_that_does_change_it",
            &TestAstralMaximumSingleWriter::test_cerfax_is_the_one_place_that_does_change_it);
        c.test(
            "test_the_king_does_apply_the_documented_increases",
            &TestAstralMaximumSingleWriter::test_the_king_does_apply_the_documented_increases);
        c.test(
            "test_the_king_conversation_is_the_production_caller",
            &TestAstralMaximumSingleWriter::test_the_king_conversation_is_the_production_caller);
    });

}  // namespace ddd
