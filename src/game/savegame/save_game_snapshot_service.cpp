#include "game/savegame/save_game_snapshot_service.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/map/world_tile_types.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"
#include "game/quests/quest_state_service.h"
#include "game/savegame/save_game_data.h"
#include "game/world/travel_state.h"
#include "game/world/turn_counter_state.h"
#include "game/world/world_monster_state.h"

namespace ddd {

Ref<SaveGameData> SaveGameSnapshotService::create_snapshot(
    Ref<GameStateData> game_state_data, Ref<CharacterData> character_data, Int slot_id) {
    Ref<SaveGameData> save = make<SaveGameData>();
    String timestamp = Time::get_datetime_string_from_system(true, true);
    save->slot_id = slot_id;
    save->created_at = timestamp;
    save->updated_at = timestamp;
    if (character_data != nullptr) {
        save->character = _character_to_dictionary(character_data);
        save->inventory = _inventory_to_dictionary(character_data);
        save->magic = _magic_to_dictionary(character_data);
    }
    if (game_state_data != nullptr) {
        save->world = _world_to_dictionary(game_state_data);
        save->locations = _locations_to_dictionary(game_state_data);
        save->flags = dict({{"values"_s, _copy_dictionary(game_state_data->game_flag_state->snapshot())}});
        save->quest_items = dict({{"amounts"_s, _copy_dictionary(game_state_data->quest_item_state->amounts)}});
        save->quests = dict(
            {{"completed"_s, _copy_dictionary(game_state_data->quest_state_service->completed)},
             {"current_steps"_s, _copy_dictionary(game_state_data->quest_state_service->current_steps)}});
        // Bewusst immer leer. Der einzige bisherige Erzeuger war der
        // BANNBRECHER -- und dessen Wirkung ist im Original NICHT dauerhaft:
        // `ddd.konj.prg` Z. 60 laedt bei jedem Ortswechsel `DDD.MAP<X>` neu
        // nach `$1800`, und der Originalspielstand (`twna` Z. 462) schreibt
        // nur 209 Bytes ab `$C000`, also keine Kartendaten. Live gemessen,
        // siehe docs/bannbrecher_persistence_measurement.md. Der Abschnitt
        // bleibt im Format v1 erhalten, weil er der Platz fuer eine kuenftige,
        // tatsaechlich dauerhafte Kartenmutation ist.
        save->map_mutations = dict({{"applied"_s, TypedArray<Dictionary>()}});
    }
    save->metadata = dict(
        {{"source"_s, "runtime_snapshot"_s},
         {"has_active_combat"_s, game_state_data != nullptr ? game_state_data->has_active_combat() : false}});
    return save;
}

Dictionary SaveGameSnapshotService::_character_to_dictionary(Ref<CharacterData> character) {
    return dict(
        {{"name"_s, character->character_name},
         {"gender"_s, character->gender},
         {"difficulty"_s, character->difficulty},
         {"attributes"_s, dict(
                              {{"strength"_s, character->strength},
                               {"dexterity"_s, character->dexterity},
                               {"intelligence"_s, character->intelligence},
                               {"charisma"_s, character->charisma}})},
         {"combat"_s, dict({{"attack"_s, character->attack}, {"defense"_s, character->defense}})},
         {"progression"_s, dict({{"level"_s, character->level}, {"experience"_s, character->experience}})},
         {"vitals"_s, dict(
                          {{"vitality"_s, character->vitality},
                           {"vitality_max"_s, character->vitality_max},
                           {"astral_energy"_s, character->astral_energy},
                           {"astral_energy_max"_s, character->astral_energy_max}})},
         {"conditions"_s, dict(
                              {{"poison_level"_s, character->poison_level},
                               {"stunned"_s, character->stunned},
                               {"stun_turns_remaining"_s, character->stun_turns_remaining},
                               {"active_effects"_s, character->active_effects.duplicate(true)},
                               {"active_effect_turns"_s, _copy_dictionary(character->active_effect_turns)}})},
         {"training"_s, dict(
                            {{"pending_combat_training_points"_s, character->pending_combat_training_points},
                             {"pending_attribute_training_points"_s, character->pending_attribute_training_points}})}});
}

Dictionary SaveGameSnapshotService::_inventory_to_dictionary(Ref<CharacterData> character) {
    return dict(
        {{"gold"_s, character->gold},
         {"food"_s, character->food},
         {"equipment"_s, dict(
                             {{"weapon_id"_s, character->equipped_weapon_id},
                              {"armor_id"_s, character->equipped_armor_id},
                              {"shield_id"_s, character->equipped_shield_id}})},
         {"owned_weapon_ids"_s, character->owned_weapon_ids.duplicate(true)},
         {"owned_armor_ids"_s, character->owned_armor_ids.duplicate(true)},
         {"owned_shield_ids"_s, character->owned_shield_ids.duplicate(true)}});
}

Dictionary SaveGameSnapshotService::_magic_to_dictionary(Ref<CharacterData> character) {
    return dict(
        {{"known_spell_ids"_s, character->known_spell_ids.duplicate(true)},
         {"ingredient_quantities"_s, character->ingredient_quantities.duplicate(true)},
         {"astral_energy"_s, character->astral_energy},
         {"astral_energy_max"_s, character->astral_energy_max},
         {"active_effects"_s, character->active_effects.duplicate(true)},
         {"active_effect_turns"_s, _copy_dictionary(character->active_effect_turns)}});
}

Dictionary SaveGameSnapshotService::_world_to_dictionary(Ref<GameStateData> game_state) {
    Dictionary data = dict(
        {{"player_map_position"_s, _vector2i_to_dictionary(game_state->player_map_position)},
         {"saved_world_position"_s, _vector2i_to_dictionary(game_state->saved_world_position)},
         {"travel_mode"_s, _travel_mode_to_string(game_state->get_travel_mode())},
         {"mount"_s, dict({{"mode"_s, game_state->travel_state->mode}, {"gallop_active"_s, game_state->travel_state->gallop_active}})},
         {"has_started_new_game"_s, game_state->has_started_new_game}});
    // Wandernde Weltkarten-Gegner (siehe
    // docs/world_map_monster_pursuit_analysis.md). Im Original ebenfalls Teil
    // des Spielstands (BASIC Z. 612 speichert $C000 + 209 Byte, worin die
    // Slot-Arrays liegen) -- ein geladener Spielstand hat also dieselben
    // Verfolger wie beim Speichern.
    if (game_state->world_monster_state != nullptr) {
        data.set("monsters"_s, game_state->world_monster_state->to_dict());
    }
    // Abgestellte Fahrzeuge (siehe TravelState, Original 49156+J/49160+J).
    // `travel_mode` oben bleibt die fuehrende Angabe zur aktuellen
    // Fortbewegungsart -- hier stehen nur die Standorte der Fahrzeuge, auf
    // denen der Spieler gerade NICHT sitzt.
    if (game_state->travel_state != nullptr) {
        data.set("vehicle_positions"_s, game_state->travel_state->to_dictionary().get("vehicle_positions"_s, Dictionary()));
    }
    // Zugzaehler (Original 49208-49210). Ebenfalls Teil des gespeicherten
    // Blocks: `twna` Z. 462 schreibt `$C000` + 209 Byte, 49208 liegt bei
    // Offset 56 mitten darin -- ein geladener Spielstand setzt den
    // Nahrungstakt also dort fort, wo er beim Speichern stand (Nr. 69).
    if (game_state->turn_counter_state != nullptr) {
        data.set("turn_counter"_s, game_state->turn_counter_state->to_dictionary());
    }
    return data;
}

Dictionary SaveGameSnapshotService::_locations_to_dictionary(Ref<GameStateData> game_state) {
    Dictionary data = dict(
        {{"current_area_id"_s, game_state->current_area_id},
         {"previous_area_id"_s, game_state->previous_area_id},
         {"player_local_position"_s, _vector2i_to_dictionary(game_state->player_local_position)},
         {"is_inside_location"_s, game_state->is_inside_location}});
    // Ego-3D-Dungeon-Laufzeitzustand (Save/Load-Grundgeruest, siehe
    // docs/dungeon3d_architecture.md) -- nur gesetzt, solange eine Dungeon-
    // Sitzung aktiv ist. Rein serialisierbar (DungeonRuntimeState.to_dictionary()).
    if (game_state->dungeon_runtime_state != nullptr) {
        data.set("dungeon"_s, game_state->dungeon_runtime_state->to_dictionary());
    }
    return data;
}

Dictionary SaveGameSnapshotService::_vector2i_to_dictionary(Vector2i value) {
    return dict({{"x"_s, value.x}, {"y"_s, value.y}});
}

String SaveGameSnapshotService::_travel_mode_to_string(Int mode) {
    switch (mode) {
        case WorldTileTypes::TravelMode::FOOT: {
            return "foot"_s;
        }
        case WorldTileTypes::TravelMode::MOUNTED: {
            return "mounted"_s;
        }
        case WorldTileTypes::TravelMode::SHIP: {
            return "ship"_s;
        }
        case WorldTileTypes::TravelMode::FLIGHT: {
            return "flight"_s;
        }
    }
    return "foot"_s;
}

Dictionary SaveGameSnapshotService::_copy_dictionary(Dictionary value) {
    return value.duplicate(true);
}

static const ClassBinder<SaveGameSnapshotService> binder_SaveGameSnapshotService(
    "SaveGameSnapshotService", "res://scripts/savegame/save_game_snapshot_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
