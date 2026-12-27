// Uebersetzt aus tests/test_progression_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/kings/king_catalog.h"
#include "game/kings/king_data.h"
#include "game/kings/king_level_up_request.h"
#include "game/kings/king_level_up_result.h"
#include "game/progression/experience_result.h"
#include "game/progression/progression_catalog.h"
#include "game/progression/progression_data.h"
#include "game/progression/progression_service.h"
#include "game/training/trainable_stat.h"
#include "game/training/trainer_catalog.h"
#include "game/training/training_rule_data.h"

namespace ddd {

// Prueft ProgressionData/ProgressionCatalog/ProgressionService (siehe
// docs/progression_system_analysis.md). Produktionsweg (grant_experience())
// veraendert ausschliesslich `experience` -- niemals `level`, Maxima oder
// Attribute (Abschnitt 3). apply_level_up_at_king() bildet den belegten
// Koenigsaufstieg nach (docs/king_level_up_analysis.md, `ddd.twnc.prg`,
// CASIODORUS REX) und wird von KingConversation im Gespraech gerufen.
//
// KORRIGIERT 2026-08-21 (Abweichung Nr. 121): hier stand "ein reiner
// Debug-/Vorbereitungsweg OHNE ORIGINALVORBILD ... nicht als Beleg fuer
// Originalverhalten". Das Originalvorbild gibt es; die Astralregel dagegen
// gehoert nicht zum Koenig -- siehe tests/test_astral_maximum_single_writer.gd.
class TestProgressionService : public McpTestSuite {
    DDD_CLASS(TestProgressionService, McpTestSuite)
public:
    // --- Die Rangtabelle (Abweichung Nr. 131) ---

    // `ddd.twnc.prg` Z. 50000-50003, in Z. 4 ueber `DIMR$(21)` eingelesen. Die
    // `DATA`-Zeilen sind unquotiert, tragen die PETSCII-Bytes aber wie ein
    // Stringliteral -- `F[HNRICHS` ist `0x5B` = Ä.
    static const TypedArray<String>& ORIGINAL_RANKS();

    String suite_name() override;
    Ref<CharacterData> _character(Int level = 1, Int experience = 0);
    void test_threshold_for_level_one_is_zero();
    void test_threshold_matches_manual_anchors();
    void test_formula_verified_against_all_anchors();
    void test_max_level_is_21();
    void test_invalid_level_is_clamped();
    void test_next_level_threshold_is_minus_one_at_max_level();
    void test_level_for_experience_exact_boundaries();
    void test_level_for_experience_spans_multiple_thresholds();
    void test_the_manual_cap_of_18_now_holds_for_every_rule();
    void test_the_threshold_formula_matches_the_original_loop();
    void test_can_level_up_false_below_threshold();
    void test_can_level_up_true_at_threshold();
    void test_available_level_ups_counts_multiple_crossed_thresholds();
    void test_available_level_ups_never_negative_when_level_already_ahead();
    void test_available_level_ups_capped_at_max_level();
    void test_grant_positive_experience();
    void test_grant_zero_experience_is_applied_without_change();
    void test_grant_negative_experience_is_rejected();
    void test_grant_experience_from_multiple_enemies_accumulates();
    void test_grant_experience_caps_at_original_maximum();
    void test_grant_experience_never_changes_level();
    void test_grant_experience_never_changes_vitality_astral_or_attributes();
    void test_grant_experience_below_threshold_reports_no_level_up();
    void test_grant_experience_at_threshold_reports_level_up_available();
    void test_grant_experience_reports_multiple_available_level_ups();
    void test_grant_experience_reports_reached_max_level_without_changing_level();
    void test_apply_level_up_at_king_rejects_below_threshold();
    void test_apply_level_up_at_king_at_exact_threshold();
    void test_apply_level_up_at_king_applies_all_available_levels();
    void test_apply_level_up_at_king_max_level_rejects_without_change();
    void test_apply_level_up_at_king_rejects_wrong_request_atomically();
    void test_every_rank_matches_the_original_data_table();
    void test_no_rank_carries_the_ascii_transcription();
    void test_exactly_one_rule_feeds_the_combat_training_points();
    void test_exactly_one_rule_feeds_the_attribute_points_and_it_gives_two();
    Array _rules_from_data();
};

String TestProgressionService::suite_name() {
    return "progression_service"_s;
}

Ref<CharacterData> TestProgressionService::_character(Int level, Int experience) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = level;
    character->experience = experience;
    character->vitality_max = 99;
    character->astral_energy_max = 0;
    character->attack = 10;
    character->defense = 10;
    character->strength = 10;
    character->dexterity = 10;
    character->intelligence = 10;
    character->charisma = 10;
    return character;
}

// --- ProgressionData/ProgressionCatalog: Schwellen ---

void TestProgressionService::test_threshold_for_level_one_is_zero() {
    assert_eq(ProgressionCatalog::get_threshold_for_level(1), 0);
}

void TestProgressionService::test_threshold_matches_manual_anchors() {
    assert_eq(ProgressionCatalog::get_threshold_for_level(2), 100, "erste Befoerderung bei 100 (Handbuch Z. 313-314)"_s);
    assert_eq(ProgressionCatalog::get_threshold_for_level(3), 300, "zweite Befoerderung bei 300"_s);
    assert_eq(ProgressionCatalog::get_threshold_for_level(4), 600, "dritte Befoerderung bei 600"_s);
    assert_eq(ProgressionCatalog::get_threshold_for_level(21), 21000, "letzte Befoerderung bei 21000"_s);
}

void TestProgressionService::test_formula_verified_against_all_anchors() {
    assert_true(ProgressionData::verify_formula_against_anchors());
}

void TestProgressionService::test_max_level_is_21() {
    assert_eq(ProgressionCatalog::get_max_level(), 21);
    assert_true(ProgressionCatalog::is_max_level(21));
    assert_false(ProgressionCatalog::is_max_level(20));
}

void TestProgressionService::test_invalid_level_is_clamped() {
    assert_eq(ProgressionCatalog::get_threshold_for_level(0), 0, "Stufe < 1 wird auf Stufe 1 begrenzt"_s);
    assert_eq(ProgressionCatalog::get_threshold_for_level(-5), 0);
    assert_eq(ProgressionCatalog::get_threshold_for_level(999), 21000, "Stufe > Maximalstufe wird begrenzt"_s);
}

void TestProgressionService::test_next_level_threshold_is_minus_one_at_max_level() {
    assert_eq(ProgressionCatalog::get_next_level_threshold(21), -1);
    assert_eq(ProgressionCatalog::get_next_level_threshold(1), 100);
}

void TestProgressionService::test_level_for_experience_exact_boundaries() {
    assert_eq(ProgressionCatalog::get_level_for_experience(99), 1, "knapp unter der Schwelle bleibt Stufe 1"_s);
    assert_eq(ProgressionCatalog::get_level_for_experience(100), 2, "genau auf der Schwelle steigt die theoretisch erreichbare Stufe"_s);
    assert_eq(ProgressionCatalog::get_level_for_experience(299), 2);
    assert_eq(ProgressionCatalog::get_level_for_experience(300), 3);
}

void TestProgressionService::test_level_for_experience_spans_multiple_thresholds() {
    assert_eq(ProgressionCatalog::get_level_for_experience(21000), 21, "grosser Sprung ueber mehrere Schwellen hinweg"_s);
    assert_eq(ProgressionCatalog::get_level_for_experience(999999), 21, "ueber der Maximalstufe bleibt es bei 21"_s);
}

// Abweichung Nr. 143. Bis zum 2026-08-21 hiess dieser Test
// `test_attribute_cap_is_18_but_unused_by_any_code_path` mit der
// Begruendung "wird aktuell von keiner Steigerung angewendet, da es keine
// gibt". Es gibt sie: sechs Trainingsregeln, jede mit Originalzeile.
//
// Der Handbuchwert 18 gilt seit dem 2026-08-23 auch fuer die Parade: die
// Referenzauflage deckelt sie in `twnc` Z. 1082 (`IFJ=17GOTO1078`) eine
// Stufe frueher als die Attacke, die G64 schreibt dort `IFJ=18`. Nach der
// Projektregel (AGENTS.md) folgt der Port der G64 -- Handbuch und Code
// sagen damit dasselbe.
void TestProgressionService::test_the_manual_cap_of_18_now_holds_for_every_rule() {
    assert_eq(ProgressionCatalog::get_attribute_cap(), 18, "manual.md Z. 322"_s);
    Dictionary caps;
    for (Ref<TrainingRuleData> rule : TrainerCatalog::get_all_rules()) {
        caps.set(rule->target_stat, rule->maximum_value);
    }
    assert_gt(caps.size(), 4, "nur %d Trainingsregeln gefunden"_s % caps.size());
    assert_eq(to_int(caps.get(TrainableStat::Stat::PARRY, -1)), 18, "G64 twnc Z. 1082 IFJ=18"_s);
    assert_eq(to_int(caps.get(TrainableStat::Stat::ATTACK, -1)), 18, "twnc Z. 1077 IFJ<18"_s);
    // Bewegliches Pruefmass: kein Deckel liegt mehr unter dem Handbuchwert.
    for (Variant stat : caps.keys()) {
        assert_eq(to_int(caps[stat]), ProgressionCatalog::get_attribute_cap(), "Deckel %s weicht vom Handbuchwert ab"_s % stat);
    }
}

// Abweichung Nr. 143, zweiter Teil: die Schwellenformel hat sehr wohl eine
// Codebestaetigung. `twnc` Z. 1205 rechnet sie Schritt fuer Schritt aus:
//
//     1205 J=0:FORI=1TOSU:J=J+100*I:NEXT:IFEF<JGOTO1222
//
// Der Kommentar an THRESHOLD_ANCHORS behauptete bis zum 2026-08-21 "Keine
// Codebestaetigung, nur Handbuch-Herleitung".
void TestProgressionService::test_the_threshold_formula_matches_the_original_loop() {
    for (Int level = 2, level_end = ProgressionData::MAX_LEVEL + 1; level < level_end; ++level) {
        Int summed = 0;
        // `FORI=1TOSU` mit SU = der Stufe VOR dem Aufstieg.
        for (Int i = 1, i_end = level; i < i_end; ++i) {
            summed += 100 * i;
        }
        assert_eq(ProgressionCatalog::get_threshold_for_level(level), summed, "Stufe %d: Z. 1205 summiert %d"_s % array({level, summed}));
    }
}

// --- ProgressionCatalog: Aufstiegserkennung (liest, veraendert nie CharacterData) ---

void TestProgressionService::test_can_level_up_false_below_threshold() {
    Ref<CharacterData> character = _character(1, 99);
    assert_false(ProgressionCatalog::can_level_up(character));
    assert_eq(ProgressionCatalog::get_available_level_ups(character), 0);
}

void TestProgressionService::test_can_level_up_true_at_threshold() {
    Ref<CharacterData> character = _character(1, 100);
    assert_true(ProgressionCatalog::can_level_up(character));
    assert_eq(ProgressionCatalog::get_available_level_ups(character), 1);
}

void TestProgressionService::test_available_level_ups_counts_multiple_crossed_thresholds() {
    Ref<CharacterData> character = _character(1, 300);
    assert_eq(
        ProgressionCatalog::get_available_level_ups(character), 2,
        "300 Punkte ueberspringen Stufe 2 direkt auf Stufe 3 -- zwei Aufstiege verfuegbar"_s);
}

void TestProgressionService::test_available_level_ups_never_negative_when_level_already_ahead() {
    // Kann im normalen Spiel nicht vorkommen (level aendert sich nur beim
    // Koenig), Randfallabsicherung fuer die Berechnung selbst.
    Ref<CharacterData> character = _character(5, 0);
    assert_eq(ProgressionCatalog::get_available_level_ups(character), 0);
}

void TestProgressionService::test_available_level_ups_capped_at_max_level() {
    Ref<CharacterData> character = _character(1, 999999);
    assert_eq(ProgressionCatalog::get_available_level_ups(character), 20, "Stufe 1 bis Maximalstufe 21 sind 20 theoretische Aufstiege"_s);
}

// --- ProgressionService.grant_experience(): Erfahrung ---

void TestProgressionService::test_grant_positive_experience() {
    Ref<CharacterData> character = _character();
    Ref<ExperienceResult> result = ProgressionService::grant_experience(character, 50);
    assert_true(result->applied);
    assert_eq(character->experience, 50);
    assert_eq(result->experience_gained, 50);
}

void TestProgressionService::test_grant_zero_experience_is_applied_without_change() {
    Ref<CharacterData> character = _character();
    Ref<ExperienceResult> result = ProgressionService::grant_experience(character, 0);
    assert_true(result->applied);
    assert_eq(character->experience, 0);
}

void TestProgressionService::test_grant_negative_experience_is_rejected() {
    Ref<CharacterData> character = _character();
    Ref<ExperienceResult> result = ProgressionService::grant_experience(character, -10);
    assert_false(result->applied);
    assert_eq(character->experience, 0, "abgelehnte Gutschrift darf CharacterData nicht veraendern"_s);
}

void TestProgressionService::test_grant_experience_from_multiple_enemies_accumulates() {
    Ref<CharacterData> character = _character();
    ProgressionService::grant_experience(character, 12);
    ProgressionService::grant_experience(character, 12);
    ProgressionService::grant_experience(character, 12);
    assert_eq(character->experience, 36);
}

void TestProgressionService::test_grant_experience_caps_at_original_maximum() {
    Ref<CharacterData> character = _character(21, 999990);
    Ref<ExperienceResult> result = ProgressionService::grant_experience(character, 50);
    assert_eq(character->experience, 999999, "Original deckelt EF auf 999999"_s);
    assert_eq(result->experience_after, 999999);
}

// --- ProgressionService.grant_experience(): Stufenaufstieg wird NUR erkannt, nie angewendet ---

void TestProgressionService::test_grant_experience_never_changes_level() {
    Ref<CharacterData> character = _character(1, 0);
    ProgressionService::grant_experience(character, 21000);
    assert_eq(character->level, 1, "grant_experience() darf CharacterData.level niemals veraendern (Koenig-Gate)"_s);
}

void TestProgressionService::test_grant_experience_never_changes_vitality_astral_or_attributes() {
    Ref<CharacterData> character = _character(1, 0);
    Int vitality_max_before = character->vitality_max;
    Int astral_max_before = character->astral_energy_max;
    Int attack_before = character->attack;
    Int defense_before = character->defense;
    Int strength_before = character->strength;
    ProgressionService::grant_experience(character, 21000);
    assert_eq(character->vitality_max, vitality_max_before);
    assert_eq(character->astral_energy_max, astral_max_before);
    assert_eq(character->attack, attack_before);
    assert_eq(character->defense, defense_before);
    assert_eq(character->strength, strength_before);
}

void TestProgressionService::test_grant_experience_below_threshold_reports_no_level_up() {
    Ref<CharacterData> character = _character(1, 0);
    Ref<ExperienceResult> result = ProgressionService::grant_experience(character, 99);
    assert_false(result->level_up_available);
    assert_eq(result->available_level_ups, 0);
    assert_eq(result->level_before, 1);
    assert_eq(result->level_after, 1);
}

void TestProgressionService::test_grant_experience_at_threshold_reports_level_up_available() {
    Ref<CharacterData> character = _character(1, 0);
    Ref<ExperienceResult> result = ProgressionService::grant_experience(character, 100);
    assert_true(result->level_up_available);
    assert_eq(result->available_level_ups, 1);
    assert_eq(character->level, 1, "trotz erkanntem Aufstieg bleibt die Stufe im Kampf unveraendert"_s);
    assert_eq(result->next_level_threshold, ProgressionCatalog::get_threshold_for_level(2));
}

void TestProgressionService::test_grant_experience_reports_multiple_available_level_ups() {
    Ref<CharacterData> character = _character(1, 0);
    Ref<ExperienceResult> result = ProgressionService::grant_experience(character, 300);
    assert_eq(result->available_level_ups, 2);
    assert_eq(character->level, 1);
}

void TestProgressionService::test_grant_experience_reports_reached_max_level_without_changing_level() {
    Ref<CharacterData> character = _character(1, 0);
    Ref<ExperienceResult> result = ProgressionService::grant_experience(character, 50000);
    assert_true(result->reached_max_level);
    assert_eq(character->level, 1, "reached_max_level beschreibt die per Erfahrung erreichbare Stufe, nicht character.level"_s);
    assert_eq(result->available_level_ups, 20);
}

// --- ProgressionService.apply_level_up_at_king(): Original-Schlossroutine ---

void TestProgressionService::test_apply_level_up_at_king_rejects_below_threshold() {
    Ref<CharacterData> character = _character(1, 99);
    Ref<KingData> king = KingCatalog::get_king("casiodorus_rex"_s);
    Ref<KingLevelUpResult> result = ProgressionService::apply_level_up_at_king(character, king);
    assert_false(result->success);
    assert_eq(character->level, 1);
    // Der Grund ist ein Schluessel, kein Anzeigetext (Abweichung Nr. 133).
    // Den Wortlaut prueft test_king_conversation, wo er hingehoert --
    // viergeteilt an den PRINT-Grenzen von `twnc` Z. 1222/1223.
    assert_eq(result->blocked_reason, ProgressionService::NOT_ENOUGH_EXPERIENCE_REASON);
}

void TestProgressionService::test_apply_level_up_at_king_at_exact_threshold() {
    Ref<CharacterData> character = _character(1, 100);
    character->vitality = 40;
    Ref<KingData> king = KingCatalog::get_king("casiodorus_rex"_s);
    Ref<KingLevelUpResult> result = ProgressionService::apply_level_up_at_king(character, king);
    assert_true(result->success);
    assert_eq(character->level, 2);
    assert_eq(character->experience, 100);
    assert_eq(character->vitality_max, 144);
    assert_eq(character->vitality, 40, "Koenig fuellt aktuelle Vitalitaet nicht auf"_s);
    assert_eq(character->astral_energy_max, 0);
    assert_eq(character->pending_combat_training_points, 1);
    assert_eq(character->pending_attribute_training_points, 2);
    assert_eq(result->levels_applied, 1);
    assert_eq(result->available_after, 0);
}

void TestProgressionService::test_apply_level_up_at_king_applies_all_available_levels() {
    Ref<CharacterData> character = _character(1, 600);
    Ref<KingData> king = KingCatalog::get_king("casiodorus_rex"_s);
    Ref<KingLevelUpResult> result = ProgressionService::apply_level_up_at_king(character, king);
    assert_true(result->success);
    assert_eq(character->level, 4);
    assert_eq(result->levels_applied, 3);
    assert_eq(character->vitality_max, 234);
    assert_eq(character->pending_combat_training_points, 3);
    assert_eq(character->pending_attribute_training_points, 6);
    assert_eq(result->level_up_results.size(), 3);
}

void TestProgressionService::test_apply_level_up_at_king_max_level_rejects_without_change() {
    Ref<CharacterData> character = _character(21, 999999);
    character->vitality_max = 999;
    Ref<KingData> king = KingCatalog::get_king("casiodorus_rex"_s);
    Ref<KingLevelUpResult> result = ProgressionService::apply_level_up_at_king(character, king);
    assert_false(result->success);
    assert_true(result->max_level_reached);
    assert_eq(character->level, 21);
    assert_eq(character->vitality_max, 999);
}

void TestProgressionService::test_apply_level_up_at_king_rejects_wrong_request_atomically() {
    Ref<CharacterData> character = _character(1, 100);
    Ref<KingData> king = KingCatalog::get_king("casiodorus_rex"_s);
    Ref<KingLevelUpRequest> request = make<KingLevelUpRequest>();
    request->king_id = king->id;
    request->city_id = "trisdic"_s;
    request->npc_id = king->npc_id;
    Ref<KingLevelUpResult> result = ProgressionService::apply_level_up_at_king(character, king, request);
    assert_false(result->success);
    assert_eq(character->level, 1);
    assert_eq(character->vitality_max, 99);
}

const TypedArray<String>& TestProgressionService::ORIGINAL_RANKS() {
    static const TypedArray<String> value =
        array_of<String>({"GEFREITEN"_s,        "OBERGEFREITEN"_s,   "HAUPTGEFREITEN"_s, "UNTEROFFIZIERS"_s, "FAHNENJUNKERS"_s,
                          "STABSUNTEROFFIZ."_s, "FELDWEBELS"_s,      "FÄHNRICHS"_s,      "OBERFELDWEBELS"_s, "HAUPTFELDWEBELS"_s,
                          "OBERFÄHNRICHS"_s,    "STABSFELDWEBELS"_s, "LEUTNANTS"_s,      "OBERLEUTNANTS"_s,  "HAUPTMANNS"_s,
                          "MAJORS"_s,           "OBERSTLEUTNANTS"_s, "OBERST"_s,         "GENERALS"_s,       "FELDMARSCHALLS"_s});
    return value;
}

// Alle zwanzig Raenge, Stufe 2 bis 21, gegen die DATA-Zeilen.
void TestProgressionService::test_every_rank_matches_the_original_data_table() {
    for (Int index = 0, index_end = ORIGINAL_RANKS().size(); index < index_end; ++index) {
        Int level = index + 2;
        Ref<CharacterData> character = _character(level, 0);
        Ref<KingData> king = KingCatalog::get_king("casiodorus_rex"_s);
        TypedArray<String> messages = ProgressionService::king_level_messages_for_test(level);
        assert_true(messages.size() > 0, "Stufe %d liefert keine Meldung"_s % level);
        String rank_line = messages[messages.size() - 1];
        assert_true(
            rank_line.begins_with(ORIGINAL_RANKS()[index]),
            "Stufe %d: erwartet \"%s\", gelesen \"%s\""_s % array({level, ORIGINAL_RANKS()[index], rank_line}));
        assert_true(character != nullptr && king != nullptr);
    }
}

// Bewegliches Pruefmass zum Test darueber: die ASCII-Umschrift darf
// NIRGENDS mehr stehen. Ein Vergleich gegen eine Liste allein wuerde nicht
// auffallen, wenn jemand beide Seiten gleichzeitig umschriebe.
void TestProgressionService::test_no_rank_carries_the_ascii_transcription() {
    for (Int index = 0, index_end = ORIGINAL_RANKS().size(); index < index_end; ++index) {
        String rank_line = ProgressionService::king_level_messages_for_test(index + 2)[4];
        assert_false(rank_line.contains("AEHNRICH"_s), rank_line);
        assert_false(rank_line.contains("OE"_s), rank_line);
        assert_false(rank_line.contains("UE"_s), rank_line);
    }
    // Und die Gegenprobe: genau ZWEI der zwanzig tragen ueberhaupt einen
    // Umlaut. Waeren es plötzlich mehr, hätte jemand welche erfunden.
    Int with_umlaut = 0;
    for (String rank : ORIGINAL_RANKS()) {
        if (rank.contains("Ä"_s) || rank.contains("Ö"_s) || rank.contains("Ü"_s)) {
            with_umlaut += 1;
        }
    }
    assert_eq(with_umlaut, 2, "FÄHNRICHS und OBERFÄHNRICHS, sonst keiner"_s);
}

// Der Koenig vergibt je Stufe **einen** Kampfpunkt (Abweichung Nr. 160):
//
//   1206 SU=SU+1:HM=54+45*SU:POKE49241,SU:POKE49344,PEEK(49344)+1
//   1207 POKE49287,PEEK(49287)+2:...
//
// Einer auf `49344` (Kampf), zwei auf `49287` (Attribute). Der Kampfpunkt
// ist dabei **kein Angriffspunkt**: ATOR laesst ihn wahlweise nach `ATTA`
// oder `PARA` fliessen (`twnc` Z. 1077/1082).
//
// In `level_up_rules.json` stand bis zum 2026-08-22 neben `attack_rule`
// ein zweites `parry_rule` -- beide mit `points_per_level: 1`, beide auf
// `pending_combat_training_points`. Zusammengezaehlt waeren das **zwei**
// Punkte je Stufe gewesen. Gelesen wurde nur `attack_rule`, der Port war
// also richtig; die Falle lag in den Daten und wartete darauf, dass jemand
// sie fuer unvollstaendig haelt.
void TestProgressionService::test_exactly_one_rule_feeds_the_combat_training_points() {
    TypedArray<String> writers;
    for (Variant rule_entry : _rules_from_data()) {
        for (Variant key : each<Variant>(rule_entry)) {
            Variant value = rule_entry[key];
            if (is<Dictionary>(value)
                && to_string(value.to<Dictionary>().get("target_field"_s, ""_s)) == "pending_combat_training_points"_s) {
                writers.append(to_string(key));
            }
        }
    }
    writers.sort();
    assert_eq(writers, array_of<String>({"attack_rule"_s}), "twnc Z. 1206 vergibt genau einen Kampfpunkt je Stufe"_s);
}

// Bewegliches Pruefmass Nr. 1: derselbe Test fuer die Attributpunkte, die
// im Original **zwei** sind (Z. 1207). Ohne ihn koennte man den Test
// darueber auch dadurch gruen halten, dass gar keine Regel mehr ein
// `target_field` traegt.
void TestProgressionService::test_exactly_one_rule_feeds_the_attribute_points_and_it_gives_two() {
    Dictionary writers;
    for (Variant rule_entry : _rules_from_data()) {
        for (Variant key : each<Variant>(rule_entry)) {
            Variant value = rule_entry[key];
            if (is<Dictionary>(value)
                && to_string(value.to<Dictionary>().get("target_field"_s, ""_s)) == "pending_attribute_training_points"_s) {
                writers.set(to_string(key), to_int(value.to<Dictionary>().get("points_per_level"_s, 0)));
            }
        }
    }
    assert_eq(writers.keys(), array({"attribute_rules"_s}), "twnc Z. 1207 POKE49287,...+2"_s);
    assert_eq(to_int(writers.get("attribute_rules"_s, 0)), 2, "zwei Attributpunkte je Stufe"_s);
}

// Die Wirkung selbst haelt bereits
// `test_apply_level_up_at_king_applies_all_available_levels` fest: drei
// Stufen ergeben dort 3 Kampf- und 6 Attributpunkte. Die beiden Tests
// hier sichern die DATEI, aus der diese Zahlen kommen -- ohne sie waere
// eine zweite Regel auf demselben Zielfeld erst dann aufgefallen, wenn
// jemand sie auch liest.

Array TestProgressionService::_rules_from_data() {
    String text = FileAccess::get_file_as_string("res://data/progression/level_up_rules.json"_s);
    Variant parsed = JSON::parse_string(text);
    assert_true(is<Dictionary>(parsed), "level_up_rules.json muss lesbar sein"_s);
    Variant rules = parsed.to<Dictionary>().get("rules"_s, Array());
    assert_true(is<Array>(rules) && rules.to<Array>().size() > 0, "mindestens eine Regel"_s);
    return rules.to<Array>();
}

static const ClassBinder<TestProgressionService> binder_TestProgressionService(
    "TestProgressionService", "res://tests/test_progression_service.gd", [](ClassInfo& c) {
        c.test("test_threshold_for_level_one_is_zero", &TestProgressionService::test_threshold_for_level_one_is_zero);
        c.test("test_threshold_matches_manual_anchors", &TestProgressionService::test_threshold_matches_manual_anchors);
        c.test("test_formula_verified_against_all_anchors", &TestProgressionService::test_formula_verified_against_all_anchors);
        c.test("test_max_level_is_21", &TestProgressionService::test_max_level_is_21);
        c.test("test_invalid_level_is_clamped", &TestProgressionService::test_invalid_level_is_clamped);
        c.test(
            "test_next_level_threshold_is_minus_one_at_max_level",
            &TestProgressionService::test_next_level_threshold_is_minus_one_at_max_level);
        c.test("test_level_for_experience_exact_boundaries", &TestProgressionService::test_level_for_experience_exact_boundaries);
        c.test(
            "test_level_for_experience_spans_multiple_thresholds",
            &TestProgressionService::test_level_for_experience_spans_multiple_thresholds);
        c.test(
            "test_the_manual_cap_of_18_now_holds_for_every_rule",
            &TestProgressionService::test_the_manual_cap_of_18_now_holds_for_every_rule);
        c.test(
            "test_the_threshold_formula_matches_the_original_loop",
            &TestProgressionService::test_the_threshold_formula_matches_the_original_loop);
        c.test("test_can_level_up_false_below_threshold", &TestProgressionService::test_can_level_up_false_below_threshold);
        c.test("test_can_level_up_true_at_threshold", &TestProgressionService::test_can_level_up_true_at_threshold);
        c.test(
            "test_available_level_ups_counts_multiple_crossed_thresholds",
            &TestProgressionService::test_available_level_ups_counts_multiple_crossed_thresholds);
        c.test(
            "test_available_level_ups_never_negative_when_level_already_ahead",
            &TestProgressionService::test_available_level_ups_never_negative_when_level_already_ahead);
        c.test("test_available_level_ups_capped_at_max_level", &TestProgressionService::test_available_level_ups_capped_at_max_level);
        c.test("test_grant_positive_experience", &TestProgressionService::test_grant_positive_experience);
        c.test(
            "test_grant_zero_experience_is_applied_without_change",
            &TestProgressionService::test_grant_zero_experience_is_applied_without_change);
        c.test("test_grant_negative_experience_is_rejected", &TestProgressionService::test_grant_negative_experience_is_rejected);
        c.test(
            "test_grant_experience_from_multiple_enemies_accumulates",
            &TestProgressionService::test_grant_experience_from_multiple_enemies_accumulates);
        c.test("test_grant_experience_caps_at_original_maximum", &TestProgressionService::test_grant_experience_caps_at_original_maximum);
        c.test("test_grant_experience_never_changes_level", &TestProgressionService::test_grant_experience_never_changes_level);
        c.test(
            "test_grant_experience_never_changes_vitality_astral_or_attributes",
            &TestProgressionService::test_grant_experience_never_changes_vitality_astral_or_attributes);
        c.test(
            "test_grant_experience_below_threshold_reports_no_level_up",
            &TestProgressionService::test_grant_experience_below_threshold_reports_no_level_up);
        c.test(
            "test_grant_experience_at_threshold_reports_level_up_available",
            &TestProgressionService::test_grant_experience_at_threshold_reports_level_up_available);
        c.test(
            "test_grant_experience_reports_multiple_available_level_ups",
            &TestProgressionService::test_grant_experience_reports_multiple_available_level_ups);
        c.test(
            "test_grant_experience_reports_reached_max_level_without_changing_level",
            &TestProgressionService::test_grant_experience_reports_reached_max_level_without_changing_level);
        c.test(
            "test_apply_level_up_at_king_rejects_below_threshold",
            &TestProgressionService::test_apply_level_up_at_king_rejects_below_threshold);
        c.test("test_apply_level_up_at_king_at_exact_threshold", &TestProgressionService::test_apply_level_up_at_king_at_exact_threshold);
        c.test(
            "test_apply_level_up_at_king_applies_all_available_levels",
            &TestProgressionService::test_apply_level_up_at_king_applies_all_available_levels);
        c.test(
            "test_apply_level_up_at_king_max_level_rejects_without_change",
            &TestProgressionService::test_apply_level_up_at_king_max_level_rejects_without_change);
        c.test(
            "test_apply_level_up_at_king_rejects_wrong_request_atomically",
            &TestProgressionService::test_apply_level_up_at_king_rejects_wrong_request_atomically);
        c.test("test_every_rank_matches_the_original_data_table", &TestProgressionService::test_every_rank_matches_the_original_data_table);
        c.test("test_no_rank_carries_the_ascii_transcription", &TestProgressionService::test_no_rank_carries_the_ascii_transcription);
        c.test(
            "test_exactly_one_rule_feeds_the_combat_training_points",
            &TestProgressionService::test_exactly_one_rule_feeds_the_combat_training_points);
        c.test(
            "test_exactly_one_rule_feeds_the_attribute_points_and_it_gives_two",
            &TestProgressionService::test_exactly_one_rule_feeds_the_attribute_points_and_it_gives_two);
    });

}  // namespace ddd
