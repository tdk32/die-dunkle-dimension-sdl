// Uebersetzt aus scripts/combat/combat_tileset_builder.gd
#pragma once

#include "engine/engine.h"
#include "game/core/original_timing.h"

namespace ddd {

// Baut das TileSet fuer das Kampffeld aus dem extrahierten Original-Atlas
// und dessen JSON-Metadaten (siehe tools/extract_combat_tiles.py,
// docs/combat_screen_analysis.md Abschnitt 5/17). Anders als
// MapTilesetBuilder werden Atlaspositionen NICHT hart kodiert, sondern
// ausschliesslich aus data/combat_tiles.json gelesen (Vorgabe: "keine hart
// kodierten Atlaspositionen ausserhalb der Metadaten").
//
// Wasser-/Lava-Tiles (0/1/2/10) sind animiert (siehe
// ANIMATED_TILE_FRAME_COUNTS unten) -- der Atlas enthaelt dafuer
// zusaetzliche Zeilen unterhalb der Basiszeile
// (tools/extract_combat_water_lava_animation.py).
//
// Bewusst kein static-var-Caching der geparsten JSON-Daten (siehe
// world_tile_types.gd/world_enemy_catalog.gd fuer denselben dokumentierten
// Grund) -- die Daten werden bei jedem Aufruf frisch geladen.
class CombatTilesetBuilder : public RefCounted {
    DDD_CLASS(CombatTilesetBuilder, RefCounted)
public:
    static constexpr Int SOURCE_ID = 0;
    inline static const String DATA_FILE_PATH = "res://assets/combat/tiles/combat_tiles.json"_s;
    inline static const String ATLAS_PATH = "res://assets/combat/tiles/combat_tiles_16x16.png"_s;
    // Wasser-/Lava-Animation (siehe docs/water_animation_original_analysis.md,
    // docs/water_lava_animation_implementation.md,
    // tools/extract_combat_water_lava_animation.py): der Kampf-Tile-Atlas nutzt
    // dieselbe ddd.code.prg-Tabelle und denselben ddd.chra.prg-Zeichensatz wie
    // die Weltkarte -- Kampf-Tile 0/1/2/10 verwenden exakt dieselben Zeichen
    // $41-$48 wie die gleichnamigen Weltkarten-Tiles (live per vice-mcp waehrend
    // eines aktiven Bruecken-Kampfes bestaetigt: Zeichen-RAM fuer Zeichen 71
    // aendert sich ueber Zeit). Zeile 0 des Atlas (Frame 0) bleibt exakt der
    // urspruengliche Einzelbild-Atlas -- nur zusaetzliche Zeilen darunter sind
    // Animationsframes. Werte identisch zu MapTilesetBuilder.ANIMATED_TILE_FRAME_COUNTS
    // (siehe dortige Klassendoku), da derselbe Original-Algorithmus/Zeichensatz.
    static const Dictionary& ANIMATED_TILE_FRAME_COUNTS();
    // 12 Original-IRQs bei angenommenen PAL-50Hz, identisch zu
    // MapTilesetBuilder.ANIMATION_FRAME_DURATION_SECONDS.
    static constexpr double ANIMATION_FRAME_DURATION_SECONDS = OriginalTiming::ANIMATION_STEP_SECONDS;

    // Eingelesene Datendateien: Pfad -> {"modified": int, "data": Dictionary}.
    // Abweichung Nr. 351: jede Einzelabfrage las die Datei neu (rund 1 ms), und
    // ein Kampffeld fragt 121 Felder ab -- 112 ms je Neuzeichnen, zweimal je
    // Zug, stand das Bild. Eine geaenderte Datei wird am Zeitstempel erkannt.
    // Das Ergebnis ist geteilt: nur lesen.
    static Dictionary& _data_cache();

    static Dictionary load_data(String data_file_path = DATA_FILE_PATH);
    static Dictionary get_tile_metadata(Int original_tile_id, String data_file_path = DATA_FILE_PATH);
    static Int get_atlas_x_for_original_tile_id(Int original_tile_id, String data_file_path = DATA_FILE_PATH);
    static Int get_atlas_x_for_marker_color(Int original_tile_id, Int color_index, String data_file_path = DATA_FILE_PATH);
    static TypedArray<Int> get_projectile_blocking_tile_ids(bool for_player, String data_file_path = DATA_FILE_PATH);
    static Ref<TileSet> build_tileset(Int tile_size = 16, String atlas_path = ATLAS_PATH, String data_file_path = DATA_FILE_PATH);
};

}  // namespace ddd
