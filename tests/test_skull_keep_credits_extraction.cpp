// Uebersetzt aus tests/test_skull_keep_credits_extraction.gd
#include "tests/suite.h"

namespace ddd {

// Prueft die extrahierten Abspanndaten (ddd.twnq.prg Z. 5010-5256) gegen die
// in docs/skull_keep_analysis.md Abschnitt 10 belegten Befunde. Vorbild:
// tests/test_skull_keep_map_extraction.gd -- dieselbe Trennung zwischen
// "Datei existiert und ist plausibel" und "Regel steht so im Original".
class TestSkullKeepCreditsExtraction : public McpTestSuite {
    DDD_CLASS(TestSkullKeepCreditsExtraction, McpTestSuite)
public:
    inline static const String CREDITS_JSON = "res://data/skull_keep/skull_keep_credits.json"_s;
    static const TypedArray<String>& GENERATED_FILES();
    // Die Reihenfolge, in der die Bilder im Abspann erscheinen (Z. 5020, 5100,
    // 5134/5136). Der Strahlenkranz blitzt zweimal auf -- weiss, dann cyan.
    // Die Bilder in der Reihenfolge, in der sie im Abspann erscheinen -- die
    // dreizehn Bildwechsel der Sprite-Animation (Z. 5132) hier zu einem Eintrag
    // zusammengefasst, sie haben ihre eigenen Pruefmasse.
    static const TypedArray<String>& PICTURE_ORDER();
    // Nur diese Schrittarten kommen im Abspann vor; `LocationDialogueStep` kennt
    // sie bereits, `PICTURE` kommt neu dazu.
    // `EFFECT` kam 2026-08-10 dazu: die vier Klangzeilen des Abspanns
    // (Z. 5004/5030/5042/5132) tragen keinen Text und stehen trotzdem MITTEN im
    // Textfluss -- als eigener Schritt landen sie an ihrer Stelle statt am Rand.
    // `DELAY` und `SCREEN_COLOR` sind seit dem 2026-09-03 dabei: die
    // Farbanimation der Explosion (`twnq` Z. 5030-5050, Abweichung Nr. 240.7).
    static const TypedArray<String>& KINDS();

    String suite_name() override;
    Dictionary _credits();
    Array _sequence();
    TypedArray<String> _lines();
    void test_generated_files_exist();
    void test_pictures_are_declared_with_size_and_origin();
    void test_demon_scream_is_window_output_others_are_full_screen();
    void test_sequence_uses_only_known_kinds();
    void test_pictures_appear_in_original_order();
    void test_demon_scream_keeps_its_top_line();
    void test_closing_questions_are_preceded_by_a_long_scroll();
    void test_sequence_ends_with_teaser_and_end_marker();
    void test_umlauts_survive_the_extraction();
    void test_no_empty_text_lines();
    void test_epilogue_switches_to_the_narrator_colour();
    void test_the_explosion_colours_follow_the_original_order();
    void test_only_three_colour_targets_exist();
    void test_the_measured_waits_stand_at_their_lines();
    void test_each_colour_change_waits_first();
    void test_the_flier_blocks_name_their_building_lines();
    void test_the_two_sprite_blocks_add_up_to_seventyeight();
    void test_the_sequence_carries_thirteen_flier_frames();
    void test_the_shockwave_carries_five_numbered_rows();
    void test_the_shockwave_sound_comes_before_the_rows();
    void test_the_fall_block_is_complete();
    void test_the_four_fall_figure_files_exist();
    void test_the_fall_names_its_machine_code_source();
    Int _blanks_before(String text);
    void test_a_wait_point_scrolls_twice_after_the_key();
    void test_gosub_999_before_a_print_is_one_blank_line();
    void test_piled_up_scrolls_match_the_measured_window();
    void test_the_blank_lines_come_when_the_window_scrolls();
    void test_the_end_stands_in_the_middle_of_the_map();
    void test_a_line_without_home_after_a_full_line_scrolls_once_more();
    void test_the_opening_lines_inherit_cyan();
};

const TypedArray<String>& TestSkullKeepCreditsExtraction::GENERATED_FILES() {
    static const TypedArray<String> value = array_of<String>(
        {"data/skull_keep/skull_keep_credits.json"_s, "assets/generated/skull_keep/credits_demon_scream.png"_s,
         "assets/generated/skull_keep/credits_exploding_crystal.png"_s, "assets/generated/skull_keep/credits_crystal_sea.png"_s,
         "assets/generated/skull_keep/credits_light_burst_white.png"_s, "assets/generated/skull_keep/credits_light_burst_cyan.png"_s,
         "assets/generated/skull_keep/credits_flier_block_63.png"_s, "assets/generated/skull_keep/credits_flier_block_15.png"_s,
         "assets/generated/skull_keep/credits_the_end.png"_s});
    return value;
}

const TypedArray<String>& TestSkullKeepCreditsExtraction::PICTURE_ORDER() {
    static const TypedArray<String> value = array_of<String>(
        {"demon_scream"_s, "crystal_sea"_s, "exploding_crystal"_s, "light_burst_white"_s, "light_burst_cyan"_s, "flier_block_63"_s,
         "flier_block_15"_s, "the_end"_s});
    return value;
}

const TypedArray<String>& TestSkullKeepCreditsExtraction::KINDS() {
    static const TypedArray<String> value =
        array_of<String>({"LINE"_s, "BLANK"_s, "WAIT"_s, "PICTURE"_s, "EFFECT"_s, "DELAY"_s, "SCREEN_COLOR"_s});
    return value;
}

String TestSkullKeepCreditsExtraction::suite_name() {
    return "skull_keep_credits_extraction"_s;
}

Dictionary TestSkullKeepCreditsExtraction::_credits() {
    String text = FileAccess::get_file_as_string(CREDITS_JSON);
    assert_true(!text.is_empty(), "Datei leer oder fehlt: %s"_s % CREDITS_JSON);
    Variant data = JSON::parse_string(text);
    assert_true(is<Dictionary>(data), "JSON ist kein Objekt: %s"_s % CREDITS_JSON);
    return data.to<Dictionary>();
}

Array TestSkullKeepCreditsExtraction::_sequence() {
    return _credits().get("sequence"_s, Array()).to<Array>();
}

TypedArray<String> TestSkullKeepCreditsExtraction::_lines() {
    TypedArray<String> out;
    for (Variant step : _sequence()) {
        if (to_string(step.to<Dictionary>().get("kind"_s, ""_s)) == "LINE"_s) {
            out.append(to_string(step.to<Dictionary>().get("text"_s, ""_s)));
        }
    }
    return out;
}

// --- Erzeugte Dateien ---

void TestSkullKeepCreditsExtraction::test_generated_files_exist() {
    for (String path : GENERATED_FILES()) {
        assert_true(FileAccess::file_exists("res://"_s + path), "fehlt: %s"_s % path);
    }
}

void TestSkullKeepCreditsExtraction::test_pictures_are_declared_with_size_and_origin() {
    Array pictures = _credits().get("pictures"_s, Array()).to<Array>();
    assert_eq(pictures.size(), PICTURE_ORDER().size(), "Bildanzahl"_s);
    for (Variant entry : pictures) {
        Dictionary picture = entry.to<Dictionary>();
        assert_true(to_int(picture.get("columns"_s, 0)) > 0, "Breite fehlt"_s);
        assert_true(to_int(picture.get("rows"_s, 0)) > 0, "Hoehe fehlt"_s);
        assert_true(
            picture.has("origin_x"_s) && picture.has("origin_y"_s), "Bildschirmposition fehlt: %s"_s % picture.get("picture_id"_s, "?"_s));
    }
}

// Der Schriftzug steht im Textfenster (Z. 5020-5022 mit SYS5681), die beiden
// anderen Bilder ueberschreiben ueber echte Cursorpositionierung den
// Kartenbereich. Die Darstellungsschicht muss das auseinanderhalten.
void TestSkullKeepCreditsExtraction::test_demon_scream_is_window_output_others_are_full_screen() {
    Dictionary modes;
    for (Variant entry : _credits().get("pictures"_s, Array()).to<Array>()) {
        Dictionary picture = entry.to<Dictionary>();
        modes.set(to_string(picture.get("picture_id"_s, ""_s)), to_string(picture.get("mode"_s, ""_s)));
    }
    assert_eq(modes.get("demon_scream"_s, ""_s), "window"_s, "Schriftzug ist Textfensterausgabe"_s);
    assert_eq(modes.get("exploding_crystal"_s, ""_s), "screen"_s, "grosses Bild ist Vollbild"_s);
    assert_eq(modes.get("light_burst_white"_s, ""_s), "screen"_s, "Strahlenkranz ist Vollbild"_s);
}

// --- Sequenz ---

void TestSkullKeepCreditsExtraction::test_sequence_uses_only_known_kinds() {
    Array sequence = _sequence();
    assert_true(sequence.size() > 0, "Sequenz ist leer"_s);
    for (Variant step : sequence) {
        String kind = to_string(step.to<Dictionary>().get("kind"_s, ""_s));
        assert_true(KINDS().has(kind), "unbekannte Schrittart: %s"_s % kind);
    }
}

void TestSkullKeepCreditsExtraction::test_pictures_appear_in_original_order() {
    TypedArray<String> seen;
    for (Variant step : _sequence()) {
        Dictionary entry = step.to<Dictionary>();
        if (to_string(entry.get("kind"_s, ""_s)) != "PICTURE"_s) {
            continue;
        }
        String picture_id = to_string(entry.get("picture_id"_s, ""_s));
        if (picture_id.begins_with("flier_"_s)) {
            if (!seen.is_empty() && seen[seen.size() - 1] == "flier"_s) {
                continue;
            }
            seen.append("flier"_s);
            continue;
        }
        seen.append(picture_id);
    }
    assert_eq(
        seen,
        array(
            {"demon_scream"_s, "crystal_sea"_s, "exploding_crystal"_s, "flier"_s, "light_burst_white"_s, "light_burst_cyan"_s,
             "the_end"_s}),
        "Bildreihenfolge im Abspann"_s);
}

// Z. 5020 beginnt mit `GOSUB 999`. Ein Extraktor, der beim ersten GOSUB
// abbricht, verliert die oberste Zeile des Schriftzugs -- deshalb muss das
// Bild fuenf Zeilen hoch sein.
void TestSkullKeepCreditsExtraction::test_demon_scream_keeps_its_top_line() {
    for (Variant entry : _credits().get("pictures"_s, Array()).to<Array>()) {
        Dictionary picture = entry.to<Dictionary>();
        if (to_string(picture.get("picture_id"_s, ""_s)) == "demon_scream"_s) {
            assert_eq(to_int(picture.get("rows"_s, 0)), 5, "Schriftzug hat fuenf Zeilen"_s);
            return;
        }
    }
    assert_true(false, "Bild demon_scream fehlt"_s);
}

// Z. 5240-5246: `FOR I=0 TO 9 : GOSUB 999 : NEXT` scrollt das Fenster zwanzig
// Mal, bevor die Schlussfragen erscheinen. Wer die Schleife uebersieht,
// zaehlt nur zwei. Das `PRINT` dahinter schreibt in die zuletzt geschobene
// Zeile -- also neunzehn Leerzeilen, nicht zwanzig (Abweichung Nr. 332).
void TestSkullKeepCreditsExtraction::test_closing_questions_are_preceded_by_a_long_scroll() {
    Array sequence = _sequence();
    for (Int index = 0, index_end = sequence.size(); index < index_end; ++index) {
        Dictionary entry = sequence[index].to<Dictionary>();
        if (to_string(entry.get("kind"_s, ""_s)) != "LINE"_s) {
            continue;
        }
        if (to_string(entry.get("text"_s, ""_s)) != "WO DU WOHL"_s) {
            continue;
        }
        Int blanks = 0;
        Int back = index - 1;
        while (back >= 0 && to_string(sequence[back].to<Dictionary>().get("kind"_s, ""_s)) == "BLANK"_s) {
            blanks += 1;
            back -= 1;
        }
        assert_eq(blanks, 19, "Leerzeilen vor der ersten Schlussfrage"_s);
        return;
    }
    assert_true(false, "Schlussfrage 'WO DU WOHL' fehlt"_s);
}

// Der Abspann endet mit dem Teaser auf den zweiten Teil und dem Schlusswort.
// Das steht seit Abweichung Nr. 332 NICHT mehr im Fenster: Z. 5255 setzt es
// per {HOME} und elf {DOWN} in Zeile 11 der Karte.
void TestSkullKeepCreditsExtraction::test_sequence_ends_with_teaser_and_end_marker() {
    TypedArray<String> lines = _lines();
    assert_true(lines.size() > 0, "keine Textzeilen"_s);
    assert_eq(lines[lines.size() - 1].strip_edges(), "BILDSCHIRM"_s, "letzte Fensterzeile"_s);
    assert_true(!lines.has("    - E  N  D  E -"_s), "das Schlusswort ist keine Fensterzeile"_s);
    String joined = "|"_s.join(PackedStringArray(lines));
    assert_true(joined.contains("DIE SCHWARZE"_s), "Teaser Zeile 1"_s);
    assert_true(joined.contains("FESTUNG"_s), "Teaser Zeile 2"_s);
}

// Umlaute stehen im Original als PETSCII 0x5B/0x5C/0x5D und muessen als
// Ä/Ö/Ü ankommen, nicht als ASCII-Ersatz.
void TestSkullKeepCreditsExtraction::test_umlauts_survive_the_extraction() {
    String joined = "|"_s.join(PackedStringArray(_lines()));
    assert_true(joined.contains("KRISTALL GLÜHT"_s), "Ü aus Z. 5010"_s);
    assert_true(joined.contains("DER ERZDÄMON"_s), "Ä aus Z. 5016"_s);
    assert_true(joined.contains("HÖLLE GESCHLEU-"_s), "Ö aus Z. 5054"_s);
}

// Keine Textzeile darf leer sein: Leerzeilen entstehen im Original
// ausschliesslich ueber GOSUB 999 und sind deshalb BLANK-Schritte. Eine leere
// LINE waere der Grafikrest von Z. 5114/5136.
void TestSkullKeepCreditsExtraction::test_no_empty_text_lines() {
    for (Variant step : _sequence()) {
        Dictionary entry = step.to<Dictionary>();
        if (to_string(entry.get("kind"_s, ""_s)) == "LINE"_s) {
            assert_true(!to_string(entry.get("text"_s, ""_s)).is_empty(), "leere Textzeile aus Z. %s"_s % entry.get("basic_line"_s, "?"_s));
        }
    }
}

// Die Rollen tragen die Farben des Originals. Der Epilog ab Z. 5200 steht in
// Gelb ({9E} -> NARRATOR), die Schilderung davor in Hellgruen ({99} -> SPEECH).
void TestSkullKeepCreditsExtraction::test_epilogue_switches_to_the_narrator_colour() {
    for (Variant step : _sequence()) {
        Dictionary entry = step.to<Dictionary>();
        if (to_string(entry.get("kind"_s, ""_s)) == "LINE"_s && to_string(entry.get("text"_s, ""_s)) == "DU PASST NUN"_s) {
            assert_eq(to_string(entry.get("role"_s, ""_s)), "NARRATOR"_s, "Epilogfarbe"_s);
            return;
        }
    }
    assert_true(false, "Epilogbeginn 'DU PASST NUN' fehlt"_s);
}

// ----- Die Farbanimation der Explosion (Abweichung Nr. 240.7) -----

// `twnq` Z. 5030-5050. Zwei Kanaele, beide mit einer Portflaeche:
// `background` ist `POKEV+33` ($D021), `landscape` sind die
// Farbtabellenzellen `$C800+4`/`$C800+8` (`POKE51204`/`POKE51208`), also
// die Kachelarten 4 und 8.
//
// `POKEV+32` ($D020, Rahmen) steht in denselben Zeilen und wird bewusst
// NICHT nachgebaut (Nr. 223) -- deshalb traegt jeder Hintergrundschritt
// genau einen Wert und es gibt kein Rahmenziel.
void TestSkullKeepCreditsExtraction::test_the_explosion_colours_follow_the_original_order() {
    TypedArray<String> farben;
    for (Variant step : _sequence()) {
        Dictionary entry = step.to<Dictionary>();
        if (to_string(entry.get("kind"_s, ""_s)) != "SCREEN_COLOR"_s) {
            continue;
        }
        farben.append("%s:%d"_s % array({to_string(entry.get("target"_s, ""_s)), to_int(entry.get("color_index"_s, -1))}));
    }
    assert_eq(
        farben, array_of<String>({
                    "crystal:3"_s,  // 5000 POKE51230,3  cyan (Nr. 515)

                    "crystal:1"_s,  // 5006 POKE51230,1  weiss

                    "background:1"_s,  // 5030 POKEV+33,1   weiss

                    "landscape:10"_s,  // 5032 POKE51204,10 hellrot

                    "landscape:7"_s,  // 5034 gelb

                    "landscape:10"_s,  // 5035 hellrot

                    "landscape:2"_s,  // 5036 rot

                    "landscape:9"_s,  // 5037 braun

                    "landscape:11"_s,  // 5038 dunkelgrau

                    "background:3"_s,  // 5040 cyan

                    "background:14"_s,  // 5046 hellblau

                    "background:6"_s,  // 5048 blau

                    "background:0"_s  // 5050 schwarz
                }));
}

// Kein Ziel ausser diesen dreien -- ein Tippfehler in der Erzeugertabelle
// faellt sonst erst im Spiel auf, wo er gar nichts tut.
void TestSkullKeepCreditsExtraction::test_only_three_colour_targets_exist() {
    for (Variant step : _sequence()) {
        Dictionary entry = step.to<Dictionary>();
        if (to_string(entry.get("kind"_s, ""_s)) != "SCREEN_COLOR"_s) {
            continue;
        }
        assert_true(
            array({"background"_s, "landscape"_s, "crystal"_s}).has(to_string(entry.get("target"_s, ""_s))),
            "unbekanntes Farbziel: %s"_s % entry.get("target"_s, ""_s));
    }
}

// Die Zeiten von Bild zu Bild, im durchgespielten `twnq` gemessen (Nr. 515):
// Warteschleife, POKEs und `SYS4361` zusammen, je BASIC-Zeile.
void TestSkullKeepCreditsExtraction::test_the_measured_waits_stand_at_their_lines() {
    Dictionary waits;
    for (Variant step : _sequence()) {
        Dictionary entry = step.to<Dictionary>();
        if (to_string(entry.get("kind"_s, ""_s)) != "DELAY"_s) {
            continue;
        }
        Int line = to_int(entry.get("basic_line"_s, 0));
        waits.set(line, to_float(waits.get(line, 0.0)) + to_float(entry.get("seconds"_s, 0.0)));
    }
    Dictionary measured = dict(
        {{5006, 1.37},  // der Kristall glueht cyan, dann weiss, dann erst der Text

         {5032, 2.61},  // 201 Toene, bevor die erste Farbe wechselt

         {5034, 0.28},
         {5035, 0.488},
         {5036, 0.28},
         {5037, 0.28},
         {5038, 0.56},
         {5040, 0.36},
         {5046, 2.091},  // die Druckwelle

         {5048, 0.99},
         {5064, 0.88},
         {5066, 0.1},
         {5114, 0.07},
         {5130, 0.1},
         {5132, 13.0 * 0.1025},
         {5134, 0.56}});
    assert_eq(waits.size(), measured.size(), "war %s"_s % array({waits}));
    for (Variant line : measured.keys()) {
        assert_true(
            absf(to_float(waits.get(line, 0.0)) - to_float(measured[line])) < 0.0005,
            "Z. %d: %f"_s % array({line, to_float(waits.get(line, 0.0))}));
    }
}

// Die Reihenfolge ist der Kern: im Original steht die Wartezeit VOR der
// naechsten Farbe (Z. 5034 beginnt mit `FORJ=0TO200:NEXT`), nicht dahinter.
// Dieselbe Falle wie beim BANNBRECHER-Fels (Z. 3026).
void TestSkullKeepCreditsExtraction::test_each_colour_change_waits_first() {
    Array seq = _sequence();
    Int erste_landschaft = -1;
    for (Int i = 0, i_end = seq.size(); i < i_end; ++i) {
        Dictionary entry = seq[i].to<Dictionary>();
        if (to_string(entry.get("kind"_s, ""_s)) == "SCREEN_COLOR"_s && to_string(entry.get("target"_s, ""_s)) == "landscape"_s
            && to_int(entry.get("basic_line"_s, 0)) == 5034) {
            erste_landschaft = i;
            break;
        }
    }
    assert_true(erste_landschaft > 0, "Z. 5034 nicht gefunden"_s);
    Dictionary davor = seq[erste_landschaft - 1].to<Dictionary>();
    assert_eq(to_string(davor.get("kind"_s, ""_s)), "DELAY"_s, "die Pause steht VOR der Farbe"_s);
    assert_eq(to_int(davor.get("basic_line"_s, 0)), 5034);
}

// --- Der emporgeschleuderte Spieler (Abweichung Nr. 240.8.1) ---

// Die zwei Spritedatenbloecke liegen in KEINER Originaldatei: `twnq` Z. 7-10
// baut sie beim Treiberstart aus acht Zeichen des eigenen Ortszeichensatzes
// zusammen. Der Extraktor muss dieselben Quelladressen benutzen -- deshalb
// nennt der Datensatz die BASIC-Zeilen, aus denen er stammt.
void TestSkullKeepCreditsExtraction::test_the_flier_blocks_name_their_building_lines() {
    Int found = 0;
    for (Variant entry : _credits().get("pictures"_s, Array()).to<Array>()) {
        Dictionary picture = entry.to<Dictionary>();
        if (!to_string(picture.get("picture_id"_s, ""_s)).begins_with("flier_"_s)) {
            continue;
        }
        found += 1;
        TypedArray<Int> lines;
        for (Variant value : picture.get("basic_lines"_s, Array()).to<Array>()) {
            lines.append(to_int(value));
        }
        for (Int number : array_of<Int>({7, 8, 9, 10, 11, 5130, 5132})) {
            assert_true(lines.has(number), "Z. %d fehlt bei %s"_s % array({number, picture.get("picture_id"_s, "?"_s)}));
        }
        assert_true(picture.has("sprite_block"_s), "Datenblocknummer fehlt"_s);
    }
    assert_eq(found, 2, "zwei Spriteformen"_s);
}

// `POKE2040,K` mit `K=78-K`: die Datenblocknummern 15 und 63 ergaenzen sich
// zu 78. Ein Tippfehler in einer der beiden Zahlen faellt hier auf.
void TestSkullKeepCreditsExtraction::test_the_two_sprite_blocks_add_up_to_seventyeight() {
    TypedArray<Int> blocks;
    for (Variant entry : _credits().get("pictures"_s, Array()).to<Array>()) {
        Dictionary picture = entry.to<Dictionary>();
        if (to_string(picture.get("picture_id"_s, ""_s)).begins_with("flier_"_s)) {
            blocks.append(to_int(picture.get("sprite_block"_s, 0)));
        }
    }
    blocks.sort();
    assert_eq(blocks, array_of<Int>({15, 63}), "Datenbloecke"_s);
    assert_eq(blocks[0] + blocks[1], 78, "K=78-K"_s);
}

// Die Sequenz muss dreizehn Bildwechsel tragen, jeder mit der gemessenen
// Pause von 0,1025 s (Nr. 515).
void TestSkullKeepCreditsExtraction::test_the_sequence_carries_thirteen_flier_frames() {
    Array sequence = _sequence();
    Int frames = 0;
    for (Int i = 0, i_end = sequence.size() - 1; i < i_end; ++i) {
        Dictionary entry = sequence[i].to<Dictionary>();
        if (to_string(entry.get("kind"_s, ""_s)) != "PICTURE"_s) {
            continue;
        }
        if (!to_string(entry.get("picture_id"_s, ""_s)).begins_with("flier_"_s)) {
            continue;
        }
        frames += 1;
        Dictionary next = sequence[i + 1].to<Dictionary>();
        assert_eq(to_string(next.get("kind"_s, ""_s)), "DELAY"_s, "Pause fehlt hinter Bild %d"_s % frames);
        assert_true(
            absf(to_float(next.get("seconds"_s, 0.0)) - 0.1025) < 0.0001, "Pausendauer war %f"_s % to_float(next.get("seconds"_s, 0.0)));
    }
    assert_eq(frames, 13, "dreizehn Bildwechsel"_s);
}

// --- Die Druckwelle (Abweichung Nr. 246) ---

// `twnq` Z. 5042 `FORI=0TO4` — fünf Durchläufe. Die Kennungen müssen
// fortlaufend nummeriert sein: der Controller rechnet aus der Nummer die
// Kartenzeile.
void TestSkullKeepCreditsExtraction::test_the_shockwave_carries_five_numbered_rows() {
    Array sequence = _sequence();
    TypedArray<String> rows;
    for (Int i = 1, i_end = sequence.size(); i < i_end; ++i) {
        Dictionary entry = sequence[i].to<Dictionary>();
        if (to_string(entry.get("kind"_s, ""_s)) != "EFFECT"_s) {
            continue;
        }
        String event_id = to_string(entry.get("event_id"_s, ""_s));
        if (!event_id.begins_with("skull_keep_shockwave_row:"_s)) {
            continue;
        }
        rows.append(event_id);
        // Erst sucht Z. 5044 die Reihe ab, dann zeichnet `SYS4361`.
        assert_eq(to_string(sequence[i - 1].to<Dictionary>().get("kind"_s, ""_s)), "DELAY"_s, "vor %s steht keine Pause"_s % event_id);
    }
    TypedArray<String> expected;
    for (Int i = 0; i < 5; ++i) {
        expected.append("skull_keep_shockwave_row:%d"_s % i);
    }
    assert_eq(rows, expected, "fünf fortlaufend nummerierte Durchläufe"_s);
}

// Der Klang der Druckwelle steht VOR den fünf Durchläufen: Z. 5042 setzt
// `POKES+4,129` (das Gate) vor der `FOR`-Schleife.
void TestSkullKeepCreditsExtraction::test_the_shockwave_sound_comes_before_the_rows() {
    Array sequence = _sequence();
    Int sound_index = -1;
    Int first_row_index = -1;
    for (Int i = 0, i_end = sequence.size(); i < i_end; ++i) {
        Dictionary entry = sequence[i].to<Dictionary>();
        if (to_string(entry.get("kind"_s, ""_s)) != "EFFECT"_s) {
            continue;
        }
        String event_id = to_string(entry.get("event_id"_s, ""_s));
        if (event_id == "skull_keep_shockwave"_s && sound_index < 0) {
            sound_index = i;
        } else if (event_id.begins_with("skull_keep_shockwave_row:"_s) && first_row_index < 0) {
            first_row_index = i;
        }
    }
    assert_true(sound_index >= 0, "der Klang der Druckwelle fehlt"_s);
    assert_true(first_row_index > sound_index, "die Durchläufe stehen vor dem Klang (Z. 5042 setzt das Gate zuerst)"_s);
}

// --- Der Sturz ins Nichts (Abweichung Nr. 248) ---

// Der Datenblock muss vollständig sein — er ersetzt beim Sturz die
// Schrittfolge, es gibt also keine zweite Quelle.
void TestSkullKeepCreditsExtraction::test_the_fall_block_is_complete() {
    Dictionary fall = _credits().get("fall_into_nothing"_s, Dictionary()).to<Dictionary>();
    assert_true(!fall.is_empty(), "der Datenblock fehlt"_s);
    for (String key :
         array_of<String>({"colour_table"_s, "pointer_top"_s, "pointer_bottom"_s, "field"_s, "figure"_s, "stages"_s, "effect_id"_s})) {
        assert_true(fall.has(key), "Schlüssel fehlt: %s"_s % key);
    }
    assert_eq(to_int(fall.get("pointer_top"_s, 0)), 1, "Z. 5220 POKEV-1,1"_s);
    assert_eq(to_int(fall.get("pointer_bottom"_s, 0)), 13, "Z. 5220 POKEV-2,13"_s);
    Dictionary field = fall.get("field"_s, Dictionary()).to<Dictionary>();
    assert_eq(to_int(field.get("width"_s, 0)), 22, "$C120 LDY #$16"_s);
    assert_eq(to_int(field.get("height"_s, 0)), 22, "$C120 LDX #$16"_s);
    assert_eq(to_int(field.get("column"_s, -1)), 1, "ab $0429 = Spalte 1"_s);
    assert_eq(to_int(field.get("row"_s, -1)), 1, "ab $0429 = Zeile 1"_s);
    Dictionary figure = fall.get("figure"_s, Dictionary()).to<Dictionary>();
    assert_eq(to_int(figure.get("column"_s, 0)), 11, "$05C3 = Spalte 11"_s);
    assert_eq(to_int(figure.get("row"_s, 0)), 11, "$05C3 = Zeile 11"_s);
    assert_eq(figure.get("phases"_s, Array()).to<Array>().size(), 4, "vier Phasen"_s);
}

// Die vier Figur-PNGs müssen erzeugt sein — sie stammen aus `ddd.chrq.prg`,
// nicht aus einer Bilddatei.
void TestSkullKeepCreditsExtraction::test_the_four_fall_figure_files_exist() {
    for (Int phase = 0; phase < 4; ++phase) {
        String path = "res://assets/generated/skull_keep/credits_fall_figure_%d.png"_s % phase;
        assert_true(FileAccess::file_exists(path), "fehlt: %s"_s % path);
    }
}

// Und die Quelle ist mitgeschrieben: der Sturz hängt an `ddd.scrl.prg`, der
// Datei, deren Fehlen ihn zwei Sitzungen lang blockiert hat.
void TestSkullKeepCreditsExtraction::test_the_fall_names_its_machine_code_source() {
    Dictionary hashes = _credits().get("source_hashes"_s, Dictionary()).to<Dictionary>();
    assert_true(hashes.has("source/full/ddd.scrl.prg"_s), "die Maschinencodedatei steht nicht in den Quell-Hashes"_s);
    Dictionary fall = _credits().get("fall_into_nothing"_s, Dictionary()).to<Dictionary>();
    assert_true(to_string(fall.get("source_reference"_s, ""_s)).contains("ddd.scrl.prg"_s), "die Belegzeile nennt ddd.scrl.prg nicht"_s);
}

// ----- Das Zeilenmodell des Fensters (Abweichung Nr. 332, am Geraet gemessen) -----

// Die Leerzeilen vor der Fensterzeile `text` (oder vor dem Fensterbild),
// zurueck bis zur vorigen Fensterausgabe. Vollbilder ueber der Karte
// beruehren das Fenster nicht und zaehlen nicht als Grenze.
Int TestSkullKeepCreditsExtraction::_blanks_before(String text) {
    Array sequence = _sequence();
    for (Int index = 0, index_end = sequence.size(); index < index_end; ++index) {
        Dictionary entry = sequence[index].to<Dictionary>();
        String kind = to_string(entry.get("kind"_s, ""_s));
        if (!(kind == "LINE"_s && to_string(entry.get("text"_s, ""_s)) == text)
            && !(kind == "PICTURE"_s && to_string(entry.get("picture_id"_s, ""_s)) == text)) {
            continue;
        }
        Int blanks = 0;
        Int back = index - 1;
        while (back >= 0) {
            String previous = to_string(sequence[back].to<Dictionary>().get("kind"_s, ""_s));
            if (previous == "BLANK"_s) {
                blanks += 1;
            } else if (
                previous == "LINE"_s
                || (previous == "PICTURE"_s && to_string(sequence[back].to<Dictionary>().get("picture_id"_s, ""_s)) == "demon_scream"_s)) {
                break;
            }
            back -= 1;
        }
        return blanks;
    }
    assert_true(false, "nicht gefunden: %s"_s % text);
    return -1;
}

// `twnq` Z. 990 hat kein `RETURN` und faellt in Z. 999 durch: der Wartepunkt
// schiebt nach der Taste zweimal. `GOSUB990:PRINT"DER ERZDÄMON"` steht im
// Original eine Zeile unter "MACHT ANSAMMELT." -- gemessen am 2026-12-23
// (Haltepunkt auf `$D6`: nach der Taste in Z. 999).
void TestSkullKeepCreditsExtraction::test_a_wait_point_scrolls_twice_after_the_key() {
    assert_eq(_blanks_before("DER ERZDÄMON"_s), 1, "Z. 5016"_s);
    assert_eq(_blanks_before("MIT DEM DÄMON"_s), 1, "Z. 5058"_s);
    assert_eq(_blanks_before("AUS GROSSER"_s), 1, "Z. 5120"_s);
    assert_eq(_blanks_before("DU WIRST AUS"_s), 1, "Z. 5210"_s);
    // `GOSUB990` und danach `SYS5681:PRINT` -- drei Vorschuebe.
    assert_eq(_blanks_before("DEINE AUFGABE"_s), 2, "Z. 5144 -> 5146"_s);
    assert_eq(_blanks_before("DU PASST NUN"_s), 2, "Z. 5149 -> 5200"_s);
}

// `GOSUB999:PRINT` ist EINE Leerzeile -- der zweite Vorschub ist die Zeile,
// in die gedruckt wird. Bis Nr. 332 standen hier zwei.
void TestSkullKeepCreditsExtraction::test_gosub_999_before_a_print_is_one_blank_line() {
    assert_eq(_blanks_before("DU HAST GEWON-"_s), 1, "Z. 5148"_s);
    assert_eq(_blanks_before("  DIE SCHWARZE"_s), 1, "Z. 5250"_s);
    assert_eq(_blanks_before("   -DEMNÄCHST"_s), 1, "Z. 5252"_s);
    assert_eq(_blanks_before("demon_scream"_s), 1, "Z. 5020: eine Zeile ueber dem Schriftzug"_s);
}

// Die gemessenen Fensterbilder an den Stellen, wo sich Vorschuebe haeufen:
// Z. 5024 `GOSUB999:GOSUB990:PRINT` -- drei Leerzeilen unter dem Schriftzug;
// Z. 5062 -> 5114 zwei Vorschuebe nach der Taste, zwei vor dem Text, das
// Vollbild dazwischen beruehrt das Fenster nicht -- drei.
void TestSkullKeepCreditsExtraction::test_piled_up_scrolls_match_the_measured_window() {
    assert_eq(_blanks_before("DANN EXPLODIERT"_s), 3, "Z. 5024"_s);
    assert_eq(_blanks_before("AUCH DU WIRST"_s), 3, "Z. 5062 -> 5114"_s);
    assert_eq(_blanks_before("DIE WOLKENDECKE"_s), 3, "Z. 5124 -> 5136"_s);
    assert_eq(_blanks_before("DIE MACHT DES"_s), 5, "Z. 5028 -> 5050"_s);
}

// Die Leerzeilen stehen dort, wo das Original schiebt: die zwei Vorschuebe
// von Z. 990 kommen gleich nach der Taste, also VOR dem Explosionsklang
// (Z. 5030) -- einer davon sichtbar, der zweite ist die Cursorzeile.
void TestSkullKeepCreditsExtraction::test_the_blank_lines_come_when_the_window_scrolls() {
    Array sequence = _sequence();
    for (Int index = 0, index_end = sequence.size(); index < index_end; ++index) {
        Dictionary entry = sequence[index].to<Dictionary>();
        if (to_string(entry.get("kind"_s, ""_s)) == "WAIT"_s && to_int(entry.get("basic_line"_s, 0)) == 5028) {
            assert_eq(
                to_string(sequence[index + 1].to<Dictionary>().get("kind"_s, ""_s)), "BLANK"_s,
                "hinter dem Wartepunkt Z. 5028 schiebt das Fenster sofort"_s);
            return;
        }
    }
    assert_true(false, "Wartepunkt Z. 5028 fehlt"_s);
}

// Z. 5255 `PRINT"{99}{13}{11}x11{1D}    - E  N  D  E -"` -- Zeile 11,
// Spalte 5, hellgruen, mitten im Kartenfeld.
void TestSkullKeepCreditsExtraction::test_the_end_stands_in_the_middle_of_the_map() {
    for (Variant entry : _credits().get("pictures"_s, Array()).to<Array>()) {
        Dictionary picture = entry.to<Dictionary>();
        if (to_string(picture.get("picture_id"_s, ""_s)) != "the_end"_s) {
            continue;
        }
        assert_eq(to_string(picture.get("mode"_s, ""_s)), "screen"_s, "Vollbild, nicht Fenster"_s);
        assert_eq(to_int(picture.get("origin_x"_s, -1)), 5, "Spalte: {RIGHT} plus vier Leerzeichen"_s);
        assert_eq(to_int(picture.get("origin_y"_s, -1)), 11, "Zeile: elfmal {DOWN}"_s);
        assert_eq(to_int(picture.get("columns"_s, 0)), 14, "- E  N  D  E -"_s);
        return;
    }
    assert_true(false, "Bild the_end fehlt"_s);
}

// Abweichung Nr. 334 (Auftraggeberentscheidung 2026-12-23: nur die
// Leerzeile im Fenster). Vier Zeilen enden ohne {13}; ist Zeile 23 da mit
// Zeile 24 verknuepft -- durch eine vorige Zeile von 16 Zeichen --, schiebt
// der KERNAL den ganzen Schirm. Gemessen: hinter `REISST AUF,` eine
// Leerzeile, hinter `ÜBERFLUTET DAS` keine (Verknuepfung aufgebraucht).
void TestSkullKeepCreditsExtraction::test_a_line_without_home_after_a_full_line_scrolls_once_more() {
    Array sequence = _sequence();
    Dictionary after;
    for (Int index = 0, index_end = sequence.size() - 1; index < index_end; ++index) {
        Dictionary entry = sequence[index].to<Dictionary>();
        if (to_string(entry.get("kind"_s, ""_s)) != "LINE"_s) {
            continue;
        }
        String text = to_string(entry.get("text"_s, ""_s)).strip_edges();
        if (one_of(text, {"REISST AUF,"_s, "ÜBERFLUTET DAS"_s, "DIE SCHWARZE"_s, "BILDSCHIRM"_s})) {
            after.set(text, to_string(sequence[index + 1].to<Dictionary>().get("kind"_s, ""_s)));
        }
    }
    assert_eq(after.get("REISST AUF,"_s, ""_s), "BLANK"_s, "Z. 5136, gemessen"_s);
    assert_true(after.get("ÜBERFLUTET DAS"_s, ""_s) != "BLANK"_s, "Z. 5138, gemessen"_s);
    assert_eq(after.get("DIE SCHWARZE"_s, ""_s), "BLANK"_s, "Z. 5250 nach WIEDER ZU HAUSE?"_s);
    assert_true(after.get("BILDSCHIRM"_s, ""_s) != "BLANK"_s, "Z. 5254"_s);
}

// Abweichung Nr. 474: Z. 5010 bringt keine Farbe mit und erbt das Cyan aus
// Z. 2314 (`DANN LÄSST DU`); erst Z. 5114 schaltet auf Hellgruen.
void TestSkullKeepCreditsExtraction::test_the_opening_lines_inherit_cyan() {
    for (Variant entry : _sequence()) {
        String text = to_string(entry.to<Dictionary>().get("text"_s, ""_s));
        if (one_of(text, {"GESCHAFFT! DER"_s, "MACHT ANSAMMELT."_s, "VERZWEIFELTES"_s})) {
            assert_eq(to_string(entry.to<Dictionary>().get("role"_s, ""_s)), "GREETING"_s, text);
        }
        if (text == "AUCH DU WIRST"_s) {
            assert_eq(to_string(entry.to<Dictionary>().get("role"_s, ""_s)), "SPEECH"_s, text);
        }
    }
}

static const ClassBinder<TestSkullKeepCreditsExtraction> binder_TestSkullKeepCreditsExtraction(
    "TestSkullKeepCreditsExtraction", "res://tests/test_skull_keep_credits_extraction.gd", [](ClassInfo& c) {
        c.test("test_generated_files_exist", &TestSkullKeepCreditsExtraction::test_generated_files_exist);
        c.test(
            "test_pictures_are_declared_with_size_and_origin",
            &TestSkullKeepCreditsExtraction::test_pictures_are_declared_with_size_and_origin);
        c.test(
            "test_demon_scream_is_window_output_others_are_full_screen",
            &TestSkullKeepCreditsExtraction::test_demon_scream_is_window_output_others_are_full_screen);
        c.test("test_sequence_uses_only_known_kinds", &TestSkullKeepCreditsExtraction::test_sequence_uses_only_known_kinds);
        c.test("test_pictures_appear_in_original_order", &TestSkullKeepCreditsExtraction::test_pictures_appear_in_original_order);
        c.test("test_demon_scream_keeps_its_top_line", &TestSkullKeepCreditsExtraction::test_demon_scream_keeps_its_top_line);
        c.test(
            "test_closing_questions_are_preceded_by_a_long_scroll",
            &TestSkullKeepCreditsExtraction::test_closing_questions_are_preceded_by_a_long_scroll);
        c.test(
            "test_sequence_ends_with_teaser_and_end_marker",
            &TestSkullKeepCreditsExtraction::test_sequence_ends_with_teaser_and_end_marker);
        c.test("test_umlauts_survive_the_extraction", &TestSkullKeepCreditsExtraction::test_umlauts_survive_the_extraction);
        c.test("test_no_empty_text_lines", &TestSkullKeepCreditsExtraction::test_no_empty_text_lines);
        c.test(
            "test_epilogue_switches_to_the_narrator_colour",
            &TestSkullKeepCreditsExtraction::test_epilogue_switches_to_the_narrator_colour);
        c.test(
            "test_the_explosion_colours_follow_the_original_order",
            &TestSkullKeepCreditsExtraction::test_the_explosion_colours_follow_the_original_order);
        c.test("test_only_three_colour_targets_exist", &TestSkullKeepCreditsExtraction::test_only_three_colour_targets_exist);
        c.test(
            "test_the_measured_waits_stand_at_their_lines", &TestSkullKeepCreditsExtraction::test_the_measured_waits_stand_at_their_lines);
        c.test("test_each_colour_change_waits_first", &TestSkullKeepCreditsExtraction::test_each_colour_change_waits_first);
        c.test(
            "test_the_flier_blocks_name_their_building_lines",
            &TestSkullKeepCreditsExtraction::test_the_flier_blocks_name_their_building_lines);
        c.test(
            "test_the_two_sprite_blocks_add_up_to_seventyeight",
            &TestSkullKeepCreditsExtraction::test_the_two_sprite_blocks_add_up_to_seventyeight);
        c.test(
            "test_the_sequence_carries_thirteen_flier_frames",
            &TestSkullKeepCreditsExtraction::test_the_sequence_carries_thirteen_flier_frames);
        c.test(
            "test_the_shockwave_carries_five_numbered_rows",
            &TestSkullKeepCreditsExtraction::test_the_shockwave_carries_five_numbered_rows);
        c.test(
            "test_the_shockwave_sound_comes_before_the_rows",
            &TestSkullKeepCreditsExtraction::test_the_shockwave_sound_comes_before_the_rows);
        c.test("test_the_fall_block_is_complete", &TestSkullKeepCreditsExtraction::test_the_fall_block_is_complete);
        c.test("test_the_four_fall_figure_files_exist", &TestSkullKeepCreditsExtraction::test_the_four_fall_figure_files_exist);
        c.test("test_the_fall_names_its_machine_code_source", &TestSkullKeepCreditsExtraction::test_the_fall_names_its_machine_code_source);
        c.test(
            "test_a_wait_point_scrolls_twice_after_the_key",
            &TestSkullKeepCreditsExtraction::test_a_wait_point_scrolls_twice_after_the_key);
        c.test(
            "test_gosub_999_before_a_print_is_one_blank_line",
            &TestSkullKeepCreditsExtraction::test_gosub_999_before_a_print_is_one_blank_line);
        c.test(
            "test_piled_up_scrolls_match_the_measured_window",
            &TestSkullKeepCreditsExtraction::test_piled_up_scrolls_match_the_measured_window);
        c.test(
            "test_the_blank_lines_come_when_the_window_scrolls",
            &TestSkullKeepCreditsExtraction::test_the_blank_lines_come_when_the_window_scrolls);
        c.test(
            "test_the_end_stands_in_the_middle_of_the_map", &TestSkullKeepCreditsExtraction::test_the_end_stands_in_the_middle_of_the_map);
        c.test(
            "test_a_line_without_home_after_a_full_line_scrolls_once_more",
            &TestSkullKeepCreditsExtraction::test_a_line_without_home_after_a_full_line_scrolls_once_more);
        c.test("test_the_opening_lines_inherit_cyan", &TestSkullKeepCreditsExtraction::test_the_opening_lines_inherit_cyan);
    });

}  // namespace ddd
