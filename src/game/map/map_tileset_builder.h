// Uebersetzt aus scripts/map/map_tileset_builder.gd
#pragma once

#include "engine/engine.h"
#include "game/core/original_timing.h"
#include "game/map/world_tile_types.h"

namespace ddd {

// Baut TileSets fuer die Weltkarte. Die normale Spielansicht nutzt den
// extrahierten Originalatlas. Der Farbmodus bleibt als expliziter Debug- und
// Testfallback erhalten.
class MapTilesetBuilder : public RefCounted {
    DDD_CLASS(MapTilesetBuilder, RefCounted)
public:
    static constexpr Int SOURCE_ID = 0;
    inline static const String ORIGINAL_ATLAS_PATH = "res://assets/map/world_tiles/world_tiles_16x16.png"_s;
    inline static const String ORIGINAL_TILE_DATA_PATH = "res://assets/map/world_tiles/world_tiles_16x16.json"_s;
    inline static const String ACTOR_ATLAS_PATH = "res://assets/map/world_actors/world_actors_16x16.png"_s;
    inline static const String MONSTER_ATLAS_PATH = "res://assets/map/world_monsters/world_monsters_16x16.png"_s;
    static constexpr Int MONSTER_TILE_COUNT = 38;
    static constexpr Int ORIGINAL_TILE_COUNT = WorldTileTypes::TILE_COUNT;
    // Ereignismarker der Weltkarte (`twna` Z. 259/263/266/285): Zeichen 23
    // liegt kurzzeitig auf dem Feld des Spielers, die Farbe unterscheidet das
    // Ereignis (13 Gift, 3 Hunger, 10 Lava). Die Kacheln stehen im Atlas
    // HINTER den Gelaendekacheln, ihre Spalten stammen aus
    // world_tiles_16x16.json -- deshalb keine Spaltennummer im Code.
    static constexpr Int MARKER_TILE_ID = 23;
    // Der Akteuratlas fuehrt seit Abweichung Nr. 285 SECHS Grafiken: 27-31 (die
    // Fortbewegungsarten) und **26**, die liegende Spielfigur (`twna` Z. 194/198/
    // 260 `POKE<Spielerzelle>,26`). 26 steht ANS ENDE angehaengt, damit sich die
    // Spalten 0-4 nicht verschieben -- die Spalte ist deshalb nicht mehr
    // `graphic_id - 27`, sondern steht in world_actors_16x16.json.
    inline static const String ACTOR_TILE_DATA_PATH = "res://assets/map/world_actors/world_actors_16x16.json"_s;
    static constexpr Int ACTOR_TILE_COUNT = 6;
    static constexpr Int FIRST_ACTOR_GRAPHIC_ID = 27;
    static constexpr Int PLAYER_DOWN_GRAPHIC_ID = 26;
    // Wasser-/Lava-Animation (siehe docs/water_animation_original_analysis.md und
    // docs/water_lava_animation_implementation.md): live per vice-mcp aus dem
    // Original disassembliert (Custom-IRQ $1000-$1082, Zeichen $41-$48) und mit
    // tools/extract_water_lava_animation.py auf den echten Zeichensatzbytes
    // simuliert. Tile 2 (seichtes Wasser) und Tile 10 (Lava) verwenden dieselben
    // Zeichen (71,71,71,72) -- keine Zufallsuebereinstimmung, siehe Analyse.
    // Zeile 0 des Atlas (Frame 0) ist weiterhin exakt der urspruengliche,
    // unveraenderte Einzelbild-Atlas -- nur zusaetzliche Zeilen darunter sind neu.
    static const Dictionary& ANIMATED_TILE_FRAME_COUNTS();
    // 12 Original-IRQs bei angenommenen PAL-50Hz (nicht zusaetzlich gegen NTSC
    // verifiziert, siehe Analyse Abschnitt 2).
    static constexpr double ANIMATION_FRAME_DURATION_SECONDS = OriginalTiming::ANIMATION_STEP_SECONDS;
    struct Mode {
        static constexpr Int ORIGINAL_TILES = 0;
        static constexpr Int DEBUG_COLORS = 1;
    };

    static Ref<TileSet> build_tileset(Int tile_size = 16, Int mode = Mode::ORIGINAL_TILES);
    static Ref<TileSet> build_original_tileset(Int tile_size = 16, String atlas_path = ORIGINAL_ATLAS_PATH);
    static Dictionary load_tile_data(String data_file_path = ORIGINAL_TILE_DATA_PATH);
    static Int get_atlas_column_count(String data_file_path = ORIGINAL_TILE_DATA_PATH);
    static Int get_marker_atlas_x_for_color(Int color_index, String data_file_path = ORIGINAL_TILE_DATA_PATH);
    static Ref<TileSet> build_actor_tileset(Int tile_size = 16, String atlas_path = ACTOR_ATLAS_PATH);
    static Dictionary load_actor_tile_data(String data_file_path = ACTOR_TILE_DATA_PATH);
    static Int get_actor_atlas_x_for_graphic_id(Int graphic_id, String data_file_path = ACTOR_TILE_DATA_PATH);
    static Ref<TileSet> build_monster_tileset(Int tile_size = 16, String atlas_path = MONSTER_ATLAS_PATH);
    static Int get_monster_atlas_x_for_enemy_index(Int enemy_index);
    static Ref<TileSet> build_placeholder_tileset(Int tile_size = 16);
};

}  // namespace ddd
