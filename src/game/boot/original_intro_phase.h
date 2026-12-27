// Uebersetzt aus scripts/boot/original_intro_phase.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Datensatz fuer eine einzelne Boot-/Introphase (siehe
// docs/original_boot_intro_phase_inventory.md). Reine Daten -- keine
// Logik, keine Node-Referenzen. OriginalIntroController interpretiert
// diese Felder, ohne grosse ungeordnete match-Bloecke (Auftragsvorgabe
// Stufe 15).
class OriginalIntroPhase : public RefCounted {
    DDD_CLASS(OriginalIntroPhase, RefCounted)
public:
    String phase_id;
    TypedArray<String> display_lines;
    bool skippable = true;
    String music_audio_id;
    String next_phase_id;
    // Wird true fuer die letzte Introphase, nach der der Uebergang zum
    // Startmenue erfolgt (kein next_phase_id mehr innerhalb der Introszene).
    bool is_final_phase = false;
    // Pixelgenau aus Live-VICE-Speicherauslesung ($0400/$D800/$3000, siehe
    // docs/original_intro_gdg_logo_presents_screen_analysis.md) extrahiertes
    // 320x200-Bild, sofort sichtbarer Teil des Aufbaus (Sternfeld + Text).
    // Leer = Phase zeigt nur den generischen DddBitmapLabel-Text (bisheriges
    // Verhalten, siehe GDG_LOGO_ALONE/TITLE_SCREEN -- fuer diese liegt noch
    // keine live-verifizierte Grafik vor).
    String background_graphic_path;
    // Optionale zusaetzliche Sprite-Ebene (hier: das Dreieck-Logo aus 5
    // VIC-II-Sprites), Position ist die exakte Bildschirm-Pixelkoordinate der
    // linken oberen Ecke innerhalb des 320x200-Frames.
    String overlay_graphic_path;
    Vector2i overlay_position = Vector2i::ZERO;
    // Verzoegerung der Sprite-Ebene. Auf dem GDG-Schirm 0: `$39E0` schaltet das
    // Dreieck mit der ersten Sternzelle ein, unmittelbar nach dem Text.
    double overlay_delay_sec = 0.0;
    // Live verifiziert (2026-08-03): am pausierten GDG_LOGO_ALONE-Frame blieb
    // der Bildinhalt ueber 1,5s Echtzeitlauf byte-identisch (kein Farbzyklus,
    // keine Sprite-Animation) -- reines Standbild mit fester Anzeigedauer,
    // danach automatischer Phasenwechsel (Nutzerangabe: "ca. 3 Sekunden").
    // Exakter Wert mangels Watchpoint-Zeitmessung ein dokumentierter
    // Schaetzwert. 0.0 = kein automatischer Phasenwechsel (bisheriges
    // Verhalten, nur RETURN/SPACE ueber `skippable`).
    double auto_advance_delay_sec = 0.0;
    // Textenthuellungs-Sequenz, die beim Ablauf von `auto_advance_delay_sec`
    // STATT eines sofortigen Phasenwechsels startet (siehe GDG_LOGO_ALONE:
    // "PRAESENTIERT"-Text). Per Live-Disassemblat/BASIC-Detokenisierung exakt
    // nachvollzogen (siehe docs/original_intro_gdg_logo_alone_screen_analysis.md):
    // das Original fuehrt KEINE Buchstabenanimation aus, sondern druckt 12x
    // eine volle Zeile per PRINT, wobei sich zwei String-Fenster
    // (MID$(U$,I,11) von links, MID$(U$,35-I) von rechts) ueberlappend
    // verschieben -- das erzeugt den Effekt "Buchstaben tauchen nahe der
    // Bildschirmmitte auf und wandern erst danach an ihre Endposition". 12
    // vorgerenderte Frames (deterministisch aus dem String-Algorithmus
    // erzeugt) statt Nachbau der MID$-Logik in Godot, gleiches Muster wie
    // Dreieck-/Ring-Farbzyklus. Leer = `auto_advance_delay_sec` loest wie
    // bisher sofort `_advance()` aus (keine Sequenz).
    // Symmetrischer Farb-Reveal eines Bildschirmbereichs (Routine `$3B89`,
    // siehe `OriginalIntroController._step_box_reveal()`). Leeres Rechteck =
    // aus. Angaben in Pixeln des 320x200-Bildes.
    Rect2i box_reveal_region;
    // Zahl der Schritte, bis der Bereich vollstaendig sichtbar ist. Im Original
    // die halbe Zellenzahl je Zeile (32 Zellen -> 16 Schritte), weil die Farbe
    // in der Mitte einspeist und nach BEIDEN Seiten wandert.
    Int box_reveal_steps = 0;
    // Dauer eines Schrittes.
    double box_reveal_step_sec = 0.0;
    TypedArray<String> reveal_sequence_paths;
    Vector2i reveal_sequence_position = Vector2i::ZERO;
    // Original: `ddd.intr.prg` Zeile 6, `FORJ=0TO99:NEXTJ,I` (100 Leerdurchlaeufe)
    // zwischen jedem der 12 PRINT-Schritte.
    //
    // **Gemessen**, nicht mehr geschaetzt: die Originalzeile 6 byte-identisch im
    // nackten VICE-BASIC nachgetippt und mit `TI` gestoppt -- 12 Schritte = 140
    // Jiffies (zweimal reproduziert), also 2,334 s gesamt und 0,194 s je Schritt.
    // Siehe docs/original_intro_animation_tick_measurement.md Abschnitt 7.
    //
    // **Am 2026-08-30 nachgemessen und auf 139 Jiffies bestaetigt** (dreimal
    // identisch, Abweichung Nr. 238). Zwei Dinge sind dabei erst belegt worden:
    //
    // 1. **Nacktes BASIC ist hier der richtige Kontext, nicht eine Naeherung.**
    //    Zeile 6 laeuft VOR Zeile 20 (`FORI=49154TO49317:READJ:POKEI,J`) und
    //    Zeile 110 (`SYS49154:POKE198,0:SYS37700,0`) -- die Intro-Maschinen-
    //    routine ist zu diesem Zeitpunkt weder gepokt noch gestartet, und der
    //    Lader `ddd.dbas` hinterlaesst keinen IRQ (sein `SYS15391` in Z. 100 ist
    //    die Busy-Loop, die vor dem Nachladen endet). Waehrend der
    //    PRAESENTIERT-Animation laeuft also nur der KERNAL-IRQ.
    // 2. **Die Variablenreihenfolge wurde nachgebildet**, weil `NEXTJ,I` die
    //    Variable `J` bei jeder Iteration linear in der Variablentabelle sucht
    //    (siehe CityController.SEARCH_DOT_MEASURED_JIFFIES_TOTAL). Im Original
    //    ist `J` die fuenfte Skalarvariable: I (Z. 0), V, D$ (Z. 2), U$ (Z. 5),
    //    J (Z. 6). Die Messzeile legt sie in genau dieser Folge an; `D$` ist
    //    mit `LEN(D$)=25`, erstem Byte 19 (HOME) und letztem 17 (CRSR DOWN)
    //    byte-echt belegt.
    //
    // 139 statt 140 ist eine Jiffy und liegt in der Aufloesung der Methode; der
    // Portwert folgt der Messung mit dem besseren Beleg.
    //
    // Stand bis 2026-08-09 auf 0,27 s, abgeleitet aus einem "Richtwert von ca.
    // 2,7 ms pro leerer FOR-NEXT-Iteration". Genau diese Naeherung hatte die
    // Messung in docs/search_dot_delay_analysis.md schon widerlegt (dort 1,4 ms
    // je Iteration fuer dieselbe langsame `NEXTJ,I`-Form).
    double reveal_sequence_frame_interval_sec = 0.0;
    // Live per vice-mcp verifizierter Farbrotationszyklus fuer die Overlay-
    // Ebene (Original-Befund: die 5 Dreieck-Sprites rotieren ihre 3 VIC-II-
    // Farbregister -- Hauptfarbe/Multi1/Multi2 -- reihum durch exakt 3 feste
    // Farben Cyan/Hellblau/Blau, siehe
    // docs/original_intro_gdg_logo_presents_screen_analysis.md Abschnitt 3).
    // 3 vorgerenderte Frames statt Shader (gleiches Muster wie die Wasser-/
    // Lava-Zeichensatzanimation, siehe [[ddd-reverse-engineering]] Abschnitt
    // 5.2). Leer = `overlay_graphic_path` bleibt statisch. Intervall per
    // Disassemblat verifiziert (Routine $3909, Taktzaehler $4FF7, Reload 13).
    //
    // Der Aufruf laeuft NICHT ueber einen Jiffy-IRQ, sondern ueber die
    // Polling-Hauptschleife $3C2D (siehe OriginalTiming.INTRO_LOOP_SECONDS).
    // 13 x 20,85 ms = 0,271 s. Stand bis 2026-08-09 auf 13/50 = 0,26 s.
    TypedArray<String> overlay_color_cycle_paths;
    double overlay_color_cycle_interval_sec = 0.0;
    // Zweite, verzoegert eingeblendete Bildebene: der Kasten "GERMAN|DESIGN|GROUP".
    // Mit ihr beginnt die Hauptschleife `$3C2D`, also auch Kugeln, Farbwechsel des
    // Dreiecks, wandernder Stern und Laufschrift.
    String delayed_graphic_path;
    double delayed_graphic_delay_sec = 0.0;
    // Die drei Kugeln (siehe OriginalIntroRingLogo). Getaktet von `$3C03`, Zaehler
    // `$4FFA`, Reload 7: 7 x 20,85 ms = 0,146 s je Farbschritt.
    bool ring_logo_enabled = false;
    double ring_logo_interval_sec = 0.0;
    // Laufschrift (siehe data/intro/gdg_logo_presents_scroll_text.json,
    // vollstaendig aus ddd.dtxt.prg dekodiert). Leer = keine Laufschrift fuer
    // diese Phase.
    String scroll_text;
    Vector2i scroll_position = Vector2i::ZERO;
    // Zeichensatz und Darstellung der Laufschrift. Leer/1/0 = der Font unserer
    // Auflage, ungestreckt und ohne Zeichenabstand (Phase GDG_LOGO_PRESENTS).
    // Die G64-Laufschrift unter dem Drachenbild bringt ihren eigenen Font mit
    // und ist doppelt breit (siehe OriginalIntroScroller.G64_FONT_ATLAS_PATH).
    String scroll_font_atlas_path;
    String scroll_font_json_path;
    Int scroll_glyph_horizontal_scale = 1;
    Int scroll_glyph_spacing = 0;
    // Punktblende beim Erscheinen und Verschwinden des Bildes (siehe
    // OriginalIntroDissolve). 0.0 = das Bild steht sofort da.
    double dissolve_in_seconds = 0.0;
    double dissolve_out_seconds = 0.0;
    // Hintergrundfarbe `$D021`, auf der sich das Bild auf- und abbaut.
    Color dissolve_empty_color = Color::BLACK;
    // SHIFT haelt die Laufschrift an, wie ihr Text es ankuendigt. Nur die G64 fragt
    // dafuer `$028D` ab; dort stehen auch CTRL und die Commodore-Taste.
    bool scroll_freezes_on_shift = false;
    // So viele Pixel rechts vom Bildrand beginnt das erste Zeichen (siehe
    // OriginalIntroScroller.lead_in_pixels).
    Int scroll_lead_in_pixels = 0;
    // Farbwechsel: unsere Auflage schiebt eine 41 Byte lange Farbtabelle durch
    // die Bildschirmspalten (Routine $38DC). Die G64-Laufschrift ist auf allen
    // vorliegenden Aufnahmen einfarbig weiss.
    bool scroll_color_cycle = true;
    Color scroll_base_color = Color::WHITE;
    // `$3810` schiebt die Laufschriftzeile bei JEDEM Durchlauf der
    // Hauptschleife `$3C2D` um genau **ein Pixel** weiter (`$60` ist dort der
    // Pixelzeilenindex 8..1, kein Wiederholungszaehler); alle 8 Durchlaeufe wird
    // die naechste Textspalte aus `$5100`ff. nachgeladen. Damit ist die
    // Scrollgeschwindigkeit direkt 1 / Schleifendauer = 47,96 px/s.
    // Stand bis 2026-08-09 auf 40,0 als offener Schaetzwert.
    double scroll_pixels_per_second = 0.0;
    // Per Disassemblat verifiziert (Routine $3A25, siehe
    // docs/original_intro_gdg_logo_presents_screen_analysis.md Abschnitt 6):
    // im Original ist EIN wandernder Stern kontinuierlich animiert (siehe
    // OriginalIntroTwinkleStar), nicht das ganze Sternfeld.
    bool dynamic_star_enabled = false;
    // Der Funkelstern der G64-Introengine auf dem Sternenfeldbild (Routine $119A,
    // siehe OriginalIntroSparkleStar). Ein ANDERER Effekt als
    // `dynamic_star_enabled`: dort ein wandernder Zeichenstern unserer eigenen
    // Auflage, hier ein Multicolor-Sprite, das an wechselnden Stellen aufblitzt.
    // Nie beide gleichzeitig -- keine Auflage zeigt beides auf einem Bild.
    bool g64_sparkle_star_enabled = false;

    OriginalIntroPhase();
    static Ref<OriginalIntroPhase> create(
        String p_phase_id, TypedArray<String> p_display_lines, String p_next_phase_id, String p_music_audio_id = ""_s,
        bool p_is_final_phase = false);
};

}  // namespace ddd
