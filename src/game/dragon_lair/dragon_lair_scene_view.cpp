#include "game/dragon_lair/dragon_lair_scene_view.h"

#include "game/death/death_viewport_snapshot.h"
#include "game/map/map_tileset_builder.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

DragonLairSceneView::DragonLairSceneView() {
    _severed = array_of<bool>({false, false, false});
}

const TypedArray<Vector2>& DragonLairSceneView::HEAD_MARKER_LOCAL_POSITION() {
    static const TypedArray<Vector2> value = array_of<Vector2>({Vector2(32.0, 128.0), Vector2(64.0, 128.0), Vector2(96.0, 128.0)});
    return value;
}

const String& DragonLairSceneView::TEXTURE_IDLE() {
    static const String value = ASSET_DIR + "dragon_lair_scene_idle.png"_s;
    return value;
}

const String& DragonLairSceneView::TEXTURE_REVISIT() {
    static const String value = ASSET_DIR + "dragon_lair_scene_revisit.png"_s;
    return value;
}

const String& DragonLairSceneView::MARKER_SWING() {
    static const String value = ASSET_DIR + "dragon_lair_marker_melee_hit.png"_s;
    return value;
}

const String& DragonLairSceneView::MARKER_HIT() {
    static const String value = ASSET_DIR + "dragon_lair_marker_physical_hit.png"_s;
    return value;
}

const String& DragonLairSceneView::MARKER_PARRY() {
    static const String value = ASSET_DIR + "dragon_lair_marker_parry.png"_s;
    return value;
}

const TypedArray<String>& DragonLairSceneView::MARKER_SEVERED() {
    static const TypedArray<String> value = array_of<String>(
        {ASSET_DIR + "dragon_lair_marker_severed_left.png"_s, ASSET_DIR + "dragon_lair_marker_severed_center.png"_s,
         ASSET_DIR + "dragon_lair_marker_severed_right.png"_s});
    return value;
}

const String& DragonLairSceneView::PLAYER_TOKEN_TEXTURE() {
    static const String value = ASSET_DIR + "dragon_lair_player_token.png"_s;
    return value;
}

const TypedArray<Vector2>& DragonLairSceneView::FLAME_ANCHOR_POSITION() {
    static const TypedArray<Vector2> value = array_of<Vector2>({Vector2(28.0, 145.0), Vector2(60.0, 145.0), Vector2(92.0, 145.0)});
    return value;
}

const TypedArray<String>& DragonLairSceneView::FLAME_FRAME_TEXTURES() {
    static const TypedArray<String> value = array_of<String>(
        {ASSET_DIR + "dragon_lair_flame_frame_0.png"_s, ASSET_DIR + "dragon_lair_flame_frame_1.png"_s,
         ASSET_DIR + "dragon_lair_flame_frame_2.png"_s});
    return value;
}

const TypedArray<Int>& DragonLairSceneView::FLAME_WOBBLE_FRAME_SEQUENCE() {
    static const TypedArray<Int> value = array_of<Int>({1, 0, 2, 0});
    return value;
}

const Color& DragonLairSceneView::FLAME_COLOR_RED() {
    static const Color value = C64Palette::COLORS()[2];
    return value;
}

const Color& DragonLairSceneView::FLAME_COLOR_LIGHTRED() {
    static const Color value = C64Palette::COLORS()[10];
    return value;
}

const Color& DragonLairSceneView::FLAME_COLOR_CALM() {
    static const Color value = C64Palette::COLORS()[0];
    return value;
}

void DragonLairSceneView::_ready() {
    _build_nodes();
    refresh_from_heads(array({100, 100, 100}));
}

void DragonLairSceneView::_build_nodes() {
    _background_rect = make<TextureRect>();
    _background_rect->name = "SceneBackground"_s;
    _background_rect->texture = cast<Texture2D>(load(TEXTURE_IDLE()));
    _background_rect->position = VIEWPORT_ORIGIN;
    _background_rect->set_size(VIEWPORT_SIZE);
    _background_rect->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    add_child(_background_rect);
    _marker_rects.clear();
    for (Int i = 0; i < 3; ++i) {
        Ref<TextureRect> rect = make<TextureRect>();
        rect->name = "HeadMarker%d"_s % i;
        rect->position = VIEWPORT_ORIGIN + HEAD_MARKER_LOCAL_POSITION()[i];
        rect->set_size(MARKER_SIZE);
        rect->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
        rect->visible = false;
        add_child(rect);
        _marker_rects.append(rect);
    }
    _attack_marker = make<TextureRect>();
    _attack_marker->name = "AttackMarker"_s;
    _attack_marker->set_size(MARKER_SIZE);
    _attack_marker->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    _attack_marker->visible = false;
    add_child(_attack_marker);
    _flame_rects.clear();
    for (Int i = 0; i < 3; ++i) {
        Ref<TextureRect> flame = make<TextureRect>();
        flame->name = "Flame%d"_s % i;
        flame->position = VIEWPORT_ORIGIN + FLAME_ANCHOR_POSITION()[i];
        flame->set_size(FLAME_FRAME_SIZE);
        flame->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
        flame->visible = false;
        flame->z_index = 5;
        add_child(flame);
        _flame_rects.append(flame);
    }
    _player_token = make<TextureRect>();
    _player_token->name = "PlayerToken"_s;
    _player_token->texture = cast<Texture2D>(load(PLAYER_TOKEN_TEXTURE()));
    _player_token->set_size(PLAYER_TOKEN_SIZE);
    _player_token->texture_filter = CanvasItem::TEXTURE_FILTER_NEAREST;
    // Unter den Flammen: Z. 11121 `POKEV+27,.` legt die Sprites VOR die
    // Zeichen, die Flamme verdeckt die Figur vor dem Kopf (Nr. 402, mit
    // Bildern aus VICE bestaetigt; bis dahin stand sie bewusst darueber).
    _player_token->z_index = 4;
    add_child(_player_token);
}

// Bewegt die Spielfigur zur originalgetreuen Pixelposition fuer die
// gegebene DragonLairEncounterState.column/row (siehe PLAYER_CELL_PIXELS-
// Klassendoku fuer die Koordinatenherleitung). Von
// dragon_lair_controller.gd nach jedem erfolgreichen Zug aufgerufen.
void DragonLairSceneView::update_player_position(Int column, Int row) {
    if (_player_token == nullptr) {
        return;
    }
    _player_token->position = VIEWPORT_ORIGIN + Vector2(double(column * PLAYER_CELL_PIXELS), double(row * PLAYER_CELL_PIXELS));
}

// Synchronisiert die dauerhaften "Kopf abgeschlagen"-Marker mit dem
// tatsaechlichen Vitalitaetszustand (DragonLairEncounterState.heads).
void DragonLairSceneView::refresh_from_heads(Array heads) {
    for (Int i = 0; i < 3; ++i) {
        bool alive = i < heads.size() ? to_int(heads[i]) > 0 : true;
        if (!alive && !_severed[i]) {
            _severed.set(i, true);
            _marker_rects[i]->texture = cast<Texture2D>(load(MARKER_SEVERED()[i]));
            _marker_rects[i]->visible = true;
        }
    }
}

// Die Zeichen eines Angriffs, eine Phase nach der anderen; danach der
// Zustand der Koepfe. Das Zeichen steht ein Feld ueber der Figur
// (Z. 310/312 `Y+Y`), auch bei "VERFEHLT!" und neben den Koepfen.
// `phases`: je Eintrag [Textur, Sekunden, Farbfaktor].
Task<void> DragonLairSceneView::play_attack_markers(Int column, Int row, Array phases, Array heads) {
    _marker_run += 1;
    Int run = _marker_run;
    _attack_marker->position = VIEWPORT_ORIGIN + Vector2(double(column), double(row - 1)) * PLAYER_CELL_PIXELS;
    for (Variant phase : phases) {
        _attack_marker->texture = cast<Texture2D>(load(to_string(phase[0])));
        _attack_marker->modulate = phase[2].to<Color>();
        _attack_marker->visible = true;
        if (is_inside_tree() && !co_await _wait(to_float(phase[1]))) {
            co_return;
        }
        if (run != _marker_run) {
            break;
        }
    }
    refresh_from_heads(heads);
    if (run == _marker_run) {
        _attack_marker->visible = false;
    }
}

// Originalgetreuer Feueratem-Effekt, per Quellcode Z. 2020-2032
// (`ddd.twnn.prg`) rekonstruiert und per Nutzerkorrektur (2026-08-02)
// gegengeprueft:
//
// - `Z` (Zeile 2020) ist eine Bitmaske der LEBENDEN Koepfe -- nur deren
//   Sprite wird ueberhaupt aktiviert (`POKEV+21,Z`). Ein toter Kopf
//   speit nie Feuer (Nutzerbestaetigung), siehe `heads`-Parameter unten.
// - Die Flamme ist NICHT durchgehend gleich lang: Sprite-Y-Expand
//   (`POKEV+23,7`/`POKEV+23,.`) wird NACH dem ersten Wobble aktiviert und
//   VOR dem letzten Wobble wieder deaktiviert -- ergibt exakt drei
//   Laengenphasen kurz->lang->kurz (Nutzerkorrektur bestaetigt dieses aus
//   dem Quellcode abgeleitete Muster). Die Randfarbe wechselt nur waehrend
//   der langen Phase Rot->Hellrot->Rot (Zeile 2028-2032).
// - Randfarbflash gilt fuer den GESAMTEN Bildschirm, nicht nur die
//   Kartenbox (siehe IngameScreen.set_background_color()).
//
// Bewusst rein dekorativ und nie awaited vom Aufrufer (siehe
// dragon_lair_controller.gd::_dragon_retaliate()): Schaden/Tod duerfen
// nicht auf die Animationsdauer warten. Da die Szene waehrend der
// Animation (Szenenwechsel bei Sieg/Rauswurf/Tod) freigegeben werden
// kann, prueft jeder Fortsetzungspunkt `is_instance_valid(self)`, bevor
// auf Kindknoten zugegriffen wird.
Task<void> DragonLairSceneView::play_flame_breath_effect(Ref<IngameScreen> ingame_screen, Array heads) {
    if (ingame_screen == nullptr || !is_instance_valid(Ref<DragonLairSceneView>(this))) {
        co_return;
    }
    TypedArray<bool> alive;
    for (Int i = 0; i < 3; ++i) {
        alive.append(i < heads.size() ? to_int(heads[i]) > 0 : false);
    }
    if (!alive.has(true)) {
        co_return;
    }
    Color original_color = ingame_screen->get_background_color();
    _show_flames(alive, FLAME_FRAME_SIZE);
    if (!co_await _play_wobble_phase(alive, FLAME_FRAME_SIZE)) {
        co_return;
    }
    _set_flame_size(alive, FLAME_FRAME_SIZE_EXPANDED);
    Array color_sequence = array({FLAME_COLOR_RED(), FLAME_COLOR_LIGHTRED(), FLAME_COLOR_RED()});
    for (Variant color : color_sequence) {
        if (!is_instance_valid(Ref<DragonLairSceneView>(this)) || !is_instance_valid(ingame_screen)) {
            co_return;
        }
        ingame_screen->set_background_color(color.to<Color>());
        if (!co_await _play_wobble_phase(alive, FLAME_FRAME_SIZE_EXPANDED)) {
            co_return;
        }
    }
    _set_flame_size(alive, FLAME_FRAME_SIZE);
    if (is_instance_valid(ingame_screen)) {
        ingame_screen->set_background_color(FLAME_COLOR_CALM());
    }
    if (!co_await _play_wobble_phase(alive, FLAME_FRAME_SIZE)) {
        co_return;
    }
    if (!is_instance_valid(Ref<DragonLairSceneView>(this))) {
        co_return;
    }
    _hide_all_flames();
    if (is_instance_valid(ingame_screen)) {
        ingame_screen->set_background_color(original_color);
    }
}

// Ein "GOSUB2300"-Aequivalent: zyklt die Flamme durch
// FLAME_WOBBLE_FRAME_SEQUENCE (Frame1->Frame0->Frame2->Frame0), je
// Teilschritt FLAME_PHASE_SECONDS/4 -- siehe FLAME_ANCHOR_POSITION-
// Klassendoku. `size` haelt die aktuelle Y-Expand-Laenge (unveraendert
// waehrend des Wobbelns, nur die Frame-Grafik wechselt).
Task<bool> DragonLairSceneView::_play_wobble_phase(TypedArray<bool> alive, Vector2 size) {
    double step_seconds = FLAME_PHASE_SECONDS / FLAME_WOBBLE_FRAME_SEQUENCE().size();
    for (Int frame_index : FLAME_WOBBLE_FRAME_SEQUENCE()) {
        if (!is_instance_valid(Ref<DragonLairSceneView>(this))) {
            co_return false;
        }
        _set_flame_frame(alive, frame_index, size);
        if (!co_await _wait(step_seconds)) {
            co_return false;
        }
    }
    co_return true;
}

void DragonLairSceneView::_show_flames(TypedArray<bool> alive, Vector2 size) {
    for (Int i = 0; i < 3; ++i) {
        _flame_rects[i]->visible = alive[i];
    }
    _set_flame_frame(alive, 0, size);
}

void DragonLairSceneView::_set_flame_frame(TypedArray<bool> alive, Int frame_index, Vector2 size) {
    if (!is_instance_valid(Ref<DragonLairSceneView>(this))) {
        return;
    }
    Ref<Resource> texture = load(FLAME_FRAME_TEXTURES()[frame_index]);
    for (Int i = 0; i < 3; ++i) {
        if (!alive[i]) {
            continue;
        }
        Ref<TextureRect> rect = _flame_rects[i];
        rect->texture = cast<Texture2D>(texture);
        rect->set_size(size);
    }
}

void DragonLairSceneView::_set_flame_size(TypedArray<bool> alive, Vector2 size) {
    for (Int i = 0; i < 3; ++i) {
        if (alive[i]) {
            _flame_rects[i]->set_size(size);
        }
    }
}

void DragonLairSceneView::_hide_all_flames() {
    for (Ref<TextureRect> rect : _flame_rects) {
        rect->visible = false;
    }
}

// Wartet `seconds`, gibt `false` zurueck, wenn die Szene waehrenddessen
// freigegeben wurde (Aufrufer muss dann sofort abbrechen).
Task<bool> DragonLairSceneView::_wait(double seconds) {
    Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
    if (tree == nullptr) {
        co_return false;
    }
    co_await tree->create_timer(seconds)->timeout;
    co_return is_instance_valid(Ref<DragonLairSceneView>(this)) && is_inside_tree();
}

// Ein Bild der Rettungsdemo (Abweichung Nr. 402): `block` ist einer der
// Bloecke aus `data/dungeons/dragon_lair_rescue_frames.json`, `index` der
// Schritt darin. Die Bilder enthalten Figur, Prinzessin und Wundmarken, die
// eigene Spielfigur und die Marker treten deshalb zurueck.
void DragonLairSceneView::show_rescue_frame(String block, Int index) {
    if (_rescue_frames.is_empty()) {
        _rescue_frames = JSON::parse_string(FileAccess::get_file_as_string(RESCUE_FRAMES_PATH)).to<Dictionary>();
    }
    Array frames = invoke(_rescue_frames["blocks"_s], "get"_s, block, Array()).to<Array>();
    if (index < 0 || index >= frames.size()) {
        return;
    }
    Int frame = to_int(frames[index]);
    Int columns = to_int(_rescue_frames["columns"_s]);
    Vector2 cell = Vector2(double(imod(frame, columns)), double(idiv(frame, columns)));
    Ref<AtlasTexture> texture = make<AtlasTexture>();
    texture->atlas = cast<Texture2D>(load(to_string(_rescue_frames["image"_s])));
    texture->region = Rect2(cell * VIEWPORT_SIZE, VIEWPORT_SIZE);
    _background_rect->texture = texture;
    _player_token->visible = false;
    for (Ref<TextureRect> rect : _marker_rects) {
        rect->visible = false;
    }
}

// Nr. 533: Z. 1800 druckt bei der Flucht zwei Zeilen Hoehlenboden ueber die
// Figur -- der Hort steht danach ohne sie da, bis die Taste kommt.
void DragonLairSceneView::remove_player() {
    if (_player_token != nullptr) {
        _player_token->visible = false;
    }
}

// Nr. 504: Z. 2052 druckt `{9B}{12}Ü^{11}{9D}{9D}_ ` auf das Feld der Figur --
// bis auf den Farbton dieselbe liegende Gestalt wie Kachel 26 der Weltkarte.
// Danach bleibt das Bild hinter der Todesmeldung stehen.
void DragonLairSceneView::lay_player_down() {
    if (_player_token == nullptr) {
        return;
    }
    Ref<AtlasTexture> fallen = make<AtlasTexture>();
    fallen->atlas = cast<Texture2D>(load(MapTilesetBuilder::ACTOR_ATLAS_PATH));
    fallen->region = Rect2(
        Vector2(double(MapTilesetBuilder::get_actor_atlas_x_for_graphic_id(MapTilesetBuilder::PLAYER_DOWN_GRAPHIC_ID)), 0.0)
            * PLAYER_TOKEN_SIZE,
        PLAYER_TOKEN_SIZE);
    _player_token->texture = fallen;
    _player_token->modulate = C64Palette::color(DeathViewportSnapshot::CORPSE_COLOR_INDEX);
}

// Das stehende Bild fuer den Todesbildschirm, von hinten nach vorn.
TypedArray<Dictionary> DragonLairSceneView::visible_pictures() {
    TypedArray<Dictionary> out;
    for (Ref<TextureRect> rect : each<TextureRect>(array({_background_rect}) + _marker_rects + array({_player_token}))) {
        if (rect != nullptr && rect->visible && rect->texture != nullptr) {
            out.append(dict(
                {{"texture"_s, rect->texture}, {"position"_s, rect->position}, {"scale"_s, rect->scale}, {"modulate"_s, rect->modulate}}));
        }
    }
    return out;
}

// Permanenter "Kadaver"-Zustand (alle drei Koepfe abgeschlagen, siehe
// VICE-Dokument Abschnitt 3.10) -- NUR fuer den erneuten, bereits
// erledigten Besuch: hier fehlen Prinzessin und Fesseln. Beim Sieg selbst
// bleibt die Kampfszene stehen (Nr. 402, bis dahin verschwand die
// Prinzessin im Augenblick des Sieges). Die drei Wundmarken sind bereits
// Teil dieses Hintergrundbilds, daher keine zusaetzlichen Kopf-Marker
// noetig.
void DragonLairSceneView::show_defeated_scene() {
    _background_rect->texture = cast<Texture2D>(load(TEXTURE_REVISIT()));
    for (Int i = 0; i < 3; ++i) {
        _severed.set(i, true);
        _marker_rects[i]->visible = false;
    }
}

static const ClassBinder<DragonLairSceneView> binder_DragonLairSceneView(
    "DragonLairSceneView", "res://scripts/dragon_lair/dragon_lair_scene_view.gd", [](ClassInfo& c) {
        c.field("_background_rect", &DragonLairSceneView::_background_rect);
        c.field("_player_token", &DragonLairSceneView::_player_token);
    });

}  // namespace ddd
