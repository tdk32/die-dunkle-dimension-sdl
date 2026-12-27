// Uebersetzt aus scripts/audio/death_screen_music_renderer.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class SidEnvelopeGenerator;

// Synthetisiert die Trauermusik des Todesbildschirms aus
// `data/audio/death_screen_music.json`.
//
// **Warum nicht ueber SidEffectRenderer**: der ist auf Katalog-EFFEKTE
// zugeschnitten -- er bestimmt seine Dauer aus der Huellkurve, kennt
// `sweeps`/`line_events` und hat kein Register fuer die
// Gesamtlautstaerke `$D418`. Genau die ist hier aber der Rhythmus: das
// Tremolo in `twnr` Z. 3006 schreibt vierzehn Lautstaerkewerte je Zyklus,
// und die Notenlaenge steht als ANZAHL dieser Zyklen in den Daten.
//
// Wiederverwendet wird, was passt: `SidEnvelopeGenerator` fuer die
// ADSR-Huellkurve und die Konstanten von `SidEffectRenderer`
// (Abtastrate, Stimmenpegel). Der Saegezahn selbst sind fuenf Zeilen.
//
// Vollstaendige Herleitung: docs/death_screen_music_analysis.md.
class DeathScreenMusicRenderer : public RefCounted {
    DDD_CLASS(DeathScreenMusicRenderer, RefCounted)
public:
    inline static const String DATA_PATH = "res://data/audio/death_screen_music.json"_s;
    // Beide Stimmen laufen mit Steuerbyte 33 = Saegezahn + Gate
    // (`POKES+4,33` / `POKES+11,33`).
    static constexpr Int WAVEFORM_SAWTOOTH = 0x20;

    String last_error;
    Dictionary _data;

    bool load_default();
    bool load_from_path(String path);
    Dictionary get_data();
    TypedArray<Dictionary> build_note_sequence();
    TypedArray<Dictionary> _part_notes(Dictionary step, Dictionary tremolo, Dictionary timing);
    TypedArray<Dictionary> _verse_notes(Dictionary step, Dictionary tremolo, Dictionary timing);
    double total_seconds();
    TypedArray<double> section_start_seconds();
    TypedArray<double> cycle_end_seconds(Int section);
    Ref<AudioStreamWAV> render();
    Ref<AudioStreamWAV> _to_stream(PackedFloat32Array mix, Int rate);
    void _render_note(
        Dictionary note, Dictionary melody_envelope, Dictionary bass_envelope, PackedFloat32Array mix, Int offset, Int length, Int rate);
    Ref<SidEnvelopeGenerator> _make_envelope(Dictionary config, double gate_off);
};

}  // namespace ddd
