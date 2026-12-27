// Uebersetzt aus scripts/boot/original_intro_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class OriginalIntroState : public RefCounted {
    DDD_CLASS(OriginalIntroState, RefCounted)
public:
    // Laufzeitzustaende der Introszene (siehe OriginalIntroController).
    struct State {
        static constexpr Int SHOWING_PHASE = 0;
        static constexpr Int FINISHED = 1;
    };
};

}  // namespace ddd
