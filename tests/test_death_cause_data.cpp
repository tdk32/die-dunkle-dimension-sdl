// Uebersetzt aus tests/test_death_cause_data.gd
#include "tests/suite.h"

#include "game/death/death_cause_data.h"
#include "game/dungeon3d/dungeon_turn_processor.h"
#include "game/ui/ingame_screen.h"
#include "game/world/world_turn_result.h"

namespace ddd {

// Prueft DeathCauseData gegen die in
// docs/death_and_game_over_original_analysis.md Abschnitt 2 belegte
// Todesursachentabelle (DDD-Quellcode.bas Z. 530-536, K=1..4).
class TestDeathCauseData : public McpTestSuite {
    DDD_CLASS(TestDeathCauseData, McpTestSuite)
public:
    String suite_name() override;
    void test_known_causes_are_recognized();
    void test_none_is_not_a_known_cause();
    void test_unknown_int_is_not_known();
    void test_ids_round_trip();
    void test_unknown_id_maps_to_none();
    void test_display_text_poison();
    void test_display_text_starvation();
    void test_display_text_burned();
    void test_display_text_monster_includes_uppercased_source_name();
    void test_display_text_none_is_keine();
    void test_display_text_dragon_fire();
    void test_display_text_unknown_cause_is_keine();
    void test_the_trap_has_its_own_label();
    void test_the_dungeon_trap_uses_it_and_the_world_lava_does_not();
    void test_every_label_line_fits_the_window();
};

String TestDeathCauseData::suite_name() {
    return "death_cause_data"_s;
}

void TestDeathCauseData::test_known_causes_are_recognized() {
    assert_true(DeathCauseData::is_known(DeathCauseData::Cause::POISON));
    assert_true(DeathCauseData::is_known(DeathCauseData::Cause::STARVATION));
    assert_true(DeathCauseData::is_known(DeathCauseData::Cause::MONSTER));
    assert_true(DeathCauseData::is_known(DeathCauseData::Cause::BURNED));
}

void TestDeathCauseData::test_none_is_not_a_known_cause() {
    assert_false(DeathCauseData::is_known(DeathCauseData::Cause::NONE));
}

void TestDeathCauseData::test_unknown_int_is_not_known() {
    assert_false(DeathCauseData::is_known(999));
}

void TestDeathCauseData::test_ids_round_trip() {
    for (Int cause : array_of<Int>(
             {DeathCauseData::Cause::POISON, DeathCauseData::Cause::STARVATION, DeathCauseData::Cause::MONSTER,
              DeathCauseData::Cause::BURNED})) {
        String id = DeathCauseData::get_id(cause);
        assert_true(!id.is_empty());
        assert_eq(DeathCauseData::from_id(id), cause);
    }
}

void TestDeathCauseData::test_unknown_id_maps_to_none() {
    assert_eq(DeathCauseData::from_id("ertrunken"_s), DeathCauseData::Cause::NONE);
}

void TestDeathCauseData::test_display_text_poison() {
    assert_eq(DeathCauseData::get_display_text(DeathCauseData::Cause::POISON), "GIFT"_s);
}

void TestDeathCauseData::test_display_text_starvation() {
    assert_eq(DeathCauseData::get_display_text(DeathCauseData::Cause::STARVATION), "VERHUNGERT"_s);
}

void TestDeathCauseData::test_display_text_burned() {
    assert_eq(DeathCauseData::get_display_text(DeathCauseData::Cause::BURNED), "VERBRANNT"_s);
}

// Originaltext Z. 532: "M$(M(I))" HAT":SYS5681:PRINT"DICH GET£TET." -- zwei
// Zeilen, Gegnername in Grossbuchstaben (siehe bereits bestehende
// Kampfmeldungskonvention, z.B. combat_state.gd _resolve_player_attack()).
void TestDeathCauseData::test_display_text_monster_includes_uppercased_source_name() {
    String text = DeathCauseData::get_display_text(DeathCauseData::Cause::MONSTER, "moorleiche"_s);
    assert_contains(text, "MOORLEICHE HAT"_s);
    assert_contains(text, "DICH GETÖTET."_s);
}

void TestDeathCauseData::test_display_text_none_is_keine() {
    assert_eq(DeathCauseData::get_display_text(DeathCauseData::Cause::NONE), "KEINE"_s);
}

// Drachenhort-Sonderkampf, source/full/ddd.twnn.prg Zeile 13022: eigener
// Ursachentext, siehe docs/giant_lindworm_escape_and_regeneration.md
// Abschnitt 7 -- bewusst getrennt von Cause.BURNED ("VERBRANNT").
void TestDeathCauseData::test_display_text_dragon_fire() {
    assert_true(DeathCauseData::is_known(DeathCauseData::Cause::DRAGON_FIRE));
    assert_eq(DeathCauseData::get_display_text(DeathCauseData::Cause::DRAGON_FIRE), "DRACHENFEUER"_s);
    assert_eq(DeathCauseData::from_id("dragon_fire"_s), DeathCauseData::Cause::DRAGON_FIRE);
}

void TestDeathCauseData::test_display_text_unknown_cause_is_keine() {
    assert_eq(DeathCauseData::get_display_text(999), "KEINE"_s);
}

// Abweichung Nr. 139. Der Zahlenwert `K=4` bedeutet je Treiber etwas
// anderes:
//
//   twna  533 IFK=4THENPRINT"{9F}VERBRANNT{13}
//   twnm  13028 IFK=4THENPRINT"{9F}IN EINE FALLE{13}":SYS5681:PRINT"GELAUFEN{13}
//
// Der Port hat die Falle bis zum 2026-08-21 ueber die Enum-Reihenfolge auf
// `BURNED` abgebildet -- die Zahl stimmte, der Text nicht.
void TestDeathCauseData::test_the_trap_has_its_own_label() {
    assert_true(DeathCauseData::is_known(DeathCauseData::Cause::TRAP));
    assert_eq(DeathCauseData::get_display_text(DeathCauseData::Cause::TRAP), "IN EINE FALLE\nGELAUFEN"_s);
    [&] {
        const String part1 = DeathCauseData::get_display_text(DeathCauseData::Cause::TRAP);
        const String part2 = DeathCauseData::get_display_text(DeathCauseData::Cause::BURNED);
        return assert_ne(part1, part2, "Falle und Verbrennen teilen sich die Nummer, nicht den Text"_s);
    }();
}

// Das bewegliche Pruefmass: der Dungeon benutzt die neue Ursache auch
// wirklich, und die Weltkarte weiterhin die alte. Ohne diesen Gegenfall
// waere ein Katalogeintrag ohne Nutzer gruen.
void TestDeathCauseData::test_the_dungeon_trap_uses_it_and_the_world_lava_does_not() {
    assert_eq(DungeonTurnProcessor::TRAP_DEATH_CAUSE, DeathCauseData::Cause::TRAP, "twnm/twnp Z. 5225"_s);
    assert_eq(
        WorldTurnResult::death_cause_to_string(WorldTurnResult::DeathCause::BURNED), "VERBRANNT"_s,
        "twna Z. 533 -- die Lava der Weltkarte bleibt VERBRANNT"_s);
}

// Jede Zeile des Labels muss ins 16 Zeichen breite Fenster passen -- der
// Todesbildschirm baut seine Zeilen selbst, bricht aber nicht nach.
void TestDeathCauseData::test_every_label_line_fits_the_window() {
    for (Int cause : array_of<Int>(
             {DeathCauseData::Cause::POISON, DeathCauseData::Cause::STARVATION, DeathCauseData::Cause::MONSTER,
              DeathCauseData::Cause::BURNED, DeathCauseData::Cause::DRAGON_FIRE, DeathCauseData::Cause::TRAP})) {
        for (String line : DeathCauseData::get_display_text(cause).split("\n"_s)) {
            assert_true(
                line.length() <= IngameScreen::MESSAGE_LOG_LINE_WIDTH, "'%s' ist %d Zeichen breit"_s % array({line, line.length()}));
        }
    }
}

static const ClassBinder<TestDeathCauseData> binder_TestDeathCauseData(
    "TestDeathCauseData", "res://tests/test_death_cause_data.gd", [](ClassInfo& c) {
        c.test("test_known_causes_are_recognized", &TestDeathCauseData::test_known_causes_are_recognized);
        c.test("test_none_is_not_a_known_cause", &TestDeathCauseData::test_none_is_not_a_known_cause);
        c.test("test_unknown_int_is_not_known", &TestDeathCauseData::test_unknown_int_is_not_known);
        c.test("test_ids_round_trip", &TestDeathCauseData::test_ids_round_trip);
        c.test("test_unknown_id_maps_to_none", &TestDeathCauseData::test_unknown_id_maps_to_none);
        c.test("test_display_text_poison", &TestDeathCauseData::test_display_text_poison);
        c.test("test_display_text_starvation", &TestDeathCauseData::test_display_text_starvation);
        c.test("test_display_text_burned", &TestDeathCauseData::test_display_text_burned);
        c.test(
            "test_display_text_monster_includes_uppercased_source_name",
            &TestDeathCauseData::test_display_text_monster_includes_uppercased_source_name);
        c.test("test_display_text_none_is_keine", &TestDeathCauseData::test_display_text_none_is_keine);
        c.test("test_display_text_dragon_fire", &TestDeathCauseData::test_display_text_dragon_fire);
        c.test("test_display_text_unknown_cause_is_keine", &TestDeathCauseData::test_display_text_unknown_cause_is_keine);
        c.test("test_the_trap_has_its_own_label", &TestDeathCauseData::test_the_trap_has_its_own_label);
        c.test(
            "test_the_dungeon_trap_uses_it_and_the_world_lava_does_not",
            &TestDeathCauseData::test_the_dungeon_trap_uses_it_and_the_world_lava_does_not);
        c.test("test_every_label_line_fits_the_window", &TestDeathCauseData::test_every_label_line_fits_the_window);
    });

}  // namespace ddd
