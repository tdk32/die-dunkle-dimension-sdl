#include "game/magic/wunderheilung_effect_service.h"

#include "game/character/character_data.h"

namespace ddd {

Dictionary WunderheilungEffectService::apply_variable_healing(Ref<CharacterData> character, Int requested_amount) {
    Dictionary result = dict(
        {{"requested"_s, clampi(requested_amount, MINIMUM_INPUT, MAXIMUM_INPUT)},
         {"healed"_s, 0},
         {"variable_astral_spent"_s, 0},
         {"vitality_before"_s, 0},
         {"vitality_after"_s, 0},
         {"astral_before"_s, 0},
         {"astral_after"_s, 0}});
    if (character == nullptr) {
        return result;
    }
    result.set("vitality_before"_s, character->vitality);
    result.set("astral_before"_s, character->astral_energy);
    Int missing_vitality = maxi(character->vitality_max - character->vitality, 0);
    Int amount = mini(to_int(result["requested"_s]), character->astral_energy);
    amount = mini(amount, missing_vitality);
    if (amount > 0) {
        character->astral_energy = maxi(character->astral_energy - amount, 0);
        character->vitality = mini(character->vitality + amount, character->vitality_max);
    }
    result.set("healed"_s, amount);
    result.set("variable_astral_spent"_s, amount);
    result.set("vitality_after"_s, character->vitality);
    result.set("astral_after"_s, character->astral_energy);
    return result;
}

static const ClassBinder<WunderheilungEffectService> binder_WunderheilungEffectService(
    "WunderheilungEffectService", "res://scripts/magic/wunderheilung_effect_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
