// Uebersetzt aus tests/test_skull_keep_archdemon.gd
#include "tests/suite.h"

#include "game/death/death_cause_data.h"
#include "game/locations/skull_keep_archdemon_service.h"

namespace ddd {

// Prueft das Erzdaemon-Ereignis der Schaedelfeste gegen die in
// docs/skull_keep_analysis.md Abschnitt 11 zitierten BASIC-Zeilen
// (ddd.twnq.prg Z. 101 / 290-322). Reine Logiktests ohne Szene.
class TestSkullKeepArchdemon : public McpTestSuite {
    DDD_CLASS(TestSkullKeepArchdemon, McpTestSuite)
public:
    String suite_name() override;
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    void test_trigger_requires_tile_ten_in_the_upper_zone();
    void test_trigger_stops_at_row_nine();
    void test_trigger_ignores_other_tiles();
    void test_trigger_is_not_random();
    void test_all_five_shouts_are_present_in_order();
    void test_shouts_are_drawn_from_the_full_set();
    void test_lines_match_the_original_print_sequence();
    void test_every_shout_line_fits_the_text_window();
    void test_damage_without_armour_stays_between_14_and_20();
    void test_magic_armour_raises_the_damage_instead_of_lowering_it();
    void test_damage_scales_with_the_armour_index();
    void test_death_source_name_matches_the_original_cause_text();
};

String TestSkullKeepArchdemon::suite_name() {
    return "skull_keep_archdemon"_s;
}

Ref<RandomNumberGenerator> TestSkullKeepArchdemon::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

// --- Ausloeser (Z. 101: IFY<9ANDQ0=10GOTO300) ---

void TestSkullKeepArchdemon::test_trigger_requires_tile_ten_in_the_upper_zone() {
    assert_true(SkullKeepArchdemonService::should_trigger(10, Vector2i(17, 8)));
    assert_true(SkullKeepArchdemonService::should_trigger(10, Vector2i(0, 0)));
}

// `Y < 9` -- Zeile 9 gehoert nicht mehr dazu.
void TestSkullKeepArchdemon::test_trigger_stops_at_row_nine() {
    assert_false(SkullKeepArchdemonService::should_trigger(10, Vector2i(17, 9)));
    assert_false(SkullKeepArchdemonService::should_trigger(10, Vector2i(17, 36)));
}

// Kachel 11 ist der Waechterkampf (Z. 102), nicht der Erzdaemon.
void TestSkullKeepArchdemon::test_trigger_ignores_other_tiles() {
    assert_false(SkullKeepArchdemonService::should_trigger(11, Vector2i(17, 5)));
    assert_false(SkullKeepArchdemonService::should_trigger(0, Vector2i(17, 5)));
}

// Z. 101 hat keinen FNR-Wurf: das Ereignis trifft jedes Mal.
void TestSkullKeepArchdemon::test_trigger_is_not_random() {
    for (Int i = 0; i < 20; ++i) {
        assert_true(SkullKeepArchdemonService::should_trigger(10, Vector2i(i, 3)));
    }
}

// --- Die Rufe (Z. 290-295) ---

void TestSkullKeepArchdemon::test_all_five_shouts_are_present_in_order() {
    assert_eq(
        SkullKeepArchdemonService::SHOUTS(),
        array({"STIRB, NARR"_s, "SEI DES TODES"_s, "VERSCHWINDE"_s, "ICH TÖTE DICH"_s, "BRENNE, WURM"_s}));
}

// `ONFNR(5)GOTO...` erreicht alle fuenf Zweige.
void TestSkullKeepArchdemon::test_shouts_are_drawn_from_the_full_set() {
    Dictionary seen;
    Ref<RandomNumberGenerator> rng = _rng(1);
    for (Int i = 0; i < 200; ++i) {
        seen.set(SkullKeepArchdemonService::pick_shout(rng), true);
    }
    assert_eq(seen.size(), SkullKeepArchdemonService::SHOUTS().size());
}

// Z. 300-301: zwei Kopfzeilen plus der Ruf in Anfuehrungszeichen.
void TestSkullKeepArchdemon::test_lines_match_the_original_print_sequence() {
    TypedArray<String> lines = SkullKeepArchdemonService::build_lines("STIRB, NARR"_s);
    assert_eq(lines, array({"DER ERZDÄMON"_s, "RUFT WÜTEND:"_s, "\"STIRB, NARR!\""_s}));
}

// Jede Zeile muss in die 16 Zeichen des Textfensters passen -- der Umbruch
// ist zeichenbasiert, nicht wortbasiert.
void TestSkullKeepArchdemon::test_every_shout_line_fits_the_text_window() {
    for (String shout : SkullKeepArchdemonService::SHOUTS()) {
        for (String line : SkullKeepArchdemonService::build_lines(shout)) {
            assert_true(line.length() <= 16, "zu lang: %s"_s % line);
        }
    }
}

// --- Schaden (Z. 318: HP=HP-21+FNR(7)-RS+(RS=6)) ---

// Ohne Ruestung: 21 - (1..7) = 14..20.
void TestSkullKeepArchdemon::test_damage_without_armour_stays_between_14_and_20() {
    Ref<RandomNumberGenerator> rng = _rng(7);
    Int lowest = 999;
    Int highest = -1;
    for (Int i = 0; i < 400; ++i) {
        Int damage = SkullKeepArchdemonService::compute_damage(0, rng);
        lowest = mini(lowest, damage);
        highest = maxi(highest, damage);
    }
    assert_eq(lowest, 14);
    assert_eq(highest, 20);
}

// Original-Eigenheit: MAG. RUESTUNG (RS=6) erhoeht den Schaden auf 21-27,
// weil der Ausdruck `-RS+(RS=6)` auf HP statt auf den Schaden wirkt
// (Analyse Abschnitt 11.4). Bewusst nicht "repariert".
void TestSkullKeepArchdemon::test_magic_armour_raises_the_damage_instead_of_lowering_it() {
    Ref<RandomNumberGenerator> rng = _rng(7);
    Int lowest = 999;
    Int highest = -1;
    for (Int i = 0; i < 400; ++i) {
        Int damage = SkullKeepArchdemonService::compute_damage(6, rng);
        lowest = mini(lowest, damage);
        highest = maxi(highest, damage);
    }
    assert_eq(lowest, 21);
    assert_eq(highest, 27);
}

// Zwischenstufen folgen derselben Formel, ohne den +1-Zuschlag.
void TestSkullKeepArchdemon::test_damage_scales_with_the_armour_index() {
    Ref<RandomNumberGenerator> rng = _rng(3);
    for (Int armour : array_of<Int>({1, 2, 3, 4, 5})) {
        for (Int i = 0; i < 50; ++i) {
            Int damage = SkullKeepArchdemonService::compute_damage(armour, rng);
            assert_true(damage >= 14 + armour && damage <= 20 + armour, "RS=%d ergab %d"_s % array({armour, damage}));
        }
    }
}

// Z. 13025: `IFK=3THENPRINT"DER DÄMON"`.
void TestSkullKeepArchdemon::test_death_source_name_matches_the_original_cause_text() {
    assert_eq(SkullKeepArchdemonService::DEATH_SOURCE_NAME, "DER DÄMON"_s);
    assert_eq(
        DeathCauseData::get_display_text(DeathCauseData::Cause::MONSTER, SkullKeepArchdemonService::DEATH_SOURCE_NAME),
        "DER DÄMON HAT\nDICH GETÖTET."_s);
}

static const ClassBinder<TestSkullKeepArchdemon> binder_TestSkullKeepArchdemon(
    "TestSkullKeepArchdemon", "res://tests/test_skull_keep_archdemon.gd", [](ClassInfo& c) {
        c.test(
            "test_trigger_requires_tile_ten_in_the_upper_zone", &TestSkullKeepArchdemon::test_trigger_requires_tile_ten_in_the_upper_zone);
        c.test("test_trigger_stops_at_row_nine", &TestSkullKeepArchdemon::test_trigger_stops_at_row_nine);
        c.test("test_trigger_ignores_other_tiles", &TestSkullKeepArchdemon::test_trigger_ignores_other_tiles);
        c.test("test_trigger_is_not_random", &TestSkullKeepArchdemon::test_trigger_is_not_random);
        c.test("test_all_five_shouts_are_present_in_order", &TestSkullKeepArchdemon::test_all_five_shouts_are_present_in_order);
        c.test("test_shouts_are_drawn_from_the_full_set", &TestSkullKeepArchdemon::test_shouts_are_drawn_from_the_full_set);
        c.test("test_lines_match_the_original_print_sequence", &TestSkullKeepArchdemon::test_lines_match_the_original_print_sequence);
        c.test("test_every_shout_line_fits_the_text_window", &TestSkullKeepArchdemon::test_every_shout_line_fits_the_text_window);
        c.test(
            "test_damage_without_armour_stays_between_14_and_20",
            &TestSkullKeepArchdemon::test_damage_without_armour_stays_between_14_and_20);
        c.test(
            "test_magic_armour_raises_the_damage_instead_of_lowering_it",
            &TestSkullKeepArchdemon::test_magic_armour_raises_the_damage_instead_of_lowering_it);
        c.test("test_damage_scales_with_the_armour_index", &TestSkullKeepArchdemon::test_damage_scales_with_the_armour_index);
        c.test(
            "test_death_source_name_matches_the_original_cause_text",
            &TestSkullKeepArchdemon::test_death_source_name_matches_the_original_cause_text);
    });

}  // namespace ddd
