// Uebersetzt aus tests/test_skull_keep_credits.gd
#include "tests/suite.h"

#include "game/dialogue/location_dialogue_step.h"
#include "game/locations/skull_keep_controller.h"
#include "game/locations/skull_keep_credits.h"

namespace ddd {

// Prueft den Abspann-Loader (SkullKeepCredits) gegen die extrahierten Daten.
// Die Herleitung steht in docs/skull_keep_analysis.md Abschnitt 10.
class TestSkullKeepCredits : public McpTestSuite {
    DDD_CLASS(TestSkullKeepCredits, McpTestSuite)
public:
    String suite_name() override;
    Ref<SkullKeepCredits> _credits();
    void test_credits_load();
    void test_build_steps_returns_a_fresh_copy();
    void test_all_pictures_have_a_texture();
    void test_sequence_ends_with_wait_then_end();
    void test_pictures_appear_as_picture_steps_in_order();
    void test_epilogue_uses_the_narrator_role();
    void test_picture_modes_are_preserved();
    void test_credits_contain_wait_points();
    void test_the_loader_turns_colour_records_into_steps();
    void test_every_delay_step_carries_a_positive_duration();
    void test_the_white_flash_comes_first_and_black_last();
    void test_the_flier_alternates_thirteen_times_starting_with_block_63();
    void test_every_flier_frame_is_followed_by_its_measured_pause();
    void test_the_light_burst_waits_between_its_two_colours();
    void test_the_flier_sits_where_the_vic_registers_put_it();
    void test_the_two_flier_poses_differ();
    void test_the_fall_is_one_step_in_the_sequence();
    void test_the_fall_colour_table_is_the_original_one();
    void test_the_fall_has_its_six_measured_stages();
    void test_the_fall_figure_has_four_distinct_phases();
    void test_the_whirl_fills_all_twentytwo_rows_from_both_ends();
    void test_the_shrinking_stage_matches_its_measured_total();
};

String TestSkullKeepCredits::suite_name() {
    return "skull_keep_credits"_s;
}

Ref<SkullKeepCredits> TestSkullKeepCredits::_credits() {
    return make<SkullKeepCredits>();
}

void TestSkullKeepCredits::test_credits_load() {
    Ref<SkullKeepCredits> credits = _credits();
    assert_true(credits->is_loaded(), "Abspann konnte nicht geladen werden"_s);
    assert_true(credits->steps.size() > 200, "zu wenige Schritte: %d"_s % credits->steps.size());
}

// Der Renderer verbraucht sein Array, deshalb muss jeder Aufruf eine frische
// Kopie liefern -- sonst laeuft der Abspann nur ein einziges Mal.
void TestSkullKeepCredits::test_build_steps_returns_a_fresh_copy() {
    Ref<SkullKeepCredits> credits = _credits();
    TypedArray<Ref<LocationDialogueStep>> first = credits->build_steps();
    Int size = first.size();
    first.clear();
    assert_eq(credits->build_steps().size(), size, "zweite Kopie ist verkuerzt"_s);
}

void TestSkullKeepCredits::test_all_pictures_have_a_texture() {
    Ref<SkullKeepCredits> credits = _credits();
    for (String picture_id : array_of<String>(
             {"demon_scream"_s, "crystal_sea"_s, "exploding_crystal"_s, "light_burst_white"_s, "light_burst_cyan"_s, "flier_block_63"_s,
              "flier_block_15"_s})) {
        Dictionary record = credits->picture(picture_id);
        assert_true(!record.is_empty(), "Bild fehlt: %s"_s % picture_id);
        assert_true(record.get("texture"_s, Variant()) != nullptr, "Textur fehlt: %s"_s % picture_id);
    }
}

// Z. 5256 ist `GOTO 5256`: das Original kehrt nie ins Spiel zurueck. Der Port
// haengt einen Wartepunkt an, damit das Schlussbild stehen bleibt.
void TestSkullKeepCredits::test_sequence_ends_with_wait_then_end() {
    TypedArray<Ref<LocationDialogueStep>> steps = _credits()->build_steps();
    assert_true(steps.size() >= 2, "Sequenz zu kurz"_s);
    assert_eq(steps[steps.size() - 1]->kind, LocationDialogueStep::Kind::END, "letzter Schritt"_s);
    assert_eq(steps[steps.size() - 2]->kind, LocationDialogueStep::Kind::WAIT, "vorletzter Schritt"_s);
}

void TestSkullKeepCredits::test_pictures_appear_as_picture_steps_in_order() {
    TypedArray<String> seen;
    for (Ref<LocationDialogueStep> step : _credits()->build_steps()) {
        if (step->kind == LocationDialogueStep::Kind::PICTURE) {
            if (step->text.begins_with("flier_"_s)) {
                // Die dreizehn Bildwechsel der Sprite-Animation haben ihre
                // eigenen Pruefmasse weiter unten; hier zaehlt nur, dass sie
                // zwischen dem grossen Bild und dem Strahlenkranz liegen.
                if (seen.is_empty() || seen[seen.size() - 1] != "flier"_s) {
                    seen.append("flier"_s);
                }
                continue;
            }
            seen.append(step->text);
        }
    }
    // `the_end`: Z. 5255 setzt das Schlusswort in die Kartenmitte (Nr. 332).
    assert_eq(
        seen,
        array(
            {"demon_scream"_s, "crystal_sea"_s, "exploding_crystal"_s, "flier"_s, "light_burst_white"_s, "light_burst_cyan"_s,
             "the_end"_s}),
        "Bildreihenfolge"_s);
}

// Der Epilog ab Z. 5200 steht im Original in Gelb ({9E}).
void TestSkullKeepCredits::test_epilogue_uses_the_narrator_role() {
    for (Ref<LocationDialogueStep> step : _credits()->build_steps()) {
        if (step->kind == LocationDialogueStep::Kind::LINE && step->text == "DU PASST NUN"_s) {
            assert_eq(step->role, LocationDialogueStep::Role::NARRATOR, "Epilogfarbe"_s);
            return;
        }
    }
    assert_true(false, "Epilogbeginn fehlt"_s);
}

// Der Schriftzug lief im Original im Textfenster, die beiden anderen Bilder
// ueberschreiben den Kartenbereich.
void TestSkullKeepCredits::test_picture_modes_are_preserved() {
    Ref<SkullKeepCredits> credits = _credits();
    assert_eq(to_string(credits->picture("demon_scream"_s).get("mode"_s, ""_s)), "window"_s, "Schriftzug"_s);
    assert_eq(to_string(credits->picture("exploding_crystal"_s).get("mode"_s, ""_s)), "screen"_s, "grosses Bild"_s);
}

// Die Wartepunkte sind die Stellen, an denen das Original auf eine Taste
// wartet (GOSUB 990) -- ohne sie liefe der Abspann in einem Zug durch.
void TestSkullKeepCredits::test_credits_contain_wait_points() {
    Int waits = 0;
    for (Ref<LocationDialogueStep> step : _credits()->build_steps()) {
        if (step->kind == LocationDialogueStep::Kind::WAIT) {
            waits += 1;
        }
    }
    assert_true(waits >= 13, "zu wenige Wartepunkte: %d"_s % waits);
}

// ----- Die Farbanimation der Explosion (Abweichung Nr. 240.7) -----

// Der Lader muss die zwei neuen Datenarten in Schritte uebersetzen. Ohne
// diesen Test waeren `DELAY` und `SCREEN_COLOR` in der JSON und trotzdem
// nicht im Abspann -- ein Schluessel in einer Datendatei ist keine Regel im
// Spiel (Nr. 176).
void TestSkullKeepCredits::test_the_loader_turns_colour_records_into_steps() {
    Ref<SkullKeepCredits> credits = _credits();
    TypedArray<String> farben;
    Int pausen = 0;
    for (Ref<LocationDialogueStep> step : credits->steps) {
        switch (step->kind) {
            case LocationDialogueStep::Kind::SCREEN_COLOR: {
                farben.append(step->text);
                break;
            }
            case LocationDialogueStep::Kind::DELAY: {
                pausen += 1;
                break;
            }
        }
    }
    assert_eq(
        farben, array_of<String>(
                    {"crystal:3"_s, "crystal:1"_s, "background:1"_s, "landscape:10"_s, "landscape:7"_s, "landscape:10"_s, "landscape:2"_s,
                     "landscape:9"_s, "landscape:11"_s, "background:3"_s, "background:14"_s, "background:6"_s, "background:0"_s}));
    // Achtzehn aus Kristall, Explosion und Druckwelle, vier fuer die Festung,
    // vierzehn aus der Sprite-Animation und eine Schlusspause.
    assert_eq(pausen, 37, "gemessene Wartezeiten"_s);
}

// Die Dauern muessen als Zahl ankommen, nicht als Text. `delay_seconds()`
// liest sie aus `text` -- ein Formatfehler faellt sonst erst im Spiel auf,
// als Abspann ohne Pausen.
void TestSkullKeepCredits::test_every_delay_step_carries_a_positive_duration() {
    Ref<SkullKeepCredits> credits = _credits();
    double summe = 0.0;
    for (Ref<LocationDialogueStep> step : credits->steps) {
        if (step->kind != LocationDialogueStep::Kind::DELAY) {
            continue;
        }
        double seconds = step->delay_seconds();
        assert_true(seconds > 0.0, "Wartezeit ist %f"_s % seconds);
        summe += seconds;
    }
    // Bis zum schwarzen Schirm 9,309 s, Meer und Festung 1,05 s (Nr. 515),
    // Sprite-Animation 0,1 + 13x0,1025 + 0,56 = 1,99 s.
    assert_true(absf(summe - 12.3515) < 0.01, "Summe war %f"_s % summe);
}

// **Bewegliches Pruefmass gegen die Reihenfolge.** Der weisse Blitz
// (Z. 5030) muss VOR der ersten Landschaftsfarbe stehen und Schwarz
// (Z. 5050) als letztes -- eine umsortierte Tabelle faellt hier auf, auch
// wenn alle elf Farben noch da sind.
void TestSkullKeepCredits::test_the_white_flash_comes_first_and_black_last() {
    Ref<SkullKeepCredits> credits = _credits();
    TypedArray<Int> indizes;
    for (Int i = 0, i_end = credits->steps.size(); i < i_end; ++i) {
        if (credits->steps[i]->kind == LocationDialogueStep::Kind::SCREEN_COLOR && !credits->steps[i]->text.begins_with("crystal:"_s)) {
            indizes.append(i);
        }
    }
    assert_true(indizes.size() == 11);
    assert_eq(credits->steps[indizes[0]]->text, "background:1"_s);
    assert_eq(credits->steps[indizes[indizes.size() - 1]]->text, "background:0"_s);
    // Und die Explosion liegt VOR dem Schlusstext "DIE MACHT DES".
    Int text_index = -1;
    for (Int i = 0, i_end = credits->steps.size(); i < i_end; ++i) {
        if (credits->steps[i]->kind == LocationDialogueStep::Kind::LINE && credits->steps[i]->text == "DIE MACHT DES"_s) {
            text_index = i;
            break;
        }
    }
    assert_true(text_index > indizes[indizes.size() - 1], "Z. 5050 steht vor Z. 5050er Text"_s);
}

// ----- Der emporgeschleuderte Spieler (Abweichung Nr. 240.8.1) -----

// `twnq` Z. 5132 `FORI=0TO12:K=78-K:POKE2040,K:...` -- dreizehn Durchlaeufe.
// `K=15` steht VOR der Schleife, der Koerper rechnet aber als Erstes
// `K=78-K`: sichtbar ist zuerst Block **63**, danach abwechselnd. Sieben
// Bilder Block 63, sechs Block 15.
//
// **Bewegliches Pruefmass:** der Test rechnet die Abfolge aus derselben
// Formel nach, statt eine abgetippte Liste zu vergleichen. Eine
// umgedrehte Startpose oder ein Wechsel zu wenig faellt damit auf.
void TestSkullKeepCredits::test_the_flier_alternates_thirteen_times_starting_with_block_63() {
    TypedArray<String> seen;
    for (Ref<LocationDialogueStep> step : _credits()->build_steps()) {
        if (step->kind == LocationDialogueStep::Kind::PICTURE && step->text.begins_with("flier_"_s)) {
            seen.append(step->text);
        }
    }
    TypedArray<String> expected;
    Int block = 15;
    for (Int _i = 0; _i < 13; ++_i) {
        block = 78 - block;
        expected.append("flier_block_%d"_s % block);
    }
    assert_eq(seen, expected, "Bildwechsel des Sprites"_s);
    assert_eq(seen.count("flier_block_63"_s), 7, "sieben Bilder Block 63"_s);
    assert_eq(seen.count("flier_block_15"_s), 6, "sechs Bilder Block 15"_s);
}

// Jeder Bildwechsel traegt seine gemessene Pause -- ohne sie liefen alle
// dreizehn in einem Bildlauf durch und man saehe nur die letzte Pose.
void TestSkullKeepCredits::test_every_flier_frame_is_followed_by_its_measured_pause() {
    TypedArray<Ref<LocationDialogueStep>> steps = _credits()->build_steps();
    Int frames = 0;
    for (Int i = 0, i_end = steps.size() - 1; i < i_end; ++i) {
        if (steps[i]->kind != LocationDialogueStep::Kind::PICTURE) {
            continue;
        }
        if (!steps[i]->text.begins_with("flier_"_s)) {
            continue;
        }
        frames += 1;
        assert_eq(steps[i + 1]->kind, LocationDialogueStep::Kind::DELAY, "hinter %s steht keine Pause"_s % steps[i]->text);
        assert_true(absf(steps[i + 1]->delay_seconds() - 0.1025) < 0.0001, "Pausendauer war %f"_s % steps[i + 1]->delay_seconds());
    }
    assert_eq(frames, 13, "dreizehn Bildwechsel"_s);
}

// Z. 5134: der weisse Strahlenkranz, dann `FORI=0TO500:NEXT` (0,56 s),
// dann erst der cyanfarbene Nachhall aus Z. 5136. Ohne diese Pause blitzte
// beides im selben Bildlauf auf und der weisse Zustand waere unsichtbar.
void TestSkullKeepCredits::test_the_light_burst_waits_between_its_two_colours() {
    TypedArray<Ref<LocationDialogueStep>> steps = _credits()->build_steps();
    for (Int i = 0, i_end = steps.size() - 2; i < i_end; ++i) {
        if (steps[i]->kind != LocationDialogueStep::Kind::PICTURE) {
            continue;
        }
        if (steps[i]->text != "light_burst_white"_s) {
            continue;
        }
        assert_eq(steps[i + 1]->kind, LocationDialogueStep::Kind::DELAY, "Pause fehlt"_s);
        assert_true(absf(steps[i + 1]->delay_seconds() - 0.56) < 0.0001, "Pausendauer war %f"_s % steps[i + 1]->delay_seconds());
        assert_eq(steps[i + 2]->text, "light_burst_cyan"_s, "Nachhall fehlt"_s);
        return;
    }
    assert_true(false, "weisser Strahlenkranz fehlt"_s);
}

// Die Figur steht doppelt hoch und breit auf (104|130). Die
// VIC-Spritekoordinate zaehlt ab dem Rahmenrand -- (104-24|130-50) = (80|80),
// also Spalte 10 / Zeile 10, und ein Spritepixel ist 2x2 Bildschirmpixel:
// 16x16 Spritepixel ergeben 32x32 = vier mal vier Zeichen.
void TestSkullKeepCredits::test_the_flier_sits_where_the_vic_registers_put_it() {
    Ref<SkullKeepCredits> credits = _credits();
    for (String picture_id : array_of<String>({"flier_block_63"_s, "flier_block_15"_s})) {
        Dictionary record = credits->picture(picture_id);
        assert_eq(record.get("origin"_s, Vector2i::ZERO), Vector2i(10, 10), picture_id);
        assert_eq(to_int(record.get("columns"_s, 0)), 4, "%s Breite"_s % picture_id);
        assert_eq(to_int(record.get("rows"_s, 0)), 4, "%s Hoehe"_s % picture_id);
        assert_eq(to_string(record.get("mode"_s, ""_s)), "screen"_s, "%s Ausgabeart"_s % picture_id);
        Ref<Texture2D> texture = cast<Texture2D>(record.get("texture"_s, Variant()));
        assert_true(texture != nullptr, "%s Textur"_s % picture_id);
        assert_eq(texture->get_size(), Vector2(32.0, 32.0), "%s Bildgroesse"_s % picture_id);
    }
}

// Die zwei Posen muessen sich unterscheiden -- eine Verwechslung der
// Quelladressen in Z. 7-10 ergaebe zweimal dieselbe Figur, und die
// Animation stuende still, ohne dass ein Zaehltest das merkt.
void TestSkullKeepCredits::test_the_two_flier_poses_differ() {
    Ref<SkullKeepCredits> credits = _credits();
    Ref<Texture2D> a = cast<Texture2D>(credits->picture("flier_block_63"_s).get("texture"_s, Variant()));
    Ref<Texture2D> b = cast<Texture2D>(credits->picture("flier_block_15"_s).get("texture"_s, Variant()));
    assert_true(a != nullptr && b != nullptr, "Texturen fehlen"_s);
    assert_true(a->get_image()->get_data() != b->get_image()->get_data(), "beide Posen sind bildgleich"_s);
}

// ----- Der Sturz ins Nichts (Abweichung Nr. 248) -------------------------

// Der Sturz kommt als Datenblock, nicht als Schrittfolge. In der Sequenz
// steht genau EIN Schritt -- die Naht, an der der Abspann die Ausgabe
// abgibt (Z. 5220).
void TestSkullKeepCredits::test_the_fall_is_one_step_in_the_sequence() {
    TypedArray<String> effects;
    for (Ref<LocationDialogueStep> step : _credits()->build_steps()) {
        if (step->kind == LocationDialogueStep::Kind::EFFECT) {
            effects.append(step->text);
        }
    }
    assert_eq(effects.count("skull_keep_fall_into_nothing"_s), 1, "genau eine Naht"_s);
    // Und sie liegt hinter dem letzten Text des Epilogs (Z. 5216) und vor
    // dem Schlussteil (Z. 5240).
    TypedArray<Ref<LocationDialogueStep>> steps = _credits()->build_steps();
    Int naht = -1;
    Int raum = -1;
    Int wo = -1;
    for (Int i = 0, i_end = steps.size(); i < i_end; ++i) {
        if (steps[i]->kind == LocationDialogueStep::Kind::EFFECT && steps[i]->text == "skull_keep_fall_into_nothing"_s) {
            naht = i;
        } else if (steps[i]->kind == LocationDialogueStep::Kind::LINE) {
            if (steps[i]->text == "UND RAUM..."_s) {
                raum = i;
            } else if (steps[i]->text == "WO DU WOHL"_s && wo < 0) {
                wo = i;
            }
        }
    }
    assert_true(raum >= 0 && naht > raum, "der Sturz steht hinter Z. 5216"_s);
    assert_true(wo > naht, "und vor Z. 5240"_s);
}

// Die 24-Byte-Farbtabelle bei `$C100` -- sechs Vierergruppen, jede beginnt
// mit Schwarz. Sie kommt aus `ddd.scrl.prg`, nicht aus dem Treiber.
void TestSkullKeepCredits::test_the_fall_colour_table_is_the_original_one() {
    // JSON kennt nur Fliesskommazahlen -- der Vergleich läuft über `int`.
    TypedArray<Int> table;
    for (Variant value : _credits()->fall_colour_table()) {
        table.append(to_int(value));
    }
    assert_eq(table.size(), 24, "24 Farben"_s);
    assert_eq(table, array_of<Int>({0, 2, 10, 7, 0, 6, 4, 10, 0, 11, 12, 15, 0, 6, 14, 3, 0, 6, 5, 13, 0, 9, 8, 7}));
    // Bewegliches Prüfmaß: JEDE Vierergruppe beginnt mit Schwarz -- daher
    // die schwarzen Zwischenzeilen im Bild.
    for (Int group = 0; group < 6; ++group) {
        assert_eq(table[group * 4], 0, "Gruppe %d beginnt nicht mit Schwarz"_s % group);
    }
}

// Die sechs Stufen aus Z. 5222-5232 mit ihren im laufenden `twnq`
// gemessenen Dauern.
void TestSkullKeepCredits::test_the_fall_has_its_six_measured_stages() {
    Array stages = _credits()->fall_stages();
    assert_eq(stages.size(), 6, "sechs Stufen"_s);
    Array expected_steps = array({0, 13, 19, 25, 126, 100});
    Array expected_lines = array({5222, 5224, 5226, 5228, 5230, 5232});
    for (Int i = 0, i_end = stages.size(); i < i_end; ++i) {
        Dictionary stage = stages[i].to<Dictionary>();
        assert_eq(to_int(stage.get("basic_line"_s, 0)), expected_lines[i], "Zeile der Stufe %d"_s % i);
        assert_eq(to_int(stage.get("steps"_s, -1)), expected_steps[i], "Schritte der Stufe %d"_s % i);
    }
    // Z. 5222 wartet auf eine Taste -- das ist der Grund, warum der Sturz
    // keine Schrittfolge sein kann.
    assert_true(truthy(stages[0].to<Dictionary>().get("until_key"_s, false)), "Z. 5222 wartet auf eine Taste"_s);
    // Die Figur verblasst 1 -> 15 -> 12 -> 11 und ist ab Z. 5230 weg.
    TypedArray<Int> colours;
    for (Int i = 0; i < 4; ++i) {
        colours.append(to_int(stages[i].to<Dictionary>().get("colour_index"_s, -1)));
    }
    assert_eq(colours, array_of<Int>({1, 15, 12, 11}), "die Farben aus $C201"_s);
    assert_true(truthy(stages[3].to<Dictionary>().get("clear_after"_s, false)), "SYS49440 am Ende von Z. 5228"_s);
    for (Int i : array_of<Int>({4, 5})) {
        assert_false(truthy(stages[i].to<Dictionary>().get("figure"_s, true)), "ab Z. 5230 ist die Figur weg"_s);
    }
}

// Die vier Phasen der Figur. Sie müssen sich unterscheiden -- vier gleiche
// Texturen sähen aus wie eine stehende Gestalt.
void TestSkullKeepCredits::test_the_fall_figure_has_four_distinct_phases() {
    Dictionary figure = _credits()->fall_into_nothing.get("figure"_s, Dictionary()).to<Dictionary>();
    Array textures = figure.get("textures"_s, Array()).to<Array>();
    assert_eq(textures.size(), 4, "vier Phasen"_s);
    TypedArray<PackedByteArray> seen;
    for (Variant texture : textures) {
        Ref<Texture2D> t = cast<Texture2D>(texture);
        assert_true(t != nullptr, "Textur fehlt"_s);
        assert_eq(t->get_size(), Vector2(16.0, 16.0), "2x2 Zeichen"_s);
        PackedByteArray data = t->get_image()->get_data();
        for (PackedByteArray other : seen) {
            assert_true(data != other, "zwei Phasen sind bildgleich"_s);
        }
        seen.append(data);
    }
}

// **Der Algorithmus aus `$C15A`, ohne Szene geprüft.** Elf Durchläufe, je
// eine Zeile von oben und eine von unten, die Zeiger zählen rückwärts und
// springen von 1 auf 24.
void TestSkullKeepCredits::test_the_whirl_fills_all_twentytwo_rows_from_both_ends() {
    Array table = _credits()->fall_colour_table();
    Dictionary colours = SkullKeepController::fall_row_colours(table, 1, 13);
    assert_eq(colours.size(), 22, "alle 22 Zeilen bekommen eine Farbe"_s);
    for (Int row = 1; row < 23; ++row) {
        assert_true(colours.has(row), "Zeile %d fehlt"_s % row);
    }
    // Zeiger 1 -> der erste Schritt springt auf 24: Zeile 1 trägt TAB[23].
    assert_eq(to_int(colours[1]), to_int(table[23]), "Zeile 1 nach dem Umlauf 1 -> 24"_s);
    // Zeiger 13 -> 12: Zeile 22 trägt TAB[11].
    assert_eq(to_int(colours[22]), to_int(table[11]), "Zeile 22 vom unteren Zeiger"_s);
}

// **Bewegliches Prüfmaß gegen die gemessene Gesamtdauer.** Die 126
// Schritte aus Z. 5230 haben je eine andere Pause; ihre Summe ist in
// `twnq` mit 380 Jiffies gemessen. Eine falsche Gerade fällt hier auf,
// auch wenn jeder Einzelwert plausibel aussieht.
void TestSkullKeepCredits::test_the_shrinking_stage_matches_its_measured_total() {
    Array stages = _credits()->fall_stages();
    Dictionary stage = stages[4].to<Dictionary>();
    double total = 0.0;
    for (Int index = 0, index_end = to_int(stage.get("steps"_s, 0)); index < index_end; ++index) {
        total += SkullKeepController::fall_shrinking_seconds(
            index, to_float(stage.get("shrinking_from"_s, 25.0)), to_float(stage.get("shrinking_step"_s, 0.2)));
    }
    double measured = to_float(stage.get("total_seconds"_s, 0.0));
    assert_true(absf(measured - 380.0 / 60.0) < 0.001, "gemessen sind 380 Jiffies"_s);
    assert_true(absf(total - measured) / measured < 0.01, "gerechnet %f gegen gemessen %f"_s % array({total, measured}));
}

static const ClassBinder<TestSkullKeepCredits> binder_TestSkullKeepCredits(
    "TestSkullKeepCredits", "res://tests/test_skull_keep_credits.gd", [](ClassInfo& c) {
        c.test("test_credits_load", &TestSkullKeepCredits::test_credits_load);
        c.test("test_build_steps_returns_a_fresh_copy", &TestSkullKeepCredits::test_build_steps_returns_a_fresh_copy);
        c.test("test_all_pictures_have_a_texture", &TestSkullKeepCredits::test_all_pictures_have_a_texture);
        c.test("test_sequence_ends_with_wait_then_end", &TestSkullKeepCredits::test_sequence_ends_with_wait_then_end);
        c.test("test_pictures_appear_as_picture_steps_in_order", &TestSkullKeepCredits::test_pictures_appear_as_picture_steps_in_order);
        c.test("test_epilogue_uses_the_narrator_role", &TestSkullKeepCredits::test_epilogue_uses_the_narrator_role);
        c.test("test_picture_modes_are_preserved", &TestSkullKeepCredits::test_picture_modes_are_preserved);
        c.test("test_credits_contain_wait_points", &TestSkullKeepCredits::test_credits_contain_wait_points);
        c.test("test_the_loader_turns_colour_records_into_steps", &TestSkullKeepCredits::test_the_loader_turns_colour_records_into_steps);
        c.test(
            "test_every_delay_step_carries_a_positive_duration", &TestSkullKeepCredits::test_every_delay_step_carries_a_positive_duration);
        c.test("test_the_white_flash_comes_first_and_black_last", &TestSkullKeepCredits::test_the_white_flash_comes_first_and_black_last);
        c.test(
            "test_the_flier_alternates_thirteen_times_starting_with_block_63",
            &TestSkullKeepCredits::test_the_flier_alternates_thirteen_times_starting_with_block_63);
        c.test(
            "test_every_flier_frame_is_followed_by_its_measured_pause",
            &TestSkullKeepCredits::test_every_flier_frame_is_followed_by_its_measured_pause);
        c.test(
            "test_the_light_burst_waits_between_its_two_colours",
            &TestSkullKeepCredits::test_the_light_burst_waits_between_its_two_colours);
        c.test(
            "test_the_flier_sits_where_the_vic_registers_put_it",
            &TestSkullKeepCredits::test_the_flier_sits_where_the_vic_registers_put_it);
        c.test("test_the_two_flier_poses_differ", &TestSkullKeepCredits::test_the_two_flier_poses_differ);
        c.test("test_the_fall_is_one_step_in_the_sequence", &TestSkullKeepCredits::test_the_fall_is_one_step_in_the_sequence);
        c.test("test_the_fall_colour_table_is_the_original_one", &TestSkullKeepCredits::test_the_fall_colour_table_is_the_original_one);
        c.test("test_the_fall_has_its_six_measured_stages", &TestSkullKeepCredits::test_the_fall_has_its_six_measured_stages);
        c.test("test_the_fall_figure_has_four_distinct_phases", &TestSkullKeepCredits::test_the_fall_figure_has_four_distinct_phases);
        c.test(
            "test_the_whirl_fills_all_twentytwo_rows_from_both_ends",
            &TestSkullKeepCredits::test_the_whirl_fills_all_twentytwo_rows_from_both_ends);
        c.test(
            "test_the_shrinking_stage_matches_its_measured_total",
            &TestSkullKeepCredits::test_the_shrinking_stage_matches_its_measured_total);
    });

}  // namespace ddd
