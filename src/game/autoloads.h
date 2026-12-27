// Dienste, die waehrend des ganzen Programms bestehen.
#pragma once

#include "game/core/game_state.h"
#include "game/audio/original_audio_controller.h"
#include "game/death/death_flow_controller.h"
#include "game/core/display_mode_toggle.h"

namespace ddd {

Ref<GameStateData>& GameState();
Ref<OriginalAudioController>& OriginalAudio();
Ref<DeathFlowController>& DeathFlow();
Ref<DisplayModeToggle>& DisplayMode();

// Legt die Dienste an und haengt sie in den Szenenbaum.
void install_autoloads();

}  // namespace ddd
