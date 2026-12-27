// Uebersetzt aus scripts/dragon_lair/sheila_rescue_sequence.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Rettungsdemo der Prinzessin Sheila nach dem Sieg ueber den
// Riesenlindwurm (Original Zeile 6000-6144, siehe
// docs/princess_sheila_rescue_demo_analysis.md fuer die vollstaendige
// Ablauftabelle A-N mit Originalzitaten). Reine Datenstruktur + Cursor,
// kein Node, keine Zeitsteuerung -- der Controller entscheidet, ob ein
// Schritt automatisch weiterlaeuft (ANIMATION) oder auf einen
// Tastendruck wartet (TEXT), `advance()` selbst ist davon unabhaengig
// aufrufbar (Testbarkeit analog zu den *_conversation.gd-Mustern).
//
// **Die Bilder** (Abweichung Nr. 402): jeder Animationsblock ist im Original
// eine Folge von PRINT-Ketten, je Schritt ein Bild, ein Klang (`GOSUB30010`
// bzw. `GOSUB30052`) und eine Warteschleife. Alle drei Zaehlungen stimmen
// Schritt fuer Schritt ueberein: 18, 3, 3, 6 und 7. Die Bilder erzeugt
// tools/build_dragon_lair_rescue_frames.py aus genau diesen Ketten.
//
// Bis dahin zeigte der Port die Bloecke gar nicht ("nur ein kleines
// Figuren-Icon bewegt sich") und spielte ihre Klaenge auf einen Schlag. Die
// frueher gefuehrte Zahl "sichtbarer Positionen" (16/3/3/4/4) war an zwei
// Bloecken zu klein und ist entfallen.
class SheilaRescueSequence : public RefCounted {
    DDD_CLASS(SheilaRescueSequence, RefCounted)
public:
    struct StepKind {
        static constexpr Int TEXT = 0;
        static constexpr Int ANIMATION = 1;
    };
    // Die Klaenge der Rettungsdemo (data/audio/sound_effect_events.json).
    //
    // Jeder Animationsblock ist im Original eine Folge von `GOSUB30010` --
    // demselben Schrittklang, den auch die Bewegung im Drachenhort benutzt.
    // Weil die Aufrufstellen verschieden sind, tragen sie eigene Namen.
    // Block E hat zusaetzlich zwei `GOSUB30052`: die beiden Fesseln, die
    // nacheinander brechen (Z. 6032 und Z. 6040).
    inline static const String SOUND_WALK_TO_PRINCESS = "dragon_lair_walk_to_princess"_s;
    inline static const String SOUND_SHACKLE_BREAKS = "dragon_lair_shackle_breaks"_s;
    inline static const String SOUND_FETCHES_CLAW = "dragon_lair_princess_fetches_claw"_s;
    inline static const String SOUND_RETURNS_WITH_CLAW = "dragon_lair_princess_returns_with_claw"_s;
    inline static const String SOUND_PRINCESS_DEPARTS = "dragon_lair_princess_departs"_s;
    inline static const String SOUND_FIRE_LIZARD_RETURNS = "dragon_lair_fire_lizard_returns"_s;
    // Basis-Zeiteinheit pro Original-Animationsschritt (`SYS30010`-Tick).
    //
    // **Gemessen 2026-08-31 (Abweichung Nr. 240), nicht mehr geschaetzt.** Die
    // Sequenz wartet zwischen ihren Schritten mit `FORJ=0TO300:NEXT` -- die
    // haeufigste der vier Formen, deshalb der Grundtakt.
    //
    // **KORRIGIERT 2026-09-01 (Nr. 240.4):** hier stand "19 von 24
    // Warteschleifen". Nachgezaehlt sind es **19 von 28**, und es gibt eine
    // **vierte** Dauer, die bisher nirgends stand:
    //
    //   0TO300  19 Stellen  6024 6026 6028 6034 6036 6100 6101 6107 6108 6109
    //                       6130 6132 6133 6134 6140 6141 6142 6143 6144
    //   0TO500   5 Stellen  6032 6040 6044 6102 6126
    //   0TO600   1 Stelle   6042          <-- fehlte in jeder Aufstellung
    //   0TO800   3 Stellen  6030 6038 6096
    //
    // Das sind CODESTELLEN; drei von ihnen laufen mehrfach (6024 ueber
    // `GOTO6024`, 6026/6036/6130/6141 ueber ein umschliessendes `FOR`). Im laufenden Treiber gemessen (Programmmodus, 20 Durchlaeufe,
    // Schleifenrahmen 0,32 Jiffies abgezogen, Kontrollzeile
    // `FORQ=1TO20:FORI=0TO500:NEXT:NEXT` = 653 Jiffies):
    //
    //   FORJ=0TO300:NEXT   421 J / 20  = 20,73 Jiffies = 0,3455 s
    //
    // Der bisherige Schaetzwert 0,3 lag damit **15 % zu niedrig**.
    //
    // **Die Sequenz kennt drei Dauern**, nicht eine -- ebenfalls gemessen:
    //
    //   FORJ=0TO300 (19x)  20,73 J = 0,3455 s   <- dieser Wert
    //   FORJ=0TO500 ( 5x)  32,33 J = 0,5388 s
    //   FORJ=0TO800 ( 3x)  50,38 J = 0,8397 s
    //
    // Der Port fasst alle Schritte unter EINEM Takt zusammen; welche Stelle
    // welche Dauer traegt, ist noch nicht auf die `Step`-Liste abgebildet
    // (Nr. 240.3). Der Grundtakt ist die beste Einzelzahl dafuer.
    //
    // Gegenprobe: die 0TO800-Messung trifft mit 50,38 Jiffies den unabhaengig
    // erhobenen Wert der Gluecksspielpause (`twnj` Z. 5080, 50,33) auf 0,1 %.
    //
    // **NACHGEMESSEN 2026-09-03 im laufenden `twnn`** -- dem Treiber, in dem
    // die Sequenz wirklich laeuft. Der Wert oben (20,73 J) stammte aus `twnp`
    // und lag **1,6 % zu niedrig**; gemessen sind es **21,07 Jiffies**. Siehe
    // WAIT_SECONDS_BY_LOOP.
    static constexpr double ANIMATION_STEP_DELAY_SECONDS = 0.3512;
    // Abweichung Nr. 329: `twnn` Z. 6020 `GOSUB13100:FORI=0TO2E3:NEXT` -- vor
    // "DU KANNST JETZT" steht die lange Kunstpause, 2001 Durchlaeufe derselben
    // Schleife, die an der Alraune mit 126,2 Jiffies je 2000 gemessen ist
    // (Abweichung Nr. 233).
    //
    // Nr. 402: davor baut `GOSUB13100` ueber Z. 10000-10020 noch alle
    // Statuswerte neu auf. Gemessen 2,86 s von "300 PUNKTE." bis "DU KANNST".
    static constexpr double STATUS_REDRAW_SECONDS = 0.756;
    static constexpr double FIRST_TEXT_PAUSE_SECONDS = 126.2 * 2001.0 / 2000.0 / 60.0 + STATUS_REDRAW_SECONDS;
    // Was ein Bildschritt ausser seiner Warteschleife kostet: die PRINT-Kette
    // und `GOSUB30010`. Gemessen an 14 Bildern von Block E: 7,71 s statt der
    // 7,08 s, die die Schleifen allein ergeben (Nr. 402).
    static constexpr double STEP_PRINT_SECONDS = 0.045;
    // Die vier Wartezeiten der Sequenz, nach der Laenge ihrer Originalschleife
    // (Abweichung Nr. 240.4).
    //
    // Bis 2026-09-01 lief JEDER Animationsblock mit dem Grundtakt mal seiner
    // Schrittzahl. Das Original wartet aber je nach Zeile verschieden lang, und
    // die 600er-Schleife (Z. 6042) fehlte ueberhaupt in jeder Aufstellung.
    //
    // **ALLE FUENF WERTE STAMMEN SEIT DEM 2026-09-03 AUS `twnn`** -- dem
    // Treiber, in dem die Sequenz laeuft. Bis dahin kamen drei aus `twnp` und
    // zwei aus `twnm`, und die Streuung zwischen den beiden war mit 0,6-1,7 %
    // beziffert, aber nicht aufgeloest.
    //
    // | Schleife | Lauf 1 | Lauf 2 | Jiffies | Sekunden | vorher | Δ |
    // |---|---:|---:|---:|---:|---:|---:|
    // | `0TO300` | 1053 | 1054 | **21,07** | **0,3512** | 0,3455 (`twnp`) | **+1,6 %** |
    // | `0TO300` mit `NEXTJ,I` | 1354 | 1355 | **27,09** | **0,4515** | 0,4513 (`twnm`) | +0,04 % |
    // | `0TO500` | 1633 | 1634 | **32,67** | **0,5445** | 0,5388 (`twnp`) | **+1,1 %** |
    // | `0TO600` | 1926 | 1926 | **38,52** | **0,6420** | 0,6420 (`twnm`) | 0,00 % |
    // | `0TO800` | 2533 | 2534 | **50,67** | **0,8445** | 0,8397 (`twnp`) | **+0,6 %** |
    //
    // Je 50 Durchlaeufe, zwei Laeufe, Streuung hoechstens **ein Jiffy**.
    //
    // **Der Befund: `twnn` und `twnm` sind praktisch identisch.** Alle fuenf
    // Werte treffen die `twnm`-Messung auf **0,05 %** genau. Die dokumentierte
    // Streuung von 0,6-1,7 % lag also vollstaendig auf der `twnp`-Seite -- die
    // `twnm`-Werte waren die richtigen, und wer nur ihre Existenz gesehen hat,
    // konnte das nicht wissen.
    //
    // **Was daraus NICHT folgt:** dass Treiber austauschbar sind. `twnp` weicht
    // nachweislich ab; warum, ist offen (Sprites/DMA sind eine Vermutung, keine
    // Messung -- in `twnn` war `$D015` = 0). Die Regel bleibt: messen, wo es
    // laeuft. Neu ist nur, dass die Abweichung auch **null** sein kann.
    //
    // **Nebenbefund derselben Messung:** innerhalb EINES Treibers ist die Reihe
    // fast linear. Eine Gerade durch die twnm-Werte fuer 301 und 801 trifft 601
    // auf 0,8 %. Die 5 % Fehler aus Nr. 241.6 kamen also nicht von der
    // Schleifenlaenge, sondern vom **Ortswechsel** -- die Regel "nie
    // hochrechnen" gilt vor allem ueber Treibergrenzen hinweg.
    // **Der Schluessel `"300J"` ist die Form mit BENANNTEM `NEXT`** (Nr. 240.5).
    // Elf der 35 Wartepunkte der Sequenz schreiben `NEXTJ,I` statt `NEXT`
    // (Z. 6026, 6036, 6130, 6141) -- und ein benanntes `NEXT` sucht seine
    // Zaehlvariable bei JEDER Iteration linear in der Variablentabelle
    // (Nr. 238). Es kostet damit spuerbar mehr:
    //
    // | Form | Jiffies | Sekunden | Aufschlag |
    // |---|---:|---:|---:|
    // | `FORJ=0TO300:NEXT` | 21,07 | 0,3512 | — |
    // | `FORJ=0TO300:NEXTJ,I` | **27,09** | **0,4515** | **+6,02 J (+29 %)** |
    //
    // Gemessen 2026-09-03 im laufenden `twnn` selbst. Die Variablenreihenfolge
    // legen dessen Z. 11000-11002 an: `S`, `V`, `J`, dann `I` (aus
    // `FORI=0TO27:READW$(I)`) -- also `J` an **Position 2**, `I` an
    // **Position 3**. Die Messzeile bildet das mit `S=0:V=0:J=0:I=0:` nach.
    //
    // **Und die Position von `I` ist hier egal, gemessen statt angenommen.**
    // `NEXTJ,I` schlaegt `J` bei jeder der 15050 Iterationen nach, `I` aber nur
    // 50-mal. Ein Kontrolllauf mit `I` an Position 8 statt 3 ergab 1355 statt
    // 1354 Jiffies -- ein Jiffy auf 50 Durchlaeufe.
    //
    // **Die Position steht in der Init-Unterroutine, nicht am Programmanfang.**
    // `twnn` Z. 10 ist `POKE53265,11:GOSUB11000:…` -- wer die Reihenfolge aus
    // dem Programmtext liest, muss dem ersten `GOSUB` folgen. Ein Werkzeug,
    // das nur die Zeilenreihenfolge liest, meldet fuer `twnm` Position 10
    // statt 1.
    static const Dictionary& WAIT_SECONDS_BY_LOOP();

    class Step : public RefCounted {
        DDD_CLASS(SheilaRescueSequence::Step, RefCounted)
    public:
        Int kind = 0;
        TypedArray<String> lines;
        String frame_block;
        TypedArray<String> wait_loops;
        TypedArray<String> sound_event_ids;
        String lead_wait_loop;

        void _init(
            Int step_kind, TypedArray<String> step_lines, String step_frame_block = ""_s,
            TypedArray<String> step_sounds = TypedArray<String>(), TypedArray<String> step_wait_loops = TypedArray<String>());
        double lead_seconds();
        double duration_seconds(Int first_tick = 0);
    };

    // Der Bildblock dieses Schritts (Nr. 402), Schluessel in
    // `data/dungeons/dragon_lair_rescue_frames.json`; leer bei TEXT.
    // Die Laengen der Original-Warteschleifen dieses Blocks, in ihrer
    // Reihenfolge (Nr. 240.4) -- je Bild eine, leer bei TEXT.
    //
    // Die Eintraege sind Schluessel von WAIT_SECONDS_BY_LOOP, also
    // Zeichenketten -- `"300"` fuer `NEXT`, `"300J"` fuer `NEXTJ,I`.
    // Die Klaenge dieses Schritts, in der Reihenfolge des Originals.
    // Abweichung Nr. 340: die Warteschleife, die im Original NACH dem
    // Wartepunkt davor und VOR dem ersten Bild dieses Blocks steht
    // (Z. 6096 `GOSUB900:FORI=0TO800`, Z. 6106 `…:FORI=1TO500`, Z. 6126
    // `…:FORI=0TO500`). Leer heisst: keine. Schluessel von
    // WAIT_SECONDS_BY_LOOP.
    // Die Vorlaufpause vor dem ersten Bild (Nr. 340), in Sekunden.
    // Die Dauer aller Schritte ab `first_tick`.

    TypedArray<Ref<SheilaRescueSequence::Step>> _steps;
    Int _cursor = -1;

    void _init();
    void start();
    bool is_active();
    bool is_finished();
    Int current_step_kind();
    TypedArray<String> current_lines();
    bool current_waits_for_key();
    bool current_starts_with_blank_line();
    String current_frame_block();
    double current_tick_seconds(Int index);
    TypedArray<String> current_wait_loops();
    double current_lead_seconds();
    double current_duration_seconds();
    TypedArray<String> current_sound_event_ids();
    static TypedArray<String> _repeat(String event_id, Int count);
    void advance();
    static TypedArray<Ref<SheilaRescueSequence::Step>> _build_steps();
};

}  // namespace ddd
