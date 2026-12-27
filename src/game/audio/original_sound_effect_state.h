// Uebersetzt aus scripts/audio/original_sound_effect_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Laufzeitzustand des zuletzt angeforderten kurzen Effekts -- reine
// Datenklasse (siehe OriginalMusicState-Pendant). Bislang belegt kein
// Original-Boot-/Introereignis einen kurzen Effekt (Negativbefund, siehe
// docs/original_boot_intro_audio_inventory.md Abschnitt 1, Zeile
// "keypress_tone") -- diese Klasse besteht dennoch bereits vollstaendig,
// damit ein spaeter doch belegter Effekt ohne Architekturaenderung
// ergaenzt werden kann.
class OriginalSoundEffectState : public RefCounted {
    DDD_CLASS(OriginalSoundEffectState, RefCounted)
public:
    String last_audio_id;
    Int last_started_at_msec = 0;
};

}  // namespace ddd
