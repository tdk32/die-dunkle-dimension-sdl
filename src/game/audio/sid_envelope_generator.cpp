#include "game/audio/sid_envelope_generator.h"

#include "game/audio/sid_envelope_table.h"

namespace ddd {

const Dictionary& SidEnvelopeGenerator::Phase::dictionary() {
    static const Dictionary value =
        dict({{"ATTACK"_s, ATTACK}, {"DECAY"_s, DECAY}, {"SUSTAIN"_s, SUSTAIN}, {"RELEASE"_s, RELEASE}, {"DONE"_s, DONE}});
    return value;
}

void SidEnvelopeGenerator::configure(Int attack_register, Int decay_register, Int sustain_register, Int release_register) {
    attack = clampi(attack_register, 0, 15);
    decay = clampi(decay_register, 0, 15);
    sustain = clampi(sustain_register, 0, 15);
    release = clampi(release_register, 0, 15);
    reset();
}

// Uebernimmt die beiden Registerbytes so, wie die Treiber sie schreiben:
// POKES+5 = Attack/Decay, POKES+6 = Sustain/Release.
void SidEnvelopeGenerator::configure_from_registers(Int attack_decay, Int sustain_release) {
    TypedArray<Int> ad = SidEnvelopeTable::split_nibbles(attack_decay);
    TypedArray<Int> sr = SidEnvelopeTable::split_nibbles(sustain_release);
    configure(ad[0], ad[1], sr[0], sr[1]);
}

void SidEnvelopeGenerator::reset() {
    _level = 0.0;
    _phase = Phase::ATTACK;
    _next_step_seconds = SidEnvelopeTable::seconds_per_rate_step(attack);
}

bool SidEnvelopeGenerator::is_finished() {
    return _phase == Phase::DONE;
}

// Huellkurvenwert 0.0-1.0 zum Zeitpunkt `seconds`.
double SidEnvelopeGenerator::level_at(double seconds) {
    double sustain_target = double(SidEnvelopeTable::sustain_level(sustain));
    if (release_from_any_phase && gate_off_seconds >= 0.0 && seconds >= gate_off_seconds
        && (_phase == Phase::ATTACK || _phase == Phase::DECAY)) {
        _phase = Phase::RELEASE;
        _next_step_seconds = gate_off_seconds + _step_seconds();
    }
    while (_phase != Phase::DONE && seconds >= _next_step_seconds) {
        if (_phase == Phase::ATTACK) {
            _level += 1.0;
            if (_level >= double(SidEnvelopeTable::PEAK_LEVEL)) {
                _level = double(SidEnvelopeTable::PEAK_LEVEL);
                _phase = Phase::DECAY;
            }
            _next_step_seconds += _step_seconds();
        } else if (_phase == Phase::DECAY) {
            if (_level <= sustain_target) {
                _phase = Phase::SUSTAIN;
                continue;
            }
            _level -= 1.0;
            _next_step_seconds += _step_seconds();
        } else if (_phase == Phase::SUSTAIN) {
            if (gate_off_seconds >= 0.0 && seconds >= gate_off_seconds) {
                _phase = Phase::RELEASE;
                _next_step_seconds = seconds + _step_seconds();
                continue;
            }
            if (sustain_target <= 0.0) {
                _phase = Phase::DONE;
                continue;
            }
            // Gate bleibt an: der Pegel steht, bis der naechste SYS6041 kommt.
            break;
        } else if (_phase == Phase::RELEASE) {
            if (_level <= 0.0) {
                _level = 0.0;
                _phase = Phase::DONE;
                continue;
            }
            _level -= 1.0;
            _next_step_seconds += _step_seconds();
        }
    }
    if (_phase == Phase::SUSTAIN && gate_off_seconds >= 0.0 && seconds >= gate_off_seconds) {
        _phase = Phase::RELEASE;
        _next_step_seconds = seconds + _step_seconds();
    }
    return _level / double(SidEnvelopeTable::PEAK_LEVEL);
}

double SidEnvelopeGenerator::_step_seconds() {
    switch (_phase) {
        case Phase::ATTACK: {
            return SidEnvelopeTable::seconds_per_rate_step(attack);
        }
        case Phase::DECAY: {
            return SidEnvelopeTable::seconds_per_rate_step(decay) * double(SidEnvelopeTable::exponential_period(Int(_level)));
        }
        case Phase::RELEASE: {
            return SidEnvelopeTable::seconds_per_rate_step(release) * double(SidEnvelopeTable::exponential_period(Int(_level)));
        }
        default: {
            return SidEnvelopeTable::seconds_per_rate_step(decay);
        }
    }
}

// Dauer, bis der Ton von selbst verstummt -- oder -1.0, wenn er das nie tut
// (Sustain > 0 und Gate bleibt an; im Original beendet ihn der naechste
// SYS6041, nicht die Huellkurve).
double SidEnvelopeGenerator::natural_duration_seconds() {
    double attack_time = SidEnvelopeTable::attack_seconds(attack);
    if (sustain > 0) {
        return -1.0;
    }
    return attack_time + SidEnvelopeTable::decay_seconds(decay, sustain);
}

static const ClassBinder<SidEnvelopeGenerator> binder_SidEnvelopeGenerator(
    "SidEnvelopeGenerator", "res://scripts/audio/sid_envelope_generator.gd", [](ClassInfo& c) {
        c.constant("Phase", [] { return Variant(SidEnvelopeGenerator::Phase::dictionary()); });
        c.field("attack", &SidEnvelopeGenerator::attack);
        c.field("decay", &SidEnvelopeGenerator::decay);
        c.field("sustain", &SidEnvelopeGenerator::sustain);
        c.field("release", &SidEnvelopeGenerator::release);
        c.field("gate_off_seconds", &SidEnvelopeGenerator::gate_off_seconds);
        c.method("reset", &SidEnvelopeGenerator::reset);
        c.method("natural_duration_seconds", &SidEnvelopeGenerator::natural_duration_seconds);
    });

}  // namespace ddd
