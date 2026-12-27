// Uebersetzt aus scripts/audio/sid_effect_renderer.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class SidEffectRenderResult;
class SidExpressionEvaluator;

// Rendert eine Klangstelle aus data/audio/original_sound_effects.json zu einem
// AudioStreamWAV -- Stufe A3 des Audiokapitels.
//
// Nachgebildet wird der SID-Signalweg, nicht ein "aehnlich klingender" Effekt:
//
//   Oszillator   24-Bit-Akkumulator, pro Takt um den Frequenzregisterwert
//                erhoeht. Daraus Dreieck/Saegezahn/Puls/Rauschen wie im Chip.
//   Rauschen     echtes 23-Bit-LFSR (Bit 22 XOR Bit 17), getaktet an den
//                Uebergaengen von Bit 19 des Akkumulators.
//   Huellkurve   SidEnvelopeGenerator (stufige Originalkurve, keine
//                Exponentialnaeherung).
//   Frequenz     stufig, NICHT interpoliert: jeder POKE ist ein Sprung. Genau
//                das macht den typischen C64-Sweep aus.
//
// Zwei Eigenheiten, die aus dem Original folgen und leicht falsch gemacht
// werden:
//
// 1. Nur das Frequenz-HI-Byte wird geschrieben. Das Lo-Byte bleibt 0, weil
//    SYS6041 es genullt hat -- die Tonhoehe ist immer ein Vielfaches von
//    256 * 985248 / 2^24 = 15,03 Hz (Analyse Abschnitt 3).
// 2. Ringmodulation ohne Stimme 3. Steuerbyte 21 ($15) = Dreieck + Ring + Gate
//    kommt an drei zentralen Kampfstellen vor (twna Z. 591 und die Kopien in
//    twnm/twnp Z. 30052). Ringmodulation ersetzt beim Dreieck das eigene
//    Akkumulator-MSB durch das der VORGAENGERSTIMME (fuer Stimme 1 also
//    Stimme 3). Stimme 3 wird im ganzen Spiel nur in twnq Z. 2401/2402/2404
//    angefasst (nachgeprueft ueber alle 18 Treiber: S+14 bis S+20 kommt sonst
//    nirgends vor), und SYS6041 loescht sie nicht, weil es nur $D400-$D40D
//    nullt. Ihr Frequenzregister steht also auf 0, der Akkumulator bewegt sich
//    nicht, das MSB bleibt 0 -- und ein Dreieck ohne Vorzeichenumkehr in der
//    zweiten Halbwelle IST ein Saegezahn mit doppelter Frequenz. Der Effekt
//    klingt deshalb rauher und eine Oktave hoeher, als "Dreieck" vermuten
//    laesst.
class SidEffectRenderer : public RefCounted {
    DDD_CLASS(SidEffectRenderer, RefCounted)
public:
    static constexpr Int SAMPLE_RATE = 44100;
    static constexpr Int ACCUMULATOR_BITS = 24;
    static constexpr Int ACCUMULATOR_SIZE = Int(1) << ACCUMULATOR_BITS;
    // Obergrenze, damit ein Effekt mit Sustain > 0 (der im Original erst vom
    // naechsten SYS6041 beendet wird) keinen endlosen Puffer erzeugt.
    static constexpr double MAX_DURATION_SECONDS = 6.0;
    static constexpr double MIN_DURATION_SECONDS = 0.02;
    // Gemessene Ausfuehrungsdauer einzelner BASIC-Zuweisungen, die im Original
    // als Wartezeit gedacht sind, ohne eine Schleife zu sein. Alles, was nicht
    // hier steht, kostet den Zeitstrahl weiterhin nichts -- siehe die
    // Reihenfolge-Doku in _apply_line_events(): zwischen zwei Anweisungen wird
    // kein Abstand erfunden.
    //
    // `9^40` steht in `twnm`/`twnp` Z. 30053, dem Wandstoss:
    //
    //   30053 POKE53281,2:SYS6041:...:POKES+4,33:J=9^40:POKE53281,.
    //
    // Zwischen dem roten und dem schwarzen Farbpoke rechnet BASIC 9 hoch 40 --
    // das ist die Blitzdauer. **Live in VICE gemessen** (2026-08-11, C64SC/PAL,
    // nacktes BASIC ohne Diskimage):
    //
    //   FORI=1TO300:NEXT            ->   21 Jiffies
    //   FORI=1TO300:J=9^40:NEXT     -> 1004 Jiffies
    //   (1004 - 21) / 300           = 3,2767 Jiffies je Anweisung
    //
    // Gegenprobe mit 100 statt 300 Durchlaeufen: 7 bzw. 335 Jiffies, also
    // 3,28 -- dieselbe Zahl. Ein Jiffy ist der KERNAL-IRQ, und der laeuft auch
    // auf PAL mit 60 Hz (frueher gemessen, siehe
    // docs/original_sound_effect_synthesis.md Abschnitt 5):
    //
    //   3,2767 / 60 = 0,0546 s
    //
    // **Im laufenden Treiber nachgemessen 2026-08-30** (Abweichung Nr. 238),
    // nach dem Verfahren aus docs/basic_wait_loop_measurements.md Abschnitt 1
    // -- `twnp`, Programmmodus, Kontrollzeile `FORI=0TO500:NEXT` x20 = 653
    // Jiffies:
    //
    //   FORQ=1TO5:FORI=1TO300:NEXT:NEXT             ->  105 Jiffies
    //   FORQ=1TO5:FORI=1TO300:J=9^40:NEXT:NEXT      -> 5081 Jiffies
    //   (5081 - 105) / 1500                         = 3,3173 Jiffies
    //
    // 3,3173 / 60 = **0,05529 s**. Die nackte Messung lag damit 1,2 % zu
    // niedrig -- genau der Anteil, den der Treiber-IRQ auch an einer leeren
    // Schleife kostet. Der leere Anteil selbst stimmte auf die Stelle
    // (105/1500 = 0,0700 gegen 21/300 = 0,0700 Jiffies je Iteration).
    //
    // **Der Restfehler ist gemessen und war zwanzigmal kleiner als notiert**
    // (2026-09-04, Abweichung Nr. 251). Der Vermerk hier lautete: „auch
    // `J=9^40` sucht `J` in der Variablentabelle, und die Messzeile hatte `J`
    // weiter vorn als der echte Treiber ... rund +1,4 %, also 0,0008 s".
    // Beides war falsch -- die Richtung und die Groesse.
    //
    // Im laufenden `twnm` (2026-09-04, Kontrollzeile 653 Jiffies) mit der
    // Variablenreihenfolge des Treibers selbst (`S`, `J`, `I`, ... -- `J` an
    // Position 2, aus VARTAB `$7427` gelesen):
    //
    //   FORQ=1TO5:FORI=1TO300:NEXT:NEXT             ->  105 Jiffies
    //   FORQ=1TO5:FORI=1TO300:J=9^40:NEXT:NEXT      -> 5075 Jiffies
    //   (5075 - 105) / 1500                         = 3,3133 Jiffies
    //
    // Die Messzeile von 2026-08-30 hatte `J` an Position 3 (Q, I, J), also
    // eine Position SPAETER als der Treiber -- sie war zu hoch, nicht zu
    // niedrig. Und der Betrag ist -0,12 %, nicht +1,4 %.
    //
    // Die Steigung im selben Lauf gegengemessen, `J` an Position 21 statt 2:
    // 5141 statt 5075 Jiffies, also 66 Jiffies fuer 19 Positionen bei 1500
    // Zugriffen = **0,00232 Jiffies je Position und Zugriff**. Aus der
    // SUCHEN-Reihe (0,92 Jiffies je Position bei 401 Iterationen) folgt
    // 0,00229 -- **derselbe Wert aus einer voellig anderen Messung**: eine
    // Zuweisung `J=` kostet den Namensnachschlag genauso wie ein `NEXTJ`.
    //
    // Die Zyklenstoppuhr des Emulators taugt hier NICHT als Messmittel: sie
    // laeuft nur im freien Lauf, und die MCP-Umlaufzeiten liegen mit im Fenster
    // (erste Rechnung ergab damit 11352 Zyklen je Jiffy -- widerlegt schon
    // dadurch, dass CIA1 Timer A mit 12685 darueber abgetastet wurde). Eine
    // Differenzmessung ueber zwei verschieden lange Fenster kommt auf 15980
    // Zyklen je Jiffy = 61,7 Hz und bestaetigt die 60 Hz im Rahmen ihres
    // Restfehlers.
    //
    // **Nr. 532: das ist nur die Rechnung, nicht der Blitz.** Vor ihr stehen
    // `SYS6041` und drei `POKE` samt Wurf, und auch sie kosten Zeit. An der
    // Originalstelle steht das Rot 0,0946 s (93 180 Zyklen zwischen den beiden
    // Schreibzugriffen auf `$D021`), der zweite Klang folgt nach 0,103 s.
    static const Dictionary& MEASURED_STATEMENT_SECONDS();
    // Spitzenpegel EINER Stimme bei voller Huellkurve -- am Original gemessen.
    //
    // Der SID-Wandler spannt fuer alle Wellenformen denselben Bereich; im
    // Original erreichen Dreieck und Rauschen deshalb dieselbe Spitze. Genau das
    // ist gemessen (parade2.wav, beide Klaenge in DERSELBEN Aufnahme, also bei
    // identischer Lautstaerkeeinstellung):
    //
    //   Dreieck+Ring (twna Z. 591)   11,26 % der Vollaussteuerung
    //   Rauschen     (twna Z. 590)   11,16 %
    //   2x Saegezahn (twna Z. 58)    24,80 %  -> 12,4 % je Stimme
    //
    // Drei Wellenformen, zwei Aufnahmen, Streuung unter 10 %. Deshalb EIN
    // gemeinsamer Wert fuer alle Stimmen -- so macht es der Chip auch.
    //
    // KORRIGIERT: der erste Versuch nahm 0,077 aus dem RMS-Wert der
    // Schrittaufnahme. Der Fehler lag im MASS: bei Rauschen haengt der RMS-Wert
    // von der Wellenformstatistik ab, und mein LFSR verteilt anders als der 6581
    // (Scheitelfaktor 2,39 gegen 3,46 beim Schrittklang). Auf RMS kalibriert
    // kommt die Spitze zu niedrig, auf Spitze kalibriert der RMS zu hoch --
    // beides zugleich geht mit diesem Rauschmodell nicht. Die Spitze eines
    // DREIECKS ist das bessere Mass, weil sie frei von Statistik ist.
    //
    // Wer es insgesamt lauter oder leiser will, dreht den Audiobus in Godot. Das
    // ist eine Mischentscheidung; dieser Wert ist eine Messung.
    static constexpr double VOICE_GAIN = 0.112;
    static constexpr double SID_VOLUME_REGISTER_MAX = 15.0;
    // Registerbelegung einer Stimme, relativ zur Stimmbasis.
    inline static const String REGISTER_FREQ_LO = "freq_lo"_s;
    inline static const String REGISTER_FREQ_HI = "freq_hi"_s;
    inline static const String REGISTER_PULSE_LO = "pulse_lo"_s;
    inline static const String REGISTER_PULSE_HI = "pulse_hi"_s;
    inline static const String REGISTER_CONTROL = "control"_s;
    inline static const String REGISTER_ATTACK_DECAY = "attack_decay"_s;
    inline static const String REGISTER_SUSTAIN_RELEASE = "sustain_release"_s;
    // Startzustand des Rauschregisters. Beliebig, aber nicht 0: ein
    // Schieberegister mit lauter Nullen bliebe fuer immer bei Null.
    static constexpr Int INITIAL_NOISE_PHASE = 0x7FFFF8;

    String last_error;
    // Stand des Rauschregisters, ueber Effektgrenzen hinweg.
    //
    // **`SYS6041` setzt es NICHT zurueck.** Die Routine nullt `$D400-$D40D`, also
    // die Register der Stimmen 1 und 2 -- das 23-Bit-Schieberegister der
    // Rauscherzeugung liegt dagegen im Chip und kennt nur zwei Ruecksetzwege:
    // das TEST-Bit und einen Chipreset. Beides kommt in keiner Klangstelle vor.
    //
    // Mit Frequenz 0 (dem Zustand direkt nach `SYS6041`) steht der Oszillator
    // still, das Register schiebt also nicht -- es HAELT seinen Stand, bis die
    // naechste Klangstelle wieder eine Frequenz setzt, und laeuft dann von dort
    // weiter. Auf dem Chip klingt deshalb kein Rauschstoss wie der vorige.
    //
    // Warum das hoerbar ist: der Schrittklang `twna_l584` ist 14 ms lang, das
    // Register schiebt darin rund 40-mal. Vierzig Werte aus einem festen
    // Startzustand ergeben JEDES MAL exakt dasselbe Geraeusch -- beim Laufen ein
    // mechanisch wiederholter Tick statt eines Kratzens, das sich jedes Mal
    // unterscheidet. Bei den langen Klaengen faellt es kaum auf, beim kuerzesten
    // sofort.
    //
    // Wer eine reproduzierbare Ausgabe braucht (Referenzvergleich, Testfixture),
    // nimmt eine frische Instanz: die faengt bei INITIAL_NOISE_PHASE an.
    Int noise_phase = INITIAL_NOISE_PHASE;
    Ref<SidExpressionEvaluator> _evaluator;
    Ref<RandomNumberGenerator> _rng;
    // Anschlaege je Stimme aus Schleifen, die mit `SYS6041` im Rumpf je
    // Durchlauf neu angaten (Abweichung Nr. 391): [{start_seconds, end_seconds}].
    // `end_seconds` ist das naechste `SYS6041` -- es nullt das Steuerbyte, die
    // Stimme verstummt sofort; INF beim letzten Anschlag, der frei ausklingt.
    Dictionary _strokes;

    SidEffectRenderer();
    void set_rng(Ref<RandomNumberGenerator> rng);
    Ref<SidEffectRenderResult> render(Dictionary effect, Dictionary initial_variables = Dictionary());
    Ref<SidEffectRenderResult> render_sequence(Array effects, Dictionary initial_variables = Dictionary());
    void _describe_frequency_range(Dictionary summary, Array steps);
    Dictionary _initial_registers(Dictionary effect, Ref<SidEffectRenderResult> result);
    Dictionary _empty_voice_registers();
    void _write_register(Dictionary registers, Int voice, String register_, Int value);
    TypedArray<Int> _apply_static_pokes(Dictionary effect, Dictionary registers, Ref<SidEffectRenderResult> result);
    Dictionary _empty_timeline(Dictionary registers, Dictionary first);
    void _accumulate_timeline(
        Dictionary effect, Dictionary registers, TypedArray<Int> resolved_pokes, Dictionary timeline, Ref<SidEffectRenderResult> result);
    void _track_oscillator_start(Dictionary timeline, Int voice, Int value, double cursor);
    double _apply_sweep(
        Variant sweep_entry, Dictionary frequency_steps, TypedArray<Dictionary> flashes, Dictionary variables, double start_seconds,
        Dictionary registers, Ref<SidEffectRenderResult> result);
    double _apply_held_loop(
        Dictionary sweep, Array events, double start_seconds, Dictionary variables, Dictionary frequency_steps,
        TypedArray<Dictionary> flashes, Dictionary registers, Ref<SidEffectRenderResult> result);
    void _end_strokes(double at_seconds);
    void _open_single_strokes(Dictionary live_control);
    void _attach_strokes(Dictionary voice);
    void _apply_body(
        Array events, Dictionary variables, double start_seconds, double span_seconds, Dictionary frequency_steps,
        TypedArray<Dictionary> flashes, Dictionary registers, Ref<SidEffectRenderResult> result);
    bool _body_resets_voices(Array events);
    void _apply_inner_loop(
        Dictionary inner, Array events, Dictionary outer_variables, double start_seconds, double span_seconds, Dictionary frequency_steps,
        TypedArray<Dictionary> flashes, Dictionary registers, Ref<SidEffectRenderResult> result);
    TypedArray<Dictionary> _prepare_voices(Dictionary registers, double duration, Dictionary gate_off, Ref<SidEffectRenderResult> result);
    double _longest_voice_duration(TypedArray<Dictionary> voices);
    String _waveform_name(Int waveform_bits, bool ring_modulation);
    static double frequency_hz(Int freq_high, Int freq_low = 0);
    static double noise_shift_rate_hz(Int freq_high, Int freq_low = 0);
    Ref<AudioStreamWAV> _synthesize(TypedArray<Dictionary> voices, Dictionary frequency_steps, Dictionary registers, double duration);
    void _render_voice(Dictionary voice, Array steps, Int ring_source_frequency, PackedFloat32Array mix, Int sample_count);
    double _triangle(Int accumulator, Int ring_accumulator, bool ring_modulation);
    Int _noise_shift_count(Int previous, Int increment);
    Int _shift_lfsr(Int lfsr);
    Int _noise_output(Int lfsr);
    void _assign(Dictionary event, Dictionary variables);
    Int _evaluate(String expression, Dictionary variables, Ref<SidEffectRenderResult> result);
};

}  // namespace ddd
