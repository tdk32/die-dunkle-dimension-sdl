#include "platform/replay.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <vector>

#include "game/autoloads.h"
#include "game/character/character_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/locations/location_registry.h"
#include "game/quests/quest_item_state.h"
#include "game/savegame/save_game_operation_result.h"
#include "game/savegame/save_game_repository.h"
#include "game/savegame/save_game_snapshot_service.h"
#include "game/world/travel_state.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

namespace {

constexpr double FRAME = 1.0 / 60.0;
constexpr double SOUND_RATE = 44100.0;

void send_key(const std::string& name, bool pressed) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->pressed = pressed;
    event->keycode = event->physical_keycode = OS::find_keycode_from_string(String(name));
    event->unicode = event->keycode < 256 ? event->keycode : 0;
    if (event->keycode >= KEY_A && event->keycode <= KEY_Z)
        event->unicode += 32;
    Input::parse_input_event(event);
}

// Gibt allen Zufallsquellen im Baum denselben Anfang.
void seed_all(const Ref<Node>& node, Int seed) {
    if (const auto* property = node->get_class_info()->find_property("_rng"))
        if (const Ref<RandomNumberGenerator> random = cast<RandomNumberGenerator>(property->get(&*node)))
            random->set_seed(seed);
    for (const Ref<Node>& child : node->children())
        seed_all(child, seed);
}

// JSON kennt nur Kommazahlen: ganze werden Ganzzahlen, {"x", "y"} wird ein Feld der Karte.
Variant plain(const Variant& value) {
    if (value.type() == TYPE_FLOAT && convert<double>(value) == std::floor(convert<double>(value)))
        return Int(convert<double>(value));
    if (const Array* list = value.peek<Array>()) {
        Array out;
        for (Int i = 0; i < list->size(); ++i)
            out.append(plain((*list)[i]));
        return out;
    }
    if (const Dictionary* entry = value.peek<Dictionary>(); entry && entry->has("x"_s))
        return Vector2i(convert<Int>(entry->get("x"_s)), convert<Int>(entry->get("y"_s)));
    return value;
}

// Zerlegt `character.gold` in den Teil des Spielzustands und den Namen darin.
std::pair<Ref<Object>, String> state_part(const String& path) {
    const PackedStringArray parts = path.split("."_s);
    const String owner = parts.size() > 1 ? parts[0] : String();
    const String name = parts[parts.size() - 1];
    if (owner == "dungeon_runtime_state"_s)
        return {GameState()->dungeon_runtime_state, name};
    if (owner == "travel_state"_s)
        return {GameState()->travel_state, name};
    if (owner == "quest_item_state"_s)
        return {GameState()->quest_item_state, name};
    return {owner.is_empty() ? Ref<Object>(GameState()) : cast<Object>(GameState()->get(owner)), name};
}

void call_state(const String& path, const Array& arguments) {
    if (path == "travel_state.acquire_vehicle"_s) {
        GameState()->travel_state->acquire_vehicle(convert<Int>(arguments[0]), convert<Vector2i>(arguments[1]));
        return;
    }
    const auto [owner, name] = state_part(path);
    owner->callv(name, arguments);
}

// Setzt einen Wert des Spielzustands, etwa `character.gold 500`. Felder werden an Ort und Stelle gefuellt, sie behalten ihre Art.
void set_by_name(const String& path, const Variant& value) {
    const auto [owner, name] = state_part(path);
    if (!owner || !owner->get_class_info()->find_property(name.utf8()))
        throw std::runtime_error("Wiedergabe: " + path.utf8() + " ist nicht unter diesem Namen angemeldet");
    const Variant old = owner->get(name);
    if (old.type() != TYPE_ARRAY) {
        owner->set(name, value);
        return;
    }
    invoke(old, "clear"_s);
    const Array entries = convert<Array>(value);
    for (Int i = 0; i < entries.size(); ++i)
        invoke(old, "append"_s, entries[i]);
}

void set_state(const String& path, const Variant& value) {
    // Diese Felder spricht das Spiel nirgends ueber ihren Namen an; sie sind deshalb nicht unter ihm angemeldet.
    const auto number = [&] { return convert<Int>(value); };
    const auto dungeon = GameState()->dungeon_runtime_state;
    if (path == "dungeon_runtime_state.level_index"_s)
        dungeon->level_index = number();
    else if (path == "dungeon_runtime_state.row"_s)
        dungeon->row = number();
    else if (path == "dungeon_runtime_state.col"_s)
        dungeon->col = number();
    else if (path == "dungeon_runtime_state.facing"_s)
        dungeon->facing = number();
    else if (path == "dungeon_runtime_state.light_source"_s)
        dungeon->light_source = number();
    else if (path == "dungeon_runtime_state.light_remaining"_s)
        dungeon->light_remaining = number();
    else if (path == "travel_state.mode"_s)
        GameState()->travel_state->mode = number();
    else if (path == "character.equipped_armor_id"_s)
        GameState()->character->equipped_armor_id = number();
    else if (path == "quest_item_state.amounts"_s)
        GameState()->quest_item_state->amounts = convert<Dictionary>(value);
    else
        set_by_name(path, value);
}

} // namespace

int run_replay(const std::string& script, const std::string& output) {
    std::ifstream file(script);
    const Ref<SceneTree> tree = main_tree();
    std::string line;
    Int frame = 0;
    // Der Ton laeuft bildgenau mit und landet als Rohdatei neben den Bildern (44100 Hz, stereo, float).
    std::ofstream sounds(output + "/ton.raw", std::ios::binary);
    std::vector<float> sound(std::size_t(SOUND_RATE * FRAME) * 2);
    const auto frames = [&](int count) {
        for (int i = 0; i < count; ++i) {
            Time::fixed_usec = ++frame * 1'000'000 / 60;
            tree->advance(FRAME);
            mix_audio(sound.data(), sound.size() / 2, SOUND_RATE);
            sounds.write(reinterpret_cast<const char*>(sound.data()), std::streamsize(sound.size() * sizeof(float)));
        }
    };
    // Godot fuehrt die Befehle mitten im Bild aus und wechselt die Szene noch an dessen Ende.
    const auto change_scene = [&](const String& path) {
        tree->change_scene_to_file(path);
        tree->flush_scene_change();
    };
    while (std::getline(file, line)) {
        std::istringstream words(line);
        std::string order, value;
        words >> order >> value;
        if (order == "wait") {
            frames(std::stoi(value));
        } else if (order == "key") {
            send_key(value, true);
            frames(2);
            send_key(value, false);
            frames(1);
        } else if (order == "scene") {
            change_scene(String(value));
        } else if (order == "newgame") {
            GameState()->reset_for_tests();
            GameState()->begin_new_game();
        } else if (order == "world") {
            Int y = 0;
            words >> y;
            GameState()->player_map_position = Vector2i(std::stoll(value), y);
            change_scene("res://scenes/map/world_map.tscn"_s);
        } else if (order == "enter") {
            Vector2i at;
            Int x = 0, y = 0;
            words >> x >> y;
            at = Vector2i(x, y);
            GameState()->player_map_position = at;
            const auto found = LocationRegistry::lookup(std::stoll(value), at);
            GameState()->enter_location(found->area_id, found->local_start_position);
            change_scene(found->scene_path);
        } else if (order == "place") {
            // Ort und Feld darin unmittelbar: Gebiet, Szene, Feld
            std::string scene;
            Int x = 0, y = 0;
            words >> scene >> x >> y;
            GameState()->enter_location(std::stoll(value), Vector2i(x, y));
            change_scene(String(scene));
        } else if (order == "set" || order == "call") {
            std::string rest;
            std::getline(words >> std::ws, rest);
            const Variant data = plain(JSON::parse_string(String(rest)));
            order == "set" ? set_state(String(value), data) : call_state(String(value), convert<Array>(data));
        } else if (order == "fight") {
            const Ref<WorldEncounterData> encounter = make<WorldEncounterData>("vergleich"_s);
            const Dictionary wanted = convert<Dictionary>(JSON::parse_string(String(line.substr(6))));
            const auto number = [&](const char* key) { return convert<Int>(plain(wanted.get(String(key)))); };
            encounter->enemy_original_id = number("enemy_original_id");
            encounter->enemy_name = convert<String>(wanted.get("enemy_name"_s));
            encounter->enemy_count = number("enemy_count");
            encounter->terrain_id = number("terrain_id");
            encounter->world_position = convert<Vector2i>(plain(wanted.get("world_position"_s)));
            encounter->player_level = number("player_level");
            encounter->travel_mode = number("travel_mode");
            encounter->world_monster_index = number("world_monster_index");
            encounter->return_scene = "res://scenes/map/world_map.tscn"_s;
            GameState()->begin_encounter(encounter);
            change_scene("res://scenes/combat/combat_field.tscn"_s);
        } else if (order == "save") {
            const auto snapshot = make<SaveGameSnapshotService>()->create_snapshot(GameState(), GameState()->character, std::stoll(value));
            const bool saved = make<SaveGameRepository>(String(output))->save(snapshot)->success;
            std::printf("gespeichert %s\n", saved ? "true" : "false");
        } else if (order == "seed") {
            seed_all(tree->root, std::stoll(value));
        } else if (order == "shot") {
            tree->root->render()->save_png(String(output + "/" + value + ".png"));
            std::printf("%s zufall %lld\n", value.c_str(), static_cast<long long>(RandomNumberGenerator::fixed_seed));
        }
    }
    std::printf("Wiedergabe beendet, Skriptfehler: %lld\n", static_cast<long long>(script_error_count()));
    return script_error_count() > 0;
}

} // namespace ddd
