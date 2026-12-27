// Uebersetzt aus tests/test_princess_sheila_rescue_sequence.gd
#include "tests/suite.h"

#include "game/dragon_lair/sheila_rescue_sequence.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Reine Ablaufpruefung von SheilaRescueSequence (siehe
// docs/princess_sheila_rescue_demo_analysis.md Abschnitt 2, Bloecke A-N).
class TestPrincessSheilaRescueSequence : public McpTestSuite {
    DDD_CLASS(TestPrincessSheilaRescueSequence, McpTestSuite)
public:
    String suite_name() override;
    void test_sequence_starts_inactive_until_start_called();
    void test_first_step_announces_the_freedom_and_runs_on_without_a_keypress();
    void test_sequence_alternates_text_and_animation_steps();
    void test_dragon_claw_handover_text_is_present_verbatim();
    void test_every_original_wait_point_is_its_own_step();
    void test_no_step_overflows_the_message_window();
    void test_sequence_finishes_after_all_steps_advanced();
    void test_advance_before_start_is_a_safe_no_op();
    void test_every_block_has_one_frame_per_sound_and_wait();
    void test_the_animation_step_delay_is_measured_not_estimated();
    void test_the_base_tick_equals_the_table_entry_for_the_same_loop();
    void test_the_sequence_knows_four_wait_lengths();
    void test_longer_loops_wait_longer();
    void test_the_named_next_costs_more_than_the_plain_one();
    void test_eleven_wait_points_use_the_named_form();
    void test_block_e_uses_its_own_wait_lengths();
};

String TestPrincessSheilaRescueSequence::suite_name() {
    return "princess_sheila_rescue_sequence"_s;
}

void TestPrincessSheilaRescueSequence::test_sequence_starts_inactive_until_start_called() {
    Ref<SheilaRescueSequence> sequence = make<SheilaRescueSequence>();
    assert_false(sequence->is_active());
}

// Abweichung Nr. 329, am Original gemessen: der erste Block wartet NICHT
// auf eine Taste -- Z. 6021 laeuft direkt in die Animation. Bis dahin hiess
// dieser Test "...requires_a_keypress".
void TestPrincessSheilaRescueSequence::test_first_step_announces_the_freedom_and_runs_on_without_a_keypress() {
    Ref<SheilaRescueSequence> sequence = make<SheilaRescueSequence>();
    sequence->start();
    assert_true(sequence->is_active());
    assert_eq(sequence->current_step_kind(), SheilaRescueSequence::StepKind::TEXT);
    assert_false(sequence->current_waits_for_key(), "Z. 6021 hat kein GOSUB900"_s);
    assert_true(sequence->current_starts_with_blank_line(), "Z. 6020 SYS5681:SYS5681"_s);
    assert_true("\\n"_s.join(PackedStringArray(sequence->current_lines())).contains("BEFREIEN"_s));
}

void TestPrincessSheilaRescueSequence::test_sequence_alternates_text_and_animation_steps() {
    Ref<SheilaRescueSequence> sequence = make<SheilaRescueSequence>();
    sequence->start();
    assert_eq(sequence->current_step_kind(), SheilaRescueSequence::StepKind::TEXT);
    sequence->advance();
    assert_eq(sequence->current_step_kind(), SheilaRescueSequence::StepKind::ANIMATION);
    assert_true(
        sequence->current_lines().is_empty(),
        "Original enthaelt in Animationsbloecken keinen Fliesstext -- keine erfundene Ersatzbeschreibung"_s);
}

// Z. 6110-6113, an den Original-PRINT-Grenzen. Der Test prueft die
// ZEILEN, nicht den Satz -- vorher stand der Text als 53-Zeichen-Fliesstext
// und der Vergleich lief auf einer verbundenen Zeichenkette
// (Abweichung Nr. 118).
void TestPrincessSheilaRescueSequence::test_dragon_claw_handover_text_is_present_verbatim() {
    Ref<SheilaRescueSequence> sequence = make<SheilaRescueSequence>();
    sequence->start();
    bool found = false;
    while (!sequence->is_finished()) {
        TypedArray<String> lines = sequence->current_lines();
        if (lines.has("DRACHENKRALLE"_s) && lines.has("SEL FÜR DIE"_s)) {
            assert_eq(
                lines,
                array_of<String>(
                    {"DIE PRINZESSIN"_s, "REICHT DIR DIE"_s, "DRACHENKRALLE"_s, "UND SAGT:"_s, "\"HIER, BENUTZE"_s, "DAS ALS SCHLÜS-"_s,
                     "SEL FÜR DIE"_s, "MAGISCHE TÜR."_s}),
                "Z. 6110-6113 Zeile fuer Zeile"_s);
            found = true;
            break;
        }
        sequence->advance();
    }
    assert_true(found, "Original Zeile 6110-6113 muss wortgetreu enthalten sein"_s);
}

// Der eigentliche Befund von Nr. 118 an dieser Datei: das Original haelt in
// der Rettungsdemo **zwanzigmal** an (`GOSUB900`), der Port tat es
// sechsmal. Wer weiterblaetterte, bekam bis zu neun Absaetze auf einmal.
// (Nr. 118 zaehlte 21 -- das sind die Textbloecke; der erste wartet nicht,
// Nr. 329.)
void TestPrincessSheilaRescueSequence::test_every_original_wait_point_is_its_own_step() {
    Ref<SheilaRescueSequence> sequence = make<SheilaRescueSequence>();
    sequence->start();
    Int text_steps = 0;
    Int waiting_steps = 0;
    while (!sequence->is_finished()) {
        if (sequence->current_step_kind() == SheilaRescueSequence::StepKind::TEXT) {
            text_steps += 1;
        }
        if (sequence->current_waits_for_key()) {
            waiting_steps += 1;
        }
        sequence->advance();
    }
    assert_eq(text_steps, 21, "21 Textbloecke zwischen Z. 6020 und Z. 6138"_s);
    // Nr. 329: gezaehlt und am Original durchgetastet -- 20 `GOSUB900`; der
    // erste Block (Z. 6020/6021) hat keinen.
    assert_eq(waiting_steps, 20, "20 GOSUB900 zwischen Z. 6020 und Z. 6144"_s);
}

// Bewegliches Pruefmass zum Test darueber: kein Halt darf mehr Zeilen
// zeigen, als das Meldungsfenster hat, und keine Zeile breiter sein als es.
// Zaehlte man nur die Schritte, bliebe der Test auch dann gruen, wenn ein
// einzelner Schritt wieder dreissig Zeilen truege.
void TestPrincessSheilaRescueSequence::test_no_step_overflows_the_message_window() {
    Ref<SheilaRescueSequence> sequence = make<SheilaRescueSequence>();
    sequence->start();
    Int widest = 0;
    Int longest_block = 0;
    while (!sequence->is_finished()) {
        TypedArray<String> lines = sequence->current_lines();
        longest_block = maxi(longest_block, lines.size());
        for (String line : lines) {
            widest = maxi(widest, line.length());
        }
        sequence->advance();
    }
    assert_true(
        widest <= IngameScreen::MESSAGE_LOG_LINE_WIDTH,
        "laengste Zeile hat %d Zeichen, das Fenster ist %d breit"_s % array({widest, IngameScreen::MESSAGE_LOG_LINE_WIDTH}));
    assert_true(
        longest_block <= IngameScreen::MESSAGE_LOG_LINE_COUNT,
        "groesster Block hat %d Zeilen, das Fenster fasst %d"_s % array({longest_block, IngameScreen::MESSAGE_LOG_LINE_COUNT}));
    assert_gt(widest, 10, "die Zeilen sind verdaechtig kurz -- misst der Test noch etwas?"_s);
}

void TestPrincessSheilaRescueSequence::test_sequence_finishes_after_all_steps_advanced() {
    Ref<SheilaRescueSequence> sequence = make<SheilaRescueSequence>();
    sequence->start();
    for (Int i = 0; i < 50; ++i) {
        if (sequence->is_finished()) {
            break;
        }
        sequence->advance();
    }
    assert_true(sequence->is_finished());
    assert_false(sequence->is_active());
}

void TestPrincessSheilaRescueSequence::test_advance_before_start_is_a_safe_no_op() {
    Ref<SheilaRescueSequence> sequence = make<SheilaRescueSequence>();
    sequence->advance();
    assert_false(sequence->is_active());
    assert_false(sequence->is_finished());
}

// Abweichung Nr. 402: Bild, Klang und Warteschleife stehen in jedem Schritt
// des Originals genau einmal -- die drei Zaehlungen muessen also gleich sein.
void TestPrincessSheilaRescueSequence::test_every_block_has_one_frame_per_sound_and_wait() {
    Dictionary frames =
        JSON::parse_string(FileAccess::get_file_as_string("res://data/dungeons/dragon_lair_rescue_frames.json"_s))["blocks"_s]
            .to<Dictionary>();
    Ref<SheilaRescueSequence> sequence = make<SheilaRescueSequence>();
    sequence->start();
    TypedArray<Int> counts;
    while (!sequence->is_finished()) {
        if (sequence->current_step_kind() == SheilaRescueSequence::StepKind::ANIMATION) {
            String block = sequence->current_frame_block();
            Int size = sequence->current_sound_event_ids().size();
            counts.append(size);
            assert_eq(sequence->current_wait_loops().size(), size, block);
            assert_eq(frames[block].to<Array>().size(), size, block);
        }
        sequence->advance();
    }
    assert_eq(counts, array_of<Int>({18, 3, 3, 6, 7}));
}

// Abweichung Nr. 240: der Animationstakt war ein Schaetzwert (0,3 s). Das
// Original wartet zwischen den Schritten mit `FORJ=0TO300:NEXT`.
//
// **Nachgemessen 2026-09-03 im laufenden `twnn`** -- dem Treiber, in dem
// die Sequenz wirklich laeuft: **21,07 Jiffies = 0,3512 s**, zwei Laeufe zu
// je 50 Durchlaeufen (1053/1054). Der bisherige Wert 20,73 stammte aus
// `twnp` und lag 1,6 % zu niedrig; der Schaetzwert davor 15 %.
void TestPrincessSheilaRescueSequence::test_the_animation_step_delay_is_measured_not_estimated() {
    assert_true(
        absf(SheilaRescueSequence::ANIMATION_STEP_DELAY_SECONDS - 0.3512) < 0.0001,
        "war %f"_s % SheilaRescueSequence::ANIMATION_STEP_DELAY_SECONDS);
    // 21,07 Jiffies -- bewegliches Pruefmass: der Wert muss die Messung
    // tragen, nicht eine gerundete Drittelsekunde.
    double jiffies = SheilaRescueSequence::ANIMATION_STEP_DELAY_SECONDS * 60.0;
    assert_true(absf(jiffies - 21.07) < 0.01, "war %f Jiffies"_s % jiffies);
    assert_true(SheilaRescueSequence::ANIMATION_STEP_DELAY_SECONDS > 0.3, "der alte Schaetzwert 0,3 lag zu niedrig"_s);
}

// **Der Grundtakt und der Tabelleneintrag muessen dieselbe Zahl sein.**
// Beide bilden `FORJ=0TO300:NEXT` ab; standen sie auseinander, liefe ein
// Schritt ohne eigene Schleifenliste anders als einer mit. Ein bewegliches
// Pruefmass: wer nur eine der beiden Stellen nachzieht, faellt hier auf --
// genau das war bis 2026-09-03 der Fall, als beide noch aus `twnp` kamen
// und die uebrigen Werte aus `twnm`.
void TestPrincessSheilaRescueSequence::test_the_base_tick_equals_the_table_entry_for_the_same_loop() {
    assert_eq(SheilaRescueSequence::WAIT_SECONDS_BY_LOOP()["300"_s].to<double>(), SheilaRescueSequence::ANIMATION_STEP_DELAY_SECONDS);
}

// ----- Die vier Wartezeiten (Abweichung Nr. 240.4) -----

// Bis 2026-09-01 lief jeder Animationsblock mit "Grundtakt mal
// Schrittzahl". Das Original wartet aber je Zeile verschieden lang, und
// eine VIERTE Dauer (`FORJ=0TO600`, `twnn` Z. 6042) fehlte in jeder
// Aufstellung -- auch in der Klassendoku, die von "19 von 24" Schleifen
// sprach. Nachgezaehlt sind es 19 von 28.
void TestPrincessSheilaRescueSequence::test_the_sequence_knows_four_wait_lengths() {
    Array keys = SheilaRescueSequence::WAIT_SECONDS_BY_LOOP().keys();
    keys.sort();
    assert_eq(keys, array({"300"_s, "300J"_s, "500"_s, "600"_s, "800"_s}), "vier Laengen, zwei NEXT-Formen"_s);
    // Die 600er: 38,52 Jiffies. Der einzige Wert der Tabelle, der sich am
    // 2026-09-03 NICHT geaendert hat -- er kam schon aus `twnm`, und `twnn`
    // misst dieselbe Zahl (1926 Jiffies in beiden Laeufen).
    double jiffies = SheilaRescueSequence::WAIT_SECONDS_BY_LOOP()["600"_s].to<double>() * 60.0;
    assert_true(absf(jiffies - 38.52) < 0.05, "war %f Jiffies"_s % jiffies);
}

// Bewegliches Pruefmass: die Werte muessen mit der Schleifenlaenge
// wachsen. Eine versehentlich gleichgesetzte Tabelle faellt hier auf.
void TestPrincessSheilaRescueSequence::test_longer_loops_wait_longer() {
    Dictionary table = SheilaRescueSequence::WAIT_SECONDS_BY_LOOP();
    for (TypedArray<String> pair : array_of<TypedArray<String>>(
             {array_of<String>({"300"_s, "500"_s}), array_of<String>({"500"_s, "600"_s}), array_of<String>({"600"_s, "800"_s})})) {
        assert_true(
            table[pair[1]].to<double>() > table[pair[0]].to<double>(), "0TO%s muss laenger warten als 0TO%s"_s % array({pair[1], pair[0]}));
    }
}

// **Abweichung Nr. 240.5:** ein benanntes `NEXTJ,I` sucht seine
// Zaehlvariable bei jeder Iteration in der Variablentabelle (Nr. 238) und
// kostet deshalb mehr als ein schlichtes `NEXT` -- bei derselben
// Schleifenlaenge. Gemessen in `twnn`: **27,09 gegen 21,07 Jiffies**.
//
// **Seit dem 2026-09-03 ist der Aufschlag AUS DER TABELLE zu rechnen.**
// Bis dahin stand hier das Gegenteil, mit gutem Grund: der `"300"`-Wert
// stammte aus `twnp`, der `"300J"`-Wert aus `twnm`, und ihre Differenz
// waere eine Treibermischung gewesen (6,35 statt 6,00 Jiffies). Jetzt
// kommen beide aus demselben Treiber und demselben Messverfahren -- die
// Tabelle traegt den Aufschlag selbst, und der Test darf ihn nachrechnen
// statt eine zweite Zahl danebenzustellen.
void TestPrincessSheilaRescueSequence::test_the_named_next_costs_more_than_the_plain_one() {
    Dictionary table = SheilaRescueSequence::WAIT_SECONDS_BY_LOOP();
    assert_true(table["300J"_s].to<double>() > table["300"_s].to<double>(), "NEXTJ,I muss teurer sein als NEXT"_s);
    double jiffies = table["300J"_s].to<double>() * 60.0;
    assert_true(absf(jiffies - 27.09) < 0.05, "war %f Jiffies"_s % jiffies);
    double aufschlag = (table["300J"_s].to<double>() - table["300"_s].to<double>()) * 60.0;
    assert_true(absf(aufschlag - 6.02) < 0.05, "Aufschlag war %f Jiffies"_s % aufschlag);
    assert_true(aufschlag / (table["300"_s].to<double>() * 60.0) > 0.25, "das benannte NEXT kostet ueber ein Viertel mehr"_s);
}

// Elf der 35 Wartepunkte tragen die benannte Form (Z. 6026 x3, 6036 x2,
// 6130 x3, 6141 x3). Ein Test, der sie zaehlt -- wer eine Stelle uebersieht,
// sieht es hier.
void TestPrincessSheilaRescueSequence::test_eleven_wait_points_use_the_named_form() {
    Ref<SheilaRescueSequence> sequence = make<SheilaRescueSequence>();
    sequence->start();
    Int named = 0;
    Int total = 0;
    while (!sequence->is_finished()) {
        if (sequence->current_step_kind() == SheilaRescueSequence::StepKind::ANIMATION) {
            for (String key : sequence->current_wait_loops()) {
                total += 1;
                if (key.ends_with("J"_s)) {
                    named += 1;
                }
            }
        }
        sequence->advance();
    }
    assert_eq(named, 11, "elf benannte Wartepunkte"_s);
    // 18 (E) + 3 (H1) + 3 (H2) + 6 (K) + 7 (M). Die beiden Wartepunkte in
    // Z. 6096 und 6126 zaehlen nicht mit -- sie stehen in TEXT-Schritten,
    // nicht in Animationsbloecken.
    assert_eq(total, 37, "37 Wartepunkte in den fuenf Animationsbloecken"_s);
}

// **Das Pruefmass der Abweichung.** Block E hat 18 Wartepunkte mit vier
// verschiedenen Laengen -- mit dem alten "16 mal Grundtakt" war er rund
// ein Drittel zu kurz.
void TestPrincessSheilaRescueSequence::test_block_e_uses_its_own_wait_lengths() {
    Ref<SheilaRescueSequence> sequence = make<SheilaRescueSequence>();
    sequence->start();
    double first_animation = -1.0;
    while (!sequence->is_finished()) {
        if (sequence->current_step_kind() == SheilaRescueSequence::StepKind::ANIMATION) {
            first_animation = sequence->current_duration_seconds();
            break;
        }
        sequence->advance();
    }
    assert_true(first_animation > 0.0, "kein Animationsschritt gefunden"_s);
    double old_way = SheilaRescueSequence::ANIMATION_STEP_DELAY_SECONDS * 16;
    assert_true(first_animation > old_way * 1.3, "Block E dauert jetzt %f statt %f"_s % array({first_animation, old_way}));
    // **Die ZUSAMMENSETZUNG ist die eigentliche Zusicherung**, nicht die
    // Summe: sie kommt aus der Auszaehlung von `twnn` Z. 6024-6044 und
    // aendert sich nicht, wenn eine Messung nachgezogen wird. Die Summe
    // darunter folgt aus ihr und der Tabelle.
    sequence->start();
    Array block_e_loops;
    while (!sequence->is_finished()) {
        if (sequence->current_step_kind() == SheilaRescueSequence::StepKind::ANIMATION) {
            block_e_loops = sequence->current_wait_loops();
            break;
        }
        sequence->advance();
    }
    Dictionary counted;
    for (Variant key : block_e_loops) {
        counted.set(key, to_int(counted.get(key, 0)) + 1);
    }
    assert_eq(counted, dict({{"300"_s, 7}, {"300J"_s, 5}, {"500"_s, 3}, {"600"_s, 1}, {"800"_s, 2}}));
    double expected = 0.0;
    for (Variant key : block_e_loops) {
        expected += SheilaRescueSequence::WAIT_SECONDS_BY_LOOP()[key].to<double>();
    }
    assert_true(absf(first_animation - expected) < 0.0001, "war %f"_s % first_animation);
    // Und die Summe in Zahlen, damit ein stiller Tabellenfehler auffaellt:
    // 7x0,3512 + 5x0,4515 + 3x0,5445 + 1x0,6420 + 2x0,8445 = 8,680 s.
    assert_true(absf(first_animation - 8.680) < 0.01, "war %f"_s % first_animation);
}

static const ClassBinder<TestPrincessSheilaRescueSequence> binder_TestPrincessSheilaRescueSequence(
    "TestPrincessSheilaRescueSequence", "res://tests/test_princess_sheila_rescue_sequence.gd", [](ClassInfo& c) {
        c.test(
            "test_sequence_starts_inactive_until_start_called",
            &TestPrincessSheilaRescueSequence::test_sequence_starts_inactive_until_start_called);
        c.test(
            "test_first_step_announces_the_freedom_and_runs_on_without_a_keypress",
            &TestPrincessSheilaRescueSequence::test_first_step_announces_the_freedom_and_runs_on_without_a_keypress);
        c.test(
            "test_sequence_alternates_text_and_animation_steps",
            &TestPrincessSheilaRescueSequence::test_sequence_alternates_text_and_animation_steps);
        c.test(
            "test_dragon_claw_handover_text_is_present_verbatim",
            &TestPrincessSheilaRescueSequence::test_dragon_claw_handover_text_is_present_verbatim);
        c.test(
            "test_every_original_wait_point_is_its_own_step",
            &TestPrincessSheilaRescueSequence::test_every_original_wait_point_is_its_own_step);
        c.test("test_no_step_overflows_the_message_window", &TestPrincessSheilaRescueSequence::test_no_step_overflows_the_message_window);
        c.test(
            "test_sequence_finishes_after_all_steps_advanced",
            &TestPrincessSheilaRescueSequence::test_sequence_finishes_after_all_steps_advanced);
        c.test("test_advance_before_start_is_a_safe_no_op", &TestPrincessSheilaRescueSequence::test_advance_before_start_is_a_safe_no_op);
        c.test(
            "test_every_block_has_one_frame_per_sound_and_wait",
            &TestPrincessSheilaRescueSequence::test_every_block_has_one_frame_per_sound_and_wait);
        c.test(
            "test_the_animation_step_delay_is_measured_not_estimated",
            &TestPrincessSheilaRescueSequence::test_the_animation_step_delay_is_measured_not_estimated);
        c.test(
            "test_the_base_tick_equals_the_table_entry_for_the_same_loop",
            &TestPrincessSheilaRescueSequence::test_the_base_tick_equals_the_table_entry_for_the_same_loop);
        c.test("test_the_sequence_knows_four_wait_lengths", &TestPrincessSheilaRescueSequence::test_the_sequence_knows_four_wait_lengths);
        c.test("test_longer_loops_wait_longer", &TestPrincessSheilaRescueSequence::test_longer_loops_wait_longer);
        c.test(
            "test_the_named_next_costs_more_than_the_plain_one",
            &TestPrincessSheilaRescueSequence::test_the_named_next_costs_more_than_the_plain_one);
        c.test("test_eleven_wait_points_use_the_named_form", &TestPrincessSheilaRescueSequence::test_eleven_wait_points_use_the_named_form);
        c.test("test_block_e_uses_its_own_wait_lengths", &TestPrincessSheilaRescueSequence::test_block_e_uses_its_own_wait_lengths);
    });

}  // namespace ddd
