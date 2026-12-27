#include "game/magic/ingredient_service.h"

#include "game/character/character_data.h"
#include "game/magic/ingredient_catalog.h"

namespace ddd {

TypedArray<Int> IngredientService::required_for_spell(Int spell_id) {
    return IngredientCatalog::get_spell_ingredient_ids(spell_id);
}

bool IngredientService::has_required(Ref<CharacterData> character, Int spell_id) {
    if (character == nullptr) {
        return false;
    }
    return character->has_ingredients(required_for_spell(spell_id));
}

bool IngredientService::consume_required(Ref<CharacterData> character, Int spell_id) {
    if (character == nullptr) {
        return false;
    }
    return character->consume_ingredients(required_for_spell(spell_id));
}

TypedArray<Int> IngredientService::missing_required(Ref<CharacterData> character, Int spell_id) {
    TypedArray<Int> missing;
    if (character == nullptr) {
        return required_for_spell(spell_id);
    }
    for (Int ingredient_id : required_for_spell(spell_id)) {
        if (character->get_ingredient_quantity(ingredient_id) <= 0) {
            missing.append(ingredient_id);
        }
    }
    return missing;
}

TypedArray<String> IngredientService::describe_required(Int spell_id) {
    TypedArray<String> names;
    for (Int ingredient_id : required_for_spell(spell_id)) {
        names.append(IngredientCatalog::get_ingredient_name(ingredient_id));
    }
    return names;
}

static const ClassBinder<IngredientService> binder_IngredientService(
    "IngredientService", "res://scripts/magic/ingredient_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
