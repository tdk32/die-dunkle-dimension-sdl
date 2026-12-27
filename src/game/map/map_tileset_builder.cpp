#include "game/map/map_tileset_builder.h"

#include "game/map/map_tile_palette.h"

namespace ddd {

const Dictionary& MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS() {
    static const Dictionary value = dict({{0, 16}, {1, 8}, {2, 8}, {10, 8}});
    return value;
}

Ref<TileSet> MapTilesetBuilder::build_tileset(Int tile_size, Int mode) {
    switch (mode) {
        case Mode::ORIGINAL_TILES: {
            return build_original_tileset(tile_size);
        }
        case Mode::DEBUG_COLORS: {
            return build_placeholder_tileset(tile_size);
        }
    }
    push_error("Unbekannter TileSet-Modus: %d"_s % mode);
    return nullptr;
}

Ref<TileSet> MapTilesetBuilder::build_original_tileset(Int tile_size, String atlas_path) {
    if (!ResourceLoader::exists(atlas_path)) {
        push_error("Original-Weltkartenatlas fehlt: %s"_s % atlas_path);
        return nullptr;
    }
    Ref<Texture2D> texture = cast<Texture2D>(load(atlas_path));
    if (texture == nullptr) {
        push_error("Original-Weltkartenatlas konnte nicht geladen werden: %s"_s % atlas_path);
        return nullptr;
    }
    // Atlashoehe = groesste Framezahl unter den animierten Kacheln (siehe
    // ANIMATED_TILE_FRAME_COUNTS) -- Zeile 0 bleibt dabei exakt der
    // urspruengliche Einzelbild-Atlas, zusaetzliche Zeilen darunter sind die
    // Wasser-/Lava-Animationsframes.
    Int max_frame_rows = 1;
    for (Variant frame_count : ANIMATED_TILE_FRAME_COUNTS().values()) {
        max_frame_rows = maxi(max_frame_rows, to_int(frame_count));
    }
    Vector2 texture_size = texture->get_size();
    // Atlasbreite = Gelaendekacheln + Markerkacheln. Bis 2026-08-22 waren es
    // nur die Gelaendekacheln; die Markerspalten kamen mit dem Sumpfgas-,
    // Gift-, Hunger- und Lavamarker dazu.
    Int columns = get_atlas_column_count();
    Vector2i expected_size = Vector2i(columns * tile_size, max_frame_rows * tile_size);
    if (Vector2i(Int(texture_size.x), Int(texture_size.y)) != expected_size) {
        push_error("Original-Weltkartenatlas hat Groesse %s, erwartet %s."_s % array({texture_size, expected_size}));
        return nullptr;
    }
    Ref<TileSetAtlasSource> atlas_source = make<TileSetAtlasSource>();
    atlas_source->texture = texture;
    atlas_source->texture_region_size = Vector2i(tile_size, tile_size);
    for (Int tile_id = 0, tile_id_end = columns; tile_id < tile_id_end; ++tile_id) {
        Vector2i coords = Vector2i(tile_id, 0);
        atlas_source->create_tile(coords);
        if (ANIMATED_TILE_FRAME_COUNTS().has(tile_id)) {
            Int frame_count = ANIMATED_TILE_FRAME_COUNTS()[tile_id].to<Int>();
            // Spalten=1 -> Frames werden vertikal (nach unten) angeordnet,
            // siehe TileSetAtlasSource.set_tile_animation_columns()-Doku --
            // passend zur Atlaslayout-Erweiterung in zusaetzlichen Zeilen.
            atlas_source->set_tile_animation_columns(coords, 1);
            atlas_source->set_tile_animation_frames_count(coords, frame_count);
            // Frame-Dauer explizit je Frame gesetzt (statt ueber
            // set_tile_animation_speed() zu skalieren) -- vermeidet jede
            // Annahme ueber die Default-Framedauer der Engine.
            for (Int frame_index = 0, frame_index_end = frame_count; frame_index < frame_index_end; ++frame_index) {
                atlas_source->set_tile_animation_frame_duration(coords, frame_index, ANIMATION_FRAME_DURATION_SECONDS);
            }
        }
    }
    Ref<TileSet> tile_set = make<TileSet>();
    tile_set->tile_size = Vector2i(tile_size, tile_size);
    tile_set->add_source(atlas_source, SOURCE_ID);
    return tile_set;
}

// Die Kacheldaten des Weltatlas. Gleiche Bauform wie
// CombatTilesetBuilder.load_data() -- ein fehlender oder kaputter Datensatz
// ist ein Fehler, kein stiller Ersatzwert.
Dictionary MapTilesetBuilder::load_tile_data(String data_file_path) {
    if (!FileAccess::file_exists(data_file_path)) {
        push_error("MapTilesetBuilder: Datendatei nicht gefunden: %s"_s % data_file_path);
        return Dictionary();
    }
    Ref<FileAccess> file = FileAccess::open(data_file_path, FileAccess::READ);
    if (file == nullptr) {
        push_error("MapTilesetBuilder: Datendatei konnte nicht geoeffnet werden: %s"_s % data_file_path);
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (typeof_(parsed) != TYPE_DICTIONARY || !truthy(invoke(parsed, "has"_s, "tiles"_s))) {
        push_error("MapTilesetBuilder: Ungueltiges JSON-Format in %s"_s % data_file_path);
        return Dictionary();
    }
    return parsed.to<Dictionary>();
}

// Spaltenzahl des Atlas laut Datendatei; faellt auf die reinen
// Gelaendekacheln zurueck, wenn die Datei fehlt.
Int MapTilesetBuilder::get_atlas_column_count(String data_file_path) {
    Dictionary data = load_tile_data(data_file_path);
    Int columns = to_int(data.get("atlas_columns"_s, 0));
    if (columns > 0) {
        return columns;
    }
    return ORIGINAL_TILE_COUNT;
}

// Atlasspalte des Ereignismarkers in der gewuenschten C64-Farbe. Liefert -1,
// wenn diese Farbvariante nicht extrahiert wurde -- der Aufrufer zeigt dann
// lieber gar keinen Marker als einen falschfarbigen.
Int MapTilesetBuilder::get_marker_atlas_x_for_color(Int color_index, String data_file_path) {
    Dictionary data = load_tile_data(data_file_path);
    for (Variant tile : each<Variant>(data.get("tiles"_s, Array()))) {
        if (!truthy(invoke(tile, "get"_s, "marker"_s, false))) {
            continue;
        }
        if (to_int(invoke(tile, "get"_s, "tile_id"_s, -1)) != MARKER_TILE_ID) {
            continue;
        }
        if (to_int(invoke(tile, "get"_s, "foreground_color_index"_s, -1)) != color_index) {
            continue;
        }
        return to_int(tile["atlas_position"_s]["x"_s]);
    }
    return -1;
}

Ref<TileSet> MapTilesetBuilder::build_actor_tileset(Int tile_size, String atlas_path) {
    if (!ResourceLoader::exists(atlas_path)) {
        push_error("Original-Akteuratlas fehlt: %s"_s % atlas_path);
        return nullptr;
    }
    Ref<Texture2D> texture = cast<Texture2D>(load(atlas_path));
    if (texture == nullptr) {
        push_error("Original-Akteuratlas konnte nicht geladen werden: %s"_s % atlas_path);
        return nullptr;
    }
    Vector2 texture_size = texture->get_size();
    Vector2i expected_size = Vector2i(ACTOR_TILE_COUNT * tile_size, tile_size);
    if (Vector2i(Int(texture_size.x), Int(texture_size.y)) != expected_size) {
        push_error("Original-Akteuratlas hat Groesse %s, erwartet %s."_s % array({texture_size, expected_size}));
        return nullptr;
    }
    Ref<TileSetAtlasSource> atlas_source = make<TileSetAtlasSource>();
    atlas_source->texture = texture;
    atlas_source->texture_region_size = Vector2i(tile_size, tile_size);
    for (Int atlas_x = 0; atlas_x < ACTOR_TILE_COUNT; ++atlas_x) {
        atlas_source->create_tile(Vector2i(atlas_x, 0));
    }
    Ref<TileSet> tile_set = make<TileSet>();
    tile_set->tile_size = Vector2i(tile_size, tile_size);
    tile_set->add_source(atlas_source, SOURCE_ID);
    return tile_set;
}

// Die Kacheldaten des Akteuratlas -- gleiche Bauform wie load_tile_data().
Dictionary MapTilesetBuilder::load_actor_tile_data(String data_file_path) {
    if (!FileAccess::file_exists(data_file_path)) {
        push_error("MapTilesetBuilder: Akteurdatendatei nicht gefunden: %s"_s % data_file_path);
        return Dictionary();
    }
    Ref<FileAccess> file = FileAccess::open(data_file_path, FileAccess::READ);
    if (file == nullptr) {
        push_error("MapTilesetBuilder: Akteurdatendatei nicht lesbar: %s"_s % data_file_path);
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (typeof_(parsed) != TYPE_DICTIONARY || !truthy(invoke(parsed, "has"_s, "actors"_s))) {
        push_error("MapTilesetBuilder: Ungueltiges JSON-Format in %s"_s % data_file_path);
        return Dictionary();
    }
    return parsed.to<Dictionary>();
}

// Atlasspalte einer Akteurgrafik. **Gelesen, nicht gerechnet** (Nr. 285):
// `ACTOR_TILE_IDS` ist im Extraktor anhaengend gefuehrt, 26 liegt deshalb
// HINTER 31. Die frueher hier stehende Differenz `graphic_id - 27` haette
// fuer 26 die Spalte -1 geliefert.
Int MapTilesetBuilder::get_actor_atlas_x_for_graphic_id(Int graphic_id, String data_file_path) {
    Dictionary data = load_actor_tile_data(data_file_path);
    for (Variant actor : each<Variant>(data.get("actors"_s, Array()))) {
        if (to_int(invoke(actor, "get"_s, "graphic_id"_s, -1)) != graphic_id) {
            continue;
        }
        return to_int(actor["atlas_position"_s]["x"_s]);
    }
    push_error("Unbekannte Aussenwelt-Akteur-Grafik-ID: %d"_s % graphic_id);
    return 0;
}

// Atlas der 38 wandernden Weltkarten-Gegner (Kachel-IDs 32-69, siehe
// tools/extract_world_monster_tiles.py und
// docs/world_map_monster_pursuit_analysis.md). Eigener Atlas statt einer
// Erweiterung des Akteuratlas, damit dessen Groessenpruefung und die
// bestehenden Tests unveraendert bleiben.
Ref<TileSet> MapTilesetBuilder::build_monster_tileset(Int tile_size, String atlas_path) {
    if (!ResourceLoader::exists(atlas_path)) {
        push_error("Weltkarten-Gegneratlas fehlt: %s"_s % atlas_path);
        return nullptr;
    }
    Ref<Texture2D> texture = cast<Texture2D>(load(atlas_path));
    if (texture == nullptr) {
        push_error("Weltkarten-Gegneratlas konnte nicht geladen werden: %s"_s % atlas_path);
        return nullptr;
    }
    Vector2 texture_size = texture->get_size();
    Vector2i expected_size = Vector2i(MONSTER_TILE_COUNT * tile_size, tile_size);
    if (Vector2i(Int(texture_size.x), Int(texture_size.y)) != expected_size) {
        push_error("Weltkarten-Gegneratlas hat Groesse %s, erwartet %s."_s % array({texture_size, expected_size}));
        return nullptr;
    }
    Ref<TileSetAtlasSource> atlas_source = make<TileSetAtlasSource>();
    atlas_source->texture = texture;
    atlas_source->texture_region_size = Vector2i(tile_size, tile_size);
    for (Int atlas_x = 0; atlas_x < MONSTER_TILE_COUNT; ++atlas_x) {
        atlas_source->create_tile(Vector2i(atlas_x, 0));
    }
    Ref<TileSet> tile_set = make<TileSet>();
    tile_set->tile_size = Vector2i(tile_size, tile_size);
    tile_set->add_source(atlas_source, SOURCE_ID);
    return tile_set;
}

// Der Atlas ist nach Gegnerindex 0-37 sortiert (Kachel-ID = Index + 32).
Int MapTilesetBuilder::get_monster_atlas_x_for_enemy_index(Int enemy_index) {
    if (enemy_index < 0 || enemy_index >= MONSTER_TILE_COUNT) {
        push_error("Unbekannter Weltkarten-Gegnerindex: %d"_s % enemy_index);
        return 0;
    }
    return enemy_index;
}

Ref<TileSet> MapTilesetBuilder::build_placeholder_tileset(Int tile_size) {
    Int atlas_columns = MapTilePalette::TILE_COUNT + 1;
    Ref<Image> image = Image::create(atlas_columns * tile_size, tile_size, false, Image::FORMAT_RGB8);
    for (Int column = 0, column_end = atlas_columns; column < column_end; ++column) {
        Int tile_id = column < MapTilePalette::TILE_COUNT ? column : -1;
        Color color = MapTilePalette::get_color_for_tile(tile_id);
        image->fill_rect(Rect2i(column * tile_size, 0, tile_size, tile_size), color);
    }
    Ref<TileSetAtlasSource> atlas_source = make<TileSetAtlasSource>();
    atlas_source->texture = ImageTexture::create_from_image(image);
    atlas_source->texture_region_size = Vector2i(tile_size, tile_size);
    for (Int column = 0, column_end = atlas_columns; column < column_end; ++column) {
        atlas_source->create_tile(Vector2i(column, 0));
    }
    Ref<TileSet> tile_set = make<TileSet>();
    tile_set->tile_size = Vector2i(tile_size, tile_size);
    tile_set->add_source(atlas_source, SOURCE_ID);
    return tile_set;
}

static const ClassBinder<MapTilesetBuilder> binder_MapTilesetBuilder(
    "MapTilesetBuilder", "res://scripts/map/map_tileset_builder.gd", [](ClassInfo&) {

    });

}  // namespace ddd
