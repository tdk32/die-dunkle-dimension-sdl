// Uebersetzt aus scripts/audio/original_sound_effect_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reine Ladeklasse fuer data/audio/original_sound_effects.json -- die 243 aus
// den Originaltreibern extrahierten Klangstellen (Stufe A1/A2, siehe
// docs/original_sound_effect_analysis.md).
//
// Bewusst getrennt von OriginalAudioCatalog: das dort geladene
// original_audio_manifest.json listet fertige Audiodateien (aktuell nur das
// Titelstueck), waehrend hier Bauanleitungen fuer synthetisierte Effekte
// stehen. Zwei Datenquellen mit unterschiedlicher Lebensdauer -- eine
// gemeinsame Ladeklasse haette nur eine Fallunterscheidung eingespart und
// dafuer beide Formate aneinander gebunden.
class OriginalSoundEffectCatalog : public RefCounted {
    DDD_CLASS(OriginalSoundEffectCatalog, RefCounted)
public:
    inline static const String DEFAULT_CATALOG_PATH = "res://data/audio/original_sound_effects.json"_s;

    String last_error;
    Dictionary _effects;
    PackedStringArray _order;
    Dictionary _metadata;

    bool load_from_file(String path = DEFAULT_CATALOG_PATH);
    bool has_effect(String effect_id);
    Dictionary get_effect(String effect_id);
    PackedStringArray get_effect_ids();
    Int get_effect_count();
    Dictionary get_metadata();
    TypedArray<Dictionary> get_effects_for_driver(String driver);
    TypedArray<Dictionary> get_subroutines_by_caller_count(Int minimum_callers = 1);
};

}  // namespace ddd
