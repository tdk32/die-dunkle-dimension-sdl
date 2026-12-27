// Uebersetzt aus scripts/dialogue/location_dialogue_step.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Ein einzelner Ausgabeschritt eines Ortsgespraechs -- die 1:1-Entsprechung
// einer Original-BASIC-Anweisung.
//
// Das Original baut seinen Gespraechstext nicht als Fliesstext auf, sondern
// als feste Folge aus `SYS5681` (eine neue Zeile ins 12-Zeilen-Textfenster
// schieben), farbigem `PRINT` und Wartepunkten. Genau diese Folge wird hier
// abgebildet, damit die Darstellung zeichen- und farbgetreu bleibt statt nur
// inhaltlich zu stimmen.
//
// Gemeinsame Klasse fuer ALLE Orte: Staedte/Schloss (`ddd.twnc-j.prg`),
// Druidenhuette (`ddd.twnb.prg`), Burg Fulgar (`ddd.twno.prg`) und die
// Magierorden benutzen denselben Gespraechsrahmen -- `GOSUB800`
// (Sprecherkopfzeile), `GOSUB900` (Schluesselwortabfrage), `GOSUB960`
// (Seitenumbruch), `GOSUB970` (J/N) und `GOSUB999` (Leerzeile) stehen
// wortgleich in jedem Ortstreiber. Ortsspezifische Bildschirmeffekte
// (z. B. Cerfax' Heilungsblitz und Magie-Empfaenglichkeit) laufen ueber
// `Kind.EFFECT`, dessen `text` die Effekt-ID nennt.
class LocationDialogueStep : public RefCounted {
    DDD_CLASS(LocationDialogueStep, RefCounted)
public:
    // `LINE`     -- `SYS5681` + `PRINT"{FARBE}TEXT"`: neue Zeile mit `text`.
    // `APPEND`   -- `PRINT"TEXT"` ohne vorheriges `SYS5681`: haengt an die
    //               aktuelle Zeile an, z.B. die Wortergaenzung "EN" hinter dem
    //               getippten "HEIL".
    // `BLANK`    -- `SYS5681` ohne `PRINT`: reine Leerzeile.
    // `WAIT`     -- `GOSUB960`: Seitenumbruch, Cursor rechts aussen, wartet auf
    //               einen beliebigen Tastendruck.
    // `ASK`      -- `GOSUB970`/`GOSUB980`: Einzeltastenabfrage direkt hinter der
    //               letzten Zeile. `text` nennt die zugelassenen Tasten
    //               ("JN" fuer die J/N-Frage, "KV" fuer "KAUFEN ODER
    //               VERKAUFEN?"); leer bedeutet "JN".
    // `PROMPT`   -- `GOSUB900`: Eingabeaufforderung plus frische Eingabezeile.
    //               `text` ist die Aufforderung ("DEIN BEGEHR?"); leer nutzt den
    //               Standardtext des Aufrufers.
    // `NPC_TURN` -- der NPC-Zyklus des Ortes: bewegliche Figuren ziehen auch
    //               waehrend eines Gespraechs weiter, einmal je Antwort.
    // `EFFECT`   -- ein ortsspezifischer Bildschirm-/Tonaffekt, den der
    //               Controller ausfuehrt (`text` = Effekt-ID). Bewusst ein
    //               eigener Schritt, weil das Original solche Effekte NACH der
    //               Textausgabe abspielt.
    // `END`      -- `GOTO100`: Gespraech beendet, zurueck in die
    //               Bewegungsschleife.
    // `TEXT_INPUT`-- freie Texteingabe statt Schluesselwort oder Einzeltaste
    //               (Schaedelfeste Z. 2200-2260: bis 12 Zeichen A-UE, DEL
    //               korrigiert, RETURN bestaetigt). `text` nennt die maximale
    //               Laenge als Zahl; leer bedeutet TEXT_INPUT_DEFAULT_LENGTH.
    // `PICTURE`  -- ein vorgerendertes PETSCII-Bild (Schaedelfeste-Abspann).
    //               `text` nennt die Bild-ID aus
    //               data/skull_keep/skull_keep_credits.json. Eigener Schritt,
    //               weil das Original diese Bilder mitten in den Textfluss
    //               setzt -- als Text sind sie nicht darstellbar, siehe
    //               docs/skull_keep_analysis.md Abschnitt 10.
    // `CURSOR`   -- `PRINT"{C7}{9D}";` ohne Text: eine frische Eingabezeile,
    //               die NUR den Cursor traegt und auf Buchstaben wartet.
    //               Schaedelfeste Z. 2010 -- anders als `PROMPT` (`GOSUB900`)
    //               steht hier keine Aufforderung in der Zeile, die
    //               Aufforderung selbst hat Z. 2000 schon an die Cursorzeile
    //               gehaengt (Abweichung Nr. 183).
    // `DELAY`    -- eine gemessene Warteschleife des Originals, die WEDER auf
    //               eine Taste wartet (das ist `WAIT`) noch etwas anzeigt.
    //               `text` nennt die Dauer in Sekunden. Bisher: das Kartenspiel
    //               in Mubrak, wo eine Karte 0,315 s verdeckt liegt
    //               (ddd.twnj.prg Z. 5020 `FORJ=0TO250:NEXT`) und "PFUI,
    //               TEUFEL!" 0,833 s auf sich warten laesst (Z. 5080
    //               `FORI=.TO800:NEXT`).
    //
    // ACHTUNG: neue Werte gehoeren ans ENDE. Ein Wert in der Mitte verschiebt
    // alle folgenden, und eine im Editor-Cache haengende Datei greift dann auf
    // den falschen `match`-Zweig (siehe MEMORY-Eintrag zur Cache-Stolperfalle).
    // `SCREEN_COLOR` -- eine Bildschirmfarbe des Originals, die WEDER Text
    //                noch Klang ist: `POKEV+33` (Hintergrund) oder eine Zelle
    //                der Farbtabelle `$C800` (Kachelart). Der Text traegt
    //                `"<ziel>:<c64index>"`, und was ein Ziel bedeutet, weiss
    //                der Ortscontroller -- wie bei `EFFECT` und `PICTURE`.
    //                Einzige Stelle: die Explosion des Abspanns der
    //                Schaedelfeste (`twnq` Z. 5030-5050, Abweichung Nr. 240.7).
    // `MASK`     -- eine Eingabemaske, deren Luecken ueberschrieben werden: das
    //               Original druckt sie ganz, geht mit `{9D}` zurueck und
    //               setzt die Zeichen hinein (`twnc` Z. 2012-2920, die
    //               Koordinaten beim Koenig, Abweichung Nr. 362).
    struct Kind {
        static constexpr Int LINE = 0;
        static constexpr Int APPEND = 1;
        static constexpr Int BLANK = 2;
        static constexpr Int WAIT = 3;
        static constexpr Int ASK = 4;
        static constexpr Int PROMPT = 5;
        static constexpr Int NPC_TURN = 6;
        static constexpr Int EFFECT = 7;
        static constexpr Int END = 8;
        static constexpr Int TEXT_INPUT = 9;
        static constexpr Int PICTURE = 10;
        static constexpr Int DELAY = 11;
        static constexpr Int CURSOR = 12;
        static constexpr Int SCREEN_COLOR = 13;
        static constexpr Int MASK = 14;
    };
    // Farbrolle statt konkreter Farbe -- die Zuordnung zu den gemessenen
    // C64-Farben liegt in der Darstellungsschicht.
    // `GREETING` = `{9F}` cyan ("DU SPRICHST ... AN."), `HEADER` = `{9E}` gelb
    // ("DER HEILER" / "SAGT:" / "DEIN BEGEHR?"), `SPEECH` = `{99}` hellgruen
    // (die Rede selbst), `NARRATOR` = `{9E}` gelb ("ER WENDET SICH AB."),
    // `ALERT` = `{96}` hellrot ("KEINE ANTWORT!"), `INPUT` = weiss.
    struct Role {
        static constexpr Int INPUT = 0;
        static constexpr Int GREETING = 1;
        static constexpr Int HEADER = 2;
        static constexpr Int SPEECH = 3;
        static constexpr Int NARRATOR = 4;
        static constexpr Int ALERT = 5;
    };
    // Original-Anfuehrungszeichen der Rede. Das Original druckt PETSCII '%';
    // dessen Bitmap ist in den Ortszeichensaetzen identisch mit der des
    // Anfuehrungszeichens (byteweise geprueft, siehe
    // docs/fire_castle_analysis.md Abschnitt 11.4), weshalb hier das
    // gewoehnliche `"` denselben Glyphen liefert.
    inline static const String QUOTE_GLYPH = "\""_s;
    // Breite des Textfensters. Was das Original dahinter druckt, faellt aus dem
    // Fenster heraus und bricht nicht um (Abweichung Nr. 361/363).
    static constexpr Int WINDOW_WIDTH = 16;
    // Standardbelegung von `ASK.text`.
    inline static const String ASK_YES_NO = "JN"_s;
    // Z. 2240 der Schaedelfeste: `IFU$<"A"ORU$>"Ü"ORK=12GOTO2220`.
    static constexpr Int TEXT_INPUT_DEFAULT_LENGTH = 12;
    // Haelt an, bis die Schleife des eben angeschlagenen Klangs durch ist
    // (Abweichung Nr. 393). BASIC faehrt solche Klaenge selbst (`FORI=...:NEXT`)
    // und druckt erst danach weiter. Die Dauer kennt nur der Klang -- beim
    // Training ist sie gewuerfelt --, deshalb eine Kennung statt einer Zahl; ohne
    // Klang ist es keine Pause.
    inline static const String UNTIL_LOOP_ENDS = "sound_loop"_s;

    Int kind = Kind::LINE;
    String text;
    Int role = Role::INPUT;
    // Abweichung Nr. 283 -- das Farbsteuerbyte der Originalzeile, als
    // C64-Registerwert. `-1` heisst "keins angegeben": dann faerbt weiterhin
    // die Rolle.
    //
    // **Warum eine Rolle nicht genuegt.** Die Rollenfarben sind an den
    // **Staedten** gemessen (`GREETING` cyan, `SPEECH` hellgruen, `ALERT`
    // hellrot). Die Sonderorte fahren mehr Farben, als es Rollen gibt -- `twnq`
    // sechs --, und sie ordnen sie nicht dem Sprecher zu, sondern dem
    // **Abschnitt**. Der Kristallblock zeigt es in vier aufeinanderfolgenden
    // Meldungen desselben Erzaehlers:
    //
    //   2102 SYS5681:PRINT"{9C}DU HAST DEN…"       violett
    //   2112 SYS5681:PRINT"{96}DU BIST ZU WEIT…"   hellrot
    //   2122 SYS5681:PRINT"{9A}DU STEHST NICHT…"   hellblau
    //   2130 SYS5681:PRINT"{9F}DU HEBST DEN…"      cyan
    //
    // Und die Farbe gilt bis zur naechsten: Z. 2132-2140 tragen gar kein Byte
    // mehr und sind trotzdem cyan
    // ([[reference_a_petscii_colour_lasts_until_the_next_one]]). Ein
    // Abschnitt ist also genau die Einheit, die eine Farbe traegt --
    // dieselbe Antwort, die schon Nr. 284 (`append_new_lines(lines, farbe)`)
    // und Nr. 286 (die Farbe reist als Spanne mit der Meldung) gegeben haben.
    //
    // Der Wert steht als **Steuerbyte** im Aufruf (`coloured_line(text, 0x9F)`),
    // nicht als Farbname: so laesst sich die Portzeile Zeichen fuer Zeichen
    // gegen die `.prg`-Zeile lesen.
    Int color_index = -1;
    // `LINE`: wie viele Zeichen am Zeilenanfang WEISS statt in der Rollenfarbe
    // stehen. Das Original schaltet die Farbe mitten in der Zeile um
    // (`ddd.twnk.prg` Z. 2842 `PRINT"{05}RÜCKWÄRTS{99}!"`) -- die einzige
    // Stelle beider Ordenstreiber, an der das vorkommt. 0 = einfarbig.
    Int emphasis_length = 0;
    // `APPEND`: wie viele bereits gedruckte Zeichen die Wortergaenzung vorher
    // ueberschreibt. Das Original setzt dafuer `{9D}` (CRSR LINKS) an den
    // Anfang der Sprungzeile: `ddd.twnk.prg` Z. 2810 `PRINT"{9D}ÜLER"` macht
    // aus dem getippten `SCHU` ein `SCHÜLER`. 0 = reines Anhaengen.
    Int backspace_count = 0;
    // `WAIT`: der Wartepunkt setzt nur die Marke in die rechte untere Ecke,
    // statt eine eingerueckte Cursorzeile anzufangen. Das Original kennt beide
    // Formen -- `GOSUB960` beginnt mit `SYS5681` eine neue Zeile, `twnj`
    // Z. 4405/4505 dagegen pokt nur Zelle 2023 und loescht sie wieder.
    bool wait_in_corner = false;
    // `ASK`: der Eingabecursor steht INLINE im PRINT-Literal, nicht hinter
    // einem `GOSUB970`. Das Original kennt beide Formen (Abweichung Nr. 244):
    //
    //     GOSUB970   PRINT"KAUFEN? ";:GOSUB970                (`twne` 1003)
    //                -> ein Leerzeichen im PRINT, ein zweites aus Z. 970
    //     inline     PRINT"KAUFEN? (B-I) {05}{C7}{9D}";       (`twnd` 2022)
    //                -> nur das eine im PRINT
    //
    // `true` heisst: das Leerzeichen steht schon in der Zeile, der Renderer
    // darf keines anhaengen.
    bool cursor_inline = false;
    // `ASK` mit Ziffern: die **blaue Schablone**, die im Original an die
    // Stelle des Eingabecursors tritt (`twni` Z. 1133 `{1F}00{9D}{9D}{05}`,
    // Abweichung Nr. 253). Leer = gewoehnlicher Cursor.
    String digit_placeholder;
    // `APPEND`: die Sprungzeile druckt an der Cursorstelle GAR NICHTS, der
    // Eingabecursor aus Z. 930 (`PRINT U$"{C7}{9D}"`) bleibt also als Zeichen
    // stehen. Einzige Stelle aller achtzehn Treiber: `twng` Z. 1120 der G64,
    // `PRINT"{11}{13}"` -- CRSR RUNTER statt der Wortergaenzung, weil das
    // Schluesselwort `OPEC` schon das ganze Wort ist (Abweichung Nr. 214.8.2).
    // Jede andere Zeile ohne Ergaenzung druckt ein Leerzeichen (Z. 400/440/449).
    //
    // In VICE gemessen: der Cursor steht vor dem `{11}` auf Bildschirmzeile 23
    // und danach auf 24 -- kein Bildlauf, keine Extrazeile. Was bleibt, ist
    // genau ein Zeichen (Schirmcode `$47`), und es wandert mit dem Fenster
    // nach oben.
    bool keeps_cursor = false;
    // `MASK`: Spalten der schon eingesetzten Zeichen, Spalte des Cursors (`-1`
    // = keiner mehr) und ob die Maske eine neue Zeile beginnt oder die
    // unterste ersetzt.
    TypedArray<Int> filled_columns;
    Int cursor_column = -1;
    bool opens_line = false;

    static String opening_speech(String line_text);
    static String closing_speech(String line_text);
    Int text_input_length();
    double delay_seconds();
    static Ref<LocationDialogueStep> delay(double seconds);
    static Ref<LocationDialogueStep> wait_for_sound_loop();
    static Ref<LocationDialogueStep> make(Int step_kind, String step_text = ""_s, Int step_role = Role::INPUT);
    static Ref<LocationDialogueStep> ask_inline(String keys = ""_s);
    static Ref<LocationDialogueStep> line(String text_value, Int role_value = Role::SPEECH);
    static Ref<LocationDialogueStep> coloured_line(String text_value, Int petscii_code);
    static TypedArray<Ref<LocationDialogueStep>> coloured_lines(Array lines, Int petscii_code);
    static Ref<LocationDialogueStep> emphasised_line(String text_value, Int length, Int role_value = Role::SPEECH);
    static Ref<LocationDialogueStep> correcting_append(String text_value, Int count);
    static Ref<LocationDialogueStep> cursor_keeping_append();
    static Ref<LocationDialogueStep> mask(String text_value, TypedArray<Int> filled, Int cursor_at, bool new_line);
    static Ref<LocationDialogueStep> blank();
    static Ref<LocationDialogueStep> coloured_append(String text_value, Int role_value);
    static Ref<LocationDialogueStep> coloured_append_petscii(String text_value, Int petscii_code);
    static Ref<LocationDialogueStep> cursor();
    String allowed_keys();
};

}  // namespace ddd
