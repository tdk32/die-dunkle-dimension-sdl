// Uebersetzt Tastenereignisse von SDL in die Tastencodes des Spiels.
#pragma once

#include <SDL3/SDL_events.h>

#include "engine/scene.h"

namespace ddd {

Ref<InputEventKey> key_event_from(const SDL_KeyboardEvent& key);

} // namespace ddd
