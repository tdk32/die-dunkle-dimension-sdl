#include "game/death/death_viewport_snapshot.h"

#include "game/ui/c64_palette.h"

namespace ddd {

bool DeathViewportSnapshot::is_empty() {
    return layers.is_empty() && pictures.is_empty();
}

Int DeathViewportSnapshot::cell_count() {
    Int total = 0;
    for (Dictionary layer : layers) {
        total += layer.get("cells"_s, Array()).to<Array>().size();
    }
    return total;
}

// Der Abzug einer laufenden Spielszene. `corpse` ist das Ergebnis der
// optionalen Szenenmethode `prepare_death_viewport()` und traegt
// `corpse_layer`/`corpse_cell` -- siehe WorldMapView und
// CombatFieldController.
Ref<DeathViewportSnapshot> DeathViewportSnapshot::capture_from_scene(Ref<Node> scene, Dictionary corpse) {
    if (scene == nullptr) {
        return make<DeathViewportSnapshot>();
    }
    return capture_from_container(scene->get_node_or_null(CONTAINER_PATH), corpse);
}

Ref<DeathViewportSnapshot> DeathViewportSnapshot::capture_from_container(Ref<Node> container, Dictionary corpse) {
    Ref<DeathViewportSnapshot> snapshot = make<DeathViewportSnapshot>();
    snapshot->pictures.assign(corpse.get("pictures"_s, Array()).to<Array>());
    snapshot->map_name = to_string(corpse.get("map_name"_s, ""_s));
    snapshot->compass = to_string(corpse.get("compass"_s, ""_s));
    if (container == nullptr) {
        return snapshot;
    }
    for (Ref<Node> child : container->get_children()) {
        Ref<TileMapLayer> layer = cast<TileMapLayer>(child);
        if (layer == nullptr || !layer->visible) {
            continue;
        }
        TypedArray<Dictionary> cells;
        for (Vector2i coords : layer->get_used_cells()) {
            cells.append(dict(
                {{"coords"_s, coords},
                 {"source_id"_s, layer->get_cell_source_id(coords)},
                 {"atlas_coords"_s, layer->get_cell_atlas_coords(coords)},
                 {"alternative_tile"_s, layer->get_cell_alternative_tile(coords)}}));
        }
        if (cells.is_empty()) {
            continue;
        }
        snapshot->layers.append(dict(
            {{"name"_s, layer->name},
             {"tile_set"_s, layer->tile_set},
             {"position"_s, layer->position},
             {"z_index"_s, layer->z_index},
             {"texture_filter"_s, layer->texture_filter},
             {"modulate"_s, layer->modulate},
             {"cells"_s, cells}}));
    }
    if (!corpse.is_empty()) {
        snapshot->corpse_layer_name = to_string(corpse.get("corpse_layer"_s, ""_s));
        snapshot->corpse_cell = corpse.get("corpse_cell"_s, Vector2i::ZERO).to<Vector2i>();
        snapshot->has_corpse = !snapshot->corpse_layer_name.is_empty();
    }
    return snapshot;
}

// Setzt den Abzug in den Kartenbereich der Todesszene. Liefert die Zahl der
// angelegten Ebenen (0, wenn nichts aufzubauen war -- dann bleibt der Bereich
// leer wie bisher, etwa nach einem Tod im 3D-Dungeon, der gar keine
// Kachelansicht hat).
Int DeathViewportSnapshot::rebuild_into(Ref<Node> container) {
    if (container == nullptr || is_empty()) {
        return 0;
    }
    Int built = 0;
    for (Dictionary picture : pictures) {
        container->add_child(_build_picture(picture));
        built += 1;
    }
    for (Dictionary layer_data : layers) {
        Ref<TileMapLayer> layer = make<TileMapLayer>();
        layer->name = "Death%s"_s % to_string(layer_data.get("name"_s, "Layer"_s));
        layer->tile_set = layer_data.get("tile_set"_s, Variant()).to<TileSet>();
        layer->position = layer_data.get("position"_s, Vector2::ZERO).to<Vector2>();
        layer->z_index = to_int(layer_data.get("z_index"_s, 0));
        layer->texture_filter = to_int(layer_data.get("texture_filter"_s, CanvasItem::TEXTURE_FILTER_NEAREST));
        layer->modulate = layer_data.get("modulate"_s, Color(1.0, 1.0, 1.0, 1.0)).to<Color>();
        container->add_child(layer);
        built += 1;
        bool corpse_here = has_corpse && to_string(layer_data.get("name"_s, ""_s)) == corpse_layer_name;
        for (Variant cell : each<Variant>(layer_data.get("cells"_s, Array()))) {
            Vector2i coords = cell["coords"_s].to<Vector2i>();
            // `POKE51226,15`: die Leiche wird auf einer eigenen Ebene
            // umgefaerbt gezeichnet, damit die Modulation NUR sie trifft --
            // das Original faerbt ebenfalls nur den Tabelleneintrag der
            // Kachel 26, nicht den Bildschirm.
            if (corpse_here && coords == corpse_cell) {
                _build_corpse_layer(container, layer_data, cell.to<Dictionary>());
                built += 1;
                continue;
            }
            layer->set_cell(coords, to_int(cell["source_id"_s]), cell["atlas_coords"_s].to<Vector2i>(), to_int(cell["alternative_tile"_s]));
        }
    }
    return built;
}

Ref<TextureRect> DeathViewportSnapshot::_build_picture(Dictionary picture) {
    Ref<TextureRect> rect = make<TextureRect>();
    rect->texture = picture.get("texture"_s, Variant()).to<Texture2D>();
    rect->position = picture.get("position"_s, Vector2::ZERO).to<Vector2>();
    rect->scale = picture.get("scale"_s, Vector2::ONE).to<Vector2>();
    rect->modulate = picture.get("modulate"_s, Color::WHITE).to<Color>();
    rect->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    rect->stretch_mode = TextureRect::STRETCH_KEEP;
    rect->mouse_filter = Control::MOUSE_FILTER_IGNORE;
    return rect;
}

void DeathViewportSnapshot::_build_corpse_layer(Ref<Node> container, Dictionary layer_data, Dictionary cell) {
    Ref<TileMapLayer> corpse = make<TileMapLayer>();
    corpse->name = CORPSE_LAYER_NAME;
    corpse->tile_set = layer_data.get("tile_set"_s, Variant()).to<TileSet>();
    corpse->position = layer_data.get("position"_s, Vector2::ZERO).to<Vector2>();
    corpse->z_index = to_int(layer_data.get("z_index"_s, 0));
    corpse->texture_filter = to_int(layer_data.get("texture_filter"_s, CanvasItem::TEXTURE_FILTER_NEAREST));
    corpse->modulate = C64Palette::color(CORPSE_COLOR_INDEX);
    container->add_child(corpse);
    corpse->set_cell(
        cell["coords"_s].to<Vector2i>(), to_int(cell["source_id"_s]), cell["atlas_coords"_s].to<Vector2i>(),
        to_int(cell["alternative_tile"_s]));
}

static const ClassBinder<DeathViewportSnapshot> binder_DeathViewportSnapshot(
    "DeathViewportSnapshot", "res://scripts/death/death_viewport_snapshot.gd", [](ClassInfo& c) {
        c.field("layers", &DeathViewportSnapshot::layers);
        c.field("pictures", &DeathViewportSnapshot::pictures);
        c.field("map_name", &DeathViewportSnapshot::map_name);
        c.field("compass", &DeathViewportSnapshot::compass);
        c.field("corpse_cell", &DeathViewportSnapshot::corpse_cell);
        c.method("is_empty", &DeathViewportSnapshot::is_empty);
        c.method("cell_count", &DeathViewportSnapshot::cell_count);
    });

}  // namespace ddd
