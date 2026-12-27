#include "game/map/world_map_debug_view.h"

#include "game/map/map_data.h"
#include "game/map/map_tileset_builder.h"
#include "game/map/world_player.h"
#include "game/map/world_tile_types.h"

namespace ddd {

void WorldMapDebugView::_ready() {
    tileset_mode = MapTilesetBuilder::Mode::DEBUG_COLORS;
    use_original_viewport = false;
    WorldMapView::_ready();
}

void WorldMapDebugView::_after_map_loaded() {
    String summary = "Weltkarte-Debugansicht: %d Tiles gezeichnet (%s)"_s % array({_tiles_drawn, _map_data->describe()});
    String tile_type_report = _build_tile_type_report(_map_data);
    print(summary);
    print(tile_type_report);
}

// Baut eine Zeile "ID Anzeigename [Kategorie] Sicherheitsgrad
// foot=.. mounted=.. ship=.. flight=.." je Tile-Wert, der tatsaechlich in
// der geladenen Karte vorkommt. Die vier Access-Werte werden immer
// ausgeschrieben (inklusive "unknown"), damit ungeklaerte Bewegungsregeln
// in der Statusanzeige sichtbar bleiben statt stillschweigend zu fehlen.
// Nutzt ausschliesslich WorldTileTypes als Quelle der Metadaten.
String WorldMapDebugView::_build_tile_type_report(Ref<MapData> map_data) {
    Dictionary seen;
    for (PackedInt32Array row : map_data->tiles) {
        for (Int value : row) {
            seen.set(value, true);
        }
    }
    Array ids = seen.keys();
    ids.sort();
    TypedArray<String> lines = array_of<String>({"Vorkommende Tile-Typen:"_s});
    for (Variant tile_id : ids) {
        Ref<WorldTileTypes::TileInfo> info = WorldTileTypes::get_info(tile_id.to<Int>());
        lines.append(
            "  %d %s [%s] %s foot=%s mounted=%s ship=%s flight=%s"_s
            % array(
                {tile_id, info->display_name, WorldTileTypes::category_to_string(info->category),
                 WorldTileTypes::confidence_to_string(info->confidence), WorldTileTypes::access_to_string(info->access_on_foot),
                 WorldTileTypes::access_to_string(info->access_mounted), WorldTileTypes::access_to_string(info->access_by_ship),
                 WorldTileTypes::access_to_string(info->access_by_flight)}));
    }
    return "\n"_s.join(PackedStringArray(lines));
}

void WorldMapDebugView::_update_status() {
    if (_map_data == nullptr) {
        return;
    }
    _status_label->text = "\n"_s.join(
        PackedStringArray::of(
            {"Weltkarte-Debugansicht"_s, "Tiles: %d (%dx%d)"_s % array({_tiles_drawn, _map_data->get_width(), _map_data->get_height()}),
             "Spieler: x=%d y=%d"_s % array({_player->map_position.x, _player->map_position.y}),
             "Aktuelles Tile: %d %s"_s % array({_player->get_current_tile_id(), _player->get_current_tile_name()}),
             "Letzter Versuch: dir=%s ziel=%s"_s % array({_player->last_move_direction, _player->last_attempted_position}),
             "Ergebnis: %s"_s % _player->last_move_result}));
}

static const ClassBinder<WorldMapDebugView> binder_WorldMapDebugView(
    "WorldMapDebugView", "res://scripts/map/world_map_debug_view.gd", [](ClassInfo&) {

    });

}  // namespace ddd
