#include "game/combat/combat_tileset_builder.h"

namespace ddd {

const Dictionary& CombatTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS() {
    static const Dictionary value = dict({{0, 16}, {1, 8}, {2, 8}, {10, 8}});
    return value;
}

Dictionary& CombatTilesetBuilder::_data_cache() {
    static Dictionary value = Dictionary();
    return value;
}

// Laedt combat_tiles.json. Liefert bei fehlender/ungueltiger Datei ein
// leeres Dictionary statt eines Absturzes (siehe WorldEnemyCatalog.build()
// fuer dasselbe Muster).
Dictionary CombatTilesetBuilder::load_data(String data_file_path) {
    if (!FileAccess::file_exists(data_file_path)) {
        push_error("CombatTilesetBuilder: Datendatei nicht gefunden: %s"_s % data_file_path);
        return Dictionary();
    }
    Int modified = FileAccess::get_modified_time(data_file_path);
    Dictionary cached = _data_cache().get(data_file_path, Dictionary()).to<Dictionary>();
    if (!cached.is_empty() && to_int(cached["modified"_s]) == modified) {
        return cached["data"_s].to<Dictionary>();
    }
    Ref<FileAccess> file = FileAccess::open(data_file_path, FileAccess::READ);
    if (file == nullptr) {
        push_error("CombatTilesetBuilder: Datendatei konnte nicht geoeffnet werden: %s"_s % data_file_path);
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (typeof_(parsed) != TYPE_DICTIONARY || !truthy(invoke(parsed, "has"_s, "tiles"_s))) {
        push_error("CombatTilesetBuilder: Ungueltiges JSON-Format in %s"_s % data_file_path);
        return Dictionary();
    }
    _data_cache().set(data_file_path, dict({{"modified"_s, modified}, {"data"_s, parsed}}));
    return parsed.to<Dictionary>();
}

// Liefert die Metadaten fuer eine Original-Tile-ID oder ein leeres
// Dictionary, wenn die ID nicht im Kampf-Tileset gefuehrt wird (sicherer
// Fehlerfall statt einer falschen Ersatzgrafik).
Dictionary CombatTilesetBuilder::get_tile_metadata(Int original_tile_id, String data_file_path) {
    Dictionary data = load_data(data_file_path);
    for (Variant tile : each<Variant>(data.get("tiles"_s, Array()))) {
        if (to_int(invoke(tile, "get"_s, "original_tile_id"_s, -1)) == original_tile_id) {
            return tile.to<Dictionary>();
        }
    }
    push_error("CombatTilesetBuilder: Unbekannte Kampf-Tile-ID: %d"_s % original_tile_id);
    return Dictionary();
}

Int CombatTilesetBuilder::get_atlas_x_for_original_tile_id(Int original_tile_id, String data_file_path) {
    Dictionary tile = get_tile_metadata(original_tile_id, data_file_path);
    if (tile.is_empty()) {
        return -1;
    }
    return to_int(tile["atlas_position"_s]["x"_s]);
}

// Atlasposition einer Marker-FARBVARIANTE (DDD-Quellcode.bas Z. 111-113:
// dasselbe Markerzeichen, nur mit umgepokter Vordergrundfarbe je gefuehrter
// Waffe -- siehe tools/extract_combat_tiles.py::MARKER_COLOR_VARIANTS).
// Faellt auf die Standardfarbvariante zurueck, wenn `color_index` nicht als
// eigene Kachel vorliegt -- ein unbekannter Farbwert darf nie zu einer
// fehlenden Grafik fuehren.
Int CombatTilesetBuilder::get_atlas_x_for_marker_color(Int original_tile_id, Int color_index, String data_file_path) {
    Dictionary data = load_data(data_file_path);
    for (Variant tile : each<Variant>(data.get("tiles"_s, Array()))) {
        if (to_int(invoke(tile, "get"_s, "original_tile_id"_s, -1)) != original_tile_id) {
            continue;
        }
        if (to_int(invoke(tile, "get"_s, "foreground_color_index"_s, -1)) == color_index) {
            return to_int(tile["atlas_position"_s]["x"_s]);
        }
    }
    return get_atlas_x_for_original_tile_id(original_tile_id, data_file_path);
}

// Original-Tile-IDs, die eine Geschossbahn stoppen (siehe
// docs/combat_message_flow_analysis.md Abschnitt 11, DDD-Quellcode.bas
// Z. 117/181). Datengetrieben aus combat_tiles.json -- die IDs stehen
// bewusst NICHT im Code, damit Zeichencode-Korrekturen nur an einer Stelle
// (dem Extraktionstool) gepflegt werden muessen.
TypedArray<Int> CombatTilesetBuilder::get_projectile_blocking_tile_ids(bool for_player, String data_file_path) {
    String key = for_player ? "blocks_player_projectile"_s : "blocks_enemy_projectile"_s;
    TypedArray<Int> blocking;
    Dictionary data = load_data(data_file_path);
    for (Variant tile : each<Variant>(data.get("tiles"_s, Array()))) {
        if (truthy(invoke(tile, "get"_s, key, false))) {
            Int tile_id = to_int(invoke(tile, "get"_s, "original_tile_id"_s, -1));
            if (tile_id >= 0 && !blocking.has(tile_id)) {
                blocking.append(tile_id);
            }
        }
    }
    return blocking;
}

// Baut das Kampf-TileSet aus dem Original-Atlas. tile_size muss zur in
// combat_tiles.json dokumentierten Tilegroesse passen (16x16, siehe
// Analyse Abschnitt 3).
Ref<TileSet> CombatTilesetBuilder::build_tileset(Int tile_size, String atlas_path, String data_file_path) {
    Dictionary data = load_data(data_file_path);
    if (data.is_empty()) {
        return nullptr;
    }
    if (!ResourceLoader::exists(atlas_path)) {
        push_error("CombatTilesetBuilder: Kampf-Tile-Atlas fehlt: %s"_s % atlas_path);
        return nullptr;
    }
    Ref<Texture2D> texture = cast<Texture2D>(load(atlas_path));
    if (texture == nullptr) {
        push_error("CombatTilesetBuilder: Kampf-Tile-Atlas konnte nicht geladen werden: %s"_s % atlas_path);
        return nullptr;
    }
    Int tile_count = to_int(data.get("tile_count"_s, 0));
    // Atlashoehe = groesste Framezahl unter den animierten Kacheln (siehe
    // ANIMATED_TILE_FRAME_COUNTS) -- Zeile 0 bleibt dabei exakt der
    // urspruengliche Einzelbild-Atlas, zusaetzliche Zeilen darunter sind die
    // Wasser-/Lava-Animationsframes (identisches Muster zu MapTilesetBuilder).
    Int max_frame_rows = 1;
    for (Variant frame_count : ANIMATED_TILE_FRAME_COUNTS().values()) {
        max_frame_rows = maxi(max_frame_rows, to_int(frame_count));
    }
    Vector2 texture_size = texture->get_size();
    Vector2i expected_size = Vector2i(tile_count * tile_size, max_frame_rows * tile_size);
    if (Vector2i(Int(texture_size.x), Int(texture_size.y)) != expected_size) {
        push_error("CombatTilesetBuilder: Kampf-Tile-Atlas hat Groesse %s, erwartet %s."_s % array({texture_size, expected_size}));
        return nullptr;
    }
    Ref<TileSetAtlasSource> atlas_source = make<TileSetAtlasSource>();
    atlas_source->texture = texture;
    atlas_source->texture_region_size = Vector2i(tile_size, tile_size);
    for (Variant tile : each<Variant>(data.get("tiles"_s, Array()))) {
        Vector2i atlas_position = Vector2i(to_int(tile["atlas_position"_s]["x"_s]), to_int(tile["atlas_position"_s]["y"_s]));
        atlas_source->create_tile(atlas_position);
        Int original_tile_id = to_int(invoke(tile, "get"_s, "original_tile_id"_s, -1));
        if (ANIMATED_TILE_FRAME_COUNTS().has(original_tile_id)) {
            Int frame_count = ANIMATED_TILE_FRAME_COUNTS()[original_tile_id].to<Int>();
            // Spalten=1 -> Frames werden vertikal (nach unten) angeordnet,
            // passend zur Atlaslayout-Erweiterung in zusaetzlichen Zeilen.
            atlas_source->set_tile_animation_columns(atlas_position, 1);
            atlas_source->set_tile_animation_frames_count(atlas_position, frame_count);
            // Frame-Dauer explizit je Frame gesetzt statt ueber
            // set_tile_animation_speed() zu skalieren -- vermeidet jede
            // Annahme ueber die Default-Framedauer der Engine.
            for (Int frame_index = 0, frame_index_end = frame_count; frame_index < frame_index_end; ++frame_index) {
                atlas_source->set_tile_animation_frame_duration(atlas_position, frame_index, ANIMATION_FRAME_DURATION_SECONDS);
            }
        }
    }
    Ref<TileSet> tile_set = make<TileSet>();
    tile_set->tile_size = Vector2i(tile_size, tile_size);
    tile_set->add_source(atlas_source, SOURCE_ID);
    return tile_set;
}

static const ClassBinder<CombatTilesetBuilder> binder_CombatTilesetBuilder(
    "CombatTilesetBuilder", "res://scripts/combat/combat_tileset_builder.gd", [](ClassInfo&) {

    });

}  // namespace ddd
