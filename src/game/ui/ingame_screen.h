// Uebersetzt aus scripts/ui/ingame_screen.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DddBitmapLabel;
class DddMapNameBanner;
class DddPlayerStatusPanel;

// Zentrale Layoutkomponente des originalgetreuen Ingame-Bildschirms
// (siehe docs/ingame_screen_layout_analysis.md, docs/ingame_screen_implementation.md).
// Feste 320x200-Pixel-Flaeche, 8x8-Zeichenraster, originaler Rahmen und
// originale Bitmapschrift. Spielcontroller (WorldMapView,
// DruidCottageController) kennen keine konkreten Pixelpositionen -- sie
// fuegen ihre TileMapLayer-Knoten in `game_viewport_container` ein und
// senden Meldungen ausschliesslich ueber die Meldungs-API dieser Klasse.
class IngameScreen : public Node2D {
    DDD_CLASS(IngameScreen, Node2D)
public:
    // Verbindliche C64-Bildschirmbasis (siehe AGENTS.md, docs/world_screen_analysis.md).
    static constexpr Vector2i SCREEN_SIZE = Vector2i(320, 200);
    static constexpr Vector2i CHAR_SIZE = Vector2i(8, 8);
    // Kartenflaeche: Spalten 1-22, Zeilen 1-22 -> Pixel (8,8), 176x176
    // (siehe docs/world_viewport_implementation.md, unveraendert).
    static constexpr Vector2i MAP_ORIGIN = Vector2i(8, 8);
    static constexpr Vector2i MAP_SIZE = Vector2i(176, 176);
    // Statusflaeche rechts oben: Spalten 23-39 -> Pixel (184,0), 136x96.
    // Pixelgenau aus den nativen 320x200-Referenzscreenshots vermessen (siehe
    // docs/ingame_border_analysis.md Abschnitt 10): 10 Statuszeilen a 8px
    // (Name + 9 Werte-/Ergebniszeilen) plus 8px Rand oben/unten = 96px. Der
    // Statusrahmen ist damit **kuerzer** als die volle Bildschirmhoehe --
    // anders als zuvor angenommen (siehe Korrektur in genanntem Abschnitt).
    static constexpr Vector2i STATUS_AREA_ORIGIN = Vector2i(184, 0);
    static constexpr Vector2i STATUS_AREA_SIZE = Vector2i(136, 96);
    // Statuswerte oben (siehe STATUS_AREA_SIZE), Meldungsbereich unten
    // beginnt direkt danach und ist bewusst **nicht** umrahmt (siehe
    // docs/ingame_border_analysis.md Abschnitt 10).
    static constexpr Int STATUS_PANEL_HEIGHT = 80;
    static constexpr Int STATUS_LINE_HEIGHT = 8;
    // Originalgetreues Textfenster (Nutzerhinweis, siehe
    // docs/ingame_screen_layout_analysis.md Abschnitt 5): 12 Zeilen, immer in
    // der untersten Zeile (Zeile 12) neu beschrieben; neuer Text verdraengt
    // aeltere Zeilen nach oben, bis die aelteste Zeile aus dem Fenster
    // herausfaellt (klassisches Scrolling-Log, kein Ersetzen der einzigen
    // Zeile).
    static constexpr Int MESSAGE_LOG_LINE_COUNT = 12;
    // Zeichenbreite einer Meldungszeile (siehe MessageLabel.max_columns in
    // scenes/ui/ingame_screen.tscn, 128px Meldungsbreite / 8px Zeichenbreite).
    // Korrekturauftrag (Nutzerhinweis): viele Meldungstexte (z.B. "DU FINDEST
    // EINEN GEHEIMGANG!", 29 Zeichen) sind laenger als diese Breite. Ohne
    // eigene Umbruchbehandlung hier wurde ein einzelner logischer Log-Eintrag
    // von DddBitmapLabel intern in mehrere physische Zeilen umgebrochen (siehe
    // DddBitmapLabel._wrap_text()), wodurch insgesamt MEHR als
    // MESSAGE_LOG_LINE_COUNT physische Zeilen gezeichnet wurden -- das
    // MessageLabel-Control clippt nicht, die ueberzaehligen Zeilen rutschten
    // sichtbar unten aus dem Rahmen heraus. Fix: _message_lines enthaelt jetzt
    // ausschliesslich bereits auf diese Breite vorgebrochene physische Zeilen
    // (siehe _wrap_to_width()), sodass DddBitmapLabels eigener Umbruch nie mehr
    // etwas zu tun hat und die Zeilenzahl garantiert bei MESSAGE_LOG_LINE_COUNT
    // bleibt.
    //
    // Korrektur 2026-08-04 (Nutzerhinweis): war faelschlich auf 15 gesetzt --
    // das ist die Breite EINER ZEILE MIT DREIECK (siehe
    // MESSAGE_LOG_LINE_WIDTH_WITH_TRIANGLE), nicht die volle dreiecklose
    // Breite. Live-Beleg: "-- DU FLIEHST --" (DDD-Quellcode.bas Z. 150,
    // SYS5681:SYS5681:PRINT"-- DU FLIEHST --":SYS5681:SYS5681) ist 16 Zeichen
    // lang und erscheint im Original UND im Live-VICE-Referenzscreenshot
    // ungebrochen auf einer Zeile. MessageArea/MessageLabel/PromptLabel wurden
    // in ingame_screen.tscn entsprechend von 120px/15 Spalten auf 128px/16
    // Spalten verbreitert (Meldungsbereich ist bewusst unumrahmt, siehe
    // STATUS_AREA_SIZE-Klassendoku, daher ohne rechten Randabstand bis zum
    // Bildschirmrand zulaessig -- anders als der umrahmte Statuswertebereich
    // darueber, der unveraendert bei 120px/15 Spalten bleibt).
    static constexpr Int MESSAGE_LOG_LINE_WIDTH = 16;
    // Maximale Zeichenlaenge einer Zeile, die mit dem Dreieck-Cursor beginnt
    // (siehe MOVEMENT_CURSOR/show_idle_cursor(), Korrekturauftrag "Textfenster,
    // Timer, Kampfbildschirme" Stufe 11). Das Dreieck belegt genau eine
    // Zeichenzelle des gemeinsamen MESSAGE_LOG_LINE_WIDTH-Bereichs -- fuer den
    // an den Cursor angehaengten Text (append_movement_result()) bleibt daher
    // eine Zelle weniger uebrig als fuer eine dreieckslose Zeile
    // (show_message() ersetzt die Zeile dagegen komplett und nutzt die volle
    // Breite, siehe dortige Dokumentation).
    static constexpr Int MESSAGE_LOG_LINE_WIDTH_WITH_TRIANGLE = MESSAGE_LOG_LINE_WIDTH - 1;
    // Eingabe-Cursor (Zeichensatz-Index 0, siehe docs/ingame_font_analysis.md),
    // im Original bei jedem Hauptschleifenzyklus auf eine frische Zeile
    // gedruckt (siehe docs/ingame_screen_layout_analysis.md Abschnitt 10.3).
    inline static const String MOVEMENT_CURSOR = "▶"_s;
    // Cursor-Folgezeichen hinter dem Dreieck. Es steht nur als Platzhalter im
    // Text und markiert die Stelle -- gezeichnet wird es von DddBitmapLabel als
    // **animierter** Cursor aus dem Bildstreifen, nicht aus dem Font-Atlas
    // (siehe DddBitmapLabel.animated_cursor_codepoint).
    //
    // KORREKTUR 2026-08-08: Frueher stand hier, dies sei das obere linke Achtel
    // der "flaches Wasser"-Kachel (Zeichensatz-Index 69), und es blinke. Beides
    // ist widerlegt. Es ist ein eigenes Zeichen an fester Zeichensatzadresse
    // ($47) mit eigener Rotationsanimation, spielweit dasselbe wie im
    // Startmenue und in der Charaktererstellung -- live gemessen, siehe
    // docs/animated_input_cursor_reverse_engineering.md Abschnitte 1-3.
    inline static const String CURSOR_FOLLOWUP_GLYPH = ""_s;
    // Sonderfaerbung fuer die "BLOCKIERT!"-Meldung (Nutzerhinweis, per
    // Live-Referenzscreenshot aus VICE abgetastet: RGB(238,123,149) -- das ist Farbindex 10 im
    // Abtastprofil, der RGB-Wert kommt seit 2026-08-23 aus C64Palette. Ein
    // helles Pink/Rot -- deutlich heller als die dschwen-Referenzpalette,
    // konsistent mit BORDER_COLOR oben, die ebenfalls die von VICE tatsaechlich
    // dargestellte, hellere Farbe statt des rohen Palettenwerts verwendet).
    // Die Meldung erhaelt ausserdem eine Leerzeile direkt danach (Nutzerhinweis).
    // ENTSCHIEDEN 2026-08-23: alle Textfensterfarben kommen aus `C64Palette`,
    // also aus dem dschwen-Profil -- derselben Tabelle, mit der auch jede
    // Grafik des Projekts extrahiert wurde.
    //
    // Bis dahin trugen sie live in VICE abgetastete Werte, die durchweg heller
    // und gesaettigter sind (Farbe 8 zum Beispiel als RGB(183,99,30) statt
    // RGB(111,79,37)). Beide waren "gemessen", und beide zugleich zu fuehren
    // hiess: dasselbe PETSCII-Steuerbyte sieht in einer Kachel anders aus als
    // im Text daneben. Die Klassendoku hat den Grund selbst benannt --
    // "die von VICE tatsaechlich dargestellte, hellere Farbe statt des rohen
    // Palettenwerts"; das ist kein zweites Messergebnis, sondern ein zweites
    // Palettenprofil des Emulators.
    //
    // **Was die Abtastungen belegt haben, bleibt gueltig**: sie haben den
    // FARBINDEX jeder Meldung bestimmt, und der steht weiterhin in jeder
    // Konstantendoku darunter. Nur den RGB-Wert liefert jetzt das Profil.
    // `test_message_colours_come_from_the_project_palette` haelt die Bindung
    // fest.
    inline static const String BLOCKED_MESSAGE_TEXT = "BLOCKIERT!"_s;
    static const Color& BLOCKED_MESSAGE_COLOR();
    static constexpr Color DEFAULT_MESSAGE_COLOR = Color::WHITE;
    // C64-Farbindex 13 ("{LT GREEN}", Original-PETSCII-Steuerbyte $99), per
    // Live-VICE-Pixelabtastung 2026-08-06 aus dem Cerfax-Gespraech bestaetigt:
    // RGB(183,255,134) im Abtastprofil (Index 13; der RGB-Wert kommt seit
    // 2026-08-23 aus C64Palette) -- exakt dieselbe Farbe, die zuvor schon fuer
    // "SUMPFGAS!" gemessen worden war. Wird ausserdem fuer alle woertlichen
    // NPC-Reden im Textfenster verwendet (ddd.twnb.prg Z. 952).
    static const Color& LIGHT_GREEN_MESSAGE_COLOR();
    // C64-Farbindex 3 ("{CYAN}", Original-PETSCII-Steuerbyte $9F), Live-VICE-
    // Pixelabtastung 2026-08-06: RGB(126,243,214) im Abtastprofil (Index 3;
    // der RGB-Wert kommt seit 2026-08-23 aus C64Palette). Original fuer die
    // Ansprache-Meldung "DU SPRICHST DEN / DRUIDEN AN." (ddd.twnb.prg Z. 400).
    static const Color& CYAN_MESSAGE_COLOR();
    // "SUMPFGAS!" (DDD-Quellcode.bas Z. 265, siehe WorldTurnResult.swamp_gas_triggered):
    // erscheint gruen, aber -- anders als BLOCKIERT! -- OHNE nachfolgende
    // Leerzeile (Nutzerhinweis, Farbe per Live-VICE-Referenzscreenshot
    // abgetastet: RGB(183,255,134)).
    inline static const String SWAMP_GAS_MESSAGE_TEXT = "SUMPFGAS!"_s;
    static const Color& SWAMP_GAS_MESSAGE_COLOR();
    // C64-Farbindex 7 ("{YEL}", Original-PETSCII-Steuerbyte $9E), Live-VICE-
    // Pixelabtastung: RGB(255,255,70) im Abtastprofil (Index 7; der RGB-Wert
    // kommt seit 2026-08-23 aus C64Palette). Gegengeprueft an der `GOLDSTCK.`-Zeile
    // des Statuskastens (siehe SPELL_CONCENTRATION_COLOR-Doku).
    static const Color& YELLOW_MESSAGE_COLOR();
    // Fluchtstrafe (CombatEscapeService.resolve_escape(), Nutzerhinweis, Farbe
    // per Live-VICE-Referenzscreenshot abgetastet: RGB(255,255,70)) --
    // "-- DU FLIEHST --" selbst bleibt in Standardfarbe, siehe show_flee_sequence().
    static const Color& FLEE_PENALTY_COLOR();
    // "DANEBEN!" (Nahkampf-/Fernkampf-Fehlschuss ins Leere, siehe CombatState)
    // -- Live-VICE-Pixelvergleich 2026-08-05 (Kampfbildschirm): dieselbe Farbe
    // wie BLOCKIERT!.
    static const Color& MISS_MESSAGE_COLOR();
    // "DU PARIERST." (Spieler pariert den Gegnerangriff, Live-VICE-Pixelvergleich
    // 2026-08-05, Kampfbildschirm: RGB(170,64,245) im Abtastprofil, Violett --
    // `{9C}` ist Farbindex 4, und den RGB-Wert liefert seit 2026-08-23
    // C64Palette).
    // **Korrektur 2026-08-05**: "HAT PARIERT." (Gegner pariert den Spielerangriff)
    // ist NICHT diese Farbe -- ein erneuter, praeziserer Live-Pixelabgleich
    // (Raeuber-Begegnung, Nutzerhinweis) zeigt sowohl die vorangestellte
    // Gegnernamenzeile als auch "HAT PARIERT." selbst in MISS_MESSAGE_COLOR
    // (Pink/Rot, identisch zu DANEBEN!/BLOCKIERT!), nicht in Violett. Die
    // fruehere Violett-Zuordnung fuer "HAT PARIERT." war vermutlich eine
    // Verwechslung mit der Betaeubungsanzeige (violettes "B", siehe
    // docs/ingame_screen_layout_analysis.md) oder dem Drachenhoehlen-Sonderfall
    // (docs/vice_dragon_lair_visual_validation.md, dort tatsaechlich Lila --
    // aber ueber eine eigene, hartkodierte Sonderroutine, nicht die normale
    // Kampfmeldungsfarbe). "HAT PARIERT." erscheint daher NICHT mehr in
    // _LINE_COLOR_OVERRIDES -- die Faerbung (inkl. der dynamischen
    // Gegnernamenzeile) kommt jetzt ueber CombatFieldController._result_message_color()
    // als `default_color` an IngameScreen.append_new_lines(), siehe dort.
    // C64-Farbindex 4 ("{PUR}", Original-PETSCII-Steuerbyte `{9C}`). Der
    // neutrale Name kam mit Nr. 243 dazu -- bis dahin gab es die Farbe nur
    // unter ihrer Fundstelle (PARRY_MESSAGE_COLOR), und die Splitterszene
    // haette ein zweites Literal fuer denselben Wert gebraucht (das war
    // Abweichung Nr. 162). Dasselbe Muster wie ORANGE_MESSAGE_COLOR/
    // SPELL_CONCENTRATION_COLOR.
    static const Color& PURPLE_MESSAGE_COLOR();
    static const Color& PARRY_MESSAGE_COLOR();
    // Eingabeaufforderungen ("-RICHTUNG? "/"-WELCHER? "/"-WELCHE? (A-S) ", Live-
    // VICE-Pixelvergleich 2026-08-05, Kampfbildschirm) -- dieselbe Farbe wie
    // FLEE_PENALTY_COLOR. Gilt nur fuer den Aufforderungstext selbst; der
    // animierte Cursor dahinter und die spaeter angehaengte Antwort (Richtung/
    // Waffenbuchstabe) bleiben weiss (siehe show_input_prompt()/
    // append_movement_result()/_set_line_split()).
    static const Color& PROMPT_COLOR();
    // C64-Farbindex 6 (Blau, Original-PETSCII-Steuerbyte `$1F`). Die
    // **Ziffernschablone** der Mengenabfragen wird darin gedruckt und von den
    // getippten Ziffern in Weiss ueberschrieben:
    //
    //   twna  Z. 315  PRINT"{1F}000{9D}{9D}{9D}"      drei Stellen, mit DEL
    //   twnm  Z. 4204 dasselbe                        drei Stellen, mit DEL
    //   twnp  Z. 4204 dasselbe                        drei Stellen, mit DEL
    //   twni  Z. 1133 PRINT"WIEVIELE? {1F}00{9D}{9D}{05}"   zwei Stellen
    //   twnj  Z. 4120 PRINT"DU SETZEN? {1F}00{9D}{9D}{05}"  zwei Stellen
    //
    // Fuenf Stellen in fuenf Treibern -- der Restlistenpunkt (Nr. 54.5) nannte
    // eine. Siehe Abweichung Nr. 253.
    static const Color& DIGIT_PLACEHOLDER_COLOR();
    // C64-Farbindex 8 ("{ORANGE}", Original-PETSCII-Steuerbyte $81), Live-VICE-
    // Pixelabtastung 2026-08-12 an der laufenden Originalpartie: RGB(183,99,30)
    // im Abtastprofil. Den RGB-Wert liefert seit 2026-08-23 C64Palette (Index 8
    // = RGB(111,79,37)); belegt hat die Abtastung den INDEX.
    // Gemessen an der `NAHR.VORRAT`-Zeile des Statuskastens, die dieselbe
    // Farbe 8 traegt. Die Messung ist gegen drei bereits hier hinterlegte
    // Farben derselben Aufnahme gegengeprueft -- VITAL. (Farbe 13) lieferte
    // exakt LIGHT_GREEN_MESSAGE_COLOR, ASTRAL (3) exakt CYAN_MESSAGE_COLOR und
    // GOLDSTCK. (7) exakt FLEE_PENALTY_COLOR; die Aufnahme benutzt also
    // dieselbe Palette wie die frueheren Messungen.
    //
    // Verwendet fuer die Konzentrationsmeldung des Zaubermenues
    // (`twna` Z. 299, `twnm`/`twnp` Z. 4046, `twnk`/`twnl`/`twnq` Z. 3016 --
    // sechsmal wortgleich `PRINT"{81}DU KONZENTRIERST"`).
    static const Color& ORANGE_MESSAGE_COLOR();
    // Derselbe Wert unter dem Namen seiner haeufigsten Fundstelle. Wer eine
    // weitere `{81}`-Stelle baut, nimmt ORANGE_MESSAGE_COLOR -- ein zweites
    // Literal fuer dieselbe Farbe war Abweichung Nr. 162.
    static const Color& SPELL_CONCENTRATION_COLOR();
    // Hinter dieser Zeile haelt der Textaufbau inne, bevor der Zauber wirkt
    // (Nr. 558). `spell_concentration_seconds = 0.0` schaltet die Pause ab.
    inline static const String SPELL_CONCENTRATION_LAST_LINE = "DICH..."_s;
    static constexpr double SPELL_CONCENTRATION_SECONDS = 0.5;
    // PETSCII-Steuerbyte `{9A}` = 154 = Hellblau = C64-Farbindex 14. Bisher
    // einzige Fundstelle im Textfenster: die verbrauchte Lichtquelle der beiden
    // Ego-3D-Dungeons (`twnm`/`twnp` Z. 220), siehe _LINE_COLOR_OVERRIDES.
    static const Color& LIGHT_BLUE_MESSAGE_COLOR();
    // Mittelgrau (Farbe 12, `{98}`). `twnn` Z. 1800 zeichnet die Spielerfigur
    // mit `{98}` und setzt keine neue Farbe vor `-- DU FLIEHST --` (Z. 1802) --
    // am G64-Original gemessen: die Zeile ist mittelgrau (Nr. 315).
    static const Color& MEDIUM_GREY_MESSAGE_COLOR();
    // Zeilen, die IMMER dieselbe Sonderfarbe erhalten, unabhaengig davon, ob sie
    // allein oder zusammen mit anderen Zeilen ueber denselben show_message()-
    // Aufruf ankommen (siehe show_message()/_color_for_line()-Klassendoku).
    // "BLOCKIERT!"/"SUMPFGAS!" bleiben bewusst separat behandelt (siehe
    // _color_for_line()), da sie einen zusaetzlichen Seiteneffekt (Leerzeile)
    // an die urspruengliche Ganztext-Pruefung knuepfen.
    static const Dictionary& _LINE_COLOR_OVERRIDES();
    // Aus dem Referenz-Screenshot gemessene Rahmenfarbe (siehe
    // docs/ingame_border_analysis.md Abschnitt 4).
    static const Color& BORDER_COLOR();
    inline static const String BORDER_ATLAS_PATH = "res://assets/ui/border/ddd_border_tiles.png"_s;
    inline static const String BORDER_JSON_PATH = "res://assets/ui/border/ddd_border_tiles.json"_s;
    // --- Zeichenweiser Textaufbau (Abweichung Nr. 211) ---
    //
    // Das Original baut einen Textblock sichtbar auf. Der Aufwand steckt dabei
    // fast vollstaendig im **Zeilenwechsel**: ein Zeichen kostet 0,51 ms, ein
    // Zeilenwechsel 29,4 ms -- Verhaeltnis 1:57 (live gemessen, siehe
    // OriginalTiming.TEXT_OUTPUT_*). Deshalb kennt die Warteschlange hier zwei
    // Schrittarten statt nur einer Zeichenzahl: wer allein je Zeichen
    // verzoegert, trifft das Original nicht.
    //
    // Der Aufbau ist rein **darstellend**. `_message_lines` ist immer sofort
    // vollstaendig; verzoegert wird nur, wie viel davon gezeichnet wird
    // (DddBitmapLabel.hidden_tail_characters). Spiellogik und Tests, die den
    // Fensterinhalt lesen, merken davon nichts.
    static constexpr Int REVEAL_STEP_LINE_BREAK = 0;
    static constexpr Int REVEAL_STEP_CHARACTER = 1;
    // Abweichung Nr. 294: eine reine Wartezeit ohne Zeichen. Sie zaehlt
    // `_hidden_chars` nicht herunter -- sie haelt die Warteschlange nur an, und
    // alles, was danach eingereiht wird, wartet mit.
    static constexpr Int REVEAL_STEP_PAUSE = 2;
    // Abweichung Nr. 294, zweiter Teil: ein Zeichen der WORTERGAENZUNG. Es
    // kostet mehr als ein gewoehnliches (siehe
    // WORD_COMPLETION_SECONDS_PER_CHARACTER) -- alles andere im Fenster laeuft
    // unveraendert im Originaltempo.
    static constexpr Int REVEAL_STEP_COMPLETION_CHARACTER = 3;
    // **Abweichung Nr. 294, im Original NICHT belegt** (Auftraggeberentscheidung
    // 2026-09-09). Hinter der Wortergaenzung einer Vierzeicheneingabe (SCHU ->
    // SCHUELER) haelt das Fenster kurz an, bevor der Antworttext folgt.
    //
    // Das Original hat dort keine Pause: auf Z. 2810 `PRINT"{9D}UELER{13}"`
    // folgt unmittelbar `GOSUB800`. Es kann sich das leisten, weil seine
    // Ausgabe ueber CHROUT laeuft und der Spieler die Ergaenzung entstehen
    // sieht. Der Port kann das nicht nachstellen: ein Zeichen kostet 0,507 ms
    // (OriginalTiming.TEXT_OUTPUT_SECONDS_PER_CHARACTER), eine Ergaenzung von
    // neun Zeichen also 4,6 ms -- weniger als ein Drittel Frame. `_process()`
    // gibt sie damit ALLE im selben Frame frei, bei jedem `speed_factor`. Der
    // zeichenweise Aufbau aus Nr. 293 ist an dieser Stelle physisch
    // unsichtbar; nur eine feste Pause macht sie sichtbar.
    //
    // Deshalb wird sie **nicht** mit `text_output_speed_factor` skaliert: sie
    // ist keine gemessene Originaldauer, sondern eine gewaehlte Wirkung. Wer
    // den Aufbau ganz abschaltet (`speed_factor <= 0`), bekommt sie ebenfalls
    // nicht -- dann ist alles sofort da.
    //
    // Laenge: 0,4 s bis 2026-12-24, dann auf Wunsch des Auftraggebers 0,1 s
    // (Nr. 349) -- mit der sichtbar aufgebauten Ergaenzung zusammen wirkte jede
    // Antwort wie ein Stocken von fast einer Sekunde.
    static constexpr double KEYWORD_COMPLETION_PAUSE_SECONDS = 0.1;
    // **Abweichung Nr. 294, zweiter Teil** (Auftraggeberentscheidung
    // 2026-09-10). Ein Zeichen der Wortergaenzung braucht **30 ms** statt der
    // gemessenen 0,507 ms.
    //
    // Der erste Wurf von Nr. 294 setzte nur die Pause DAHINTER und liess die
    // Ergaenzung im Originaltempo laufen. Am Geraet gemeldet: *"dort wird nach
    // den 4 worten eine pause eingelegt. aber ich haette die pause gerne nach
    // vervollstaendigung des worts gehabt."*
    //
    // Nachgemessen war die Pause bereits an der richtigen Stelle -- die
    // Ergaenzung stand nach **50 ms**, danach kam der Halt. Nur ist das von
    // "sofort" nicht zu unterscheiden: acht Zeichen kosten im Originaltempo
    // 4 ms. Wer das Wort nicht WACHSEN sieht, nimmt die Pause als Wartezeit
    // hinter seinem eigenen Tastendruck wahr, nicht als Halt hinter dem Wort.
    //
    // Mit 30 ms baut sich `ERSEHEN.` in 0,24 s auf und `MAGISCHE RUEST.` in
    // 0,30 s. Wie die Pause ist das eine **gewaehlte Wirkung**, keine gemessene
    // Originaldauer -- deshalb ebenfalls ohne `speed_factor`.
    static constexpr double WORD_COMPLETION_SECONDS_PER_CHARACTER = 0.030;
    // Vorgabe: doppelt so schnell wie das Original (Auftraggeberentscheidung
    // 2026-08-27). Ueber die Projekteinstellungen aenderbar; `1.0` waere
    // Originaltempo, groessere Werte sind schneller.
    //
    // **Das gemessene Originaltempo** (69. Sitzung, Abweichung Nr. 211):
    // **0,51 ms je Zeichen** und **29,4 ms je Zeilenwechsel** -- rund 38 ms je
    // voller Fensterzeile, weil `SYS5681` 48 Cursor-Steuerzeichen ausgibt.
    // Das Verhaeltnis Zeilenwechsel zu Zeichen ist also 57 : 1.
    //
    // Diese zwei Zahlen standen als Kommentar in `project.godot`. **Godot
    // verwirft Kommentare in eigenen Abschnitten, sobald der Editor die Datei
    // neu schreibt** -- am 2026-08-28 beim Editor-Neustart passiert, fuenf
    // Zeilen weg (Abweichung Nr. 219.1). Deshalb stehen sie hier: `.gd` fasst
    // der Editor nicht an.
    inline static const String TEXT_OUTPUT_SPEED_SETTING = "ddd/text_output/speed_factor"_s;
    inline static const String TEXT_OUTPUT_ENABLED_SETTING = "ddd/text_output/enabled"_s;
    static constexpr double DEFAULT_TEXT_OUTPUT_SPEED_FACTOR = 2.0;
    // Rundungsreserve beim Kostenvergleich. Ohne sie bleibt bei exakt
    // passendem Zeitbudget das letzte Zeichen stehen: das Konto wird einmal
    // erhoeht und dann Schritt fuer Schritt belastet, und die Summe der
    // Belastungen ist in Fliesskomma minimal groesser als die Gutschrift.
    // 1 ns gegen 0,5 ms Zeichenkosten -- klein genug, um keine echte
    // Wartezeit zu verschlucken.
    static constexpr double REVEAL_EPSILON_SECONDS = 0.000000001;

    // Eine Zeile ist nach oben gerutscht (`SYS5681`). Wer eigene Grafik an
    // festen Zeilen im Meldungsfenster liegen hat, muss sie mitschieben -- im
    // Original ist sie Fensterinhalt und scrollt mit. Bisher einziger Hoerer:
    // GamblingTableView (Kartenspiel im Kasino von Mubrak).
    Signal message_log_scrolled{this, "message_log_scrolled"_s};

    // Das Dreieck "▶" bleibt immer statisch sichtbar; animiert wird nur das
    // CURSOR_FOLLOWUP_GLYPH-Zeichen dahinter. Es verschwindet dabei nie -- die
    // acht Phasen sind Drehungen desselben Musters, keine Ein/Aus-Zustaende.

    // true, waehrend die unterste Zeile auf eine Eingabe wartet (Nutzerhinweis
    // 2026-08-05, Live-VICE-Pixelvergleich Kampfbildschirm) -- gilt nicht nur
    // fuer die reine Cursor-Zeile "▶" (show_idle_cursor()), sondern auch fuer
    // Eingabeaufforderungen wie "-RICHTUNG? "/"-WELCHE? (A-S) " (show_input_prompt()),
    // die dort ebenfalls einen animierten Cursor zeigen. Wird von jeder Methode,
    // die die Zeile ENDGUELTIG befuellt (append_movement_result(), show_message(),
    // append_new_lines()), wieder auf false gesetzt (siehe
    // _trim_and_redraw_message_log()).
    bool _awaiting_input_on_current_line = false;
    double spell_concentration_seconds = SPELL_CONCENTRATION_SECONDS;
    // Parallel zu _message_lines gefuehrte Farbe je Zeile (siehe
    // DddBitmapLabel.line_colors) -- bleibt bis auf die BLOCKIERT!-Sonderzeile
    // immer DEFAULT_MESSAGE_COLOR.
    TypedArray<Color> _message_line_colors;
    // Zweifarbige Zeilen (Live-VICE-Pixelvergleich 2026-08-05, Kampfbildschirm
    // "-RICHTUNG? OST"): die Bitmap-Textzeile ist nicht immer einfarbig -- eine
    // Eingabeaufforderung wie "-RICHTUNG? " bleibt gelb (siehe PROMPT_COLOR),
    // der animierte Cursor dahinter UND die spaeter angehaengte Antwort
    // ("OST"/Waffenbuchstabe) sind dagegen weiss. `_message_line_color_splits[i]`
    // ist der Zeichenindex, ab dem `_message_line_colors_secondary[i]` statt
    // `_message_line_colors[i]` gilt (`-1` = keine Aufteilung, ganze Zeile
    // einfarbig). Siehe DddBitmapLabel.line_color_splits/line_colors_secondary
    // fuer die Zeichenseite, _set_line_split()/show_input_prompt()/
    // append_movement_result() fuer die Schreibseite.
    TypedArray<Int> _message_line_color_splits;
    TypedArray<Color> _message_line_colors_secondary;
    // Der ZWEITE Umschaltpunkt derselben Zeile, fuer die **blaue
    // Ziffernschablone** des Originals (Abweichung Nr. 253). Eine
    // Mengenabfrage wie `twna` Z. 315 hat drei Farbabschnitte: Aufforderung in
    // der Rollenfarbe, getippte Ziffern weiss, noch nicht ueberschriebene
    // Nullen blau. `-1` = kein zweiter Wechsel; dann ist alles wie zuvor.
    TypedArray<Int> _message_line_color_splits_second;
    TypedArray<Color> _message_line_colors_tertiary;
    // Weiss gesetzte Einzelspalten je Zeile (Eingabemaske, Nr. 362).
    TypedArray<PackedInt32Array> _message_line_highlights;
    Ref<ColorRect> _background;
    Ref<ColorRect> _paper_flash;
    Ref<NinePatchRect> _map_border;
    Ref<NinePatchRect> _status_border;
    // Abweichung Nr. 203 -- siehe _configure_borders().
    Ref<ColorRect> _status_corner_mask;
    Ref<DddMapNameBanner> _map_name_banner;
    Ref<DddMapNameBanner> _compass_banner;
    Ref<Node2D> _game_viewport_container;
    Ref<Control> _status_panel_container;
    Ref<Control> _inventory_overview_container;
    Ref<DddBitmapLabel> _inventory_overview_body_label;
    Ref<DddBitmapLabel> _message_label;
    Ref<DddBitmapLabel> _corner_marker_label;
    Ref<DddBitmapLabel> _prompt_label;
    Ref<DddBitmapLabel> _status_line_label;
    Ref<Control> _debug_overlay;
    Ref<Label> _debug_label;
    TypedArray<String> _message_lines;
    // Vielfaches des Originaltempos. `1.0` = Original, `2.0` = doppelt so
    // schnell. Werte <= 0 gelten als "sofort".
    double text_output_speed_factor = DEFAULT_TEXT_OUTPUT_SPEED_FACTOR;
    // Schaltet den Aufbau ganz ab -- dann verhaelt sich das Fenster wie vor
    // Nr. 211 (alles sofort sichtbar).
    bool text_output_reveal_enabled = true;
    // Schrittindex -> Dauer in Sekunden, fuer Pausen mit EIGENER Laenge
    // (Abweichung Nr. 288, Restpunkt). Ein `REVEAL_STEP_PAUSE` ohne Eintrag
    // behaelt die feste Wortergaenzungspause aus Nr. 294 -- die Warteschlange
    // traegt Bytes, keine Zahlen, deshalb liegt die Dauer hier daneben.
    //
    // `_drop_finished_reveal_steps()` verschiebt die Schlüssel mit, sonst
    // zeigte der Eintrag nach dem ersten Aufräumen auf einen fremden Schritt.
    Dictionary _reveal_pause_seconds;
    PackedByteArray _reveal_steps;
    Int _reveal_index = 0;
    double _reveal_accum = 0.0;
    Int _hidden_chars = 0;
    // Zuletzt gesetzte Blitzfarben als C64-Index (siehe apply_screen_flash()).
    // Oeffentlich, weil Tests sie lesen. `last_border_color_index` bleibt trotz
    // der Entscheidung von Nr. 223 (Rahmen wird nicht nachgebaut) bestehen: er
    // ist die Ablage, die verhindert, dass ein Rahmenpoke im Hintergrund landet.
    Int last_background_color_index = 0;
    Int last_border_color_index = 0;

    void _onready() override;
    void _enter_tree() override;
    void _exit_tree() override;
    void _ready() override;
    Ref<Node2D> get_game_viewport_container();
    Ref<Control> get_message_area_container();
    Ref<Control> get_status_panel_container();
    Ref<DddPlayerStatusPanel> get_status_panel();
    void set_map_name_banner(String banner_text);
    void set_compass_banner(String direction_text);
    String get_map_name_banner_text();
    String get_compass_banner_text();
    void show_inventory_overview_page(TypedArray<String> body_lines);
    void hide_inventory_overview();
    void show_message(String text);
    Color _color_for_line(String line, Color fallback = DEFAULT_MESSAGE_COLOR);
    Color color_for_message_line(String line, Color fallback = DEFAULT_MESSAGE_COLOR);
    void append_new_lines(TypedArray<String> lines, Color default_color = DEFAULT_MESSAGE_COLOR);
    void show_flee_sequence(TypedArray<String> messages);
    void show_combat_encounter_start(TypedArray<String> attack_lines, TypedArray<String> equipment_lines, bool is_ambush = true);
    void show_attack_announcement(PackedStringArray lines, bool is_ambush);
    Color _attack_color(bool is_ambush);
    Int max_text_length_for_line(bool has_triangle);
    TypedArray<String> _wrap_to_width(String value);
    virtual void append_movement_result(
        String text, Color color = DEFAULT_MESSAGE_COLOR, bool reveal = false, bool is_word_completion = false);
    bool _line_ends_in(Int index, Color color);
    virtual void show_idle_cursor();
    void withdraw_idle_cursor();
    bool is_idle_cursor_showing();
    void show_corner_wait_marker();
    void clear_corner_wait_marker();
    bool has_corner_wait_marker();
    virtual void show_input_prompt(String text, Color color = DEFAULT_MESSAGE_COLOR);
    void update_input_prompt(String text, String answer, Color color = DEFAULT_MESSAGE_COLOR, Int placeholder_length = 0);
    void mark_last_line_as_digit_field(Int field_start, Int placeholder_length, Color prompt_color = PROMPT_COLOR());
    void mark_line_as_digit_field(Int index, Int field_start, Int placeholder_length, Color prompt_color = PROMPT_COLOR());
    void begin_digit_placeholder(String placeholder);
    void update_digit_placeholder(String typed, Int digits);
    void show_input_mask(String text, TypedArray<Int> filled_columns, Int cursor_column, Color color, bool new_line);
    virtual void push_blank_line();
    virtual void append_message_line(String text, Color color = DEFAULT_MESSAGE_COLOR, Int emphasis_length = 0);
    void append_message_line_with_inset(String text, Color outer_color, Int inset_start, Int inset_end, Color inset_color);
    void backspace_message_line(Int count);
    void set_input_line(String text, Color color = DEFAULT_MESSAGE_COLOR);
    void set_message_log_line(Int index, String text, Color color = DEFAULT_MESSAGE_COLOR);
    void begin_inline_input(Color cursor_color = DEFAULT_MESSAGE_COLOR, bool add_space = true);
    void keep_inline_cursor(Color cursor_color = DEFAULT_MESSAGE_COLOR);
    TypedArray<String> _padded_start_lines();
    TypedArray<Color> _padded_start_colors();
    TypedArray<Int> _padded_start_splits();
    void _set_line_split(
        Int index, Int split_at, Color secondary_color, Int split_at_second = -1, Color tertiary_color = DEFAULT_MESSAGE_COLOR);
    void _push_line(String text);
    void _trim_and_redraw_message_log();
    Array snapshot_message_lines();
    void restore_message_lines(Array snapshot, bool keep_trailing_blanks = false);
    void clear_message();
    void clear_start_cursor();
    void show_prompt(String text);
    void set_status_line(String text);
    bool is_debug_visible();
    void set_debug_visible(bool visible_state);
    void set_debug_text(String text);
    String get_debug_text();
    Color get_background_color();
    void set_background_color(Color color);
    void _configure_background();
    void apply_screen_flash(Int register_, Int color_index);
    void reset_screen_flash();
    void _configure_borders();
    Dictionary _load_border_block_regions();
    void _configure_nine_patch_margins(Ref<NinePatchRect> nine_patch);
    void _load_text_output_settings();
    bool _reveal_active();
    double _reveal_step_seconds(Int kind, Int index = -1);
    void _queue_reveal_for_line(String line_text);
    void _queue_reveal_for_append(String text, bool is_word_completion = false);
    void _drop_finished_reveal_steps();
    void _apply_reveal_limit();
    void _process(double delta) override;
    void finish_text_reveal();
    bool is_text_revealing();
    Int get_hidden_character_count();
    void queue_reveal_pause(double seconds);
    double get_pending_reveal_seconds();
    void set_text_output_speed_factor(double factor);
};

}  // namespace ddd
