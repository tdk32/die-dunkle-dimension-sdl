#include "game/magic/spell_effect_registry.h"

#include "game/magic/spell_data.h"

namespace ddd {

const Dictionary& SpellEffectRegistry::EFFECT_GROUPS() {
    static const Dictionary value = dict(
        {{"damage"_s, GROUP_DAMAGE},
         {"damage_all_enemies_and_self"_s, GROUP_DAMAGE},
         {"cure_poison"_s, GROUP_HEALING},
         {"heal_variable"_s, GROUP_HEALING},
         {"buff_armor_double"_s, GROUP_PROTECTION},
         {"buff_block_enemy_magic"_s, GROUP_PROTECTION},
         {"buff_skip_enemy_turn_odd"_s, GROUP_STATUS},
         {"buff_skip_enemy_turn_full"_s, GROUP_STATUS},
         {"poison_status"_s, GROUP_STATUS},
         {"instant_kill_filtered"_s, GROUP_STATUS},
         {"vitality_reduce_filtered"_s, GROUP_STATUS},
         {"not_implemented"_s, GROUP_CONTROLLED_BLOCK},
         {"magic_light"_s, GROUP_WORLD},
         {"bannbrecher"_s, GROUP_WORLD}});
    return value;
}

bool SpellEffectRegistry::has_effect(String effect_id) {
    return EFFECT_GROUPS().has(effect_id);
}

String SpellEffectRegistry::get_effect_group(String effect_id) {
    return to_string(EFFECT_GROUPS().get(effect_id, ""_s));
}

TypedArray<String> SpellEffectRegistry::validate_spell(Ref<SpellData> spell) {
    TypedArray<String> errors;
    if (spell == nullptr) {
        errors.append("spell_missing"_s);
    } else if (!has_effect(spell->effect_type)) {
        errors.append("unknown_effect_id:%s"_s % spell->effect_type);
    }
    return errors;
}

static const ClassBinder<SpellEffectRegistry> binder_SpellEffectRegistry(
    "SpellEffectRegistry", "res://scripts/magic/spell_effect_registry.gd", [](ClassInfo&) {

    });

}  // namespace ddd
