#include "game/savegame/save_game_restore_service.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/items/equipment_service.h"
#include "game/map/world_tile_types.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"
#include "game/quests/quest_state_service.h"
#include "game/savegame/save_game_data.h"
#include "game/savegame/save_game_operation_result.h"
#include "game/world/travel_state.h"
#include "game/world/turn_counter_state.h"
#include "game/world/world_monster_state.h"

namespace ddd {

Ref<GameStateData> SaveGameRestoreService::restore_to_new_state(Ref<SaveGameData> save_game_data) {
    last_result = _validate_for_restore(save_game_data);
    if (!last_result->success) {
        return nullptr;
    }
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character = _dictionary_to_character(save_game_data);
    _restore_world(state, save_game_data);
    _restore_flags(state, save_game_data);
    _restore_quest_items(state, save_game_data);
    _restore_quests(state, save_game_data);
    state->clear_active_combat();
    state->clear_encounter();
    state->character_updated.emit(state->character);
    return state;
}

bool SaveGameRestoreService::restore_into_state(Ref<GameStateData> target_state, Ref<SaveGameData> save_game_data) {
    Ref<GameStateData> restored = restore_to_new_state(save_game_data);
    if (restored == nullptr || target_state == nullptr) {
        return false;
    }
    target_state->character = restored->character;
    target_state->player_map_position = restored->player_map_position;
    // Traegt Modus UND Fahrzeugstandorte; `travel_mode` allein wuerde die
    // abgestellten Fahrzeuge des geladenen Spielstands verlieren.
    target_state->travel_state = restored->travel_state;
    target_state->has_started_new_game = restored->has_started_new_game;
    target_state->current_area_id = restored->current_area_id;
    target_state->previous_area_id = restored->previous_area_id;
    target_state->player_local_position = restored->player_local_position;
    target_state->saved_world_position = restored->saved_world_position;
    target_state->is_inside_location = restored->is_inside_location;
    target_state->dungeon_runtime_state = restored->dungeon_runtime_state;
    target_state->world_monster_state = restored->world_monster_state;
    target_state->game_flag_state->values = restored->game_flag_state->values.duplicate(true);
    target_state->quest_item_state->amounts = restored->quest_item_state->amounts.duplicate(true);
    target_state->quest_state_service->completed = restored->quest_state_service->completed.duplicate(true);
    target_state->quest_state_service->current_steps = restored->quest_state_service->current_steps.duplicate(true);
    target_state->clear_active_combat();
    target_state->clear_encounter();
    target_state->character_updated.emit(target_state->character);
    return true;
}

Ref<SaveGameOperationResult> SaveGameRestoreService::_validate_for_restore(Ref<SaveGameData> save_game_data) {
    if (save_game_data == nullptr) {
        return SaveGameOperationResult::fail("restore"_s, 1, "save_data_missing"_s);
    }
    Ref<SaveGameOperationResult> result = save_game_data->validate();
    if (!result->success) {
        result->operation = "restore"_s;
    }
    return result;
}

Ref<CharacterData> SaveGameRestoreService::_dictionary_to_character(Ref<SaveGameData> save_game_data) {
    Ref<CharacterData> character = make<CharacterData>();
    Dictionary data = save_game_data->character;
    character->character_name = to_string(data.get("name"_s, ""_s));
    character->gender = to_int(data.get("gender"_s, CharacterData::Gender::MALE));
    character->difficulty = to_int(data.get("difficulty"_s, CharacterData::Difficulty::MEDIUM));
    Dictionary attributes = data.get("attributes"_s, Dictionary()).to<Dictionary>();
    character->strength = to_int(attributes.get("strength"_s, 0));
    character->dexterity = to_int(attributes.get("dexterity"_s, 0));
    character->intelligence = to_int(attributes.get("intelligence"_s, 0));
    character->charisma = to_int(attributes.get("charisma"_s, 0));
    Dictionary combat = data.get("combat"_s, Dictionary()).to<Dictionary>();
    character->attack = to_int(combat.get("attack"_s, 0));
    character->defense = to_int(combat.get("defense"_s, 0));
    Dictionary progression = data.get("progression"_s, Dictionary()).to<Dictionary>();
    character->level = maxi(to_int(progression.get("level"_s, 1)), 1);
    character->experience = maxi(to_int(progression.get("experience"_s, 0)), 0);
    Dictionary vitals = data.get("vitals"_s, Dictionary()).to<Dictionary>();
    character->vitality_max = maxi(to_int(vitals.get("vitality_max"_s, 0)), 0);
    character->vitality = clampi(to_int(vitals.get("vitality"_s, 0)), 0, character->vitality_max);
    character->astral_energy_max = maxi(to_int(vitals.get("astral_energy_max"_s, 0)), 0);
    character->astral_energy = clampi(to_int(vitals.get("astral_energy"_s, 0)), 0, character->astral_energy_max);
    Dictionary conditions = data.get("conditions"_s, Dictionary()).to<Dictionary>();
    character->poison_level = clampi(to_int(conditions.get("poison_level"_s, 0)), 0, 9);
    character->stunned = truthy(conditions.get("stunned"_s, false));
    character->stun_turns_remaining = maxi(to_int(conditions.get("stun_turns_remaining"_s, 0)), 0);
    character->active_effects = _to_array(conditions.get("active_effects"_s, Array()));
    character->active_effect_turns = _to_dictionary(conditions.get("active_effect_turns"_s, Dictionary()));
    Dictionary training = data.get("training"_s, Dictionary()).to<Dictionary>();
    character->pending_combat_training_points = maxi(to_int(training.get("pending_combat_training_points"_s, 0)), 0);
    character->pending_attribute_training_points = maxi(to_int(training.get("pending_attribute_training_points"_s, 0)), 0);
    _restore_inventory(character, save_game_data->inventory);
    _restore_magic(character, save_game_data->magic);
    return character;
}

void SaveGameRestoreService::_restore_inventory(Ref<CharacterData> character, Dictionary inventory) {
    character->gold = maxi(to_int(inventory.get("gold"_s, 0)), 0);
    character->food = maxi(to_int(inventory.get("food"_s, 0)), 0);
    Dictionary equipment = inventory.get("equipment"_s, Dictionary()).to<Dictionary>();
    character->equipped_weapon_id = to_int(equipment.get("weapon_id"_s, 0));
    character->equipped_armor_id = to_int(equipment.get("armor_id"_s, 0));
    character->equipped_shield_id = to_int(equipment.get("shield_id"_s, -1));
    character->owned_weapon_ids = _to_int_array(inventory.get("owned_weapon_ids"_s, Array()));
    character->owned_armor_ids = _to_int_array(inventory.get("owned_armor_ids"_s, Array()));
    character->owned_shield_ids = _to_int_array(inventory.get("owned_shield_ids"_s, Array()));
    // Abweichung Nr. 206: die Startpruefung des Originals. Hier kommen die
    // drei `equipped_*` aus einer DATEI -- was der laufende Spielbetrieb nie
    // herstellt, kann eine Datei sehr wohl enthalten. `twna` Z. 471-473
    // faengt genau das ab, und zwar bei jedem Start des Weltkartentreibers,
    // also auch nach dem Laden. Muss NACH den owned_*-Listen stehen: die
    // Pruefung braucht sie.
    EquipmentService::normalize_equipment(character);
}

void SaveGameRestoreService::_restore_magic(Ref<CharacterData> character, Dictionary magic) {
    character->known_spell_ids = _to_int_array(magic.get("known_spell_ids"_s, Array()));
    TypedArray<Int> ingredients = _to_int_array(magic.get("ingredient_quantities"_s, Array()));
    character->ingredient_quantities.clear();
    for (Int i = 0; i < 8; ++i) {
        character->ingredient_quantities.append(clampi(i < ingredients.size() ? ingredients[i] : 0, 0, 99));
    }
    character->astral_energy_max = maxi(to_int(magic.get("astral_energy_max"_s, character->astral_energy_max)), 0);
    character->astral_energy = clampi(to_int(magic.get("astral_energy"_s, character->astral_energy)), 0, character->astral_energy_max);
    character->active_effects = _to_array(magic.get("active_effects"_s, character->active_effects));
    character->active_effect_turns = _to_dictionary(magic.get("active_effect_turns"_s, character->active_effect_turns));
}

void SaveGameRestoreService::_restore_world(Ref<GameStateData> state, Ref<SaveGameData> save_game_data) {
    Dictionary world = save_game_data->world;
    Dictionary locations = save_game_data->locations;
    state->player_map_position = _dictionary_to_vector2i(world.get("player_map_position"_s, dict({{"x"_s, 64}, {"y"_s, 89}})));
    state->saved_world_position = _dictionary_to_vector2i(world.get("saved_world_position"_s, dict({{"x"_s, 64}, {"y"_s, 89}})));
    // Reihenfolge beachtet: `travel_state` traegt beide Angaben, `travel_mode`
    // schreibt in dasselbe Objekt (siehe GameStateData.travel_mode) -- die
    // Fahrzeugstandorte muessen deshalb VOR dem Modus gesetzt werden, sonst
    // ueberschreibt der frisch geladene TravelState den Modus wieder.
    // Fehlt der Abschnitt (aeltere Spielstaende), besitzt der Spieler kein
    // abgestelltes Fahrzeug -- ein gueltiger Zustand, kein Migrationsschritt.
    Variant vehicle_data = world.get("vehicle_positions"_s, Dictionary());
    state->travel_state = TravelState::from_dictionary(
        dict({{"vehicle_positions"_s, is<Dictionary>(vehicle_data) ? Variant(vehicle_data) : Variant(Dictionary())}}));
    state->set_travel_mode(_travel_mode_from_string(to_string(world.get("travel_mode"_s, "foot"_s))));
    // Nr. 399: "mounted" trennt Pferd und Einhorn nicht; Reittier und Galopp
    // (`$C005`, `$C0C2`) stehen deshalb eigens im Spielstand.
    Variant mount_data = world.get("mount"_s, Dictionary());
    if (is<Dictionary>(mount_data) && !mount_data.to<Dictionary>().is_empty()) {
        Ref<TravelState> mount = TravelState::from_dictionary(mount_data.to<Dictionary>());
        if (TravelState::to_world_travel_mode(mount->mode) == state->get_travel_mode()) {
            state->travel_state->mode = mount->mode;
        }
        state->travel_state->gallop_active = mount->gallop_active;
    }
    state->has_started_new_game = truthy(world.get("has_started_new_game"_s, true));
    // Wandernde Weltkarten-Gegner. Fehlt der Abschnitt (Spielstaende, die vor
    // dieser Funktion gespeichert wurden), startet die Karte gegnerfrei --
    // kein Migrationsschritt noetig, der Fallback ist ein gueltiger Zustand.
    Variant monster_data = world.get("monsters"_s, Dictionary());
    state->world_monster_state = is<Dictionary>(monster_data) && !monster_data.to<Dictionary>().is_empty()
                                     ? WorldMonsterState::from_dict(monster_data.to<Dictionary>())
                                     : make<WorldMonsterState>();
    // Zugzaehler (Original 49208-49210, Teil der gespeicherten 209 Bytes).
    // Fehlt der Abschnitt (aeltere Spielstaende), beginnt der Zaehler bei 0 --
    // ein gueltiger Zustand, kein Migrationsschritt (Nr. 69).
    Variant turn_data = world.get("turn_counter"_s, Dictionary());
    state->turn_counter_state =
        is<Dictionary>(turn_data) ? TurnCounterState::from_dictionary(turn_data.to<Dictionary>()) : make<TurnCounterState>();
    state->current_area_id = to_int(locations.get("current_area_id"_s, GameStateData::AREA_OVERWORLD));
    state->previous_area_id = to_int(locations.get("previous_area_id"_s, GameStateData::AREA_OVERWORLD));
    state->player_local_position = _dictionary_to_vector2i(locations.get("player_local_position"_s, dict({{"x"_s, -1}, {"y"_s, -1}})));
    state->is_inside_location = truthy(locations.get("is_inside_location"_s, false));
    Variant dungeon_data = locations.get("dungeon"_s, Dictionary());
    state->dungeon_runtime_state = is<Dictionary>(dungeon_data) && !dungeon_data.to<Dictionary>().is_empty()
                                       ? DungeonRuntimeState::from_dictionary(dungeon_data.to<Dictionary>())
                                       : Ref<DungeonRuntimeState>(nullptr);
}

void SaveGameRestoreService::_restore_flags(Ref<GameStateData> state, Ref<SaveGameData> save_game_data) {
    Dictionary values = save_game_data->flags.get("values"_s, Dictionary()).to<Dictionary>();
    for (Variant flag_id : values.keys()) {
        // Aus der Datei kommt jede Zahl als Kommazahl zurueck, der Katalog
        // kennt nur Ganzzahlen (Nr. 487).
        Variant value = values[flag_id];
        state->game_flag_state->set_value(to_string(flag_id), is<double>(value) ? Variant(to_int(value)) : Variant(value));
    }
}

void SaveGameRestoreService::_restore_quest_items(Ref<GameStateData> state, Ref<SaveGameData> save_game_data) {
    Dictionary amounts = save_game_data->quest_items.get("amounts"_s, Dictionary()).to<Dictionary>();
    for (Variant item_id : amounts.keys()) {
        if (state->quest_item_state->definitions.has(item_id)) {
            state->quest_item_state->amounts.set(item_id, maxi(to_int(amounts[item_id]), 0));
        }
    }
}

void SaveGameRestoreService::_restore_quests(Ref<GameStateData> state, Ref<SaveGameData> save_game_data) {
    state->quest_state_service->completed = _to_dictionary(save_game_data->quests.get("completed"_s, Dictionary()));
    state->quest_state_service->current_steps = _to_dictionary(save_game_data->quests.get("current_steps"_s, Dictionary()));
}

Vector2i SaveGameRestoreService::_dictionary_to_vector2i(Variant value) {
    if (!is<Dictionary>(value)) {
        return Vector2i::ZERO;
    }
    Dictionary data = value.to<Dictionary>();
    return Vector2i(to_int(data.get("x"_s, 0)), to_int(data.get("y"_s, 0)));
}

Int SaveGameRestoreService::_travel_mode_from_string(String value) {
    if (value == "mounted"_s) {
        return WorldTileTypes::TravelMode::MOUNTED;
    } else if (value == "ship"_s) {
        return WorldTileTypes::TravelMode::SHIP;
    } else if (value == "flight"_s) {
        return WorldTileTypes::TravelMode::FLIGHT;
    }
    return WorldTileTypes::TravelMode::FOOT;
}

Array SaveGameRestoreService::_to_array(Variant value) {
    return is<Array>(value) ? value.to<Array>().duplicate(true) : Array();
}

Dictionary SaveGameRestoreService::_to_dictionary(Variant value) {
    return is<Dictionary>(value) ? value.to<Dictionary>().duplicate(true) : Dictionary();
}

TypedArray<Int> SaveGameRestoreService::_to_int_array(Variant value) {
    TypedArray<Int> result;
    if (is<Array>(value)) {
        for (Variant entry : each<Variant>(value)) {
            result.append(to_int(entry));
        }
    }
    return result;
}

static const ClassBinder<SaveGameRestoreService> binder_SaveGameRestoreService(
    "SaveGameRestoreService", "res://scripts/savegame/save_game_restore_service.gd",
    [](ClassInfo& c) { c.field("last_result", &SaveGameRestoreService::last_result); });

}  // namespace ddd
