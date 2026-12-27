// Uebersetzt aus scripts/audio/sid_envelope_table.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Huellkurvenzeiten des SID (MOS 6581/8580) -- NACHGESCHLAGEN, nicht geschaetzt.
//
// Grundlage sind die Perioden des Huellkurven-Ratenzaehlers. Der Zaehler laeuft
// mit dem Systemtakt; nach RATE_COUNTER_PERIODS[wert] Takten aendert sich der
// Huellkurvenwert um eine Stufe.
//
//   Attack   : 256 Stufen linear aufwaerts -> 256 * periode / takt
//   Decay    : abwaerts, aber ueber einen Exponentialzaehler ausgebremst
//              (EXPONENTIAL_PERIODS) -- deshalb dauert ein Abfall von 255 auf 0
//              nicht 256, sondern 756 Ratenschritte.
//   Release  : dieselbe Kurve wie Decay, vom Sustainpegel aus.
//
// Gegenprobe zum Datenblatt (dort in ganzen Millisekunden gerundet, bezogen auf
// einen 1-MHz-Takt): Attack 0 = 9*256/1e6 = 2,3 ms ("2 ms"), Attack 9 =
// 977*256/1e6 = 250,1 ms ("250 ms"), Attack 15 = 31251*256/1e6 = 8,000 s
// ("8 s"). Decay/Release sind laut Datenblatt genau dreimal so lang wie Attack
// desselben Wertes (6 ms ... 24 s); aus dem Exponentialmodell faellt
// 756/256 = 2,95 heraus -- das Verhaeltnis wird also nicht angenommen, sondern
// reproduziert (siehe test_sid_envelope_table).
//
// Verwendet wird der PAL-Takt 985248 Hz, nicht das 1-MHz-Datenblattmodell:
// das Original laeuft auf PAL (siehe docs/original_sound_effect_analysis.md
// Abschnitt 1, wo derselbe Takt die Tonhoehen der twnn-Melodie exakt trifft).
class SidEnvelopeTable : public RefCounted {
    DDD_CLASS(SidEnvelopeTable, RefCounted)
public:
    // Takte je Huellkurvenstufe, Index = Registerwert 0-15.
    static const TypedArray<Int>& RATE_COUNTER_PERIODS();
    // Der Attackzaehler laeuft linear von 0 auf 255 -- 256 Stufen.
    static constexpr Int ATTACK_STEPS = 256;
    // Stuetzstellen des Exponentialzaehlers: ab dem angegebenen Huellkurvenwert
    // abwaerts kostet jede weitere Stufe so viele Ratenschritte. Absteigend
    // sortiert, der jeweils letzte zutreffende Eintrag gewinnt.
    static const Array& EXPONENTIAL_PERIODS();
    static constexpr double PAL_CLOCK_HZ = 985248.0;
    // Hoechster Huellkurvenwert des SID (8 Bit).
    static constexpr Int PEAK_LEVEL = 255;

    static Int _clamp_register(Int value);
    static Int exponential_period(Int level);
    static Int decay_rate_steps(Int from_level, Int to_level);
    static Int sustain_level(Int sustain_register);
    static double seconds_per_rate_step(Int register_value);
    static double attack_seconds(Int register_value);
    static double decay_seconds(Int register_value, Int sustain_register);
    static double release_seconds(Int register_value, Int sustain_register);
    static TypedArray<Int> split_nibbles(Int register_value);
};

}  // namespace ddd
