#include "game/audio/sid_envelope_table.h"

namespace ddd {

const TypedArray<Int>& SidEnvelopeTable::RATE_COUNTER_PERIODS() {
    static const TypedArray<Int> value =
        array_of<Int>({9, 32, 63, 95, 149, 220, 267, 313, 392, 977, 1954, 3126, 3907, 11719, 19531, 31251});
    return value;
}

const Array& SidEnvelopeTable::EXPONENTIAL_PERIODS() {
    static const Array value = array_of<TypedArray<Int>>(
        {array_of<Int>({255, 1}), array_of<Int>({93, 2}), array_of<Int>({54, 4}), array_of<Int>({26, 8}), array_of<Int>({14, 16}),
         array_of<Int>({6, 30})});
    return value;
}

Int SidEnvelopeTable::_clamp_register(Int value) {
    return clampi(value, 0, 15);
}

// Ratenschritte, die eine einzelne Abwaertsstufe von `level` nach `level - 1`
// kostet. Der Exponentialzaehler wird gesetzt, sobald der Huellkurvenwert die
// Stuetzstelle ERREICHT -- die Stufe von 93 nach 92 kostet also schon 2.
Int SidEnvelopeTable::exponential_period(Int level) {
    if (level <= 0) {
        return 1;
    }
    Int period = 1;
    for (Variant entry : EXPONENTIAL_PERIODS()) {
        if (level <= to_int(entry[0])) {
            period = to_int(entry[1]);
        }
    }
    return period;
}

// Ratenschritte fuer den Abfall von `from_level` auf `to_level`.
Int SidEnvelopeTable::decay_rate_steps(Int from_level, Int to_level) {
    Int steps = 0;
    Int level = clampi(from_level, 0, PEAK_LEVEL);
    Int target = clampi(to_level, 0, PEAK_LEVEL);
    while (level > target) {
        steps += exponential_period(level);
        level -= 1;
    }
    return steps;
}

// Sustainpegel: das Nibble wird auf beide Halbbytes gespiegelt (s * 17),
// Sustain 15 entspricht also dem vollen Anschlagspegel 255.
Int SidEnvelopeTable::sustain_level(Int sustain_register) {
    return _clamp_register(sustain_register) * 17;
}

double SidEnvelopeTable::seconds_per_rate_step(Int register_value) {
    return double(RATE_COUNTER_PERIODS()[_clamp_register(register_value)]) / PAL_CLOCK_HZ;
}

double SidEnvelopeTable::attack_seconds(Int register_value) {
    return seconds_per_rate_step(register_value) * double(ATTACK_STEPS);
}

// Zeit vom Anschlagspegel 255 herunter auf den Sustainpegel.
double SidEnvelopeTable::decay_seconds(Int register_value, Int sustain_register) {
    Int steps = decay_rate_steps(PEAK_LEVEL, sustain_level(sustain_register));
    return seconds_per_rate_step(register_value) * double(steps);
}

// Zeit vom Sustainpegel herunter auf Stille.
double SidEnvelopeTable::release_seconds(Int register_value, Int sustain_register) {
    Int steps = decay_rate_steps(sustain_level(sustain_register), 0);
    return seconds_per_rate_step(register_value) * double(steps);
}

// Zerlegt das Registerpaar in seine Nibbles: $D405 = Attack/Decay,
// $D406 = Sustain/Release, jeweils Hi-Nibble zuerst.
TypedArray<Int> SidEnvelopeTable::split_nibbles(Int register_value) {
    Int value = clampi(register_value, 0, 255);
    return array_of<Int>({value >> 4, value & 0x0F});
}

static const ClassBinder<SidEnvelopeTable> binder_SidEnvelopeTable(
    "SidEnvelopeTable", "res://scripts/audio/sid_envelope_table.gd", [](ClassInfo& c) {
        c.method("attack_seconds", &SidEnvelopeTable::attack_seconds);
        c.method("decay_seconds", &SidEnvelopeTable::decay_seconds);
    });

}  // namespace ddd
