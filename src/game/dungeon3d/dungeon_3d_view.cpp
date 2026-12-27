#include "game/dungeon3d/dungeon_3d_view.h"

#include "game/dungeon3d/dungeon_camera_motion_controller.h"
#include "game/dungeon3d/dungeon_geometry_builder.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_monster_graphics.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_stamp_renderer.h"

namespace ddd {

Dungeon3DView::Dungeon3DView() {
    locked_arch_color_index = DungeonMapData::DEFAULT_LOCKED_ARCH_COLOR_INDEX;
}

void Dungeon3DView::_ready() {
    if (camera_controller == nullptr) {
        camera_controller = cast<DungeonCameraMotionController>(get_node_or_null("DungeonCameraMotionController"_s));
    }
    if (_geometry_root == nullptr) {
        _geometry_root = cast<Node3D>(get_node_or_null("GeometryRoot"_s));
    }
    if (_stamp_view == nullptr) {
        _stamp_view = cast<TextureRect>(get_node_or_null("StampView"_s));
    }
    if (_monster_view == nullptr) {
        _monster_view = cast<TextureRect>(get_node_or_null("MonsterView"_s));
    }
}

// Baut die 3D-Geometrie der uebergebenen Ebene neu auf, falls sich die
// Ebene seit dem letzten Aufruf geaendert hat (billige No-Op sonst).
void Dungeon3DView::render_level(Ref<DungeonLevelData> level) {
    if (_geometry_root == nullptr || level == nullptr) {
        return;
    }
    if (_current_level_index == level->level_index && _geometry_root->get_child_count() > 0) {
        return;
    }
    for (Ref<Node> child : _geometry_root->get_children()) {
        _geometry_root->remove_child(child);
        child->queue_free();
    }
    Ref<Node3D> geometry = DungeonGeometryBuilder::build_level_geometry(level);
    _geometry_root->add_child(geometry);
    _current_level_index = level->level_index;
}

void Dungeon3DView::update_camera(Ref<DungeonRuntimeState> state, bool is_turn_only, bool animate) {
    if (camera_controller == nullptr || state == nullptr) {
        return;
    }
    if (animate) {
        camera_controller->animate_to(state->row, state->col, state->facing, is_turn_only);
    } else {
        camera_controller->snap_to(state->row, state->col, state->facing);
    }
}

bool Dungeon3DView::is_camera_busy() {
    return camera_controller != nullptr && camera_controller->is_busy;
}

void Dungeon3DView::set_geometry_visible(bool is_geometry_visible) {
    if (_geometry_root != nullptr) {
        _geometry_root->visible = is_geometry_visible;
    }
    _last_is_lit = is_geometry_visible;
    if (_stamp_view != nullptr) {
        _stamp_view->texture = DungeonStampRenderer::render_viewport(Dictionary(), _last_is_lit);
    }
}

// Zeichnet die originalgetreue 2D-Stempelansicht fuer die aktuelle
// Position/Blickrichtung neu (siehe dungeon_stamp_renderer.gd). Wird vom
// Controller nach jeder Bewegung/Drehung aufgerufen, analog zu
// render_level()/update_camera() fuer die (weiterhin bestehende, aber
// nicht mehr sichtbare) 3D-Darstellung.
void Dungeon3DView::update_stamp_view(Ref<DungeonLevelData> level, Ref<DungeonRuntimeState> state) {
    if (_stamp_view == nullptr || level == nullptr || state == nullptr) {
        return;
    }
    Dictionary mask = DungeonStampRenderer::compute_sight_mask(level, state->row, state->col, state->facing);
    Int fwd_r = DungeonRuntimeState::row_offset(state->facing);
    Int fwd_c = DungeonRuntimeState::col_offset(state->facing);
    Dictionary ladder_tiles = dict(
        {{0, level->get_tile_code(state->row, state->col)},
         {1, level->get_tile_code(state->row + fwd_r, state->col + fwd_c)},
         {2, level->get_tile_code(state->row + fwd_r * 2, state->col + fwd_c * 2)},
         {3, level->get_tile_code(state->row + fwd_r * 3, state->col + fwd_c * 3)},
         {4, level->get_tile_code(state->row + fwd_r * 4, state->col + fwd_c * 4)},
         {5, level->get_tile_code(state->row + fwd_r * 5, state->col + fwd_c * 5)}});
    // **Der Bogen haengt am FUND, nicht am Passierschein** (Nr. 300): hier
    // stand bis zum 2026-09-12 `state.door_pass_flag`. Das trifft in drei
    // von vier Faellen zu -- aber `twnm` Z. 6220 nimmt den Passierschein
    // nach der Reaktion der MAG. RUESTUNG zurueck (`T=.`) und laesst den
    // Bogen stehen, mitsamt einem vierten Zeichen. Genau dort zeichnete der
    // Port nichts.
    _stamp_view->texture =
        DungeonStampRenderer::render_viewport(mask, _last_is_lit, ladder_tiles, locked_arch_color_index, state->door_arch_state);
    // Die Splitter-Ueberlagerung gehoert zum Bildstand DAVOR: im Original
    // schreibt Z. 5552 in den Bildschirm, und der naechste `SYS49650` malt
    // ihn wieder voll. Hier faellt sie deshalb mit der Neuzeichnung weg --
    // und nicht am Ende der Szene, wo sie im Original noch stehenbleibt.
    hide_shard_overlay();
}

// Der Raum hinter der Sonderkachel 5 (Nr. 376) -- auch ohne Licht: Z. 5600
// ruft `SYS49650` direkt auf und geht an der Lichtpruefung Z. 301 vorbei.
void Dungeon3DView::show_special_room_view() {
    if (_stamp_view == nullptr) {
        return;
    }
    hide_shard_overlay();
    _stamp_view->texture = DungeonStampRenderer::render_special_room_view();
}

// Die Schlussszene beim Hinausklettern (Nr. 375).
void Dungeon3DView::show_exit_view(Int light_rows) {
    if (_stamp_view == nullptr) {
        return;
    }
    hide_shard_overlay();
    _stamp_view->texture = DungeonStampRenderer::render_exit_view(light_rows);
}

// Zeigt das Kampfmonster ueber dem Dungeonblick. `color_index` ist der
// C64-Farbindex aus dungeon_monster_stats.json -- der Atlas ist weiss,
// die Faerbung passiert hier per `modulate` (siehe
// DungeonMonsterGraphics-Klassendoku).
void Dungeon3DView::show_combat_monster(Int graphic_id, Int color_index) {
    Ref<AtlasTexture> texture = DungeonMonsterGraphics::build_texture(graphic_id);
    if (texture == nullptr) {
        return;
    }
    _ensure_monster_view();
    if (_monster_view == nullptr) {
        return;
    }
    _monster_view->texture = texture;
    _monster_view->modulate = DungeonMonsterGraphics::get_monster_color(color_index);
    _monster_view->visible = true;
}

void Dungeon3DView::hide_combat_monster() {
    if (_monster_view != nullptr) {
        _monster_view->visible = false;
    }
}

bool Dungeon3DView::is_combat_monster_visible() {
    return _monster_view != nullptr && _monster_view->visible;
}

// Erzeugt die Anzeigeflaeche beim ersten Kampf und setzt sie auf die
// Originalzelle im Sichtfenster (`_stamp_view`, falls vorhanden) -- ohne
// eigenen Hintergrund, damit der Dungeonblick sichtbar bleibt. Zur
// Position siehe MONSTER_CELL_COLUMN/MONSTER_CELL_ROW.
void Dungeon3DView::_ensure_monster_view() {
    if (_monster_view != nullptr && is_instance_valid(_monster_view)) {
        return;
    }
    _monster_view = make<TextureRect>();
    _monster_view->name = "MonsterView"_s;
    _monster_view->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    _monster_view->stretch_mode = TextureRect::STRETCH_KEEP;
    _monster_view->mouse_filter = Control::MOUSE_FILTER_IGNORE;
    _monster_view->custom_minimum_size =
        Vector2(double(DungeonMonsterGraphics::TILE_SIZE * MONSTER_SCALE), double(DungeonMonsterGraphics::TILE_SIZE * MONSTER_SCALE));
    _monster_view->set_size(_monster_view->custom_minimum_size);
    _monster_view->scale = Vector2(double(MONSTER_SCALE), double(MONSTER_SCALE));
    _monster_view->z_index = 20;
    if (_stamp_view != nullptr && is_instance_valid(_stamp_view)) {
        _stamp_view->add_child(_monster_view);
        _monster_view->position = Vector2(double(MONSTER_CELL_COLUMN * CHAR_CELL_SIZE), double(MONSTER_CELL_ROW * CHAR_CELL_SIZE));
    } else {
        add_child(_monster_view);
    }
}

void Dungeon3DView::show_shard_overlay(Ref<Texture2D> texture) {
    if (texture == nullptr) {
        return;
    }
    _ensure_shard_view();
    if (_shard_view == nullptr) {
        return;
    }
    _shard_view->texture = texture;
    _shard_view->visible = true;
}

void Dungeon3DView::hide_shard_overlay() {
    if (_shard_view != nullptr && is_instance_valid(_shard_view)) {
        _shard_view->visible = false;
    }
}

bool Dungeon3DView::is_shard_overlay_visible() {
    return _shard_view != nullptr && is_instance_valid(_shard_view) && _shard_view->visible;
}

// Deckungsgleich mit `_stamp_view` (Ursprung oben links, keine Skalierung)
// -- die Ueberlagerung traegt ihre Position in den Bildpunkten selbst, weil
// der Renderer sie schon in Fensterkoordinaten zeichnet. Sie liegt UNTER
// der Monstergrafik (z_index 20), damit ein Kampf sie nicht verdeckt
// bekommt; die beiden koennen im Original ohnehin nicht zusammentreffen.
void Dungeon3DView::_ensure_shard_view() {
    if (_shard_view != nullptr && is_instance_valid(_shard_view)) {
        return;
    }
    _shard_view = make<TextureRect>();
    _shard_view->name = "ShardView"_s;
    _shard_view->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    _shard_view->stretch_mode = TextureRect::STRETCH_KEEP;
    _shard_view->mouse_filter = Control::MOUSE_FILTER_IGNORE;
    _shard_view->z_index = 10;
    _shard_view->position = Vector2::ZERO;
    if (_stamp_view != nullptr && is_instance_valid(_stamp_view)) {
        _stamp_view->add_child(_shard_view);
    } else {
        add_child(_shard_view);
    }
}

// Alles, was gerade im Sichtfenster steht: die Ansicht und was darueber liegt.
TypedArray<Dictionary> Dungeon3DView::visible_pictures() {
    TypedArray<Dictionary> out;
    if (_stamp_view == nullptr) {
        return out;
    }
    out.append(_picture_of(_stamp_view, WINDOW_ORIGIN));
    for (Ref<Node> child : _stamp_view->get_children()) {
        Ref<TextureRect> rect = cast<TextureRect>(child);
        if (rect != nullptr && rect->visible) {
            out.append(_picture_of(rect, WINDOW_ORIGIN + rect->position));
        }
    }
    return out;
}

Dictionary Dungeon3DView::_picture_of(Ref<TextureRect> rect, Vector2 at) {
    return dict({{"texture"_s, rect->texture}, {"position"_s, at}, {"scale"_s, rect->scale}, {"modulate"_s, rect->modulate}});
}

static const ClassBinder<Dungeon3DView> binder_Dungeon3DView(
    "Dungeon3DView", "res://scripts/dungeon3d/dungeon_3d_view.gd", [](ClassInfo& c) {
        c.field("camera_controller", &Dungeon3DView::camera_controller);
        c.method("is_camera_busy", &Dungeon3DView::is_camera_busy);
        c.field("locked_arch_color_index", &Dungeon3DView::locked_arch_color_index);
        c.method("is_combat_monster_visible", &Dungeon3DView::is_combat_monster_visible);
    });

}  // namespace ddd
