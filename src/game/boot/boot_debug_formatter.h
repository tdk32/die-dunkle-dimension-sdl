// Uebersetzt aus scripts/boot/boot_debug_formatter.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class GameStateData;

class BootDebugFormatter : public RefCounted {
    DDD_CLASS(BootDebugFormatter, RefCounted)
public:
    static String format_block(Ref<GameStateData> game_state);
    static String format_death_block(Ref<GameStateData> game_state);
};

}  // namespace ddd
