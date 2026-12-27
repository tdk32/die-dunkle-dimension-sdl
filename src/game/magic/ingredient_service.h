// Uebersetzt aus scripts/magic/ingredient_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;

class IngredientService : public RefCounted {
    DDD_CLASS(IngredientService, RefCounted)
public:
    static TypedArray<Int> required_for_spell(Int spell_id);
    static bool has_required(Ref<CharacterData> character, Int spell_id);
    static bool consume_required(Ref<CharacterData> character, Int spell_id);
    static TypedArray<Int> missing_required(Ref<CharacterData> character, Int spell_id);
    static TypedArray<String> describe_required(Int spell_id);
};

}  // namespace ddd
