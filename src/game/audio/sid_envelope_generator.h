// Uebersetzt aus scripts/audio/sid_envelope_generator.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Nachbildung des SID-Huellkurvengenerators als Zustandsmaschine ueber der Zeit.
//
// Bewusst als Schrittsimulation gebaut und nicht als analytische Kurve: der
// Abfall des SID ist kein `exp(-t)`, sondern eine stufige Naeherung mit sechs
// Steigungsabschnitten (siehe SidEnvelopeTable.EXPONENTIAL_PERIODS). Wer ihn
// durch eine glatte Exponentialfunktion ersetzt, trifft zwar die Gesamtdauer,
// aber nicht den Verlauf -- und der Verlauf ist bei den kurzen Kampfeffekten
// praktisch der ganze Klang.
//
// Verwendung: configure() -> reset() -> level_at(t) mit monoton wachsendem t.
// `level_at` darf nicht rueckwaerts aufgerufen werden (der Zustand wandert nur
// vorwaerts) -- fuer einen Neuanfang reset() rufen.
class SidEnvelopeGenerator : public RefCounted {
    DDD_CLASS(SidEnvelopeGenerator, RefCounted)
public:
    struct Phase {
        static constexpr Int ATTACK = 0;
        static constexpr Int DECAY = 1;
        static constexpr Int SUSTAIN = 2;
        static constexpr Int RELEASE = 3;
        static constexpr Int DONE = 4;
        static const Dictionary& dictionary();
    };

    Int attack = 0;
    Int decay = 0;
    Int sustain = 0;
    Int release = 0;
    // Zeitpunkt des Gate-Abfalls (Sekunden). Negativ = Gate bleibt an.
    // Im Original schaltet nichts das Gate ab; der naechste SYS6041 nullt die
    // Register. Der Renderer setzt den Wert trotzdem, damit ein Effekt mit
    // Sustain > 0 in Stille endet statt hart abzuschneiden.
    double gate_off_seconds = -1.0;
    // Wie der echte SID: das Gate-aus schickt die Huellkurve aus JEDER Phase in
    // den Release, nicht erst aus dem Sustain. An bei der Trauermusik (Nr. 337)
    // und bei jedem Klangeffekt, der sein Gate selbst loescht (Nr. 342 -- im
    // Katalog trifft das nur die Heilerklaenge im Abfall). Aus bleibt es beim
    // kuenstlichen Gate-aus am Ende gehaltener Toene: dort haelt im Original
    // das Gate, bis der naechste SYS6041 kommt.
    bool release_from_any_phase = false;
    double _level = 0.0;
    Int _phase = Phase::ATTACK;
    double _next_step_seconds = 0.0;

    void configure(Int attack_register, Int decay_register, Int sustain_register, Int release_register);
    void configure_from_registers(Int attack_decay, Int sustain_release);
    void reset();
    bool is_finished();
    double level_at(double seconds);
    double _step_seconds();
    double natural_duration_seconds();
};

}  // namespace ddd
