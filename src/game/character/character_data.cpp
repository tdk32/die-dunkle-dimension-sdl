#include "game/character/character_data.h"

#include "game/training/trainable_stat.h"
#include "game/training/training_point_type.h"

namespace ddd {

CharacterData::CharacterData() {
    ingredient_quantities = array_of<Int>({0, 0, 0, 0, 0, 0, 0, 0});
}

// KEIN eigenes Feld fuer MAG. LICHT: das Original fuehrt Fackel, Lampe und
// Zauberlicht in EINER Variablen `F` (twnm/twnp Z. 220-222, 800-804, 4126).
// Im Port ist das `DungeonRuntimeState.light_remaining`, gesetzt ueber
// DungeonLightService.apply_magic_light(). Das frueher hier gefuehrte
// `magic_light_turns_remaining` war eine zweite, widersprechende
// Lichtquelle -- siehe
// docs/non_combat_spell_world_effects_implementation.md Abschnitt 2.

bool CharacterData::is_valid() {
    return !character_name.is_empty();
}

Int CharacterData::get_ingredient_quantity(Int ingredient_id) {
    if (ingredient_id < 0 || ingredient_id >= ingredient_quantities.size()) {
        return 0;
    }
    return ingredient_quantities[ingredient_id];
}

void CharacterData::set_ingredient_quantity(Int ingredient_id, Int amount) {
    if (ingredient_id < 0 || ingredient_id >= ingredient_quantities.size()) {
        return;
    }
    ingredient_quantities.set(ingredient_id, clampi(amount, 0, 99));
}

void CharacterData::add_ingredient(Int ingredient_id, Int amount) {
    if (ingredient_id < 0 || ingredient_id >= ingredient_quantities.size() || amount <= 0) {
        return;
    }
    set_ingredient_quantity(ingredient_id, get_ingredient_quantity(ingredient_id) + amount);
}

bool CharacterData::has_ingredients(TypedArray<Int> ingredient_ids) {
    for (Int ingredient_id : ingredient_ids) {
        if (get_ingredient_quantity(ingredient_id) <= 0) {
            return false;
        }
    }
    return true;
}

bool CharacterData::consume_ingredients(TypedArray<Int> ingredient_ids) {
    if (!has_ingredients(ingredient_ids)) {
        return false;
    }
    for (Int ingredient_id : ingredient_ids) {
        set_ingredient_quantity(ingredient_id, get_ingredient_quantity(ingredient_id) - 1);
    }
    return true;
}

String CharacterData::get_gender_display_name() {
    switch (gender) {
        case Gender::MALE: {
            return "männlich"_s;
        }
        case Gender::FEMALE: {
            return "weiblich"_s;
        }
    }
    return "unbekannt"_s;
}

// Liefert den verfuegbaren Punktestand der angegebenen Trainingspunktart
// (Wert aus TrainingPointType.Type). CharacterData bleibt einzige Quelle
// der Trainingspunkte -- siehe docs/training_system_analysis.md.
Int CharacterData::get_training_points(Int point_type) {
    switch (point_type) {
        case TrainingPointType::Type::COMBAT: {
            return pending_combat_training_points;
        }
        case TrainingPointType::Type::GENERAL: {
            return pending_attribute_training_points;
        }
    }
    return 0;
}

// Verbraucht `amount` Punkte der angegebenen Art. Gibt bei ausreichendem
// Punktestand `true` zurueck und veraendert CharacterData; sonst `false`
// ohne jede Aenderung (keine Teilanwendung).
bool CharacterData::spend_training_points(Int point_type, Int amount) {
    if (amount <= 0 || get_training_points(point_type) < amount) {
        return false;
    }
    switch (point_type) {
        case TrainingPointType::Type::COMBAT: {
            pending_combat_training_points -= amount;
            break;
        }
        case TrainingPointType::Type::GENERAL: {
            pending_attribute_training_points -= amount;
            break;
        }
        default: {
            return false;
        }
    }
    return true;
}

// Liefert den aktuellen Wert des angegebenen trainierbaren Attributs (Wert
// aus TrainableStat.Stat). "Parade" entspricht dem bestehenden Feld
// `defense`.
Int CharacterData::get_trainable_stat(Int stat) {
    switch (stat) {
        case TrainableStat::Stat::ATTACK: {
            return attack;
        }
        case TrainableStat::Stat::PARRY: {
            return defense;
        }
        case TrainableStat::Stat::STRENGTH: {
            return strength;
        }
        case TrainableStat::Stat::DEXTERITY: {
            return dexterity;
        }
        case TrainableStat::Stat::INTELLIGENCE: {
            return intelligence;
        }
        case TrainableStat::Stat::CHARISMA: {
            return charisma;
        }
    }
    return 0;
}

void CharacterData::set_trainable_stat(Int stat, Int value) {
    switch (stat) {
        case TrainableStat::Stat::ATTACK: {
            attack = value;
            break;
        }
        case TrainableStat::Stat::PARRY: {
            defense = value;
            break;
        }
        case TrainableStat::Stat::STRENGTH: {
            strength = value;
            break;
        }
        case TrainableStat::Stat::DEXTERITY: {
            dexterity = value;
            break;
        }
        case TrainableStat::Stat::INTELLIGENCE: {
            intelligence = value;
            break;
        }
        case TrainableStat::Stat::CHARISMA: {
            charisma = value;
            break;
        }
    }
}

String CharacterData::describe() {
    return "%s (%s), Stufe %d -- STR %d GES %d KLG %d CHA %d -- ANG %d PAR %d -- HP %d/%d"_s
           % array(
               {character_name, get_gender_display_name(), level, strength, dexterity, intelligence, charisma, attack, defense, vitality,
                vitality_max});
}

static const ClassBinder<CharacterData> binder_CharacterData(
    "CharacterData", "res://scripts/character/character_data.gd", [](ClassInfo& c) {
        c.field("gender", &CharacterData::gender);
        c.field("difficulty", &CharacterData::difficulty);
        c.field("strength", &CharacterData::strength);
        c.field("dexterity", &CharacterData::dexterity);
        c.field("intelligence", &CharacterData::intelligence);
        c.field("charisma", &CharacterData::charisma);
        c.field("attack", &CharacterData::attack);
        c.field("defense", &CharacterData::defense);
        c.field("vitality", &CharacterData::vitality);
        c.field("vitality_max", &CharacterData::vitality_max);
        c.field("astral_energy", &CharacterData::astral_energy);
        c.field("astral_energy_max", &CharacterData::astral_energy_max);
        c.field("experience", &CharacterData::experience);
        c.field("level", &CharacterData::level);
        c.field("gold", &CharacterData::gold);
        c.field("food", &CharacterData::food);
        c.field("poison_level", &CharacterData::poison_level);
        c.field("stunned", &CharacterData::stunned);
        c.field("pending_combat_training_points", &CharacterData::pending_combat_training_points);
        c.field("pending_attribute_training_points", &CharacterData::pending_attribute_training_points);
        c.field("stun_turns_remaining", &CharacterData::stun_turns_remaining);
        c.field("active_effects", &CharacterData::active_effects);
        c.field("active_effect_turns", &CharacterData::active_effect_turns);
        c.field("owned_weapon_ids", &CharacterData::owned_weapon_ids);
        c.field("owned_armor_ids", &CharacterData::owned_armor_ids);
        c.field("owned_shield_ids", &CharacterData::owned_shield_ids);
        c.field("known_spell_ids", &CharacterData::known_spell_ids);
        c.field("ingredient_quantities", &CharacterData::ingredient_quantities);
    });

}  // namespace ddd
