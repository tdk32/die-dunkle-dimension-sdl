#include "game/dungeon3d/dungeon_geometry_builder.h"

#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/ui/c64_palette.h"

namespace ddd {

const Color& DungeonGeometryBuilder::WALL_INK_COLOR() {
    static const Color value = C64Palette::COLORS()[12];
    return value;
}

const TypedArray<Int>& DungeonGeometryBuilder::_DIRECTIONS() {
    static const TypedArray<Int> value = array_of<Int>(
        {DungeonRuntimeState::Facing::NORTH, DungeonRuntimeState::Facing::EAST, DungeonRuntimeState::Facing::SOUTH,
         DungeonRuntimeState::Facing::WEST});
    return value;
}

Ref<Node3D> DungeonGeometryBuilder::build_level_geometry(Ref<DungeonLevelData> level) {
    Ref<Node3D> root = make<Node3D>();
    root->name = "DungeonLevelGeometry"_s;
    if (level == nullptr) {
        return root;
    }
    Ref<SurfaceTool> floor_st = make<SurfaceTool>();
    floor_st->begin(Mesh::PRIMITIVE_TRIANGLES);
    Ref<SurfaceTool> ladder_floor_st = make<SurfaceTool>();
    ladder_floor_st->begin(Mesh::PRIMITIVE_TRIANGLES);
    Ref<SurfaceTool> ceiling_st = make<SurfaceTool>();
    ceiling_st->begin(Mesh::PRIMITIVE_TRIANGLES);
    Ref<SurfaceTool> wall_st = make<SurfaceTool>();
    wall_st->begin(Mesh::PRIMITIVE_TRIANGLES);
    Ref<SurfaceTool> door_st = make<SurfaceTool>();
    door_st->begin(Mesh::PRIMITIVE_TRIANGLES);
    Ref<SurfaceTool> locked_st = make<SurfaceTool>();
    locked_st->begin(Mesh::PRIMITIVE_TRIANGLES);
    Dictionary counts = dict({{"floor"_s, 0}, {"ladder_floor"_s, 0}, {"ceiling"_s, 0}, {"wall"_s, 0}, {"door"_s, 0}, {"locked"_s, 0}});
    for (Int row = 0, row_end = level->height; row < row_end; ++row) {
        for (Int col = 0, col_end = level->width; col < col_end; ++col) {
            Int tile_code = level->get_tile_code(row, col);
            if (DungeonCellData::blocks_line_of_sight(tile_code)) {
                continue;
            }
            Vector3 center = Vector3(col * CELL_SIZE, 0.0, row * CELL_SIZE);
            if (DungeonCellData::is_ladder(tile_code)) {
                _add_floor_quad(ladder_floor_st, center);
                counts.set("ladder_floor"_s, counts["ladder_floor"_s] + 1);
            } else {
                _add_floor_quad(floor_st, center);
                counts.set("floor"_s, counts["floor"_s] + 1);
            }
            _add_ceiling_quad(ceiling_st, center);
            counts.set("ceiling"_s, counts["ceiling"_s] + 1);
            for (Int facing : _DIRECTIONS()) {
                Int neighbor_row = row + DungeonRuntimeState::row_offset(facing);
                Int neighbor_col = col + DungeonRuntimeState::col_offset(facing);
                Int neighbor_tile = level->get_tile_code(neighbor_row, neighbor_col);
                switch (neighbor_tile) {
                    case DungeonCellData::WALL: {
                        _add_wall_quad(wall_st, center, facing);
                        counts.set("wall"_s, counts["wall"_s] + 1);
                        break;
                    }
                    case DungeonCellData::DOOR: {
                        _add_wall_quad(door_st, center, facing);
                        counts.set("door"_s, counts["door"_s] + 1);
                        break;
                    }
                    case DungeonCellData::LOCKED: {
                        _add_wall_quad(locked_st, center, facing);
                        counts.set("locked"_s, counts["locked"_s] + 1);
                        break;
                    }
                }
            }
        }
    }
    _append_mesh_instance(root, floor_st, "Floor"_s, counts["floor"_s].to<Int>(), _floor_material());
    _append_mesh_instance(root, ladder_floor_st, "LadderFloor"_s, counts["ladder_floor"_s].to<Int>(), _ladder_material());
    _append_mesh_instance(root, ceiling_st, "Ceiling"_s, counts["ceiling"_s].to<Int>(), _ceiling_material());
    _append_mesh_instance(root, wall_st, "Walls"_s, counts["wall"_s].to<Int>(), _wall_material());
    _append_mesh_instance(root, door_st, "Doors"_s, counts["door"_s].to<Int>(), _door_material());
    _append_mesh_instance(root, locked_st, "Locked"_s, counts["locked"_s].to<Int>(), _locked_material());
    return root;
}

void DungeonGeometryBuilder::_add_floor_quad(Ref<SurfaceTool> st, Vector3 center) {
    double half = CELL_SIZE / 2.0;
    Vector3 p0 = center + Vector3(-half, 0.0, -half);
    Vector3 p1 = center + Vector3(half, 0.0, -half);
    Vector3 p2 = center + Vector3(half, 0.0, half);
    Vector3 p3 = center + Vector3(-half, 0.0, half);
    _add_quad(st, p0, p1, p2, p3, Vector3::UP);
}

void DungeonGeometryBuilder::_add_ceiling_quad(Ref<SurfaceTool> st, Vector3 center) {
    Vector3 top = center + Vector3(0.0, CELL_HEIGHT, 0.0);
    double half = CELL_SIZE / 2.0;
    Vector3 p0 = top + Vector3(-half, 0.0, -half);
    Vector3 p1 = top + Vector3(-half, 0.0, half);
    Vector3 p2 = top + Vector3(half, 0.0, half);
    Vector3 p3 = top + Vector3(half, 0.0, -half);
    _add_quad(st, p0, p1, p2, p3, Vector3::DOWN);
}

// Wandflaeche liegt an der dem blockierenden Nachbarn zugewandten Kante der
// aktuellen (begehbaren) Zelle; Normalenvektor zeigt in den begehbaren Raum
// zurueck.
void DungeonGeometryBuilder::_add_wall_quad(Ref<SurfaceTool> st, Vector3 center, Int facing) {
    double half = CELL_SIZE / 2.0;
    Vector3 bottom_a;
    Vector3 bottom_b;
    Vector3 normal;
    switch (facing) {
        case DungeonRuntimeState::Facing::NORTH: {
            bottom_a = center + Vector3(-half, 0.0, -half);
            bottom_b = center + Vector3(half, 0.0, -half);
            normal = Vector3(0.0, 0.0, 1.0);
            break;
        }
        case DungeonRuntimeState::Facing::SOUTH: {
            bottom_a = center + Vector3(half, 0.0, half);
            bottom_b = center + Vector3(-half, 0.0, half);
            normal = Vector3(0.0, 0.0, -1.0);
            break;
        }
        case DungeonRuntimeState::Facing::EAST: {
            bottom_a = center + Vector3(half, 0.0, -half);
            bottom_b = center + Vector3(half, 0.0, half);
            normal = Vector3(-1.0, 0.0, 0.0);
            break;
        }
        case DungeonRuntimeState::Facing::WEST: {
            bottom_a = center + Vector3(-half, 0.0, half);
            bottom_b = center + Vector3(-half, 0.0, -half);
            normal = Vector3(1.0, 0.0, 0.0);
            break;
        }
        default: {
            return;
        }
    }
    Vector3 top_a = bottom_a + Vector3(0.0, CELL_HEIGHT, 0.0);
    Vector3 top_b = bottom_b + Vector3(0.0, CELL_HEIGHT, 0.0);
    _add_quad(st, bottom_a, bottom_b, top_b, top_a, normal);
}

void DungeonGeometryBuilder::_add_quad(Ref<SurfaceTool> st, Vector3 p0, Vector3 p1, Vector3 p2, Vector3 p3, Vector3 normal) {
    st->set_normal(normal);
    st->set_uv(Vector2(0.0, 1.0));
    st->add_vertex(p0);
    st->set_uv(Vector2(1.0, 1.0));
    st->add_vertex(p1);
    st->set_uv(Vector2(1.0, 0.0));
    st->add_vertex(p2);
    st->set_normal(normal);
    st->set_uv(Vector2(0.0, 1.0));
    st->add_vertex(p0);
    st->set_uv(Vector2(1.0, 0.0));
    st->add_vertex(p2);
    st->set_uv(Vector2(0.0, 0.0));
    st->add_vertex(p3);
}

void DungeonGeometryBuilder::_append_mesh_instance(
    Ref<Node3D> root, Ref<SurfaceTool> st, String mesh_name, Int quad_count, Ref<StandardMaterial3D> material) {
    if (quad_count <= 0) {
        return;
    }
    st->index();
    Ref<ArrayMesh> mesh = st->commit();
    if (mesh == nullptr || mesh->get_surface_count() == 0) {
        return;
    }
    mesh->surface_set_material(0, material);
    Ref<MeshInstance3D> instance = make<MeshInstance3D>();
    instance->name = mesh_name;
    instance->mesh = mesh;
    root->add_child(instance);
}

// Laedt eine einzelne 8x8-Original-Glyphe aus dem Wandglyphen-Atlas
// (weisses Motiv auf transparentem Hintergrund, siehe
// tools/extract_dungeon_wall_glyphs.py) und kachelt sie `tile_repeat`x
// `tile_repeat`-fach in eine neue Textur, dabei mit `ink_color`/
// `paper_color` eingefaerbt. Faellt auf eine reine Flaechenfarbe zurueck,
// falls der Atlas nicht geladen werden kann (z.B. fehlender Reimport) --
// kein harter Fehler in der Geometrieerzeugung.
Ref<ImageTexture> DungeonGeometryBuilder::_build_glyph_texture(Int atlas_column, Int tile_repeat, Color ink_color, Color paper_color) {
    Ref<Texture2D> atlas_texture = cast<Texture2D>(load(WALL_GLYPH_ATLAS_PATH));
    if (atlas_texture == nullptr) {
        push_error("DungeonGeometryBuilder: Wandglyphen-Atlas nicht gefunden: %s"_s % WALL_GLYPH_ATLAS_PATH);
        return _build_flat_texture(paper_color);
    }
    Ref<Image> atlas_image = atlas_texture->get_image();
    if (atlas_image == nullptr) {
        push_error("DungeonGeometryBuilder: Wandglyphen-Atlas konnte nicht gelesen werden."_s);
        return _build_flat_texture(paper_color);
    }
    Ref<Image> glyph = atlas_image->get_region(Rect2i(atlas_column * GLYPH_SIZE, 0, GLYPH_SIZE, GLYPH_SIZE));
    Int tiled_size = GLYPH_SIZE * maxi(tile_repeat, 1);
    Ref<Image> image = Image::create(tiled_size, tiled_size, false, Image::FORMAT_RGBA8);
    image->fill(paper_color);
    for (Int tile_y = 0, tile_y_end = tile_repeat; tile_y < tile_y_end; ++tile_y) {
        for (Int tile_x = 0, tile_x_end = tile_repeat; tile_x < tile_x_end; ++tile_x) {
            for (Int y = 0; y < GLYPH_SIZE; ++y) {
                for (Int x = 0; x < GLYPH_SIZE; ++x) {
                    if (glyph->get_pixel(x, y).a > 0.5) {
                        image->set_pixel(tile_x * GLYPH_SIZE + x, tile_y * GLYPH_SIZE + y, ink_color);
                    }
                }
            }
        }
    }
    return ImageTexture::create_from_image(image);
}

Ref<ImageTexture> DungeonGeometryBuilder::_build_flat_texture(Color color) {
    Ref<Image> image = Image::create(GLYPH_SIZE, GLYPH_SIZE, false, Image::FORMAT_RGBA8);
    image->fill(color);
    return ImageTexture::create_from_image(image);
}

Ref<StandardMaterial3D> DungeonGeometryBuilder::_build_material(Ref<ImageTexture> texture) {
    Ref<StandardMaterial3D> material = make<StandardMaterial3D>();
    material->albedo_texture = texture;
    material->texture_filter = BaseMaterial3D::TEXTURE_FILTER_NEAREST;
    material->shading_mode = BaseMaterial3D::SHADING_MODE_UNSHADED;
    material->cull_mode = BaseMaterial3D::CULL_DISABLED;
    return material;
}

// Boden/Decke bewusst EINFARBIG SCHWARZ (kein Muster): eigene
// Live-Gegenprobe per VICE-MCP (Schatzhoehle, Gewoelbe 1, Fackel per
// Speicherschreibzugriff PEEK(49356) gesetzt und entzuendet, siehe
// Screenshot-Vergleich dieser Sitzung) zeigt, dass der Original-Renderer
// Boden UND Decke durchgehend schwarz laesst -- NUR die Waende tragen ein
// Steinmuster, die Leiter ist eine helle Einzelgrafik mittig im Gang.
Ref<StandardMaterial3D> DungeonGeometryBuilder::_floor_material() {
    return _build_material(_build_flat_texture(Color(0.0, 0.0, 0.0)));
}

Ref<StandardMaterial3D> DungeonGeometryBuilder::_ceiling_material() {
    return _build_material(_build_flat_texture(Color(0.0, 0.0, 0.0)));
}

// Original-Wandglyphe "dichtes Steinmuster" (Zeichencode $4F, siehe
// assets/dungeon3d/wall_glyphs.json) in der byte-verifizierten
// Original-Wandfarbe VIC-II $0C.
Ref<StandardMaterial3D> DungeonGeometryBuilder::_wall_material() {
    return _build_material(_build_glyph_texture(GLYPH_COLUMN_WALL_BRICK, WALL_TILE_REPEAT, WALL_INK_COLOR(), WALL_PAPER_COLOR));
}

// Original sieht optisch KEINEN Unterschied zwischen Wand/Geheimtuer/
// Sonderzelle vor (identische Sichtmaskenbehandlung, siehe
// docs/original_3d_dungeon_map_format.md) -- Tuer/Sonderzelle erhalten
// hier bewusst eigene Farbgebung als Spielkomfort-Abweichung (leichtere
// Unterscheidbarkeit interaktiver Zellen), nutzen aber ebenfalls echte
// Original-Glyphen ("Tuerpfosten"/"Rahmen") statt einer erfundenen Form.
Ref<StandardMaterial3D> DungeonGeometryBuilder::_door_material() {
    return _build_material(
        _build_glyph_texture(GLYPH_COLUMN_DOOR_JAMB, WALL_TILE_REPEAT, Color(0.62, 0.42, 0.22), Color(0.18, 0.11, 0.05)));
}

Ref<StandardMaterial3D> DungeonGeometryBuilder::_locked_material() {
    return _build_material(
        _build_glyph_texture(GLYPH_COLUMN_FRAME_BORDER, WALL_TILE_REPEAT, Color(0.62, 0.24, 0.68), Color(0.16, 0.05, 0.18)));
}

Ref<StandardMaterial3D> DungeonGeometryBuilder::_ladder_material() {
    return _build_material(
        _build_glyph_texture(GLYPH_COLUMN_WALL_BRICK, WALL_TILE_REPEAT, Color(0.70, 0.62, 0.20), Color(0.20, 0.17, 0.05)));
}

static const ClassBinder<DungeonGeometryBuilder> binder_DungeonGeometryBuilder(
    "DungeonGeometryBuilder", "res://scripts/dungeon3d/dungeon_geometry_builder.gd", [](ClassInfo&) {

    });

}  // namespace ddd
