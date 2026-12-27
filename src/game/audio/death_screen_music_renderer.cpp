#include "game/audio/death_screen_music_renderer.h"

#include "game/audio/sid_effect_renderer.h"
#include "game/audio/sid_envelope_generator.h"

namespace ddd {

bool DeathScreenMusicRenderer::load_default() {
    return load_from_path(DATA_PATH);
}

bool DeathScreenMusicRenderer::load_from_path(String path) {
    last_error = ""_s;
    if (!FileAccess::file_exists(path)) {
        last_error = "Musikdaten nicht gefunden: %s"_s % path;
        return false;
    }
    String text = FileAccess::get_file_as_string(path);
    Variant parsed = JSON::parse_string(text);
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        last_error = "Musikdaten sind kein Objekt: %s"_s % path;
        return false;
    }
    _data = parsed.to<Dictionary>();
    return true;
}

Dictionary DeathScreenMusicRenderer::get_data() {
    return _data;
}

// Die Notenfolge, wie sie das Original abspielt: Z. 3002-3009 -> 3020-3028
// -> 3040-3046 -> zurueck nach 3001 -> Z. 50.
//
// Jeder Eintrag traegt Frequenz, Bassfrequenz (0 = Stimme 2 schweigt), die
// klingende Dauer (`seconds`, Vorlauf plus Tremolo-Zyklen), die Pause bis
// zum naechsten Gate-an (`gap_seconds`), die Zykluslaenge des Tremolos und
// die Nummer des Teils (`section`, 0-3) -- an ihr haengt die Animation des
// Todesbildschirms (Abweichung Nr. 338).
//
// **Abweichung Nr. 337:** Vorlauf und Pause sind am Original gemessen. Bis
// dahin spielte der Port nur die Zyklen -- 26,3 s statt 32,75 s.
TypedArray<Dictionary> DeathScreenMusicRenderer::build_note_sequence() {
    TypedArray<Dictionary> notes;
    if (_data.is_empty()) {
        return notes;
    }
    Dictionary tremolo = _data.get("tremolo"_s, Dictionary()).to<Dictionary>();
    Dictionary timing = _data.get("timing"_s, Dictionary()).to<Dictionary>();
    Array part_gaps = timing.get("part_gap_seconds"_s, Array()).to<Array>();
    Array sequence = _data.get("sequence"_s, Array()).to<Array>();
    for (Int section = 0, section_end = sequence.size(); section < section_end; ++section) {
        Dictionary step = sequence[section].to<Dictionary>();
        TypedArray<Dictionary> part_notes = _part_notes(step, tremolo, timing);
        Int repeats = to_int(step.get("repeats"_s, 1));
        for (Int repeat = 0, repeat_end = repeats; repeat < repeat_end; ++repeat) {
            for (Dictionary entry : part_notes) {
                Dictionary copy = entry.duplicate();
                copy.set("section"_s, section);
                notes.append(copy);
            }
            // Nr. 346: zwischen den beiden Durchgaengen von `FORL=0TO1`
            // (Z. 3040) dauert die Pause laenger -- gemessen 4,04 statt 3,03 J.
            double pass_gap = to_float(step.get("pass_gap_seconds"_s, -1.0));
            if (repeat < repeats - 1 && pass_gap >= 0.0 && !notes.is_empty()) {
                notes[notes.size() - 1].set("gap_seconds"_s, pass_gap);
            }
        }
        // Der Uebergang in den naechsten Teil ersetzt die letzte Pause.
        if (section < part_gaps.size() && !notes.is_empty()) {
            notes[notes.size() - 1].set("gap_seconds"_s, to_float(part_gaps[section]));
        }
    }
    if (!notes.is_empty()) {
        // Hinter dem Schlusston folgt Z. 50 -- das ist die Animation.
        notes[notes.size() - 1].set("gap_seconds"_s, 0.0);
    }
    return notes;
}

// Die Toene EINES Durchgangs von `step`.
TypedArray<Dictionary> DeathScreenMusicRenderer::_part_notes(Dictionary step, Dictionary tremolo, Dictionary timing) {
    if (to_string(step.get("part"_s, ""_s)) == "verse"_s) {
        return _verse_notes(step, tremolo, timing);
    }
    TypedArray<Dictionary> notes;
    Dictionary coda_spacing = timing.get("coda"_s, Dictionary()).to<Dictionary>();
    double coda_cycle = to_float(tremolo.get("coda_cycle_seconds"_s, 0.0));
    double coda_lead = to_float(coda_spacing.get("lead_seconds"_s, 0.0));
    for (Variant entry_note : each<Variant>(_data.get("coda"_s, Array()))) {
        Dictionary note = entry_note.to<Dictionary>();
        notes.append(dict(
            {{"melody_hz"_s, to_float(note.get("melody_hz"_s, 0.0))},  // Z. 3042-3046 fassen Stimme 2 nie an.

             {"bass_hz"_s, 0.0},
             {"seconds"_s, coda_lead + to_int(note.get("tremolo_cycles"_s, 0)) * coda_cycle},
             {"lead_seconds"_s, coda_lead},
             {"gap_seconds"_s, to_float(coda_spacing.get("gap_seconds"_s, 0.0))},
             {"cycle_seconds"_s, coda_cycle},
             {"tremolo_steps"_s, tremolo.get("steps_coda"_s, Array())},
             {"part"_s, "coda"_s}}));
    }
    return notes;
}

TypedArray<Dictionary> DeathScreenMusicRenderer::_verse_notes(Dictionary step, Dictionary tremolo, Dictionary timing) {
    TypedArray<Dictionary> notes;
    bool detuned = truthy(step.get("detuned"_s, false));
    Int final_cycles = to_int(step.get("final_note_cycles"_s, 0));
    // Nr. 346: die Schlussstrophe hat eigene Werte (`timing`/`cycle_seconds`
    // im Ablaufeintrag) -- nach Z. 3046 sind die Sprites aus, der Zyklus ist
    // kuerzer.
    double cycle_seconds = to_float(step.get("cycle_seconds"_s, tremolo.get("cycle_seconds"_s, 0.0)));
    String spacing_key = to_string(step.get("timing"_s, detuned ? "verse_detuned"_s : "verse"_s));
    Dictionary spacing = timing.get(spacing_key, Dictionary()).to<Dictionary>();
    double lead_plain = to_float(spacing.get("lead_seconds"_s, 0.0));
    // Z. 3004 setzt den Bass nur `IFX` -- ein Ton mit Bass braucht laenger.
    double lead_bass = to_float(spacing.get("lead_bass_seconds"_s, lead_plain));
    Array verse = _data.get("verse"_s, Array()).to<Array>();
    for (Int index = 0, index_end = verse.size(); index < index_end; ++index) {
        Dictionary note = verse[index].to<Dictionary>();
        Int cycles = to_int(note.get("tremolo_cycles"_s, 0));
        // Z. 3046 setzt `TN(10)=20` -- nur der Schlusston, und
        // nur beim letzten Durchgang.
        if (final_cycles > 0 && index == verse.size() - 1) {
            cycles = final_cycles;
        }
        double bass_hz = to_float(note.get("bass_hz"_s, 0.0));
        double lead = bass_hz > 0.0 ? lead_bass : lead_plain;
        notes.append(dict(
            {{"melody_hz"_s,
              to_float(
                  note.get(detuned ? "melody_hz_repeat"_s : "melody_hz"_s, 0.0))},  // Z. 3024 ruft GOSUB3010, nicht 3012: der Bass wird
                                                                                    // NICHT mittransponiert.

             {"bass_hz"_s, bass_hz},
             {"seconds"_s, lead + cycles * cycle_seconds},
             {"lead_seconds"_s, lead},
             {"gap_seconds"_s, to_float(spacing.get("gap_seconds"_s, 0.0))},
             {"cycle_seconds"_s, cycle_seconds},
             {"tremolo_steps"_s, tremolo.get("steps"_s, Array())},
             {"part"_s, "verse"_s}}));
    }
    return notes;
}

double DeathScreenMusicRenderer::total_seconds() {
    double total = 0.0;
    for (Dictionary note : build_note_sequence()) {
        total += to_float(note["seconds"_s]) + to_float(note.get("gap_seconds"_s, 0.0));
    }
    return total;
}

// Wann jeder der vier Teile beginnt (Sekunden ab Musikbeginn), dazu als
// letzter Eintrag das Ende der Musik. Die Animation des Todesbildschirms
// haengt sich daran (Abweichung Nr. 338) -- so bleiben Bild und Ton beisammen.
TypedArray<double> DeathScreenMusicRenderer::section_start_seconds() {
    TypedArray<double> starts;
    double time = 0.0;
    Int current = -1;
    for (Dictionary note : build_note_sequence()) {
        Int section = to_int(note.get("section"_s, 0));
        if (section != current) {
            starts.append(time);
            current = section;
        }
        time += to_float(note["seconds"_s]) + to_float(note.get("gap_seconds"_s, 0.0));
    }
    starts.append(time);
    return starts;
}

// Das Ende jedes Tremolo-Zyklus im Teil `section` (Sekunden ab
// Musikbeginn). In der Schlusspassage ist jeder Zyklus ein Schritt von
// Z. 3044/3045, und an seinem Ende steht `Y=Y-1:POKEV+3,Y` -- das Sprite
// steigt eine Zeile (Abweichung Nr. 338).
TypedArray<double> DeathScreenMusicRenderer::cycle_end_seconds(Int section) {
    TypedArray<double> ends;
    double time = 0.0;
    for (Dictionary note : build_note_sequence()) {
        double cycle = to_float(note.get("cycle_seconds"_s, 0.0));
        double lead = to_float(note.get("lead_seconds"_s, 0.0));
        double sounding = to_float(note["seconds"_s]);
        if (to_int(note.get("section"_s, -1)) == section && cycle > 0.0) {
            Int count = Int(roundf((sounding - lead) / cycle));
            for (Int index = 0, index_end = count; index < index_end; ++index) {
                ends.append(time + lead + double(index + 1) * cycle);
            }
        }
        time += sounding + to_float(note.get("gap_seconds"_s, 0.0));
    }
    return ends;
}

// Rendert die ganze Melodie in einen Stream.
Ref<AudioStreamWAV> DeathScreenMusicRenderer::render() {
    TypedArray<Dictionary> notes = build_note_sequence();
    if (notes.is_empty()) {
        last_error = "keine Noten -- wurden die Daten geladen?"_s;
        return nullptr;
    }
    Int rate = SidEffectRenderer::SAMPLE_RATE;
    double total = total_seconds();
    Int sample_count = maxi(Int(roundf(total * double(rate))), 1);
    PackedFloat32Array mix;
    mix.resize(sample_count);
    Dictionary envelopes = _data.get("envelopes"_s, Dictionary()).to<Dictionary>();
    Dictionary melody_envelope = envelopes.get("melody"_s, Dictionary()).to<Dictionary>();
    Dictionary bass_envelope = envelopes.get("bass"_s, Dictionary()).to<Dictionary>();
    Int cursor = 0;
    for (Dictionary entry : notes) {
        Dictionary note = entry;
        double span = to_float(note["seconds"_s]) + to_float(note.get("gap_seconds"_s, 0.0));
        Int length = mini(Int(roundf(span * double(rate))), sample_count - cursor);
        if (length <= 0) {
            continue;
        }
        _render_note(note, melody_envelope, bass_envelope, mix, cursor, length, rate);
        cursor += length;
    }
    return _to_stream(mix, rate);
}

Ref<AudioStreamWAV> DeathScreenMusicRenderer::_to_stream(PackedFloat32Array mix, Int rate) {
    PackedByteArray data;
    data.resize(mix.size() * 2);
    for (Int index = 0, index_end = mix.size(); index < index_end; ++index) {
        data.encode_s16(index * 2, Int(roundf(clampf(mix[index], -1.0, 1.0) * 32767.0)));
    }
    Ref<AudioStreamWAV> stream = make<AudioStreamWAV>();
    stream->format = AudioStreamWAV::FORMAT_16_BITS;
    stream->mix_rate = rate;
    stream->stereo = false;
    stream->data = data;
    return stream;
}

// Eine Note: zwei Saegezahnstimmen mit eigener Huellkurve, darueber das
// Tremolo als Gesamtlautstaerke.
//
// Abweichung Nr. 337: ein Tremolo-Durchlauf dauert EINEN Zyklus
// (`cycle_seconds`) und wiederholt sich, solange der Ton steht -- bis dahin
// war die ganze Note ein einziger Durchlauf, ein Achtzyklenton zitterte also
// achtmal zu langsam. Waehrend Vorlauf und Pause steht die Lautstaerke auf
// dem letzten Tremolowert (Z. 3006 endet mit `POKES+24,7`), und mit dem
// Gate-aus (Z. 3008) klingt der Ton im Release aus.
void DeathScreenMusicRenderer::_render_note(
    Dictionary note, Dictionary melody_envelope, Dictionary bass_envelope, PackedFloat32Array mix, Int offset, Int length, Int rate) {
    double seconds_per_sample = 1.0 / double(rate);
    double gate_off = to_float(note["seconds"_s]);
    Ref<SidEnvelopeGenerator> melody = _make_envelope(melody_envelope, gate_off);
    Ref<SidEnvelopeGenerator> bass = _make_envelope(bass_envelope, gate_off);
    double melody_hz = to_float(note.get("melody_hz"_s, 0.0));
    double bass_hz = to_float(note.get("bass_hz"_s, 0.0));
    Array steps = note.get("tremolo_steps"_s, Array()).to<Array>();
    double lead = to_float(note.get("lead_seconds"_s, 0.0));
    double step_seconds = to_float(note.get("cycle_seconds"_s, 0.0)) / double(maxi(steps.size(), 1));
    double resting_gain = !steps.is_empty() ? to_float(steps[steps.size() - 1]) / 15.0 : 1.0;
    double melody_phase = 0.0;
    double bass_phase = 0.0;
    for (Int index = 0, index_end = length; index < index_end; ++index) {
        double time = double(index) * seconds_per_sample;
        double gain = resting_gain;
        if (!steps.is_empty() && step_seconds > 0.0 && time >= lead && time < gate_off) {
            Int step_index = imod(Int(floorf((time - lead) / step_seconds)), steps.size());
            gain = to_float(steps[step_index]) / 15.0;
        }
        double sample = 0.0;
        if (melody_hz > 0.0) {
            melody_phase = fmodf(melody_phase + melody_hz * seconds_per_sample, 1.0);
            sample += (melody_phase * 2.0 - 1.0) * melody->level_at(time);
        }
        if (bass_hz > 0.0) {
            bass_phase = fmodf(bass_phase + bass_hz * seconds_per_sample, 1.0);
            sample += (bass_phase * 2.0 - 1.0) * bass->level_at(time);
        }
        mix.set(offset + index, mix[offset + index] + sample * gain * SidEffectRenderer::VOICE_GAIN);
    }
}

// `gate_off` = Z. 3008 `POKES+4,32`. Der SID geht dann aus JEDER Phase in
// den Release -- die Melodie (Decay 10, rund 1,5 s) steht dabei oft noch im
// Abfall, deshalb `release_from_any_phase`.
Ref<SidEnvelopeGenerator> DeathScreenMusicRenderer::_make_envelope(Dictionary config, double gate_off) {
    Ref<SidEnvelopeGenerator> envelope = make<SidEnvelopeGenerator>();
    envelope->configure_from_registers(to_int(config.get("attack_decay"_s, 0)), to_int(config.get("sustain_release"_s, 0)));
    envelope->release_from_any_phase = true;
    envelope->gate_off_seconds = gate_off;
    envelope->reset();
    return envelope;
}

static const ClassBinder<DeathScreenMusicRenderer> binder_DeathScreenMusicRenderer(
    "DeathScreenMusicRenderer", "res://scripts/audio/death_screen_music_renderer.gd",
    [](ClassInfo& c) { c.method("total_seconds", &DeathScreenMusicRenderer::total_seconds); });

}  // namespace ddd
