// Uebersetzt aus scripts/magic/wunderheilung_effect_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;

class WunderheilungEffectService : public RefCounted {
    DDD_CLASS(WunderheilungEffectService, RefCounted)
public:
    static constexpr Int BASE_ASTRAL_COST = 10;
    static constexpr Int MINIMUM_INPUT = 0;
    static constexpr Int MAXIMUM_INPUT = 999;

    static Dictionary apply_variable_healing(Ref<CharacterData> character, Int requested_amount);
};

}  // namespace ddd
