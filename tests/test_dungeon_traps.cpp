// Uebersetzt aus tests/test_dungeon_traps.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_trap_data.h"
#include "game/dungeon3d/dungeon_trap_result.h"
#include "game/dungeon3d/dungeon_turn_processor.h"
#include "game/dungeon3d/dungeon_turn_result.h"
#include "game/loot/gold_service.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Die Fallentabelle `twnm`/`twnp` Z. 5200-5292, Zweig fuer Zweig gegen den
// detokenisierten Originaltreiber.
//
// Diese Suite ist am 2026-08-10 zusammen mit der Korrektur von zehn
// Abweichungen entstanden (Fundliste mit Belegzeilen:
// docs/dungeon_trap_original_divergences.md). Sie prueft bewusst die
// TEXTE und die WIRKUNGEN, nicht nur die Struktur -- alle zehn Fehler waren
// gegen die vorhandenen Tests gruen.
class TestDungeonTraps : public McpTestSuite {
    DDD_CLASS(TestDungeonTraps, McpTestSuite)
public:
    // Ein Fallentyp laesst sich nicht direkt bestellen: roll() wuerfelt ihn.
    // Ueber genug Wuerfe kommt jeder vor, und weil jeder Wurf vollstaendig
    // geprueft wird, reicht das.
    static constexpr Int ROLLS = 600;
    // --- Zeile 5220-5292: die acht Zweige -----------------------------------------

    // Alle PRINT-Texte, an den Original-Zeilengrenzen vorgebrochen. Der Port
    // bricht zeichenbasiert um (siehe DddBitmapLabel), die Grenzen muessen also
    // hier stehen.
    static const Dictionary& EXPECTED_MESSAGES();
    // --- Anbindung an den Zug -----------------------------------------------------

    // Gewoelbe 9 (level_index 8), damit die Freischaltschwelle aus Z. 5200 nie
    // greift und wirklich jeder Fallentyp vorkommen kann.
    static constexpr Int TEST_LEVEL_INDEX = 8;
    // --- Die Wurfspannen, mit beweglichem Pruefmass (Abweichung Nr. 132) ---------

    // Jede Falle wuerfelt `FNR(x)+1`, also `randi_range(1, x) + 1` -- der
    // Bereich beginnt bei **2**, nicht bei 1. Genau dieses `+1` hat im
    // Dungeonkampf gefehlt (Abweichung Nr. 126), und dort stand daneben ein
    // Test, der eine Spanne mit EINEM Wurf prueft. Ein einzelner Wert liegt
    // aber auch in einem um eins verschobenen Bereich.
    //
    // Diese Suite prueft deshalb ueber viele Runden und verlangt, dass **beide
    // Grenzen tatsaechlich vorkommen**.
    //
    //   twnm 5221  J=FNR(6)+1     Steinschlag    2..7
    //   twnm 5242  J=FNR(11)+1    Saeure         2..12
    //   twnm 5272  J=FNR(17)+1    Pfeil          2..18
    //   twnm 5292  J=FNR(26)+1    Explosion      2..27
    //   twnm 5261  J=FNR(19)+1    Astralfeld     2..20
    static const Dictionary& TRAP_SPANS();

    String suite_name() override;
    Ref<CharacterData> _character(Int dexterity = 0, Int poison = 0);
    Dictionary _sample_each_type(Int dexterity, bool has_light = true, Int level = 9);
    void test_treasure_cave_threshold_has_no_divisor();
    void test_kroloc_threshold_divides_by_two_and_a_half();
    void test_treasure_gold_scales_with_the_dungeon_level();
    void test_treasure_message_is_the_original_three_lines();
    void test_treasure_never_shows_the_trap_intro();
    void test_trap_intro_is_two_lines();
    void test_evading_ends_the_branch_before_the_type_table();
    void test_every_branch_prints_the_original_text();
    void test_astral_field_names_the_amount_it_drains();
    void test_astral_field_line_carries_both_basic_spaces();
    void test_only_the_four_damaging_branches_report_hit_points();
    void test_gas_poisons_instead_of_stunning();
    void test_needle_adds_two_poison_levels_and_no_stun();
    void test_the_trap_table_has_no_stun_at_all();
    void test_magic_wind_does_nothing_without_light();
    void test_magic_wind_blows_out_a_burning_light();
    Ref<DungeonMapData> _one_cell_map(double divisor = DungeonTrapData::TYPE_LEVEL_DIVISOR);
    Ref<DungeonRuntimeState> _state();
    void test_a_sprung_trap_ends_the_turn_before_the_encounter_roll();
    void test_without_a_trap_the_encounter_roll_still_runs();
    void test_poison_from_traps_is_capped_at_nine();
    Dictionary _observed_spans(String field);
    void test_every_damage_span_is_reached_at_both_ends();
    void test_the_astral_field_span_is_reached_at_both_ends();
    void test_the_four_spans_are_actually_different();
    void test_the_gold_click_repeats_with_the_amount();
    void test_the_gold_sound_steps_follow_the_gold_found();
    void test_a_rolled_treasure_carries_the_repeated_sound();
    void test_trap_gold_is_capped_like_the_original();
    void test_trap_gold_below_the_cap_is_added_in_full();
    void test_every_branch_has_its_original_colour();
    void test_which_branches_end_on_a_blank_line();
    void test_the_poison_rests_after_a_redrawn_status_box();
};

String TestDungeonTraps::suite_name() {
    return "dungeon_traps"_s;
}

Ref<CharacterData> TestDungeonTraps::_character(Int dexterity, Int poison) {
    Ref<CharacterData> character = make<CharacterData>();
    character->dexterity = dexterity;
    character->poison_level = poison;
    character->vitality = 999;
    character->vitality_max = 999;
    character->astral_energy = 999;
    character->astral_energy_max = 999;
    return character;
}

// Sammelt je Fallentyp den ersten Wurf, der ihn getroffen hat.
Dictionary TestDungeonTraps::_sample_each_type(Int dexterity, bool has_light, Int level) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260810);
    Dictionary samples;
    for (Int i = 0; i < ROLLS; ++i) {
        Ref<DungeonTrapResult> trap = DungeonTrapData::roll(_character(dexterity), level, rng, has_light);
        if (trap->trap_type == DungeonTrapResult::Type::NONE) {
            continue;
        }
        if (!samples.has(trap->trap_type)) {
            samples.set(trap->trap_type, trap);
        }
    }
    return samples;
}

// --- Zeile 5200: die Freischaltschwelle ---------------------------------------

// `twnm` Z. 5200 `IFH>KGOTO240` -- ohne Teiler. Auf Gewoelbe 1 kommen damit
// nur Goldfund (H=0) und Steinschlag (H=1) vor.
void TestDungeonTraps::test_treasure_cave_threshold_has_no_divisor() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1234);
    Dictionary seen;
    for (Int i = 0; i < ROLLS; ++i) {
        Ref<DungeonTrapResult> trap = DungeonTrapData::roll(_character(), 1, rng);
        seen.set(trap->trap_type, true);
    }
    assert_true(seen.has(DungeonTrapResult::Type::NONE), "H>1 muss vorkommen"_s);
    assert_true(seen.has(DungeonTrapResult::Type::TREASURE));
    assert_true(seen.has(DungeonTrapResult::Type::ROCKFALL));
    assert_false(seen.has(DungeonTrapResult::Type::WIND), "H=2 ist auf Gewoelbe 1 gesperrt, solange nicht durch 2,5 geteilt wird"_s);
}

// `twnp` Z. 5200 `IFH/2.5>KGOTO240` -- auf Ebene 1 sind H=0..2 frei.
void TestDungeonTraps::test_kroloc_threshold_divides_by_two_and_a_half() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1234);
    Dictionary seen;
    for (Int i = 0; i < ROLLS; ++i) {
        Ref<DungeonTrapResult> trap = DungeonTrapData::roll(_character(), 1, rng, true, DungeonTrapData::TYPE_LEVEL_DIVISOR_KROLOC);
        seen.set(trap->trap_type, true);
    }
    assert_true(seen.has(DungeonTrapResult::Type::WIND), "H=2 ist bei Teiler 2,5 frei"_s);
    assert_false(seen.has(DungeonTrapResult::Type::ACID), "H=3 waere 3/2,5 = 1,2 > 1 und damit gesperrt"_s);
}

// --- Zeile 5202-5208: der Goldfund --------------------------------------------

// `G=FNR(K*4)+1` -- die Menge haengt an der Gewoelbetiefe. Auf Gewoelbe 1
// also 2..5, auf Gewoelbe 9 hoechstens 37.
void TestDungeonTraps::test_treasure_gold_scales_with_the_dungeon_level() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(99);
    Int lowest = 9999;
    Int highest = 0;
    for (Int i = 0; i < ROLLS; ++i) {
        Ref<DungeonTrapResult> trap = DungeonTrapData::roll(_character(), 1, rng);
        if (trap->trap_type != DungeonTrapResult::Type::TREASURE) {
            continue;
        }
        lowest = mini(lowest, trap->gold_found);
        highest = maxi(highest, trap->gold_found);
    }
    assert_gt(highest, 0, "der Lauf muss Goldfunde getroffen haben"_s);
    assert_true(lowest >= 2, "FNR(4)+1 ist mindestens 2, war %d"_s % lowest);
    assert_true(highest <= 5, "FNR(1*4)+1 ist hoechstens 5, war %d"_s % highest);
}

// Z. 5202/5204/5206: drei Zeilen. `MID$("N BEUTEL TRUHE",FNR(1)*8+1,8)`
// liefert IMMER " TRUHE" -- FNR(1) ist `INT(1*RND+1)` und damit konstant 1,
// der Zweig "N BEUTEL" ist im fertigen Programm unerreichbar.
void TestDungeonTraps::test_treasure_message_is_the_original_three_lines() {
    Dictionary samples = _sample_each_type(0);
    Ref<DungeonTrapResult> trap = samples[DungeonTrapResult::Type::TREASURE].to<DungeonTrapResult>();
    assert_eq(trap->messages.size(), 3);
    assert_eq(trap->messages[0], "DU FINDEST"_s);
    assert_eq(trap->messages[1], "EINE TRUHE MIT"_s);
    assert_eq(trap->messages[2], "%d GOLDSTÜCKEN!"_s % trap->gold_found);
}

// Z. 5208 kehrt VOR der Fallenmeldung zurueck: der Goldfund zeigt kein
// "IN EINE FALLE GELAUFEN:".
void TestDungeonTraps::test_treasure_never_shows_the_trap_intro() {
    Dictionary samples = _sample_each_type(0);
    Ref<DungeonTrapResult> trap = samples[DungeonTrapResult::Type::TREASURE].to<DungeonTrapResult>();
    assert_false(trap->messages.has(DungeonTrapData::MSG_TRAP_INTRO_LINES()[0]));
    assert_false(trap->evaded, "der Ausweichwurf in Z. 5212 kommt erst danach"_s);
}

// --- Zeile 5210-5212: Einstieg und Ausweichen ---------------------------------

void TestDungeonTraps::test_trap_intro_is_two_lines() {
    Dictionary samples = _sample_each_type(0);
    for (Variant trap_type : samples.keys()) {
        if (trap_type == DungeonTrapResult::Type::TREASURE) {
            continue;
        }
        Ref<DungeonTrapResult> trap = samples[trap_type].to<DungeonTrapResult>();
        assert_eq(trap->messages[0], "IN EINE FALLE"_s);
        assert_eq(trap->messages[1], "GELAUFEN:"_s);
    }
}

// Z. 5212 endet auf `GOTO100`: die Typtabelle ab Z. 5220 wird nie erreicht.
// Wer ausweicht, sieht vier Zeilen und sonst nichts -- keinen Typnamen,
// keine Wirkung.
void TestDungeonTraps::test_evading_ends_the_branch_before_the_type_table() {
    Dictionary samples = _sample_each_type(999);
    Int evaded_count = 0;
    for (Variant trap_type : samples.keys()) {
        Ref<DungeonTrapResult> trap = samples[trap_type].to<DungeonTrapResult>();
        if (trap_type == DungeonTrapResult::Type::TREASURE) {
            assert_false(trap->evaded);
            continue;
        }
        evaded_count += 1;
        assert_true(trap->evaded, "Geschick 999 weicht immer aus"_s);
        assert_eq(
            trap->messages, array({"IN EINE FALLE"_s, "GELAUFEN:"_s, "GERADE NOCH"_s, "AUSGEWICHEN."_s}),
            "Typ %d verraet sich beim Ausweichen"_s % trap_type);
        assert_eq(trap->damage, 0);
        assert_eq(trap->poison_added, 0);
        assert_eq(trap->astral_lost, 0);
        assert_false(trap->light_extinguished, "auch der Magische Wind wird in Z. 5212 abgefangen"_s);
    }
    assert_gt(evaded_count, 5, "der Lauf muss die meisten Fallentypen getroffen haben"_s);
}

const Dictionary& TestDungeonTraps::EXPECTED_MESSAGES() {
    static const Dictionary value = dict(
        {{DungeonTrapResult::Type::ROCKFALL, array_of<String>({"STEINSCHLAG!"_s})},
         {DungeonTrapResult::Type::WIND, array_of<String>({"MAGISCHER WIND"_s, "BLÄST LICHT AUS!"_s})},
         {DungeonTrapResult::Type::ACID, array_of<String>({"SÄURE TROPFT"_s, "HERAB!"_s})},
         {DungeonTrapResult::Type::GAS, array_of<String>({"GAS STRÖMT AUS;"_s, "DU BIST"_s, "VERGIFTET!"_s})},
         {DungeonTrapResult::Type::ARROW, array_of<String>({"EIN PFEIL AUS"_s, "DEM DUNKEL!"_s})},
         {DungeonTrapResult::Type::NEEDLE, array_of<String>({"DURCH EINE"_s, "NADELFALLE"_s, "UM ZWEI STUFEN"_s, "VERGIFTET!"_s})},
         {DungeonTrapResult::Type::EXPLOSION, array_of<String>({"EXPLOSION!"_s})}});
    return value;
}

void TestDungeonTraps::test_every_branch_prints_the_original_text() {
    Dictionary samples = _sample_each_type(0);
    for (Int trap_type : each<Int>(EXPECTED_MESSAGES().keys())) {
        assert_true(samples.has(trap_type), "Fallentyp %d nicht gewuerfelt"_s % trap_type);
        Ref<DungeonTrapResult> trap = samples[trap_type].to<DungeonTrapResult>();
        Array lines = trap->messages.slice(2);
        Array expected = EXPECTED_MESSAGES()[trap_type].to<TypedArray<String>>();
        // Die Schadenszeile aus Z. 5222 haengt hinten an, wo es Schaden gibt.
        if (trap->damage > 0) {
            assert_eq(lines[lines.size() - 1], "%d SCHADENSPKT."_s % trap->damage);
            lines = lines.slice(0, lines.size() - 1);
        }
        assert_eq(lines, expected, "Fallentyp %d"_s % trap_type);
    }
}

// Z. 5261: die Meldung nennt die Menge, und die steht zwischen den beiden
// anderen Zeilen -- `PRINT"ENTZIEHT DIR"J;`.
void TestDungeonTraps::test_astral_field_names_the_amount_it_drains() {
    Dictionary samples = _sample_each_type(0);
    Ref<DungeonTrapResult> trap = samples[DungeonTrapResult::Type::ASTRAL_FIELD].to<DungeonTrapResult>();
    assert_eq(trap->messages.slice(2), array({"MAGISCHES FELD"_s, "ENTZIEHT DIR %d "_s % trap->astral_lost, "ASTRALPUNKTE!"_s}));
    assert_true(trap->astral_lost >= 2 && trap->astral_lost <= 20, "J=FNR(19)+1"_s);
}

// Nr. 199.2: `PRINT"ENTZIEHT DIR"J;` setzt um die Zahl BEIDE BASIC-Zwischen-
// raeume. Der Vorzeichenplatz davor war immer da, das Nachlaufleerzeichen
// dahinter fehlte bis zur 70. Sitzung. Geprueft wird der Wortlaut Zeichen fuer
// Zeichen, nicht ueber dieselbe Formatzeichenkette wie im Portcode -- sonst
// bestaetigte der Test nur sich selbst ([[feedback_a_literal_test_confirms_the_bug]]).
void TestDungeonTraps::test_astral_field_line_carries_both_basic_spaces() {
    Dictionary samples = _sample_each_type(0);
    Ref<DungeonTrapResult> trap = samples[DungeonTrapResult::Type::ASTRAL_FIELD].to<DungeonTrapResult>();
    String line = trap->messages[3];
    assert_true(line.begins_with("ENTZIEHT DIR "_s), "Vorzeichenplatz vor der Zahl"_s);
    assert_true(line.ends_with(" "_s), "Nachlaufleerzeichen hinter der Zahl"_s);
    assert_eq(line, "ENTZIEHT DIR "_s + str(trap->astral_lost) + " "_s);
    // Zweistellig ist der breiteste Fall (J=FNR(19)+1, also 2..20) und bleibt
    // mit 16 Zeichen genau in der Fensterbreite -- kein Vorbruch.
    assert_true(line.length() <= IngameScreen::MESSAGE_LOG_LINE_WIDTH, "passt in die Fensterbreite: %d"_s % line.length());
}

// Z. 5222: Steinschlag, Saeure, Pfeil und Explosion nennen die Trefferpunkte.
// Gas, Nadelfalle, Astralfeld und Wind richten keinen Trefferschaden an.
void TestDungeonTraps::test_only_the_four_damaging_branches_report_hit_points() {
    Dictionary samples = _sample_each_type(0);
    Dictionary ranges = dict(
        {{DungeonTrapResult::Type::ROCKFALL, array({2, 7})},
         {DungeonTrapResult::Type::ACID, array({2, 12})},
         {DungeonTrapResult::Type::ARROW, array({2, 18})},
         {DungeonTrapResult::Type::EXPLOSION, array({2, 27})}});
    for (Variant trap_type : samples.keys()) {
        Ref<DungeonTrapResult> trap = samples[trap_type].to<DungeonTrapResult>();
        if (ranges.has(trap_type)) {
            Array span = ranges[trap_type].to<Array>();
            assert_true(
                trap->damage >= to_int(span[0]) && trap->damage <= to_int(span[1]),
                "Fallentyp %d: Schaden %d ausserhalb %s"_s % array({trap_type, trap->damage, str(span)}));
        } else {
            assert_eq(trap->damage, 0, "Fallentyp %d darf keinen Trefferschaden machen"_s % trap_type);
        }
    }
}

// Z. 5251/5252 -> 3404: die Gasfalle VERGIFTET. Die Betaeubung, die hier bis
// 2026-08-10 stand, war eine Porterfindung.
void TestDungeonTraps::test_gas_poisons_instead_of_stunning() {
    Dictionary samples = _sample_each_type(0);
    Ref<DungeonTrapResult> trap = samples[DungeonTrapResult::Type::GAS].to<DungeonTrapResult>();
    assert_eq(trap->poison_added, 1, "GOSUB3404 erhoeht um genau eine Stufe"_s);
    assert_eq(trap->damage, 0);
    assert_true(trap->messages.has("VERGIFTET!"_s));
}

// Z. 5281/5282: zwei Stufen, keine Betaeubung.
void TestDungeonTraps::test_needle_adds_two_poison_levels_and_no_stun() {
    Dictionary samples = _sample_each_type(0);
    Ref<DungeonTrapResult> trap = samples[DungeonTrapResult::Type::NEEDLE].to<DungeonTrapResult>();
    assert_eq(trap->poison_added, 2);
    assert_true(trap->messages.has("UM ZWEI STUFEN"_s));
    assert_true(trap->messages.has("VERGIFTET!"_s));
}

// Es gibt in der ganzen Tabelle keine Betaeubung mehr -- das Feld existiert
// nicht einmal. Dieser Test faellt um, sobald es jemand wieder einfuehrt.
void TestDungeonTraps::test_the_trap_table_has_no_stun_at_all() {
    Ref<DungeonTrapResult> result = make<DungeonTrapResult>();
    PackedStringArray names;
    for (Dictionary entry : result->get_property_list()) {
        names.append(to_string(entry.get("name"_s, ""_s)));
    }
    assert_false(Array(names).has("stunned"_s), "die Fallentabelle des Originals betaeubt nirgends"_s);
}

// Z. 5231 `IFF=.GOTO100`: ohne brennendes Licht endet der Zweig VOR seiner
// Meldung. Der Spieler sieht nur die zwei Zeilen aus Z. 5210.
void TestDungeonTraps::test_magic_wind_does_nothing_without_light() {
    Dictionary samples = _sample_each_type(0, false);
    Ref<DungeonTrapResult> trap = samples[DungeonTrapResult::Type::WIND].to<DungeonTrapResult>();
    assert_eq(trap->messages, array({"IN EINE FALLE"_s, "GELAUFEN:"_s}));
    assert_false(trap->light_extinguished);
    assert_eq(trap->sound_steps.size(), 0, "Z. 5233 wird nicht erreicht, also kein Klang"_s);
}

void TestDungeonTraps::test_magic_wind_blows_out_a_burning_light() {
    Dictionary samples = _sample_each_type(0, true);
    Ref<DungeonTrapResult> trap = samples[DungeonTrapResult::Type::WIND].to<DungeonTrapResult>();
    assert_true(trap->light_extinguished);
    assert_eq(trap->messages.slice(2), array({"MAGISCHER WIND"_s, "BLÄST LICHT AUS!"_s}));
    assert_eq(trap->sound_steps.size(), 1);
}

Ref<DungeonMapData> TestDungeonTraps::_one_cell_map(double divisor) {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(TEST_LEVEL_INDEX, TEST_LEVEL_INDEX + 1, 2, 1);
    level->cells = array_of<Ref<DungeonCellData>>(
        {make<DungeonCellData>(DungeonCellData::FREE, 0, 0), make<DungeonCellData>(DungeonCellData::FREE, 0, 1)});
    Ref<DungeonMapData> map_data = make<DungeonMapData>();
    map_data->id = "schatzhoehle"_s;
    map_data->levels = array_of<Ref<DungeonLevelData>>({level});
    map_data->trap_chance_denominator = 1;  // garantierte Falle
    map_data->trap_type_level_divisor = divisor;
    map_data->encounter_chance_denominator = 1;  // garantierte Begegnung, WENN sie laeuft
    return map_data;
}

Ref<DungeonRuntimeState> TestDungeonTraps::_state() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->level_index = TEST_LEVEL_INDEX;
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    return state;
}

// Original Z. 5210-5292: jeder Fallenzweig endet auf `GOTO100`. Der
// Begegnungswurf der Zeile 240 wird danach nicht mehr erreicht -- selbst
// wenn er garantiert anschlagen wuerde.
void TestDungeonTraps::test_a_sprung_trap_ends_the_turn_before_the_encounter_roll() {
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(5);
    Ref<CharacterData> character = _character();
    character->food = 99;
    Ref<DungeonTurnResult> result = [&] {
        const Ref<DungeonMapData> part1 = _one_cell_map();
        const Ref<DungeonRuntimeState> part2 = _state();
        const Ref<CharacterData> part3 = character;
        const Int part4 = DungeonTurnProcessor::Action::MOVE_FORWARD;
        const Ref<RandomNumberGenerator> part5 = rng;
        return processor->process_action(part1, part2, part3, part4, part5);
    }();
    assert_true(result->moved);
    assert_true(result->trap_result != nullptr, "bei Nenner 1 muss die Falle ausloesen"_s);
    assert_true(result->encounter == nullptr, "nach einer Falle darf kein Begegnungswurf mehr laufen (GOTO100)"_s);
}

// Gegenprobe: ohne Falle laeuft der Begegnungswurf sehr wohl (Z. 5200
// `GOTO240`).
void TestDungeonTraps::test_without_a_trap_the_encounter_roll_still_runs() {
    Ref<DungeonMapData> map_data = _one_cell_map();
    map_data->trap_chance_denominator = 1000000;  // praktisch nie eine Falle
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(5);
    Ref<CharacterData> character = _character();
    character->food = 99;
    Ref<DungeonTurnResult> result =
        processor->process_action(map_data, _state(), character, DungeonTurnProcessor::Action::MOVE_FORWARD, rng);
    assert_true(result->moved);
    assert_true(result->trap_result == nullptr);
    assert_true(result->encounter != nullptr, "ohne Falle muss Zeile 240 erreicht werden"_s);
}

// Die Wirkungen landen auf dem Charakter -- Gift gedeckelt bei 9 (Z. 3404).
void TestDungeonTraps::test_poison_from_traps_is_capped_at_nine() {
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(11);
    Int applied = 0;
    for (Int i = 0; i < 200; ++i) {
        Ref<CharacterData> character = _character(0, 8);
        character->food = 99;
        Ref<DungeonTurnResult> result = [&] {
            const Ref<DungeonMapData> part1 = _one_cell_map();
            const Ref<DungeonRuntimeState> part2 = _state();
            const Ref<CharacterData> part3 = character;
            const Int part4 = DungeonTurnProcessor::Action::MOVE_FORWARD;
            const Ref<RandomNumberGenerator> part5 = rng;
            return processor->process_action(part1, part2, part3, part4, part5);
        }();
        if (result->trap_result == nullptr || result->trap_result->poison_added <= 0) {
            continue;
        }
        applied += 1;
        assert_eq(character->poison_level, DungeonTrapData::POISON_LEVEL_MAX, "8 + 1 bzw. 8 + 2 muss bei 9 stehenbleiben"_s);
    }
    assert_gt(applied, 0, "der Lauf muss Gift- oder Nadelfallen getroffen haben"_s);
}

const Dictionary& TestDungeonTraps::TRAP_SPANS() {
    static const Dictionary value = dict(
        {{DungeonTrapResult::Type::ROCKFALL, array_of<Int>({2, 7})},
         {DungeonTrapResult::Type::ACID, array_of<Int>({2, 12})},
         {DungeonTrapResult::Type::ARROW, array_of<Int>({2, 18})},
         {DungeonTrapResult::Type::EXPLOSION, array_of<Int>({2, 27})}});
    return value;
}

// Sammelt ueber viele Runden den kleinsten und groessten Wert je Fallentyp.
Dictionary TestDungeonTraps::_observed_spans(String field) {
    Dictionary out;
    // 6000 Runden: eine Falle faellt mit 1/6, davon ist jeder neunte Typ
    // eine Explosion, und deren kleinster Wert faellt mit 1/26. Mit 400
    // Runden kam die 2 dort nie vor -- was den Test gruen gelassen haette,
    // waere die Formel um eins verschoben.
    for (Int seed_value = 0; seed_value < 6000; ++seed_value) {
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(seed_value);
        Ref<DungeonTrapResult> trap = DungeonTrapData::roll(_character(0), 9, rng, true);
        if (trap->trap_type == DungeonTrapResult::Type::NONE) {
            continue;
        }
        Int value = to_int(trap->get(field));
        if (value <= 0) {
            continue;
        }
        if (!out.has(trap->trap_type)) {
            out.set(trap->trap_type, array({value, value}));
        } else {
            Array span = out[trap->trap_type].to<Array>();
            span.set(0, mini(to_int(span[0]), value));
            span.set(1, maxi(to_int(span[1]), value));
        }
    }
    return out;
}

// Die Regel: der Schaden jeder der vier schaedigenden Fallen liegt in
// seiner Spanne -- und beruehrt sie an BEIDEN Enden.
void TestDungeonTraps::test_every_damage_span_is_reached_at_both_ends() {
    Dictionary observed = _observed_spans("damage"_s);
    for (Int trap_type : each<Int>(TRAP_SPANS().keys())) {
        assert_true(observed.has(trap_type), "Fallentyp %d kam nicht vor"_s % trap_type);
        Array expected = TRAP_SPANS()[trap_type].to<TypedArray<Int>>();
        Array seen = observed[trap_type].to<Array>();
        assert_eq(
            to_int(seen[0]), to_int(expected[0]),
            "Fallentyp %d: kleinster Schaden %d, erwartet %d (FNR(x)+1 beginnt bei 2)"_s % array({trap_type, seen[0], expected[0]}));
        assert_eq(
            to_int(seen[1]), to_int(expected[1]),
            "Fallentyp %d: groesster Schaden %d, erwartet %d"_s % array({trap_type, seen[1], expected[1]}));
    }
}

// Dasselbe fuer das Astralfeld, das keinen Trefferschaden macht.
void TestDungeonTraps::test_the_astral_field_span_is_reached_at_both_ends() {
    Dictionary observed = _observed_spans("astral_lost"_s);
    Int key = DungeonTrapResult::Type::ASTRAL_FIELD;
    assert_true(observed.has(key), "das Astralfeld kam nicht vor"_s);
    Array seen = observed[key].to<Array>();
    assert_eq(to_int(seen[0]), 2, "twnm Z. 5261 J=FNR(19)+1 beginnt bei 2"_s);
    assert_eq(to_int(seen[1]), 20, "und endet bei 20"_s);
}

// Bewegliches Pruefmass zu den beiden Tests darueber: die Spannen muessen
// sich voneinander UNTERSCHEIDEN. Waeren alle vier gleich, pruefte der
// Test oben nur, dass irgendein Wurf stattfindet -- und ein vertauschter
// Fallentyp fiele nicht auf.
void TestDungeonTraps::test_the_four_spans_are_actually_different() {
    Dictionary uppers;
    for (Int trap_type : each<Int>(TRAP_SPANS().keys())) {
        uppers.set(TRAP_SPANS()[trap_type].to<TypedArray<Int>>()[1], true);
    }
    assert_eq(uppers.size(), TRAP_SPANS().size(), "vier verschiedene Obergrenzen erwartet"_s);
    // Und die Reihenfolge des Originals: Steinschlag < Saeure < Pfeil < Explosion.
    assert_true(
        TRAP_SPANS()[DungeonTrapResult::Type::ROCKFALL].to<TypedArray<Int>>()[1]
        < TRAP_SPANS()[DungeonTrapResult::Type::ACID].to<TypedArray<Int>>()[1]);
    assert_true(
        TRAP_SPANS()[DungeonTrapResult::Type::ACID].to<TypedArray<Int>>()[1]
        < TRAP_SPANS()[DungeonTrapResult::Type::ARROW].to<TypedArray<Int>>()[1]);
    assert_true(
        TRAP_SPANS()[DungeonTrapResult::Type::ARROW].to<TypedArray<Int>>()[1]
        < TRAP_SPANS()[DungeonTrapResult::Type::EXPLOSION].to<TypedArray<Int>>()[1]);
}

// --- Nr. 195: die Klickfolge des Goldfunds haengt an der Menge ----------------

// `twnm`/`twnp` Z. 5206: `FORI=1TOG*1.5:GOSUB30052:NEXT`. Der Klang laeuft
// `INT(G*1.5)`-mal, nicht einmal -- ein Fund von 5 Goldstuecken rattert
// siebenmal, einer von 2 dreimal. Der Port spielte bis zur Korrektur immer
// genau einen Schritt.
void TestDungeonTraps::test_the_gold_click_repeats_with_the_amount() {
    assert_eq(DungeonTrapData::treasure_sound_repeats(2), 3, "2*1.5 = 3.0"_s);
    assert_eq(DungeonTrapData::treasure_sound_repeats(3), 4, "3*1.5 = 4.5, FOR laeuft bis 4"_s);
    assert_eq(DungeonTrapData::treasure_sound_repeats(5), 7, "5*1.5 = 7.5, FOR laeuft bis 7"_s);
    assert_eq(DungeonTrapData::treasure_sound_repeats(37), 55, "37*1.5 = 55.5"_s);
}

// Bewegliches Pruefmass: die Schrittzahl muss sich MIT der Goldmenge
// aendern. Eine feste Zahl -- egal welche -- faellt hier durch, auch die
// alte 1.
void TestDungeonTraps::test_the_gold_sound_steps_follow_the_gold_found() {
    Dictionary lengths;
    for (Int gold : array_of<Int>({2, 3, 5, 37})) {
        TypedArray<Dictionary> steps = DungeonTrapData::build_sound_steps(DungeonTrapResult::Type::TREASURE, false, gold);
        assert_eq(
            steps.size(), DungeonTrapData::treasure_sound_repeats(gold),
            "%d Goldstuecke muessen %d Schritte ergeben"_s % array({gold, DungeonTrapData::treasure_sound_repeats(gold)}));
        for (Dictionary step : steps) {
            assert_eq(to_string(step.get("sound_event_id"_s, ""_s)), "dungeon_treasure_gold_found"_s);
        }
        lengths.set(steps.size(), true);
    }
    assert_eq(lengths.size(), 4, "vier verschiedene Goldmengen, vier verschiedene Laengen"_s);
}

// Und der gewuerfelte Fund selbst traegt die Folge -- nicht nur die
// Hilfsfunktion. Gegenprobe ueber echte Wuerfe.
void TestDungeonTraps::test_a_rolled_treasure_carries_the_repeated_sound() {
    Dictionary samples = _sample_each_type(0);
    Ref<DungeonTrapResult> trap = samples[DungeonTrapResult::Type::TREASURE].to<DungeonTrapResult>();
    assert_gt(trap->gold_found, 0);
    assert_eq(
        trap->sound_steps.size(), DungeonTrapData::treasure_sound_repeats(trap->gold_found),
        "der gewuerfelte Fund von %d muss %d Klangschritte tragen"_s
            % array({trap->gold_found, DungeonTrapData::treasure_sound_repeats(trap->gold_found)}));
}

// --- Nr. 196: die Goldobergrenze des Fallenfunds ------------------------------

// `twnm`/`twnp` Z. 5208 springt nach Z. 3220 `GP=GP+G:IFGP>5E4THENGP=5E4`.
// Der Fallenfund ist also gedeckelt; der Port addierte ungedeckelt.
void TestDungeonTraps::test_trap_gold_is_capped_like_the_original() {
    Int cap = GoldService::get_gold_cap();
    assert_eq(cap, 50000, "Z. 3220 deckelt bei 5E4"_s);
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260826);
    Ref<CharacterData> character = _character();
    character->food = 99;
    character->gold = cap - 1;
    bool found = false;
    for (Int attempt = 0; attempt < 200; ++attempt) {
        Ref<DungeonTurnResult> result = [&] {
            const Ref<DungeonMapData> part1 = _one_cell_map();
            const Ref<DungeonRuntimeState> part2 = _state();
            const Ref<CharacterData> part3 = character;
            const Int part4 = DungeonTurnProcessor::Action::MOVE_FORWARD;
            const Ref<RandomNumberGenerator> part5 = rng;
            return processor->process_action(part1, part2, part3, part4, part5);
        }();
        if (result->trap_result == nullptr) {
            continue;
        }
        if (result->trap_result->trap_type != DungeonTrapResult::Type::TREASURE) {
            character->gold = cap - 1;
            character->vitality = 999;
            character->poison_level = 0;
            continue;
        }
        found = true;
        assert_eq(character->gold, cap, "%d + %d muss bei %d stehenbleiben"_s % array({cap - 1, result->trap_result->gold_found, cap}));
        // Die MELDUNG nennt weiter den vollen Betrag: Z. 5206 druckt `G`,
        // bevor Z. 3220 ueberhaupt erreicht wird.
        assert_eq(result->gold_found, result->trap_result->gold_found);
        break;
    }
    assert_true(found, "der Lauf muss einen Goldfund getroffen haben"_s);
}

// Gegenprobe, damit der Test oben nicht auch mit einer festen Zuweisung
// `character.gold = cap` gruen waere: weit unter der Grenze kommt der volle
// Betrag an.
void TestDungeonTraps::test_trap_gold_below_the_cap_is_added_in_full() {
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260826);
    Ref<CharacterData> character = _character();
    character->food = 99;
    character->gold = 100;
    for (Int attempt = 0; attempt < 200; ++attempt) {
        Int before = character->gold;
        Ref<DungeonTurnResult> result = [&] {
            const Ref<DungeonMapData> part1 = _one_cell_map();
            const Ref<DungeonRuntimeState> part2 = _state();
            const Ref<CharacterData> part3 = character;
            const Int part4 = DungeonTurnProcessor::Action::MOVE_FORWARD;
            const Ref<RandomNumberGenerator> part5 = rng;
            return processor->process_action(part1, part2, part3, part4, part5);
        }();
        if (result->trap_result == nullptr) {
            continue;
        }
        if (result->trap_result->trap_type != DungeonTrapResult::Type::TREASURE) {
            character->vitality = 999;
            character->poison_level = 0;
            continue;
        }
        assert_eq(character->gold, before + result->trap_result->gold_found, "unter der Grenze zaehlt der volle Fund"_s);
        return;
    }
    assert_true(false, "der Lauf muss einen Goldfund getroffen haben"_s);
}

// Die Farbbytes der Fallentabelle (Nr. 453).
void TestDungeonTraps::test_every_branch_has_its_original_colour() {
    Dictionary last_colors = dict(
        {{DungeonTrapResult::Type::WIND, 14},
         {DungeonTrapResult::Type::GAS, 13},
         {DungeonTrapResult::Type::ASTRAL_FIELD, 4},
         {DungeonTrapResult::Type::NEEDLE, 13},
         {DungeonTrapResult::Type::TREASURE, 7}});
    Dictionary named_colors = dict(
        {{DungeonTrapResult::Type::ROCKFALL, 15},
         {DungeonTrapResult::Type::ACID, 15},
         {DungeonTrapResult::Type::ARROW, 15},
         {DungeonTrapResult::Type::EXPLOSION, 8}});
    Dictionary samples = _sample_each_type(0);
    for (Variant trap_type : samples.keys()) {
        Ref<DungeonTrapResult> trap = samples[trap_type].to<DungeonTrapResult>();
        assert_eq(trap->message_colors.size(), trap->messages.size());
        assert_eq(trap->message_colors[0], 7);
        if (last_colors.has(trap_type)) {
            assert_eq(trap->message_colors[-1], last_colors[trap_type], "Fallentyp %d"_s % trap_type);
        } else {
            assert_eq(trap->message_colors[2], named_colors[trap_type], "Fallentyp %d"_s % trap_type);
            assert_eq(trap->message_colors[-1], 10, "Schadenszeile Z. 5222"_s);
        }
    }
}

// Z. 3220, 3404 und 5210 rollen nach der letzten Zeile noch einmal weiter
// (Nr. 454).
void TestDungeonTraps::test_which_branches_end_on_a_blank_line() {
    Dictionary samples = _sample_each_type(0);
    for (Variant trap_type : samples.keys()) {
        assert_eq(
            cast<DungeonTrapResult>(samples[trap_type])->blank_line_after,
            array({DungeonTrapResult::Type::TREASURE, DungeonTrapResult::Type::GAS, DungeonTrapResult::Type::NEEDLE}).has(trap_type),
            "Fallentyp %d"_s % trap_type);
    }
    Dictionary dark = _sample_each_type(0, false);
    assert_true(cast<DungeonTrapResult>(dark[DungeonTrapResult::Type::WIND])->blank_line_after);
}

// Nr. 463: Z. 10000 ueberschreibt `U$`. Nach Truhe, Schadensfalle und
// Astralfeld (Z. 3230/5224/5264) kann Z. 100 deshalb kein Gift wuerfeln.
void TestDungeonTraps::test_the_poison_rests_after_a_redrawn_status_box() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(463);
    Int redrawn = 0;
    Int poisoned_elsewhere = 0;
    for (Int i = 0; i < 600; ++i) {
        Ref<CharacterData> character = _character(5, 5);
        character->food = 99;
        Ref<DungeonTurnResult> result = [&] {
            const Ref<DungeonMapData> part1 = _one_cell_map();
            const Ref<DungeonRuntimeState> part2 = _state();
            const Ref<CharacterData> part3 = character;
            const Int part4 = DungeonTurnProcessor::Action::MOVE_FORWARD;
            const Ref<RandomNumberGenerator> part5 = rng;
            return make<DungeonTurnProcessor>()->process_action(part1, part2, part3, part4, part5);
        }();
        Ref<DungeonTrapResult> trap = result->trap_result;
        if (trap != nullptr && trap->gold_found + trap->damage + trap->astral_lost > 0) {
            redrawn += 1;
            assert_false(result->poison_damage_applied, "Fallentyp %d"_s % trap->trap_type);
        } else if (result->poison_damage_applied) {
            poisoned_elsewhere += 1;
        }
    }
    assert_gt(redrawn, 0);
    assert_gt(poisoned_elsewhere, 0, "nach Gas, Wind und Ausweichen wirkt das Gift weiter"_s);
}

static const ClassBinder<TestDungeonTraps> binder_TestDungeonTraps(
    "TestDungeonTraps", "res://tests/test_dungeon_traps.gd", [](ClassInfo& c) {
        c.test("test_treasure_cave_threshold_has_no_divisor", &TestDungeonTraps::test_treasure_cave_threshold_has_no_divisor);
        c.test("test_kroloc_threshold_divides_by_two_and_a_half", &TestDungeonTraps::test_kroloc_threshold_divides_by_two_and_a_half);
        c.test("test_treasure_gold_scales_with_the_dungeon_level", &TestDungeonTraps::test_treasure_gold_scales_with_the_dungeon_level);
        c.test("test_treasure_message_is_the_original_three_lines", &TestDungeonTraps::test_treasure_message_is_the_original_three_lines);
        c.test("test_treasure_never_shows_the_trap_intro", &TestDungeonTraps::test_treasure_never_shows_the_trap_intro);
        c.test("test_trap_intro_is_two_lines", &TestDungeonTraps::test_trap_intro_is_two_lines);
        c.test("test_evading_ends_the_branch_before_the_type_table", &TestDungeonTraps::test_evading_ends_the_branch_before_the_type_table);
        c.test("test_every_branch_prints_the_original_text", &TestDungeonTraps::test_every_branch_prints_the_original_text);
        c.test("test_astral_field_names_the_amount_it_drains", &TestDungeonTraps::test_astral_field_names_the_amount_it_drains);
        c.test("test_astral_field_line_carries_both_basic_spaces", &TestDungeonTraps::test_astral_field_line_carries_both_basic_spaces);
        c.test(
            "test_only_the_four_damaging_branches_report_hit_points",
            &TestDungeonTraps::test_only_the_four_damaging_branches_report_hit_points);
        c.test("test_gas_poisons_instead_of_stunning", &TestDungeonTraps::test_gas_poisons_instead_of_stunning);
        c.test("test_needle_adds_two_poison_levels_and_no_stun", &TestDungeonTraps::test_needle_adds_two_poison_levels_and_no_stun);
        c.test("test_the_trap_table_has_no_stun_at_all", &TestDungeonTraps::test_the_trap_table_has_no_stun_at_all);
        c.test("test_magic_wind_does_nothing_without_light", &TestDungeonTraps::test_magic_wind_does_nothing_without_light);
        c.test("test_magic_wind_blows_out_a_burning_light", &TestDungeonTraps::test_magic_wind_blows_out_a_burning_light);
        c.test(
            "test_a_sprung_trap_ends_the_turn_before_the_encounter_roll",
            &TestDungeonTraps::test_a_sprung_trap_ends_the_turn_before_the_encounter_roll);
        c.test("test_without_a_trap_the_encounter_roll_still_runs", &TestDungeonTraps::test_without_a_trap_the_encounter_roll_still_runs);
        c.test("test_poison_from_traps_is_capped_at_nine", &TestDungeonTraps::test_poison_from_traps_is_capped_at_nine);
        c.test("test_every_damage_span_is_reached_at_both_ends", &TestDungeonTraps::test_every_damage_span_is_reached_at_both_ends);
        c.test("test_the_astral_field_span_is_reached_at_both_ends", &TestDungeonTraps::test_the_astral_field_span_is_reached_at_both_ends);
        c.test("test_the_four_spans_are_actually_different", &TestDungeonTraps::test_the_four_spans_are_actually_different);
        c.test("test_the_gold_click_repeats_with_the_amount", &TestDungeonTraps::test_the_gold_click_repeats_with_the_amount);
        c.test("test_the_gold_sound_steps_follow_the_gold_found", &TestDungeonTraps::test_the_gold_sound_steps_follow_the_gold_found);
        c.test("test_a_rolled_treasure_carries_the_repeated_sound", &TestDungeonTraps::test_a_rolled_treasure_carries_the_repeated_sound);
        c.test("test_trap_gold_is_capped_like_the_original", &TestDungeonTraps::test_trap_gold_is_capped_like_the_original);
        c.test("test_trap_gold_below_the_cap_is_added_in_full", &TestDungeonTraps::test_trap_gold_below_the_cap_is_added_in_full);
        c.test("test_every_branch_has_its_original_colour", &TestDungeonTraps::test_every_branch_has_its_original_colour);
        c.test("test_which_branches_end_on_a_blank_line", &TestDungeonTraps::test_which_branches_end_on_a_blank_line);
        c.test("test_the_poison_rests_after_a_redrawn_status_box", &TestDungeonTraps::test_the_poison_rests_after_a_redrawn_status_box);
    });

}  // namespace ddd
