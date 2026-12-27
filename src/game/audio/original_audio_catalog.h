// Uebersetzt aus scripts/audio/original_audio_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reine Ladeklasse fuer das zentrale Audiomanifest (siehe
// docs/boot_intro_audio_implementation_decision.md,
// docs/original_boot_intro_audio_inventory.md). Kein Zustand ausser den
// geladenen Eintraegen -- Wiedergabe/Zustand lebt in
// OriginalAudioController/OriginalMusicState.
class OriginalAudioCatalog : public RefCounted {
    DDD_CLASS(OriginalAudioCatalog, RefCounted)
public:
    inline static const String DEFAULT_MANIFEST_PATH = "res://data/audio/original_audio_manifest.json"_s;

    Dictionary _events;
    String last_error;

    bool load_from_file(String path = DEFAULT_MANIFEST_PATH);
    bool has_event(String audio_id);
    Dictionary get_event(String audio_id);
    Array get_all_event_ids();
};

}  // namespace ddd
