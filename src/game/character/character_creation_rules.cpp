#include "game/character/character_creation_rules.h"

#include "game/character/character_data.h"

namespace ddd {

const Dictionary& CharacterCreationRules::DIFFICULTY_BONUS_POINTS() {
    static const Dictionary value =
        dict({{CharacterData::Difficulty::EASY, 9}, {CharacterData::Difficulty::MEDIUM, 6}, {CharacterData::Difficulty::HARD, 3}});
    return value;
}

const TypedArray<String>& CharacterCreationRules::STAT_FIELD_NAMES() {
    static const TypedArray<String> value = array_of<String>({"strength"_s, "dexterity"_s, "intelligence"_s, "charisma"_s});
    return value;
}

void CharacterCreationRules::_init(Ref<RandomNumberGenerator> rng) {
    _rng = rng != nullptr ? rng : make<RandomNumberGenerator>();
}

// Original Zeile 1142: Leerzeichen, Punkt, Ausrufezeichen, Apostroph,
// Ä/Ö/Ü, Bindestrich zusaetzlich zu A-Z/0-9 (Zeile 1140).
bool CharacterCreationRules::is_allowed_name_character(String character) {
    if (character.length() != 1) {
        return false;
    }
    if (character >= "A"_s && character <= "Z"_s) {
        return true;
    }
    if (character >= "0"_s && character <= "9"_s) {
        return true;
    }
    return ALLOWED_NAME_EXTRA_CHARS.find(character) != -1;
}

bool CharacterCreationRules::is_valid_name(String name) {
    if (name.length() < MIN_NAME_LENGTH || name.length() > MAX_NAME_LENGTH) {
        return false;
    }
    for (Int i = 0, i_end = name.length(); i < i_end; ++i) {
        if (!is_allowed_name_character(name[i])) {
            return false;
        }
    }
    return true;
}

// Original Zeilen 1160-1163: Namensendung bestimmt die Geschlechts-
// vermutung, bevor die Sicherheitsnachfrage gestellt wird.
Int CharacterCreationRules::guess_gender_from_name(String name) {
    String upper_name = name.to_upper();
    String last_one = upper_name.right(1);
    if (last_one == "A"_s || last_one == "E"_s) {
        return CharacterData::Gender::FEMALE;
    }
    String last_two = upper_name.right(2);
    if (last_two == "IS"_s || last_two == "IN"_s || last_two == "ID"_s || last_two == "UN"_s) {
        return CharacterData::Gender::FEMALE;
    }
    return CharacterData::Gender::MALE;
}

// Original Zeile 1220: Grundwerte je 5, plus Geschlechtsbonus, plus feste
// Kampfwert-Basis. Ergibt einen vollstaendigen, aber noch nicht fertigen
// Charakter (Haupteigenschaft, Schwierigkeitsgrad, Kampfausrichtung und
// Startressourcen fehlen noch).
Ref<CharacterData> CharacterCreationRules::create_base_character(String character_name, Int gender) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = character_name;
    character->gender = gender;
    character->strength = BASE_STAT_VALUE;
    character->dexterity = BASE_STAT_VALUE;
    character->intelligence = BASE_STAT_VALUE;
    character->charisma = BASE_STAT_VALUE;
    character->attack = BASE_ATTACK;
    character->defense = BASE_DEFENSE;
    _apply_gender_bonus(character);
    return character;
}

void CharacterCreationRules::_apply_gender_bonus(Ref<CharacterData> character) {
    switch (character->gender) {
        case CharacterData::Gender::MALE: {
            character->strength += GENDER_BONUS;
            break;
        }
        case CharacterData::Gender::FEMALE: {
            character->charisma += GENDER_BONUS;
            break;
        }
    }
}

// Original Zeile 1270: frei gewaehlte Haupteigenschaft erhaelt +2.
// `stat_index` folgt STAT_FIELD_NAMES (0=Staerke, 1=Geschickl., 2=Klugheit,
// 3=Charisma).
void CharacterCreationRules::apply_chosen_stat_bonus(Ref<CharacterData> character, Int stat_index) {
    String field_name = STAT_FIELD_NAMES()[stat_index];
    character->set(field_name, to_int(character->get(field_name)) + CHOSEN_STAT_BONUS);
}

// Original Zeile 1360-1364: Anzahl Bonuspunkte je Schwierigkeitsgrad.
Int CharacterCreationRules::get_difficulty_bonus_point_count(Int difficulty) {
    return DIFFICULTY_BONUS_POINTS()[difficulty].to<Int>();
}

// Vergibt EINEN einzelnen Zufallsbonuspunkt (Original Zeilen 1372-1374:
// zufaellige Eigenschaft, bei bereits erreichtem Wert 12 neu gewuerfelt).
// Oeffentlich, damit die animierte Einzelschritt-Anzeige (siehe
// AttributeValuesView/CharacterCreationController.choose_difficulty) exakt
// denselben Zufallszug nachvollziehen kann wie die Sammel-Anwendung unten.
// Gibt den tatsaechlich erhoehten STAT_FIELD_NAMES-Index zurueck.
Int CharacterCreationRules::apply_one_difficulty_bonus_point(Ref<CharacterData> character) {
    Int stat_index = _rng->randi_range(0, STAT_FIELD_NAMES().size() - 1);
    String field_name = STAT_FIELD_NAMES()[stat_index];
    while (to_int(character->get(field_name)) >= RANDOM_BONUS_STAT_CAP) {
        stat_index = _rng->randi_range(0, STAT_FIELD_NAMES().size() - 1);
        field_name = STAT_FIELD_NAMES()[stat_index];
    }
    character->set(field_name, to_int(character->get(field_name)) + 1);
    return stat_index;
}

// Original Zeilen 1370-1376: pro Bonuspunkt wird zufaellig eine der vier
// Grundeigenschaften gewaehlt; ist sie bereits bei 12, wird neu gewuerfelt.
// Wendet ALLE Punkte sofort an (fuer Regel-/Testzwecke, siehe
// apply_one_difficulty_bonus_point fuer die animierte Einzelschritt-Variante).
// Gibt die Reihenfolge der getroffenen STAT_FIELD_NAMES-Indizes zurueck.
TypedArray<Int> CharacterCreationRules::apply_difficulty_bonus(Ref<CharacterData> character, Int difficulty) {
    character->difficulty = difficulty;
    Int point_count = get_difficulty_bonus_point_count(difficulty);
    TypedArray<Int> applied_stat_indices;
    for (Int _point_index = 0, point_index_end = point_count; _point_index < point_index_end; ++_point_index) {
        applied_stat_indices.append(apply_one_difficulty_bonus_point(character));
    }
    return applied_stat_indices;
}

// Original Zeilen 1384/1386: harter Zielwert statt additivem Bonus.
void CharacterCreationRules::apply_combat_focus(Ref<CharacterData> character, Int focus) {
    switch (focus) {
        case CharacterData::CombatFocus::ATTACK: {
            character->attack = ATTACK_FOCUS_VALUE;
            break;
        }
        case CharacterData::CombatFocus::DEFENSE: {
            character->defense = DEFENSE_FOCUS_VALUE;
            break;
        }
    }
}

// Original Zeilen 1200 (Speicher zuerst geloescht) und 1440-1450: Start-
// Vitalitaet 99, Astralenergie/Erfahrung/Gold/Giftfaktor 0, Stufe 1,
// Nahrung 50, keine Betaeubung, keine aktiven Effekte.
void CharacterCreationRules::finalize_start_state(Ref<CharacterData> character) {
    character->vitality = START_VITALITY;
    character->vitality_max = START_VITALITY;
    character->astral_energy = 0;
    character->astral_energy_max = 0;
    character->experience = 0;
    character->level = START_LEVEL;
    character->gold = 0;
    character->food = START_FOOD;
    character->poison_level = 0;
    character->stunned = false;
    character->active_effects = Array();
}

static const ClassBinder<CharacterCreationRules> binder_CharacterCreationRules(
    "CharacterCreationRules", "res://scripts/character/character_creation_rules.gd",
    [](ClassInfo& c) { c.field("_rng", &CharacterCreationRules::_rng); });

}  // namespace ddd
