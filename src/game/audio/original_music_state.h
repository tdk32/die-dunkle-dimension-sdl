// Uebersetzt aus scripts/audio/original_music_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Laufzeitzustand der aktuell (angeforderten) Musik -- reine Datenklasse,
// siehe OriginalAudioController fuer die Logik. Verhindert Doppel-
// wiedergabe (Stufe 14: "keine mehrfach gestartete Musik nach
// Szenenwechsel"), indem der Controller current_audio_id gegen die neue
// Anfrage prueft, bevor er tatsaechlich neu startet.
class OriginalMusicState : public RefCounted {
    DDD_CLASS(OriginalMusicState, RefCounted)
public:
    String current_audio_id;
    bool is_playing = false;
};

}  // namespace ddd
