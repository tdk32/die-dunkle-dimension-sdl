// Uebersetzt aus scripts/death/death_scene_controller.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DddBitmapLabel;
class DddPlayerStatusPanel;
class DeathAnimationPlayer;
class DeathResult;
class DeathViewportSnapshot;
class GameStateData;
class IngameScreen;

// Originalgetreue Todesszene (DDD-Quellcode.bas Z. 530-536, siehe
// docs/death_scene_implementation.md). Zeigt ausschliesslich die belegte
// Todesmeldung -- kein modernes Game-Over-Menue, keine Maus, kein Fade ohne
// Beleg. Original-Eingabe ist "beliebige Taste" (`WAIT198,1`, siehe Analyse
// Abschnitt 3) -- danach kehrt das Original vollautomatisch (kein zweiter
// Tastendruck) zum Titelbild zurueck (siehe DeathFlowController fuer den
// Godot-Rueckkehrpfad).
//
// Live per vice-mcp gegen das Original abgeglichen (Hungertod, KARLOS,
// 111 Zuege, `Die_dunkle_Dimension.d81`, siehe
// docs/death_and_game_over_validation.md Abschnitt "Todesszene"):
// Statuspanel (`IngameScreen`) bleibt waehrend der Todesanzeige sichtbar
// (GOSUB466-Aequivalent), Box hat nur 1 Leerzeile ueber/unter der
// Kopfzeile (nicht 2 ueber wie zuvor angenommen), die Kopfzeile ist von
// Sternchen auf derselben Zeile eingerahmt, und der Text ist mehrfarbig
// (Box/Kopfzeile/"TODESURSACHE:" weiss, Zugzahl gelb, Todesursache cyan).
//
// **Korrektur (live per vice-mcp auf `Golden_Disk_89-05_s1.d64`, einer
// frueheren 1989er Originalversion, verifiziert)**: die zuvor auf
// `Die_dunkle_Dimension.d81` beobachtete Version war eine bearbeitete
// Fassung ohne Totenkopf und ohne automatische Menuerueckkehr. Das echte
// Original zeigt nach der Bestaetigungstaste sehr wohl einen Totenkopf
// (Kachel-Mosaik aus einem eigens fuer diese Szene nachgeladenen
// Zeichensatz, KEIN Bitmap-Modus -- byteweise aus Bildschirm-/Farb-RAM
// rekonstruiert, siehe assets/death/death_skull_map_image.png) im
// Kartenviewport, dazu "TOT" in der Statuszeile und "DU BIST TOT!"
// unverrahmt im Meldungsbereich -- und kehrt danach vollautomatisch (ohne
// weiteren Tastendruck) zum Startmenue zurueck. Die vorherige
// Nutzerentscheidung "ohne Schaedel" ist damit ueberholt, siehe
// docs/death_scene_implementation.md Abschnitt 2.
//
// **KORREKTUR 2026-09-08 (Abweichung Nr. 289): Phase 1 steht im
// MELDUNGSFENSTER, nicht im Kartenviewport.** Am Geraet gemeldet ("wieso
// steht in Godot die Todesmeldung mitten im Kartenscreen?") und im
// Maschinencode entschieden. `SYS5681` ist die Scrollroutine des
// Meldungsfensters:
//
//   $1631  Zeiger $061F -> $05F7   = Zeile 13/12, Spalte 23
//   $164F  LDY #$10                 kopiert Y=16..1 -> Spalten 24-39
//   $164D  LDX #$0C                 12 Zeilen  (= MESSAGE_LOG_LINE_COUNT)
//   $167C  HOME, 23x CRSR-DOWN, 24x CRSR-RIGHT -> Cursor (23|24)
//
// Der Kasten ist 16 Zeichen breit, weil das die Fensterbreite ist, und
// Z. 527/528/530-533 setzen `SYS5681` vor JEDES `PRINT`. Der Kartenviewport
// bleibt in Phase 1 unberuehrt -- erst Phase 2 (`twnr`) ersetzt ihn durch
// den Totenkopf.
//
// Die frueher hier notierte Gegenbehauptung ("im linken Kartenviewport,
// deckt sich mit VICE") stammt aus einer Messung an der **Golden Disk
// 89-05**, einer anderen Auflage. Es gilt die G64.
//
// **ERGAENZUNG 2026-09-08 (Abweichung Nr. 290): der Kartenausschnitt bleibt
// in Phase 1 STEHEN.** Nr. 289 hat den Text an seinen Platz geholt, aber der
// Bereich daneben blieb leer. Das Original wechselt den Bildschirm gar
// nicht: Z. 194/260 legen die Leiche auf das Spielerfeld
// (`POKE…,26:SYS4361`), Z. 530 faerbt sie mit `POKE51226,15` auf hellgrau um
// und zeichnet ein letztes Mal neu, und erst Z. 534 wartet auf eine Taste.
// Der Port kann den Ausschnitt nicht stehen lassen -- DeathFlowController
// baut die Szene ab --, also zieht er vorher einen Zellabzug
// (DeathViewportSnapshot) und setzt ihn hier wieder auf.
class DeathSceneController : public Node2D {
    DDD_CLASS(DeathSceneController, Node2D)
public:
    // Original-Boxgeometrie (GOSUB527/528, live verifiziert): 16 literale
    // Sternchen als Rahmen, Seitenlinie mit 14 Leerzeichen, Kopfzeile direkt
    // von Sternchen eingerahmt (kein Originalbeleg fuer die genaue Bedeutung
    // der im Quelltext zusaetzlich um die Kopfzeile eingebetteten PETSCII-
    // Steuerbytes -- siehe Analyse Abschnitt 2.2 "Offene Fragen" -- daher hier
    // nur die live bestaetigte sichtbare Erscheinung nachgebaut).
    inline static const String BOX_BORDER = "****************"_s;
    inline static const String BOX_SIDE = "*              *"_s;
    inline static const String DEATH_HEADLINE = "DU BIST TOT!"_s;
    inline static const String CAUSE_HEADER = "TODESURSACHE:"_s;
    // Bei so vielen Ursachenzeilen fuellt der Todesblock das Fenster genau aus.
    static constexpr Int CAUSE_LINES_IN_FULL_WINDOW = 2;
    static constexpr double WINDOW_LINE_HEIGHT = 8.0;
    static constexpr Int WINDOW_COLUMNS = 16;
    // Nr. 320: `{9E}` gelb und `{9F}` cyan der C64-Palette wie jede andere
    // Meldung -- hier standen reines Gelb `Color(1, 1, 0)` und reines Cyan
    // `Color(0, 1, 1)`.
    static const Color& COLOR_TURNS();
    static const Color& COLOR_CAUSE();
    // Nr. 320: die Farbe der Ursache steht in jedem Treiber als eigenes Byte vor
    // dem Text -- cyan war nur die des Hungertods, an dem die Szene gemessen
    // wurde. `{99}` hellgruen, `{96}` hellrot, `{9F}` cyan (G64):
    //   twna 530-533   {99}GIFT  {9F}VERHUNGERT  {96}<NAME> HAT  {9F}VERBRANNT
    //   twnm/twnp 13022-13029  dito, {9F}IN EINE FALLE, {9F}GRAF KROLOC HAT
    //   twnn 13022     {96}DRACHENFEUER
    //   twnq 13022-13025  {99}EIN PHANTOM  {9F}EIN GOLEM  {9F}DER DÄMON
    static const Color& COLOR_CAUSE_POISON();
    static const Color& COLOR_CAUSE_MONSTER();
    // Die Ortstreiber, die ihren Gegner selbst nennen statt ueber `M$()`.
    static const Dictionary& MONSTER_CAUSE_COLOURS();
    // Original-Folgetext nach der Totenkopf-Anzeige: im Meldungsbereich, nicht
    // mehr im Sternchenrahmen.
    //
    //   twnr 40 GOSUB4000:SYS5681:PRINT"{99}  DU BIST TOT!{13}":FORI=1TO5:SYS5681:NEXT:GOTO3000
    //
    // **Abweichung Nr. 336, am Original gemessen (D81, Farb-RAM):** ZWEI
    // Leerzeichen davor, hellgruen (`{99}`, Farbe 13), und die fuenf `SYS5681`
    // dahinter tragen die Zeile nach Fensterzeile 18. Der Port hatte ein
    // Leerzeichen, die Rahmenfarbe (aus einer Golden-Disk-Sichtung -- deren
    // Z. 40 ist byteweise dieselbe) und Zeile 17.
    inline static const String SKULL_MESSAGE_TEXT = "  DU BIST TOT!"_s;
    static const Color& SKULL_MESSAGE_COLOR();
    // Rueckfall-Haltezeit der Totenkopf-Anzeige. **Seit 2026-08-19 ist sie
    // nur noch das: ein Rueckfall.**
    //
    // Massgeblich ist die Dauer der TRAUERMUSIK. Im Original folgt auf
    // "DU BIST TOT!" (twnr Z. 40) unmittelbar `GOTO3000` -- die Melodie --,
    // und erst danach laden Z. 50/610 das Startmenue nach. Die Haltezeit ist
    // also keine freie Wahl, sondern die Spielzeit der Musik: rund 26
    // Sekunden, aus der Notentabelle und der gemessenen Tremolo-Dauer
    // (siehe docs/death_screen_music_analysis.md).
    //
    // Der Wert hier greift nur, wenn die Musikdaten fehlen -- dann bleibt es
    // beim bisherigen Naeherungswert, damit die Zustandsmaschine auch ohne
    // Assets laeuft.
    static constexpr double SKULL_HOLD_SECONDS = 2.0;

    Signal continue_requested{this, "continue_requested"_s};

    Ref<IngameScreen> _ingame_screen;
    Ref<DddBitmapLabel> _box_label;
    Ref<DddBitmapLabel> _turns_label;
    Ref<DddBitmapLabel> _cause_header_label;
    Ref<DddBitmapLabel> _cause_label;
    Ref<DddBitmapLabel> _overflow_label;
    Ref<Node2D> _viewport_container;
    Ref<Sprite2D> _skull_image;
    Ref<DddBitmapLabel> _skull_message_label;
    Ref<DeathResult> death_result;
    bool _awaiting_input = false;
    bool _continue_emitted = false;
    bool _skull_phase_active = false;
    Ref<Timer> _skull_hold_timer;
    // Abweichung Nr. 338: die Animation des Todesbildschirms. Ohne ihre Daten
    // bleibt es beim stehenden Totenkopf und dem Haltetimer.
    Ref<DeathAnimationPlayer> _animation;
    Ref<Sprite2D> _soul_sprite;
    Ref<Sprite2D> _bar_sprite;
    // Die in Phase 1 aufgesetzten Ebenen des uebernommenen Kartenausschnitts
    // (Abweichung Nr. 290) -- in Phase 2 raeumt sie der Totenkopf weg.
    TypedArray<Ref<Node>> _viewport_layers;
    // Bereits angewandte Verschiebung, damit ein zweites Zeichnen nichts addiert.
    double _box_shift = 0.0;

    void _onready() override;
    void _ready() override;
    void _load_death_result();
    void _bind_status_panel();
    void _restore_death_viewport();
    Ref<DeathViewportSnapshot> _death_viewport_snapshot();
    void _clear_death_viewport();
    void _render();
    void _print_cause(String text);
    void _align_box_to_window_bottom(Int cause_line_count);
    static String build_box_text();
    static String build_turns_text(Ref<DeathResult> result);
    static String build_cause_text(Ref<DeathResult> result);
    static Color cause_color(Ref<DeathResult> result);
    void _unhandled_input(Ref<InputEvent> event) override;
    void begin_skull_phase();
    void _configure_animation();
    Ref<Sprite2D> _make_animation_sprite(String node_name, Dictionary record, Int layer);
    Ref<DeathAnimationPlayer> get_animation();
    Ref<Sprite2D> get_soul_sprite();
    Ref<Sprite2D> get_bar_sprite();
    Ref<DddPlayerStatusPanel> _get_status_panel();
    void _play_dirge();
    double _skull_hold_seconds();
    void _start_skull_hold_timer();
    void confirm_continue();
    void _consume_input();
    Ref<GameStateData> _get_game_state();
};

}  // namespace ddd
