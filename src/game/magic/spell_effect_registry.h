// Uebersetzt aus scripts/magic/spell_effect_registry.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class SpellData;

// Zentrale Zuordnung von effect_type/effect_id zu fachlichen Effektgruppen.
// Keine Zaubernamen-Switches. Unbekannte IDs werden kontrolliert abgelehnt.
class SpellEffectRegistry : public RefCounted {
    DDD_CLASS(SpellEffectRegistry, RefCounted)
public:
    inline static const String GROUP_DAMAGE = "damage"_s;
    inline static const String GROUP_HEALING = "healing"_s;
    inline static const String GROUP_PROTECTION = "protection"_s;
    inline static const String GROUP_STATUS = "status"_s;
    inline static const String GROUP_CONTROLLED_BLOCK = "controlled_block"_s;
    inline static const String GROUP_WORLD = "world"_s;
    static const Dictionary& EFFECT_GROUPS();

    static bool has_effect(String effect_id);
    static String get_effect_group(String effect_id);
    static TypedArray<String> validate_spell(Ref<SpellData> spell);
};

}  // namespace ddd
