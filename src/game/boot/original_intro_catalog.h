// Uebersetzt aus scripts/boot/original_intro_catalog.gd
#pragma once

#include "engine/engine.h"
#include "game/core/original_timing.h"

namespace ddd {

class OriginalIntroPhase;

class OriginalIntroCatalog : public RefCounted {
    DDD_CLASS(OriginalIntroCatalog, RefCounted)
public:
    // Datengetriebener Phasenkatalog der Boot-/Introsequenz (siehe
    // docs/original_boot_intro_phase_inventory.md, Stufe 15 dieses Auftrags).
    // Nur Text/Grafik, die live per VICE bestaetigt wurde. Die Laufschrift der
    // Phase GDG_LOGO_PRESENTS ist vollstaendig aus `ddd.dtxt.prg` dekodiert
    // (siehe docs/original_intro_gdg_logo_presents_screen_analysis.md,
    // data/intro/gdg_logo_presents_scroll_text.json) -- kein erfundener Text.
    //
    // GDG_LOGO_PRESENTS ist die ERSTE Phase (Nutzer-Korrektur, siehe
    // docs/original_intro_gdg_logo_presents_screen_analysis.md Abschnitt 11):
    // ein fruehes, live pausiertes Frame zeigte die Ring-/Kastentext-Grafik
    // bereits vollstaendig (nur unsichtbar schwarz) im Bildschirm-RAM -- es
    // gibt keinen separaten, davor liegenden leeren "STUDIO_CREDIT"-Bildschirm
    // im Original. Der vormalige `PHASE_STUDIO_CREDIT`-Platzhalter (reiner
    // Text ohne Grafik) wurde entfernt.
    inline static const String PHASE_GDG_LOGO_PRESENTS = "GDG_LOGO_PRESENTS"_s;
    inline static const String PHASE_GDG_LOGO_ALONE = "GDG_LOGO_ALONE"_s;
    // Das zusaetzliche Titelbild der G64-Auflage (`ddd.dttl`) -- Sternenfeld mit
    // G.D.G.-Schriftzug, "GERMAN DESIGN GROUP PRÄSENTIERT:", dem Logo "Die
    // Dunkle Dimension" und der Zeile "Das ultimative Fantasy-Rollenspiel".
    // Gibt es NUR in der G64; unsere Linie zeigt zwei Introbilder, die G64 drei
    // (siehe docs/original_edition_comparison.md Abschnitt 2.1/32).
    inline static const String PHASE_G64_TITLE_PICTURE = "G64_TITLE_PICTURE"_s;
    inline static const String PHASE_TITLE_PICTURE = "TITLE_PICTURE"_s;
    inline static const String PHASE_TITLE_SCREEN = "TITLE_SCREEN"_s;
    // Die Titelmusik UNSERER Auflage (`ddd.musc`, `SYS37700`). Sie laeuft nur
    // noch, wenn die G64-Uebernahmen abgeschaltet sind -- mit ihnen spielt die
    // Introkette die beiden G64-Stuecke (Nutzerentscheidung 2026-08-20: "ich
    // moechte bei beiden die g64 variante, die andere titelmelodie nur merken
    // und nicht benutzen"). Der Manifesteintrag bleibt deshalb bestehen.
    inline static const String MUSIC_TITLE_THEME = "title_theme"_s;
    // Die G64-Introengine bringt ZWEI eigene Stuecke mit, die einander an
    // derselben Adresse ueberschreiben (`docs/original_edition_comparison.md`
    // Abschnitt 25): `ddd.dsnd` fuer das Sternenfeldbild, `ddd.dtun` fuer das
    // Drachenbild. Mit `ddd.musc` hat keines von beiden ein gemeinsames Byte.
    //
    // Dass auf dem Sternenfeldbild ueberhaupt Musik laeuft, war bis zum
    // 2026-08-20 offen und ist seitdem live belegt: waehrend das Standbild auf
    // eine Taste wartet, stehen alle drei SID-Stimmen auf Gate an, die
    // Registerwerte wechseln fortlaufend, Lautstaerke 15
    // (docs/g64_intro_scroll_speed_measurement.md Abschnitt 5).
    inline static const String MUSIC_G64_INTRO_THEME_DSND = "g64_intro_theme_dsnd"_s;
    inline static const String MUSIC_G64_INTRO_THEME_DTUN = "g64_intro_theme_dtun"_s;
    // Stueck 1 von `ddd.musc`: der kurze Jingle des Schriftbilds (Nr. 556).
    inline static const String MUSIC_TITLE_SCREEN_JINGLE = "title_screen_jingle"_s;
    // Live per vice-mcp aus $0400 (Screen-RAM)/$D800 (Color-RAM)/$3000
    // (Zeichensatz, VIC-Bank 0)/5 Sprites (Dreieck) ausgelesen und pixelgenau
    // nachgebaut, siehe docs/original_intro_gdg_logo_presents_screen_analysis.md.
    // Der Aufbau, am laufenden Original gemessen (Abweichung Nr. 555): Text, Sterne
    // und Dreieck stehen nach 0,04 s; 0,24 s nach dem Text beginnt die Hauptschleife
    // und faerbt Kugeln und Kasten von der Mitte nach aussen ein. Die Bilder erzeugt
    // `tools/extract_gd_intro_assets.py`.
    inline static const String GDG_LOGO_PRESENTS_STAGE1 = "res://assets/intro/images/gdg_logo_presents_stage1_text.png"_s;
    inline static const String GDG_LOGO_PRESENTS_BOX = "res://assets/intro/images/gdg_logo_presents_box.png"_s;
    // Live verifizierter 3-Farben-Rotationszyklus des Dreiecks (Cyan->Hellblau
    // ->Blau->Cyan..., siehe Analyse-Dokument Abschnitt 3) als 3 vorgerenderte
    // Frames.
    static const TypedArray<String>& GDG_LOGO_PRESENTS_TRIANGLE_CYCLE();
    // Bildschirm-Pixelkoordinate der linken oberen Ecke der Dreieck-Sprite-
    // Bounding-Box (5 Sprites, x=124..196, y=143..185 im 320x200-Frame).
    static constexpr Vector2i GDG_LOGO_PRESENTS_TRIANGLE_POSITION = Vector2i(124, 143);
    // `$39E0` (Sterne) bis `$3C1F` (Hauptschleife), an der Zyklenstoppuhr.
    static constexpr double GDG_LOGO_PRESENTS_LOOP_DELAY_SEC = 0.241;
    // Der Kastentext baut sich von der MITTE nach aussen auf -- Routine `$3B89`
    // in `ddd.dcod.prg`, disassembliert 2026-08-29 (Abweichung Nr. 231).
    //
    //     $3B89  DEC $4FF6 / BNE / LDA #$01 / STA $4FF6   ; Index bleibt 1
    //     $3B93  LDX $4FF6 / LDA $505F,X / STA $4FF5      ; Einspeisewert
    //     $3B9C  ($22) = $D96C, $D994, $D9BC              ; Farb-RAM Zeilen 9-11
    //     $3BB2  Zellen  0..15 einen Platz nach LINKS,  Zelle 15 = neuer Wert
    //     $3BC5  Zellen 16..31 einen Platz nach RECHTS, Zelle 16 = neuer Wert
    //
    // Also **32 Zellen je Zeile** (nicht 16, wie
    // `original_intro_animation_tick_measurement.md` Abschnitt 10 sagte), ab
    // Spalte 4 -- `$D96C - $D800 = 364 = 9*40 + 4`. Zwei gegenlaeufige Haelften,
    // und der eingespeiste Wert landet in der MITTE (Zellen 15/16) und wandert
    // nach aussen.
    //
    // Der Wert ist **konstant**: `$4FF6` wird von der Routine selbst immer
    // wieder auf 1 gesetzt, gelesen wird also stets `$5060`, und das setzt
    // `ddd.dbas.prg` Zeile 16 mit `POKE20576,14` fest auf Hellblau. Die
    // Kopierroutine, die eine ganze Farbtabelle nach `$5060` schriebe
    // (`$3C61` = `SYS15457`), wird **nie aufgerufen** -- toter Code.
    //
    // Vorher ist das Farb-RAM dort schwarz (live belegt, siehe
    // `original_intro_gdg_logo_presents_screen_analysis.md` Abschnitt 11): der
    // Kastentext steht die ganze Zeit im Bildschirm-RAM und wird nur
    // eingefaerbt. Genau deshalb ist der Nachbau eine **Blende** und kein
    // Bildwechsel -- zwei schwarze Abdeckungen weichen von der Mitte nach
    // aussen.
    //
    // Zeichenzeilen 9-11 -> y 72..95 (24 px), Spalten 4..35 -> x 32..287
    // (256 px).
    static constexpr Rect2i GDG_LOGO_PRESENTS_BOX_REVEAL_REGION = Rect2i(32, 72, 256, 24);
    // 32 Zellen je Zeile, Einspeisung in der Mitte -> nach 16 Schritten ist die
    // Zeile voll.
    static constexpr Int GDG_LOGO_PRESENTS_BOX_REVEAL_STEPS = 16;
    // Zaehler `$4FFB`, Reload 5 (`$3C11`) -- ein Schritt sind fuenf Durchlaeufe
    // der Intro-Pollingschleife: 5 * `OriginalTiming.INTRO_LOOP_SECONDS`
    // (0,020850 s, gemessen) = 0,10425 s. Die ganze Enthuellung dauert damit
    // 16 * 0,10425 = **1,668 s**.
    static constexpr Int GDG_LOGO_PRESENTS_BOX_REVEAL_RELOAD = 5;
    static constexpr double GDG_LOGO_PRESENTS_BOX_REVEAL_STEP_SEC =
        double(GDG_LOGO_PRESENTS_BOX_REVEAL_RELOAD) * OriginalTiming::INTRO_LOOP_SECONDS;
    inline static const String SCROLL_TEXT_JSON_PATH = "res://data/intro/gdg_logo_presents_scroll_text.json"_s;
    // Bildschirm-Pixelzeile der Laufschrift (letzte Zeile des 320x200-Frames,
    // dort stand im Original-Screenshot das "***"-Fragment, siehe
    // Analyse-Dokument).
    static constexpr Vector2i GDG_LOGO_PRESENTS_SCROLL_POSITION = Vector2i(0, 192);
    // Einlauf von rechts, je Engine: `$3888` laedt das erste Zeichen nach acht
    // Durchlaeufen (= acht Pixel) in die Spalte rechts neben dem Bild; die G64 laedt
    // es nach dem ersten Bit (= zwei Pixel) an den Bildrand (`$10FE`).
    static constexpr Int GDG_LOGO_PRESENTS_SCROLL_LEAD_IN = 8;
    static constexpr Int G64_SCROLL_LEAD_IN = 2;
    // Live per vice-mcp aus $0400 (Screen-RAM)/$D800 (Color-RAM)/$D000 (Zeichen-
    // ROM-Bank, NICHT die CPU-RAM-Ansicht von $1000 -- siehe Fund unten) fuer
    // die auf GDG_LOGO_PRESENTS folgende Phase ausgelesen und pixelgenau
    // nachgebaut: rotes Ringlogo "GDG" aus Standardzeichensatz-Grafikzeichen
    // + weisser Text "GERMAN DESIGN GROUP", schwarzer Hintergrund, kein
    // Dreieck, keine Laufschrift, keine Kastenumrandung. Reines Standbild
    // (siehe OriginalIntroPhase.auto_advance_delay_sec).
    //
    // Wichtiger Methodenfund: `vice_vicii_get_state().memory_pointers` zeigte
    // Zeichenbasis $1000 -- das ist die VIC-Bank-0-Hardwareverdrahtung
    // ("$1000-$1FFF zeigt dem VIC-Chip immer den eingebauten Zeichen-ROM"),
    // gilt aber NUR fuer den VIC-Chip-eigenen Adressbus, NICHT fuer CPU-Lesen
    // ueber die normale Speicherbank -- ein `vice_memory_read($1000)` liefert
    // dort gewoehnliches RAM, nicht den Zeichen-ROM (fuehrte zu einem stark
    // verunstalteten ersten Render mit durchgaengigen horizontalen Streifen).
    // Korrekt: `vice_memory_read($D000, size=2048, bank="rom")` liefert den
    // echten Zeichen-ROM-Inhalt (verifiziert: Code $20 = leeres 8x8-Glyph).
    inline static const String GDG_LOGO_ALONE_SCREEN = "res://assets/intro/images/gdg_logo_alone_screen.png"_s;
    static constexpr double GDG_LOGO_ALONE_AUTO_ADVANCE_SEC = 3.0;
    // "PRAESENTIERT"-Enthuellungssequenz (siehe OriginalIntroPhase.
    // reveal_sequence_paths). Aus der live per vice-mcp gefundenen und
    // detokenisierten BASIC-Quelle exakt nachgebaut (siehe
    // docs/original_intro_gdg_logo_alone_screen_analysis.md):
    //   U$="            P R A E S E N T I E R T":FOR I=1 TO 12
    //   PRINT LEFT$(D$,21) "{lightgreen}" SPC(7) MID$(U$,I,11) MID$(U$,35-I)
    //     : FOR J=0 TO 99: NEXT J,I
    // LEFT$(D$,21) = HOME + 20x CRSR-DOWN (Zeile 20), SPC(7) = Spalte 7,
    // Farbe 153/PETSCII = C64-Farbe 13 (hellgruen). Die 12 Frames sind
    // deterministisch aus diesem Algorithmus vorgerendert (Zeichen-ROM,
    // gleiche Palette wie der Rest des Intros).
    static constexpr Int GDG_LOGO_ALONE_REVEAL_FRAME_COUNT = 12;
    inline static const String GDG_LOGO_ALONE_REVEAL_DIR =
        "res://assets/intro/images/gdg_logo_alone_praesentiert/praesentiert_frame_%02d.png"_s;
    // Bildschirm-Pixelkoordinate der linken oberen Ecke des 320x8px breiten
    // Streifens (Zeile 20 = y=160, Frames beginnen selbst bei Spalte 0).
    static constexpr Vector2i GDG_LOGO_ALONE_REVEAL_POSITION = Vector2i(0, 160);
    // Live per vice-mcp ausgelesen (siehe docs/original_title_sequence_analysis.md
    // Abschnitt 1): Titelbild (Ritter vs. gruener Drache, Prinzessin, Vulkan),
    // Multicolor-Bitmap-Modus ($D018=$1D -> Schirm $0400/Bitmap $2000, VIC-Bank0,
    // Hintergrundfarbe0-Nibble=9). Reines Standbild, live bestaetigt: KEIN
    // Fade-in/Fade-out beim Erscheinen/Verschwinden. Traegt die SID-Titelmusik
    // (Audiodatei selbst noch nicht produziert, siehe
    // docs/boot_intro_audio_implementation_decision.md). Weiterschalten per
    // SPACE (deckt `_is_skip_input()` bereits ab), kein Zeit-Trigger beobachtet.
    inline static const String TITLE_PICTURE_SCREEN = "res://assets/intro/images/title_picture_dragon.png"_s;
    // Live per vice-mcp ausgelesen (siehe docs/original_title_sequence_analysis.md
    // Abschnitt 2): letzter Bildschirm vor dem Startmenue -- "Die Dunkle
    // Dimension"/"EIN FANTASY-ROLLENSPIEL" + GDG-Ringsignet darunter.
    // Standard-Zeichenmodus, $D018-Zeichenbasis $1000 (Standard-Zeichen-ROM,
    // Hardware-Shadow in VIC-Bank0 -- der kursive Schriftzug entsteht durch
    // Kombination von ROM-Grafikzeichen, KEIN eigener Font, exakt wie beim
    // GDG-Ringlogo). Alle Sprites deaktiviert (kein Sprite-Text). Statisch,
    // keine Animation (Nutzer live bestaetigt). Das Original laesst es stehen, bis
    // der naechste Teil geladen ist (rund 40 s); im Port steht es, bis der Jingle
    // ausgeklungen ist, danach automatisch das Startmenue (Abweichung Nr. 556).
    inline static const String TITLE_TEXT_SCREEN = "res://assets/intro/images/title_text_screen.png"_s;
    static constexpr double TITLE_TEXT_SCREEN_AUTO_ADVANCE_SEC = 4.3;
    // --- Die beiden Zutaten der G64-Auflage (Nutzerentscheidung 2026-08-19/20,
    // siehe docs/original_edition_comparison.md Abschnitt 32) ---
    //
    // Sie stehen bewusst NEBEN der Linie, der der Port sonst folgt: das
    // Sternenfeldbild `ddd.dttl` als zusaetzliche Phase, und die Laufschrift
    // unter dem Drachenbild. Beides ist hinter EIN Flag gelegt, damit die
    // originalgetreue Reihenfolge unserer eigenen Auflage weiter pruefbar
    // bleibt (siehe build_phases() und tests/test_original_intro_phase_order.gd).
    static constexpr bool INCLUDE_G64_ADDITIONS_BY_DEFAULT = true;
    // Aus `ddd.dttl.prg` gerendert (Koala-Multicolor-Bitmap, 2+8000+1000+1000+1),
    // siehe tools/extract_g64_intro_assets.py. Im Original wartet das Bild auf eine
    // Taste -- deshalb kein auto_advance_delay_sec. Darunter laeuft schon hier die
    // Laufschrift, gelb statt weiss und sechs Zeilen hoeher (`ddd.dbas` Z. 10:
    // `POKE4143,235`, `POKE4138,7`), und der Stern aus `ddd.dspr` funkelt
    // (Abweichung Nr. 552).
    inline static const String G64_TITLE_PICTURE_SCREEN = "res://assets/intro/images/g64_title_picture_dttl.png"_s;
    // Der Laufschrifttext der G64 (`ddd.dtxt`, $4000, 2034 Byte), vollstaendig
    // dekodiert -- Fassung von 1989/90 mit Stellenanzeige und dem Hinweis auf
    // die SHIFT-Taste. Bis zum 2026-09-04 stand daneben noch
    // `data/intro/intro_scroll_text.txt` -- der Text des FANREMAKES (N.
    // N. / N. N. 2003/04), der nur eine Formulierung von hier
    // uebernommen hatte. Er ist auf Entscheidung des Auftraggebers entfernt,
    // zusammen mit dem uebrigen Fanremake-Bestand (Sperrliste, siehe
    // docs/port_vs_original_deviations.md Nr. 252).
    inline static const String G64_TITLE_PICTURE_SCROLL_JSON_PATH = "res://data/intro/g64_title_picture_scroll_text.json"_s;
    // Am Live-Screenshot `g64_intro_07.png` nachgemessen: die Laufschriftzeile
    // belegt im 320x200-Frame die Pixelzeilen 190-197 ueber die volle Breite.
    // Zwei aufeinanderfolgende Aufnahmen unterscheiden sich AUSSCHLIESSLICH in
    // diesen acht Zeilen -- das Drachenbild selbst steht still.
    static constexpr Vector2i G64_TITLE_PICTURE_SCROLL_POSITION = Vector2i(0, 190);
    static constexpr Vector2i G64_STARFIELD_SCROLL_POSITION = Vector2i(0, 184);
    static constexpr Int G64_STARFIELD_SCROLL_COLOR = 7;
    static constexpr Int G64_TITLE_PICTURE_SCROLL_COLOR = 1;
    // Das letzte Byte der beiden Koala-Bilder: Hintergrund schwarz bzw. braun.
    static constexpr Int G64_STARFIELD_BACKGROUND_COLOR = 0;
    static constexpr Int G64_DRAGON_BACKGROUND_COLOR = 9;
    // **Gemessen am 2026-08-20** (129,24 px/s), vorher stand hier als Naeherung
    // der Wert unserer eigenen Auflage (47,96 px/s) -- der lag um den Faktor 2,7
    // daneben. Die G64 scrollt ihre Laufschrift nicht mit einer BASIC-Schleife,
    // sondern mit sieben X-expandierten Sprites, die eine eigene Schleife in
    // `ddd.dcod` bitweise weiterschiebt; Herleitung und Messprotokoll siehe
    // OriginalTiming.G64_INTRO_SCROLL_CYCLES_PER_BIT und
    // docs/g64_intro_scroll_speed_measurement.md.
    static constexpr double G64_TITLE_PICTURE_SCROLL_PIXELS_PER_SECOND = OriginalTiming::G64_INTRO_SCROLL_PIXELS_PER_SECOND;

    static TypedArray<Ref<OriginalIntroPhase>> build_phases(bool include_g64_additions = INCLUDE_G64_ADDITIONS_BY_DEFAULT);
    static void _add_g64_dissolve(Ref<OriginalIntroPhase> phase, double seconds, Int background);
    static void _add_g64_scroll_text(Ref<OriginalIntroPhase> phase, Vector2i position, Int color_index, double pixels_per_second);
    static String load_scroll_text(String json_path);
    static TypedArray<String> build_praesentiert_reveal_paths();
    static Ref<OriginalIntroPhase> find_phase(TypedArray<Ref<OriginalIntroPhase>> phases, String phase_id);
};

}  // namespace ddd
