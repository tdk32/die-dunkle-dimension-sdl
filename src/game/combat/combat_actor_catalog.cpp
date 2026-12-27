#include "game/combat/combat_actor_catalog.h"

namespace ddd {

Dictionary& CombatActorCatalog::_data_cache() {
    static Dictionary value = Dictionary();
    return value;
}

Dictionary CombatActorCatalog::load_data(String data_file_path) {
    if (!FileAccess::file_exists(data_file_path)) {
        push_error("CombatActorCatalog: Datendatei nicht gefunden: %s"_s % data_file_path);
        return Dictionary();
    }
    Int modified = FileAccess::get_modified_time(data_file_path);
    Dictionary cached = _data_cache().get(data_file_path, Dictionary()).to<Dictionary>();
    if (!cached.is_empty() && to_int(cached["modified"_s]) == modified) {
        return cached["data"_s].to<Dictionary>();
    }
    Ref<FileAccess> file = FileAccess::open(data_file_path, FileAccess::READ);
    if (file == nullptr) {
        push_error("CombatActorCatalog: Datendatei konnte nicht geoeffnet werden: %s"_s % data_file_path);
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (typeof_(parsed) != TYPE_DICTIONARY || !truthy(invoke(parsed, "has"_s, "actors"_s))) {
        push_error("CombatActorCatalog: Ungueltiges JSON-Format in %s"_s % data_file_path);
        return Dictionary();
    }
    _data_cache().set(data_file_path, dict({{"modified"_s, modified}, {"data"_s, parsed}}));
    return parsed.to<Dictionary>();
}

// Liefert den Akteur-Datensatz fuer eine actor_id oder ein leeres
// Dictionary bei unbekannter ID (sicherer Fehlerfall, siehe Klassendoku).
Dictionary CombatActorCatalog::get_actor_by_id(String actor_id, String data_file_path) {
    Dictionary data = load_data(data_file_path);
    for (Variant actor : each<Variant>(data.get("actors"_s, Array()))) {
        if (to_string(invoke(actor, "get"_s, "actor_id"_s, ""_s)) == actor_id) {
            return actor.to<Dictionary>();
        }
    }
    push_error("CombatActorCatalog: Unbekannte actor_id: %s"_s % actor_id);
    return Dictionary();
}

// Liefert den Akteur-Datensatz fuer eine Original-Grafik-ID (Tile 26-69)
// oder ein leeres Dictionary, wenn keine solche Grafik existiert.
Dictionary CombatActorCatalog::get_actor_by_graphic_id(Int graphic_id, String data_file_path) {
    Dictionary data = load_data(data_file_path);
    for (Variant actor : each<Variant>(data.get("actors"_s, Array()))) {
        Variant actor_graphic_id = invoke(actor, "get"_s, "original_graphic_id"_s);
        if (actor_graphic_id != nullptr && to_int(actor_graphic_id) == graphic_id) {
            return actor.to<Dictionary>();
        }
    }
    push_error("CombatActorCatalog: Unbekannte Grafik-ID: %d"_s % graphic_id);
    return Dictionary();
}

// Liefert den Akteur-Datensatz, den die Aussenwelt-Begegnung project_name
// (z.B. "Moorleichen", "Seeschlange", siehe WorldEnemyCatalog) im Kampf
// verwenden soll. Fuer eine nicht sicher identifizierte Grafik wird der
// als solcher gekennzeichnete Debug-Platzhalter geliefert -- niemals eine
// andere echte Monstergrafik als Ersatz (siehe Klassendoku).
Dictionary CombatActorCatalog::get_actor_for_project_encounter(String project_name, String data_file_path) {
    Dictionary data = load_data(data_file_path);
    Variant mapping;
    for (Variant entry : each<Variant>(data.get("project_encounter_mapping"_s, Array()))) {
        if (to_string(invoke(entry, "get"_s, "project_name"_s, ""_s)) == project_name) {
            mapping = entry;
            break;
        }
    }
    if (mapping == nullptr) {
        push_error("CombatActorCatalog: Keine Kampfgrafik-Zuordnung fuer Begegnung '%s' bekannt."_s % project_name);
        return Dictionary();
    }
    Variant graphic_id = invoke(mapping, "get"_s, "graphic_id"_s);
    if (graphic_id == nullptr) {
        return get_actor_by_id(PLACEHOLDER_ACTOR_ID, data_file_path);
    }
    return get_actor_by_graphic_id(to_int(graphic_id), data_file_path);
}

Dictionary CombatActorCatalog::get_player_actor(bool is_down, String data_file_path) {
    return get_actor_by_id(is_down ? PLAYER_DOWN_ACTOR_ID : PLAYER_FOOT_ACTOR_ID, data_file_path);
}

// Liefert den rohen project_encounter_mapping-Eintrag zu project_name (siehe
// combat_actors.json) oder ein leeres Dictionary bei unbekanntem Namen.
// Anders als get_actor_for_project_encounter() ohne push_error -- Aufrufer
// wie CombatMapLoader werten ein fehlendes Mapping als legitimes "keine
// eigene Kampfwerttabellen-ID fuer diese Begegnung bekannt", nicht als
// Fehlerfall (siehe CombatMapLoader._resolved_own_movement_type()).
Dictionary CombatActorCatalog::get_project_encounter_mapping(String project_name, String data_file_path) {
    Dictionary data = load_data(data_file_path);
    for (Variant entry : each<Variant>(data.get("project_encounter_mapping"_s, Array()))) {
        if (to_string(invoke(entry, "get"_s, "project_name"_s, ""_s)) == project_name) {
            return entry.to<Dictionary>();
        }
    }
    return Dictionary();
}

Int CombatActorCatalog::get_atlas_x_for_actor_id(String actor_id, String data_file_path) {
    Dictionary actor = get_actor_by_id(actor_id, data_file_path);
    if (actor.is_empty()) {
        return -1;
    }
    return to_int(actor["atlas_position"_s]["x"_s]);
}

// Baut das Kampfakteur-TileSet aus dem Original-Atlas (Player, 38
// Monstergrafiken, ein Debug-Platzhalter). tile_size muss zur in
// combat_actors.json dokumentierten Tilegroesse passen (16x16).
Ref<TileSet> CombatActorCatalog::build_tileset(Int tile_size, String atlas_path, String data_file_path) {
    Dictionary data = load_data(data_file_path);
    if (data.is_empty()) {
        return nullptr;
    }
    if (!ResourceLoader::exists(atlas_path)) {
        push_error("CombatActorCatalog: Kampfakteur-Atlas fehlt: %s"_s % atlas_path);
        return nullptr;
    }
    Ref<Texture2D> texture = cast<Texture2D>(load(atlas_path));
    if (texture == nullptr) {
        push_error("CombatActorCatalog: Kampfakteur-Atlas konnte nicht geladen werden: %s"_s % atlas_path);
        return nullptr;
    }
    Int actor_count = to_int(data.get("actor_count"_s, 0));
    Vector2 texture_size = texture->get_size();
    Vector2i expected_size = Vector2i(actor_count * tile_size, tile_size);
    if (Vector2i(Int(texture_size.x), Int(texture_size.y)) != expected_size) {
        push_error("CombatActorCatalog: Kampfakteur-Atlas hat Groesse %s, erwartet %s."_s % array({texture_size, expected_size}));
        return nullptr;
    }
    Ref<TileSetAtlasSource> atlas_source = make<TileSetAtlasSource>();
    atlas_source->texture = texture;
    atlas_source->texture_region_size = Vector2i(tile_size, tile_size);
    for (Variant actor : each<Variant>(data.get("actors"_s, Array()))) {
        Vector2i atlas_position = Vector2i(to_int(actor["atlas_position"_s]["x"_s]), to_int(actor["atlas_position"_s]["y"_s]));
        atlas_source->create_tile(atlas_position);
    }
    Ref<TileSet> tile_set = make<TileSet>();
    tile_set->tile_size = Vector2i(tile_size, tile_size);
    tile_set->add_source(atlas_source, SOURCE_ID);
    return tile_set;
}

static const ClassBinder<CombatActorCatalog> binder_CombatActorCatalog(
    "CombatActorCatalog", "res://scripts/combat/combat_actor_catalog.gd", [](ClassInfo&) {

    });

}  // namespace ddd
