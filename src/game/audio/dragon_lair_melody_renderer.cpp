#include "game/audio/dragon_lair_melody_renderer.h"

#include "game/audio/sid_effect_renderer.h"

namespace ddd {

bool DragonLairMelodyRenderer::load_melodies() {
    return load_from_path(MELODIES_PATH);
}

Array DragonLairMelodyRenderer::get_notes(String melody_id) {
    return _data.get("melodies"_s, Dictionary()).to<Dictionary>().get(melody_id, Array()).to<Array>();
}

// So lange haelt die Melodie das Programm an (ohne den Nachklang).
double DragonLairMelodyRenderer::melody_seconds(String melody_id) {
    double total = 0.0;
    for (Variant note : get_notes(melody_id)) {
        total += to_float(note["seconds"_s]);
    }
    return total;
}

Ref<AudioStreamWAV> DragonLairMelodyRenderer::render_melody(String melody_id) {
    Array notes = get_notes(melody_id);
    if (notes.is_empty()) {
        last_error = "keine Noten: %s"_s % melody_id;
        return nullptr;
    }
    Int rate = SidEffectRenderer::SAMPLE_RATE;
    PackedFloat32Array mix;
    mix.resize(Int((melody_seconds(melody_id) + TAIL_SECONDS) * rate));
    Dictionary envelopes = _data["envelopes"_s].to<Dictionary>();
    double time = 0.0;
    for (Int index = 0, index_end = notes.size(); index < index_end; ++index) {
        Dictionary note = notes[index].to<Dictionary>();
        double start = time + to_float(note["silent_seconds"_s]);
        time += to_float(note["seconds"_s]);
        double sounding = time - start;
        if (index == notes.size() - 1) {
            sounding += TAIL_SECONDS;
        }
        Int offset = Int(start * rate);
        Int length = mini(Int(sounding * rate), mix.size() - offset);
        _render_note(
            dict({{"seconds"_s, sounding}, {"melody_hz"_s, note["melody_hz"_s]}, {"bass_hz"_s, note["bass_hz"_s]}}),
            envelopes["melody"_s].to<Dictionary>(), envelopes["bass"_s].to<Dictionary>(), mix, offset, length, rate);
    }
    return _to_stream(mix, rate);
}

static const ClassBinder<DragonLairMelodyRenderer> binder_DragonLairMelodyRenderer(
    "DragonLairMelodyRenderer", "res://scripts/audio/dragon_lair_melody_renderer.gd", [](ClassInfo&) {

    });

}  // namespace ddd
